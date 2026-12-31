// no-port-check: NereusSDR-original. See NeuralVoiceChannel.h.
// =================================================================
// src/core/voice/NeuralVoiceChannel.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Created (R-DV-04 to R-DV-07). AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-12-31  J.J. Boyd (KG4VCF)  Encodes on the Core's one encoder thread
//                 (VoiceEncodeWorker), short converters, an over that ends
//                 while the next begins. AI-assisted implementation via
//                 Anthropic Claude Code.
// =================================================================

#include "core/voice/NeuralVoiceChannel.h"

#include "core/RadeRxWorker.h"
#include "core/Resampler.h"
#include "core/voice/VoiceEncodeWorker.h"

#include <QLoggingCategory>
#include <QMetaObject>
#include <QPointer>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <deque>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace NereusSDR {

namespace {

Q_LOGGING_CATEGORY(lcVoiceChannel, "nereus.voicechannel")

constexpr int kAudioRate = 24000;
constexpr int kStereoFrameBytes = 2 * int(sizeof(float));
// The most samples given to a resampler at once.
constexpr int kResamplerMaxBlock = 16384;

// When a signal is found, the decoder hands over the speech it had stored,
// up to seconds of it. Of more than 500 ms only the last 300 ms is played.
// HamDV's numbers: src/vocoders/VoiceCodecReceiveStep.cpp, CATCH_UP_SAMPLES
// and KEEP_SAMPLES [@1ccbde3e].
constexpr size_t kCatchUpSpeech16k = 8000;
constexpr size_t kKeepSpeech16k = 4800;

// Speech comes in steps of 120 ms and is played block by block. Playing
// starts so that this much is still waiting when the next step comes.
constexpr int kStepFrames24k = VoiceCodec::kStepSpeech16k * 3 / 2;
constexpr int kSpareFrames24k = kAudioRate / 100;

// Signal and offset are sent when they change, and this often otherwise, so
// that a view which starts listening hears the current values.
constexpr int kMetricsRefreshSamples8k = VoiceCodec::kModemRate;
// How often the decoder's counters are logged.
constexpr int kLogEverySamples8k = 10 * VoiceCodec::kModemRate;

// The most microphone audio that waits for the encoder, one second.
constexpr qsizetype kTxQueueMaxBytes = VoiceCodec::kSpeechRate * qsizetype(sizeof(int16_t));

// Silence after the end of an over. The transmitter holds back about 65 ms of
// the signal, and the radio unkeys once this has gone in: without it the last
// of the end marker would be cut.
constexpr int kSilenceAfterEnd8k = VoiceCodec::kModemRate * 80 / 1000;

#ifdef NEREUS_BUILD_TESTS
std::mutex s_openerMutex;
NeuralVoiceChannel::Opener s_opener;
#endif

std::unique_ptr<VoiceCodec> openCodec(DSPMode mode, const QString& modelPath)
{
#ifdef NEREUS_BUILD_TESTS
    NeuralVoiceChannel::Opener opener;
    {
        std::lock_guard<std::mutex> lock(s_openerMutex);
        opener = s_opener;
    }
    if (opener) {
        return opener(mode, modelPath);
    }
#endif
    return VoiceCodec::open(mode, modelPath);
}

// Decoded speech, 24 kHz stereo, on its way from steps to blocks.
class SpeechQueue {
public:
    void clear()
    {
        m_frames.clear();
        m_state = State::Empty;
    }
    // What waited is replaced, not followed: the decoder caught up.
    void restart() { m_frames.clear(); }
    void append(const QByteArray& stereo24k) { m_frames.append(stereo24k); }

    // The next block. `more`: the decoder follows a signal, so more will come.
    QByteArray take(int frames, bool more)
    {
        const int have = int(m_frames.size() / kStereoFrameBytes);
        if (m_state == State::Empty && have > 0) {
            // Wait here, before the first word, rather than run dry in it.
            m_state = State::Starting;
            m_wait = std::max(0, kStepFrames24k + kSpareFrames24k - have);
        }
        if (m_state == State::Starting && (m_wait <= 0 || !more)) {
            m_state = State::Playing;
        }
        QByteArray block(qsizetype(frames) * kStereoFrameBytes, '\0');
        if (m_state == State::Starting) {
            m_wait -= frames;
        } else if (m_state == State::Playing) {
            const qsizetype bytes = std::min(block.size(), m_frames.size());
            std::copy_n(m_frames.constData(), bytes, block.data());
            m_frames.remove(0, bytes);
            if (bytes < block.size()) {
                m_state = State::Empty;
            }
        }
        return block;
    }

private:
    enum class State { Empty, Starting, Playing };
    QByteArray m_frames;
    State m_state{State::Empty};
    int m_wait{0};
};

QByteArray toStereo24k(Resampler& up, const float* mono, size_t samples)
{
    QByteArray out;
    for (size_t at = 0; at < samples; at += kResamplerMaxBlock) {
        const int n = int(std::min(samples - at, size_t(kResamplerMaxBlock)));
        out.append(up.processMonoToStereo(mono + at, n));
    }
    return out;
}

// The rest of what `up` was given.
QByteArray flushStereo24k(Resampler& up)
{
    const std::vector<float> zeros(size_t(up.latencyInputSamples()), 0.0f);
    QByteArray out = toStereo24k(up, zeros.data(), zeros.size());
    up.clear();
    return out;
}

}  // namespace

// What the receiver learned during one block, for the main thread.
struct NeuralVoiceChannel::RxReport {
    struct Item {
        std::optional<bool> sync;
        std::optional<std::pair<float, float>> signal;  // dB, Hz
        std::optional<std::pair<QString, QString>> station;
    };
    std::vector<Item> items;
};

// Everything the threads use. Each thread holds it by shared_ptr, so it
// outlives the channel for as long as one of them is still at work.
struct NeuralVoiceChannel::Engine {
    explicit Engine(NeuralVoiceChannel* owner)
        : channel(owner)
    {
    }

    // ── The way back to the channel ────────────────────────────────────────
    // Null once the channel is closed. Held only while something is handed
    // over, never while a codec works, so closing waits for no more than that.
    std::mutex channelMutex;
    NeuralVoiceChannel* channel;

    // Runs `call` with the channel on the main thread, later, unless the
    // channel is closed by then.
    template <typename Call>
    void post(Call call)
    {
        std::lock_guard<std::mutex> lock(channelMutex);
        if (NeuralVoiceChannel* const target = channel) {
            QMetaObject::invokeMethod(target, [target, call = std::move(call)]() mutable {
                call(target);
            }, Qt::QueuedConnection);
        }
    }

    // ── The codec ──────────────────────────────────────────────────────────
    // The opened codec waits here until the decoder or the encoder takes it
    // over, so that handing it over never waits for either.
    std::mutex incomingMutex;
    std::unique_ptr<VoiceCodec> incoming;

    // A library's receiver and transmitter are one object, for one thread at
    // a time. Held while it works; never taken on the main thread.
    std::mutex codecMutex;
    std::unique_ptr<VoiceCodec> codec;

    // codecMutex held.
    bool haveCodec()
    {
        std::unique_ptr<VoiceCodec> fresh;
        {
            std::lock_guard<std::mutex> lock(incomingMutex);
            fresh = std::move(incoming);
        }
        if (fresh) {
            codec = std::move(fresh);
            rxFresh = true;
            encodingOver = 0;
            overOpen = false;
            idCallsign.clear();
            idGrid.clear();
        }
        return codec != nullptr;
    }

    // ── Receive: codecMutex, except the atomics ────────────────────────────
    // Counts resetRx() in its upper 24 bits; the low 8 are RADE's receive
    // policy and stay 0 here.
    std::atomic<quint32> rxRevision{0};
    quint32 rxDecodedRevision{0};
    bool rxFresh{true};
    Resampler down{kAudioRate, VoiceCodec::kModemRate, kResamplerMaxBlock};
    Resampler speechUp{VoiceCodec::kSpeechRate, kAudioRate, kResamplerMaxBlock};
    SpeechQueue queue;
    std::vector<float> mono;
    std::vector<float> speech16k;
    bool sync{false};
    std::optional<std::pair<float, float>> signalSent;
    int sinceSignalSent{0};
    QString callsignSent;
    QString gridSent;
    int sinceLog{0};

    QByteArray decodeBlock(const QByteArray& iqSamples, quint32 revision,
                           const RadeRxBridge* bridge, int channelId);
    void note(const VoiceStatus& now, int samples8k, RxReport& report);
    void restartReceiver(quint32 revision);

    // ── Transmit ───────────────────────────────────────────────────────────
    struct TxItem {
        quint64 over{0};
        QByteArray speech;  // empty: the end of the over
    };
    std::mutex txMutex;  // the queue; held only to move items
    std::deque<TxItem> txItems;
    qsizetype txWaitingBytes{0};
    QString txCallsign;
    QString txGrid;
    // The over that takes speech now.
    std::atomic<quint64> txOver{1};
    // The first over that is still to be sent: txOver, or the one before while
    // that is ending. An item, or encoded audio, of an earlier one is dropped.
    std::atomic<quint64> txFirstOver{1};
    // Encoder thread, under codecMutex.
    quint64 encodingOver{0};
    bool overOpen{false};  // encodingOver has not ended
    // What the codec was last given.
    QString idCallsign;
    QString idGrid;
    Resampler modemUp{VoiceCodec::kModemRate, kAudioRate, kResamplerMaxBlock,
                      Resampler::kWideTransitionPercent};

    void encodeNext();
    QByteArray encodeItem(const TxItem& item);
    void applyTxId();
    void checkTxId();
};

// ── Receive, on the decoder thread ──────────────────────────────────────────

void NeuralVoiceChannel::Engine::restartReceiver(quint32 revision)
{
    codec->resetRx();
    down.clear();
    speechUp.clear();
    queue.clear();
    sync = false;
    signalSent.reset();
    callsignSent.clear();
    gridSent.clear();
    rxDecodedRevision = revision;
    rxFresh = false;
}

void NeuralVoiceChannel::Engine::note(const VoiceStatus& now, int samples8k, RxReport& report)
{
    RxReport::Item item;
    const bool changed = now.sync != sync;
    if (changed) {
        sync = now.sync;
        item.sync = now.sync;
        if (sync) {
            // The slice forgets the station when a signal starts. One the
            // library still names is the same over, and is reported again.
            callsignSent.clear();
            gridSent.clear();
        }
    }
    sinceSignalSent += samples8k;
    const std::pair<float, float> signal{now.snrDb, now.offsetHz};
    if (now.sync
        && (changed || signalSent != signal || sinceSignalSent >= kMetricsRefreshSamples8k)) {
        item.signal = signal;
        signalSent = signal;
        sinceSignalSent = 0;
    }
    // Read whether or not the signal is still there: NORA V2, and PACE V1 on
    // weak signals, may give the callsign only as the over ends. Sent when it
    // is new, and again if the grid square follows it later. The library
    // clears it when the next over begins, and then it is new again.
    if (now.callsign.isEmpty()) {
        if (now.sync && !changed && !callsignSent.isEmpty()) {
            // The next over began with no loss of signal in between.
            item.station.emplace();
        }
        callsignSent.clear();
        gridSent.clear();
    } else if (now.callsign != callsignSent || (!now.grid.isEmpty() && now.grid != gridSent)) {
        callsignSent = now.callsign;
        gridSent = now.grid;
        item.station = std::pair{now.callsign, now.grid};
    }
    if (item.sync || item.signal || item.station) {
        report.items.push_back(std::move(item));
    }
}

QByteArray NeuralVoiceChannel::Engine::decodeBlock(const QByteArray& iqSamples, quint32 revision,
                                                   const RadeRxBridge* bridge, int channelId)
{
    const int frames = int(iqSamples.size() / kStereoFrameBytes);
    if (frames <= 0) {
        return {};
    }
    quint64 waveformToken = 0;
    {
        std::lock_guard<std::mutex> lock(channelMutex);
        if (channel == nullptr) {
            return {};
        }
        waveformToken = channel->m_speechWaveform.bindingToken();
    }
    const qint64 waveformNs = waveformToken != 0 ? waveformNowNs() : 0;

    RxReport report;
    QByteArray speech;  // as decoded, for the waveform displays
    QByteArray block;
    {
        std::lock_guard<std::mutex> lock(codecMutex);
        if (!haveCodec() || revision != rxRevision.load()) {
            return {};
        }
        if (rxFresh || rxDecodedRevision != revision) {
            restartReceiver(revision);
        }

        // The audio is in the first of each pair; the second is zero.
        mono.resize(size_t(frames));
        const auto* pairs = reinterpret_cast<const float*>(iqSamples.constData());
        for (int i = 0; i < frames; ++i) {
            const float sample = pairs[2 * i];
            // One bad sample would stay in the filters.
            mono[size_t(i)] = std::isfinite(sample) ? sample : 0.0f;
        }
        for (int from = 0; from < frames; from += kResamplerMaxBlock) {
            const QByteArray modem = down.process(mono.data() + from,
                                                  std::min(kResamplerMaxBlock, frames - from));
            const auto* modem8k = reinterpret_cast<const float*>(modem.constData());
            const int samples = int(modem.size() / qsizetype(sizeof(float)));
            for (int at = 0; at < samples; at += VoiceCodec::kStepModem8k) {
                const int n = std::min(VoiceCodec::kStepModem8k, samples - at);
                codec->decode(modem8k + at, n, speech16k);
                const float* first = speech16k.data();
                size_t count = speech16k.size();
                if (count > kCatchUpSpeech16k) {
                    // Speech still waiting from an earlier piece is older
                    // still, and would keep the rest of the over late.
                    queue.restart();
                    first += count - kKeepSpeech16k;
                    count = kKeepSpeech16k;
                }
                QByteArray stereo;
                if (count > 0) {
                    stereo = toStereo24k(speechUp, first, count);
                }
                const bool hadSync = sync;
                note(codec->status(), n, report);
                if (hadSync && !sync) {
                    // The end of the last word is still in the resampler.
                    stereo.append(flushStereo24k(speechUp));
                }
                if (!stereo.isEmpty()) {
                    queue.append(stereo);
                    if (waveformToken != 0) {
                        speech.append(stereo);
                    }
                }
                sinceLog += n;
            }
        }
        block = queue.take(frames, sync);

        if (sinceLog >= kLogEverySamples8k) {
            sinceLog = 0;
            qCInfo(lcVoiceChannel).noquote()
                << QStringLiteral("channel=%1 silentSlots=%2 playedSlots=%3 lateDrops=%4 "
                                  "inputDrops=%5 outputDrops=%6 synced=%7")
                       .arg(channelId)
                       .arg(bridge != nullptr ? bridge->silentSlots() : 0)
                       .arg(bridge != nullptr ? bridge->playedSlots() : 0)
                       .arg(bridge != nullptr ? bridge->lateDrops() : 0)
                       .arg(bridge != nullptr ? bridge->inputDrops() : 0)
                       .arg(bridge != nullptr ? bridge->outputDrops() : 0)
                       .arg(sync ? QStringLiteral("yes") : QStringLiteral("no"));
        }
    }

    if (!report.items.empty()) {
        post([report = std::move(report), revision](NeuralVoiceChannel* target) {
            target->deliver(report, revision);
        });
    }
    std::lock_guard<std::mutex> lock(channelMutex);
    if (channel == nullptr || revision != rxRevision.load()) {
        return {};
    }
    if (!speech.isEmpty()) {
        channel->m_speechWaveform.appendFloat(waveformToken,
            reinterpret_cast<const float*>(speech.constData()),
            int(speech.size() / kStereoFrameBytes), 2, waveformNs, true);
    }
    emit channel->rxSpeechReady(block);
    return block;
}

// ── Transmit, on the encoder thread ─────────────────────────────────────────

QByteArray NeuralVoiceChannel::Engine::encodeItem(const TxItem& item)
{
    std::lock_guard<std::mutex> lock(codecMutex);
    if (!haveCodec()) {
        return {};
    }
    if (encodingOver != item.over) {
        applyTxId();
        codec->resetTx();
        modemUp.clear();
        encodingOver = item.over;
        overOpen = true;
    }

    std::vector<float> modem8k;
    if (item.speech.isEmpty()) {
        codec->encodeEnd(modem8k);
        overOpen = false;
        applyTxId();  // one set during the over
        modem8k.resize(modem8k.size() + size_t(kSilenceAfterEnd8k), 0.0f);
        QByteArray out = toStereo24k(modemUp, modem8k.data(), modem8k.size());
        out.append(flushStereo24k(modemUp));
        return out;
    }
    const auto* pcm = reinterpret_cast<const int16_t*>(item.speech.constData());
    const size_t samples = size_t(item.speech.size()) / sizeof(int16_t);
    std::vector<float> speech(samples);
    std::transform(pcm, pcm + samples, speech.begin(),
                   [](int16_t sample) { return float(sample) / 32768.0f; });
    QByteArray out;
    for (size_t at = 0; at < samples; at += VoiceCodec::kStepSpeech16k) {
        const int n = int(std::min(samples - at, size_t(VoiceCodec::kStepSpeech16k)));
        codec->encode(speech.data() + at, n, modem8k);
        out.append(toStereo24k(modemUp, modem8k.data(), modem8k.size()));
    }
    return out;
}

// codecMutex held. Between overs only: the libraries send the callsign in
// parts, and a new one would start in the middle.
void NeuralVoiceChannel::Engine::applyTxId()
{
    QString callsign;
    QString grid;
    {
        std::lock_guard<std::mutex> lock(txMutex);
        callsign = txCallsign;
        grid = txGrid;
    }
    if (callsign == idCallsign && grid == idGrid) {
        return;
    }
    idCallsign = callsign;
    idGrid = grid;
    const bool canSend = codec->setTxId(callsign, grid);
    if (!canSend) {
        qCInfo(lcVoiceChannel) << "this callsign cannot be sent in this mode:" << callsign;
    }
    post([canSend](NeuralVoiceChannel* target) { emit target->txIdChecked(canSend); });
}

void NeuralVoiceChannel::Engine::checkTxId()
{
    std::lock_guard<std::mutex> lock(codecMutex);
    if (haveCodec() && (!overOpen || encodingOver < txFirstOver.load())) {
        applyTxId();
    }
}

// One item of the queue. There is a job for each; one that was dropped since
// leaves its job nothing to do.
void NeuralVoiceChannel::Engine::encodeNext()
{
    TxItem item;
    {
        std::lock_guard<std::mutex> lock(txMutex);
        if (txItems.empty()) {
            return;
        }
        item = std::move(txItems.front());
        txItems.pop_front();
        txWaitingBytes -= item.speech.size();
    }
    if (item.over < txFirstOver.load()) {
        return;
    }
    const bool isEnd = item.speech.isEmpty();
    const QByteArray modem = encodeItem(item);
    // The end is reported even without a codec: the radio waits for it.
    if (isEnd || !modem.isEmpty()) {
        post([modem, over = item.over, isEnd](NeuralVoiceChannel* target) {
            target->deliverModem(modem, over, isEnd);
        });
    }
}

// ── The channel, on the main thread ─────────────────────────────────────────

NeuralVoiceChannel::NeuralVoiceChannel(DSPMode mode, QObject* parent)
    : DigitalVoiceChannel(parent)
    , m_mode(mode)
    , m_engine(std::make_shared<Engine>(this))
{
}

NeuralVoiceChannel::~NeuralVoiceChannel()
{
    cancelOpening();
    {
        std::lock_guard<std::mutex> lock(m_engine->channelMutex);
        m_engine->channel = nullptr;
    }
    m_active = false;
    m_synced = false;  // stopRxWorker() has nothing to report now
    stopRxWorker();
    dropTxAudio();
}

void NeuralVoiceChannel::cancelOpening()
{
    if (m_openingCancelled) {
        m_openingCancelled->store(true);
        m_openingCancelled.reset();
    }
}

void NeuralVoiceChannel::openAsync(const QString& modelPath)
{
    cancelOpening();
    m_modelPath = modelPath;
    m_openingCancelled = std::make_shared<std::atomic<bool>>(false);
    runInVoiceBackground([engine = m_engine, cancelled = m_openingCancelled, mode = m_mode, modelPath] {
        if (cancelled->load()) {
            return;  // closed, or asked for another file, while waiting
        }
        // Shared only because an event must be copyable.
        auto codec = std::make_shared<std::unique_ptr<VoiceCodec>>(openCodec(mode, modelPath));
        engine->post([codec, cancelled](NeuralVoiceChannel* target) {
            if (cancelled->load()) {
                return;
            }
            if (!*codec) {
                emit target->openFailed();
                return;
            }
            {
                std::lock_guard<std::mutex> lock(target->m_engine->incomingMutex);
                target->m_engine->incoming = std::move(*codec);
            }
            target->m_active = true;
            const QPointer<NeuralVoiceChannel> alive(target);
            target->resetRx();  // a model replaced during an over starts over
            if (alive) {
                target->checkTxId();
                emit target->opened();
            }
        });
    });
}

void NeuralVoiceChannel::startRxWorker()
{
    if (m_rxWorker) {
        return;
    }
    // The worker outlives the channel when it is closed during a block, so
    // what it runs holds the Engine and never the channel.
    const auto bridgeOf = std::make_shared<std::weak_ptr<RadeRxBridge>>();
    m_rxWorker = std::make_unique<RadeRxWorker>(
        [engine = m_engine, bridgeOf, id = channelId()](const QByteArray& iq,
                                                        const RadeRxBridge::Header& header) {
            const std::shared_ptr<RadeRxBridge> bridge = bridgeOf->lock();
            return engine->decodeBlock(iq, header.revision, bridge.get(), id);
        },
        kNeuralVoiceLateLimit8k);
    *bridgeOf = m_rxWorker->bridge();
    m_rxWorker->bridge()->setReceiveRevision(m_engine->rxRevision.load());
    m_rxWorker->setGated(rxGated());
    m_rxWorker->start(QStringLiteral("VoiceRx%1").arg(channelId()), channelId(),
                      kVoiceThreadStackBytes);
}

void NeuralVoiceChannel::stopRxWorker()
{
    if (!m_rxWorker) {
        return;
    }
    // The block in hand is finished without us, and dropped.
    m_rxWorker->requestStop();
    std::shared_ptr<RadeRxWorker> worker = std::move(m_rxWorker);
    resetRx();
    runInVoiceBackground([worker = std::move(worker)] { worker->stop(); });
}

void NeuralVoiceChannel::setRxGated(bool gated)
{
    const bool opens = rxGated() && !gated;
    if (opens) {
        resetRx();
    }
    DigitalVoiceChannel::setRxGated(gated);
}

void NeuralVoiceChannel::resetRx()
{
    // Blocks already queued, speech already decoded and reports already on
    // their way carry the old revision, and each is dropped where it arrives.
    const quint32 revision = m_engine->rxRevision.load() + 256u;
    m_engine->rxRevision.store(revision);
    if (m_rxWorker) {
        m_rxWorker->bridge()->setReceiveRevision(revision);
    }
    const QPointer<NeuralVoiceChannel> alive(this);
    if (m_synced.exchange(false)) {
        emit syncChanged(false);
    }
    if (alive) {
        emit receiverRestarted();
    }
}

void NeuralVoiceChannel::deliver(const RxReport& report, quint32 revision)
{
    // Reports come in the order they were made: one decoder thread posts them
    // to this thread's event queue, and in an item the signal's start or end
    // goes before the station. So a callsign of one over never comes after the
    // start of the next.
    // What listens may start the receiver over, or close the channel.
    const QPointer<NeuralVoiceChannel> self(this);
    const auto current = [&self, revision] {
        return self && self->m_engine->rxRevision.load() == revision;
    };
    for (const RxReport::Item& item : report.items) {
        if (item.sync && current()) {
            m_synced = *item.sync;
            emit syncChanged(*item.sync);
        }
        if (item.signal && current()) {
            emit snrChanged(item.signal->first);
        }
        if (item.signal && current()) {
            emit freqOffsetChanged(item.signal->second);
        }
        if (item.station && current()) {
            emit rxTextDecoded(item.station->first, item.station->second);
        }
        if (!current()) {
            return;
        }
    }
}

void NeuralVoiceChannel::setTxId(const QString& callsign, const QString& grid)
{
    {
        std::lock_guard<std::mutex> lock(m_engine->txMutex);
        m_engine->txCallsign = callsign.trimmed().toUpper();
        m_engine->txGrid = grid.trimmed().toUpper();
    }
    checkTxId();
}

// Whether a callsign can be sent is the library's to say, on the encoder's
// thread.
void NeuralVoiceChannel::checkTxId()
{
    if (isActive()) {
        encoder().post([engine = m_engine] { engine->checkTxId(); });
    }
}

void NeuralVoiceChannel::setEncoder(std::shared_ptr<VoiceEncodeWorker> encoder)
{
    m_encoder = std::move(encoder);
}

VoiceEncodeWorker& NeuralVoiceChannel::encoder()
{
    if (!m_encoder) {
        m_encoder = std::make_shared<VoiceEncodeWorker>();
    }
    return *m_encoder;
}

void NeuralVoiceChannel::txEncode(const QByteArray& speechSamples)
{
    if (!txSelected() || !isActive() || m_endOfOverQueued || speechSamples.isEmpty()) {
        return;
    }
    queueForEncoder(speechSamples);
}

bool NeuralVoiceChannel::queueEndOfOver(const QString& callsign, std::function<void()> onSent)
{
    Q_UNUSED(callsign)
    if (!isActive()) {
        return false;
    }
    m_endOfOverQueued = true;
    m_endOfOverSent = std::move(onSent);
    queueForEncoder({});
    return true;
}

void NeuralVoiceChannel::queueForEncoder(const QByteArray& speech)
{
    {
        std::lock_guard<std::mutex> lock(m_engine->txMutex);
        if (m_engine->txWaitingBytes + speech.size() > kTxQueueMaxBytes) {
            m_txDrops.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        m_engine->txItems.push_back({m_engine->txOver.load(), speech});
        m_engine->txWaitingBytes += speech.size();
    }
    encoder().post([engine = m_engine] { engine->encodeNext(); });
}

void NeuralVoiceChannel::deliverModem(const QByteArray& modem, quint64 over, bool isEnd)
{
    if (over < m_engine->txFirstOver.load()) {
        return;  // that over was dropped
    }
    const QPointer<NeuralVoiceChannel> self(this);
    if (!modem.isEmpty()) {
        if (over != m_txOverHeard) {
            m_txOverHeard = over;
            emit txOverStarted();
        }
        if (!self) {
            return;
        }
        emit txModemReady(modem);
    }
    if (self && isEnd && over == m_engine->txOver.load()) {
        const std::function<void()> sent = std::exchange(m_endOfOverSent, {});
        if (sent) {
            sent();
        }
    }
}

void NeuralVoiceChannel::dropTxAudio()
{
    m_endOfOverQueued = false;
    m_endOfOverSent = {};
    std::lock_guard<std::mutex> lock(m_engine->txMutex);
    m_engine->txFirstOver.store(m_engine->txOver.fetch_add(1) + 1);
    m_engine->txItems.clear();
    m_engine->txWaitingBytes = 0;
}

void NeuralVoiceChannel::startNextOver()
{
    if (!m_endOfOverQueued) {
        queueForEncoder({});  // keyed again before the last word was in
    }
    m_endOfOverQueued = false;
    m_endOfOverSent = {};
    m_engine->txOver.fetch_add(1);
}

void NeuralVoiceChannel::resetTx()
{
    dropTxAudio();
}

#ifdef NEREUS_BUILD_TESTS
void NeuralVoiceChannel::setOpenerForTest(Opener opener)
{
    std::lock_guard<std::mutex> lock(s_openerMutex);
    s_opener = std::move(opener);
}

QByteArray NeuralVoiceChannel::decodeRxBlockForTest(const QByteArray& iqSamples)
{
    return m_engine->decodeBlock(iqSamples, m_engine->rxRevision.load(), nullptr, channelId());
}
#endif

}  // namespace NereusSDR
