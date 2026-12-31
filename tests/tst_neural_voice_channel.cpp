// tests/tst_neural_voice_channel.cpp  (NereusSDR)
//
// R-DV-04 to R-DV-07: the channel that runs NORA V2, PACE V1 or MONDRIAN for a
// slice. Overs made by the real libraries are fed as RxDspWorker feeds them;
// what depends on time or on a slow computer uses a stand-in codec and a
// counted clock.

#include <QtTest>

#include "core/ModelPaths.h"
#include "core/RadeRxWorker.h"
#include "core/Resampler.h"
#include "core/voice/NeuralVoiceChannel.h"
#include "core/voice/VoiceCodec.h"
#include "voice/VoiceWav.h"

#include <QSemaphore>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <deque>
#include <map>
#include <random>

using namespace NereusSDR;

namespace {

constexpr int kBlockFrames = 32;  // one 64-frame block of the mixer at 24 kHz
constexpr int kFrameBytes = 2 * int(sizeof(float));
using Station = std::pair<QString, QString>;
const Station kW1aw{QStringLiteral("W1AW"), QStringLiteral("FN31")};
const Station kK1jt{QStringLiteral("K1JT"), QStringLiteral("FN20")};
const Station kN4ip{QStringLiteral("N4IP"), QStringLiteral("EL96")};

QString modelOf(DSPMode mode)
{
    switch (mode) {
    case DSPMode::NORA2: return ModelPaths::nora2Bin();
    case DSPMode::PACE:  return ModelPaths::paceBin();
    default:             return ModelPaths::mondrianBin();
    }
}

const std::vector<float>& speech()
{
    static const std::vector<float> samples = voicetest::readWav(
        ModelPaths::fopenPath(QStringLiteral(NEREUS_VOICE_TEST_DATA "/pace/speech.wav")).toStdString(),
        16000);
    return samples;
}

// What an over says. PACE V1 sends the grid square only inside a pause, at the
// earliest 10 s into an over, so its W1AW over is longer and has one.
std::vector<float> wordsOf(DSPMode mode, const Station& station)
{
    const bool withPause = mode == DSPMode::PACE && station == kW1aw;
    std::vector<float> said(speech().begin(), speech().begin() + (withPause ? 12 : 6) * 16000);
    if (withPause) {
        said.insert(said.begin() + 11 * 16000, 16000, 0.0f);
    }
    return said;
}

// A whole over as 24 kHz mono, made once per mode and station.
const std::vector<float>& over(DSPMode mode, const Station& station)
{
    static std::map<std::pair<int, QString>, std::vector<float>> made;
    std::vector<float>& audio = made[{int(mode), station.first}];
    if (!audio.empty()) {
        return audio;
    }
    const std::unique_ptr<VoiceCodec> codec = VoiceCodec::open(mode, modelOf(mode));
    if (!codec || !codec->setTxId(station.first, station.second)) {
        return audio;
    }
    std::vector<float> modem;
    std::vector<float> piece;
    codec->resetTx();
    if (mode == DSPMode::PACE && station == kW1aw) {
        // Every third such pause has the grid square, counted across overs:
        // two go by in an over nobody hears.
        std::vector<float> before(speech().begin(), speech().begin() + 16000);
        before.resize(26 * 16000);
        for (size_t at = 0; at < before.size(); at += 1920) {
            codec->encode(before.data() + at, int(std::min<size_t>(1920, before.size() - at)), piece);
        }
        codec->encodeEnd(piece);
        codec->resetTx();
    }
    const std::vector<float> said = wordsOf(mode, station);
    for (size_t at = 0; at < said.size(); at += 1920) {
        codec->encode(said.data() + at, int(std::min<size_t>(1920, said.size() - at)), piece);
        modem.insert(modem.end(), piece.begin(), piece.end());
    }
    codec->encodeEnd(piece);
    modem.insert(modem.end(), piece.begin(), piece.end());
    Resampler up(8000, 24000, 16384);
    modem.resize(modem.size() + size_t(up.latencyInputSamples()));
    const QByteArray out = up.process(modem.data(), int(modem.size()));
    const auto* samples = reinterpret_cast<const float*>(out.constData());
    audio.assign(samples, samples + out.size() / qsizetype(sizeof(float)));
    return audio;
}

std::vector<float> noise(double seconds)
{
    std::mt19937 random(7);
    std::normal_distribution<float> level(0.0f, 0.02f);
    std::vector<float> out(size_t(seconds * 24000));
    std::generate(out.begin(), out.end(), [&] { return level(random); });
    return out;
}

void append(std::vector<float>& to, const std::vector<float>& more)
{
    to.insert(to.end(), more.begin(), more.end());
}

// Block `index` of the audio as RxDspWorker sends it: (audio, 0) pairs.
QByteArray blockOf(const std::vector<float>& audio, size_t index)
{
    QByteArray block(kBlockFrames * kFrameBytes, '\0');
    auto* out = reinterpret_cast<float*>(block.data());
    for (size_t i = 0; i < size_t(kBlockFrames); ++i) {
        const size_t at = index * kBlockFrames + i;
        out[2 * i] = at < audio.size() ? audio[at] : 0.0f;
    }
    return block;
}

QByteArray level(float value)
{
    return blockOf(std::vector<float>(size_t(kBlockFrames), value), 0);
}

// What a channel reported, in order.
struct Heard {
    explicit Heard(NeuralVoiceChannel& channel)
    {
        QObject::connect(&channel, &DigitalVoiceChannel::syncChanged, &channel,
                         [this](bool on) { syncs.push_back(on); });
        QObject::connect(&channel, &DigitalVoiceChannel::snrChanged, &channel,
                         [this](float db) { snrs.push_back(db); });
        QObject::connect(&channel, &DigitalVoiceChannel::freqOffsetChanged, &channel,
                         [this](float hz) { offsets.push_back(hz); });
        QObject::connect(&channel, &DigitalVoiceChannel::rxTextDecoded, &channel,
                         [this](const QString& callsign, const QString& grid) {
                             stations.push_back({callsign, grid});
                         });
    }
    QStringList callsigns() const
    {
        QStringList out;
        for (const Station& station : stations) {
            if (out.isEmpty() || out.last() != station.first) {
                out.append(station.first);
            }
        }
        return out;
    }
    std::vector<bool> syncs;
    std::vector<float> snrs;
    std::vector<float> offsets;
    std::vector<Station> stations;
};

bool openAndWait(NeuralVoiceChannel& channel, const QString& path)
{
    QSignalSpy opened(&channel, &NeuralVoiceChannel::opened);
    channel.openAsync(path);
    return opened.wait(30000) && channel.isActive();
}

// Decodes all of `audio` on this thread; the speech, left channel.
std::vector<float> listen(NeuralVoiceChannel& channel, const std::vector<float>& audio)
{
    std::vector<float> out;
    for (size_t i = 0; i * kBlockFrames < audio.size(); ++i) {
        const QByteArray got = channel.decodeRxBlockForTest(blockOf(audio, i));
        const auto* samples = reinterpret_cast<const float*>(got.constData());
        for (qsizetype n = 0; n < got.size() / kFrameBytes; ++n) {
            out.push_back(samples[2 * n]);
        }
        QCoreApplication::processEvents();
    }
    return out;
}

double energy(const std::vector<float>& samples)
{
    double sum = 0.0;
    for (float sample : samples) {
        sum += double(sample) * sample;
    }
    return sum;
}

// A codec that does what a test tells it to.
struct Script {
    std::function<void(int step, std::vector<float>& speech, VoiceStatus& status)> onStep;
    std::function<void()> beforeDecode;
    std::function<void()> beforeEncode;
    std::atomic<int> steps{0};
    std::atomic<int> rxResets{0};
    std::atomic<int> txResets{0};
    std::atomic<int> alive{0};
    std::atomic<Qt::HANDLE> encodedOn{nullptr};
    std::vector<Station> ids;  // encoder thread; read it once that is idle
};

class ScriptedCodec : public VoiceCodec {
public:
    explicit ScriptedCodec(std::shared_ptr<Script> script)
        : m_script(std::move(script))
    {
        ++m_script->alive;
    }
    ~ScriptedCodec() override { --m_script->alive; }
    bool setTxId(const QString& callsign, const QString& grid) override
    {
        m_script->ids.push_back({callsign, grid});
        return true;
    }
    void resetTx() override { ++m_script->txResets; }
    void encode(const float*, int n, std::vector<float>& modem8k) override
    {
        m_script->encodedOn = QThread::currentThreadId();
        if (m_script->beforeEncode) {
            m_script->beforeEncode();
        }
        modem8k.assign(size_t(n / 2), 0.25f);
    }
    void encodeEnd(std::vector<float>& modem8k) override { modem8k.assign(4000, 0.75f); }
    void resetRx() override
    {
        ++m_script->rxResets;
        m_status = {};
        m_waiting = 0;
    }
    void decode(const float*, int n, std::vector<float>& speech16k) override
    {
        if (m_script->beforeDecode) {
            m_script->beforeDecode();
        }
        speech16k.clear();
        m_waiting += n;
        if (m_waiting >= kStepModem8k) {
            m_waiting -= kStepModem8k;
            const int step = m_script->steps++;
            if (m_script->onStep) {
                m_script->onStep(step, speech16k, m_status);
            }
        }
    }
    VoiceStatus status() const override { return m_status; }

private:
    std::shared_ptr<Script> m_script;
    VoiceStatus m_status;
    int m_waiting{0};
};

void openScripts(const std::shared_ptr<Script>& script)
{
    NeuralVoiceChannel::setOpenerForTest([script](DSPMode, const QString&) {
        return std::make_unique<ScriptedCodec>(script);
    });
}

void addModes()
{
    QTest::addColumn<DSPMode>("mode");
    QTest::newRow("NORA V2") << DSPMode::NORA2;
    QTest::newRow("PACE V1") << DSPMode::PACE;
    QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN;
}

}  // namespace

class TestNeuralVoiceChannel : public QObject {
    Q_OBJECT

private slots:
    void cleanup() { NeuralVoiceChannel::setOpenerForTest({}); }

    void anOverGivesSpeechAndTheStation_data() { addModes(); }
    void anOverGivesSpeechAndTheStation()
    {
        QFETCH(DSPMode, mode);
        QVERIFY(!over(mode, kW1aw).empty());
        NeuralVoiceChannel channel(mode);
        QCOMPARE(channel.dspMode(), mode);
        QVERIFY(openAndWait(channel, modelOf(mode)));
        Heard heard(channel);
        int blocks = 0;
        int wrongSize = 0;
        connect(&channel, &DigitalVoiceChannel::rxSpeechReady, &channel,
                [&](const QByteArray& pcm) {
                    ++blocks;
                    wrongSize += pcm.size() == kBlockFrames * kFrameBytes ? 0 : 1;
                }, Qt::DirectConnection);

        std::vector<float> audio = noise(0.5);
        append(audio, over(mode, kW1aw));
        append(audio, noise(2.0));
        const std::vector<float> out = listen(channel, audio);

        QCOMPARE(blocks, int((audio.size() + kBlockFrames - 1) / kBlockFrames));
        QCOMPARE(wrongSize, 0);
        // Speech of about the strength that was sent, at 24 kHz.
        const double sent = energy(wordsOf(mode, kW1aw)) * 1.5;
        const double got = energy(out);
        QVERIFY2(got > sent / 4 && got < sent * 4,
                 qPrintable(QStringLiteral("sent %1, got %2").arg(sent).arg(got)));
        QCOMPARE(heard.callsigns(), QStringList{kW1aw.first});
        QCOMPARE(std::count(heard.stations.begin(), heard.stations.end(), kW1aw), 1);
        QCOMPARE(heard.syncs.front(), true);
        QCOMPARE(heard.syncs.back(), false);
        QVERIFY(!channel.isSynced());
        QVERIFY(heard.snrs.size() > 5 && heard.offsets.size() == heard.snrs.size());
        QVERIFY(*std::max_element(heard.snrs.begin(), heard.snrs.end()) > 10.0f);
        QVERIFY(std::abs(heard.offsets.back()) < 5.0f);
    }

    // Two stations with noise between: the first is never named during the
    // second's over. After a gap of under a second MONDRIAN's library may go on
    // giving the first callsign until the signal is gone; it is not reported
    // anew, and the over after that has its own name.
    void theNextStationHasItsOwnName_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::addColumn<double>("gap");
        QTest::newRow("NORA V2") << DSPMode::NORA2 << 1.5;
        QTest::newRow("PACE V1") << DSPMode::PACE << 1.5;
        QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN << 1.5;
        QTest::newRow("MONDRIAN, short gap") << DSPMode::MONDRIAN << 0.5;
    }
    void theNextStationHasItsOwnName()
    {
        QFETCH(DSPMode, mode);
        QFETCH(double, gap);
        NeuralVoiceChannel channel(mode);
        QVERIFY(openAndWait(channel, modelOf(mode)));
        Heard heard(channel);
        std::vector<float> first = noise(0.5);
        append(first, over(mode, kW1aw));
        append(first, noise(gap));
        listen(channel, first);
        QCOMPARE(heard.callsigns(), QStringList{kW1aw.first});
        heard.stations.clear();
        std::vector<float> second = over(mode, kK1jt);
        append(second, noise(2.0));
        listen(channel, second);
        if (gap < 1.0) {
            QVERIFY(!heard.callsigns().contains(kW1aw.first));
            heard.stations.clear();
            listen(channel, second);
        }
        QCOMPARE(heard.callsigns(), QStringList{kK1jt.first});
    }

    // Tuned away in the middle of an over, onto the start of another.
    void resetRxStartsClean_data() { addModes(); }
    void resetRxStartsClean()
    {
        QFETCH(DSPMode, mode);
        NeuralVoiceChannel channel(mode);
        QVERIFY(openAndWait(channel, modelOf(mode)));
        Heard heard(channel);
        std::vector<float> half = over(mode, kW1aw);
        half.resize(half.size() / 2);
        listen(channel, half);
        QVERIFY(channel.isSynced());
        heard.stations.clear();
        channel.resetRx();
        QVERIFY(!channel.isSynced());
        QCOMPARE(heard.syncs.back(), false);
        std::vector<float> next = over(mode, kK1jt);
        append(next, noise(2.0));
        listen(channel, next);
        QCOMPARE(heard.callsigns(), QStringList{kK1jt.first});
    }

    void severalChannelsAtOnce_data()
    {
        QTest::addColumn<QList<DSPMode>>("modes");
        QTest::newRow("two of NORA V2") << QList<DSPMode>{DSPMode::NORA2, DSPMode::NORA2};
        QTest::newRow("two of PACE V1") << QList<DSPMode>{DSPMode::PACE, DSPMode::PACE};
        QTest::newRow("two of MONDRIAN") << QList<DSPMode>{DSPMode::MONDRIAN, DSPMode::MONDRIAN};
        QTest::newRow("one of each")
            << QList<DSPMode>{DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN};
    }
    void severalChannelsAtOnce()
    {
        QFETCH(QList<DSPMode>, modes);
        const std::vector<Station> stations{kW1aw, kK1jt, kN4ip};
        std::vector<std::unique_ptr<NeuralVoiceChannel>> channels;
        std::vector<std::unique_ptr<Heard>> heard;
        std::vector<std::vector<float>> audio;
        std::vector<quint32> epochs;
        size_t longest = 0;
        for (int i = 0; i < modes.size(); ++i) {
            channels.push_back(std::make_unique<NeuralVoiceChannel>(modes[i]));
            NeuralVoiceChannel& channel = *channels.back();
            channel.setChannelId(i);
            channel.startRxWorker();
            QCOMPARE(channel.rxThreadNameForTest(), QStringLiteral("VoiceRx%1").arg(i));
            QVERIFY(openAndWait(channel, modelOf(modes[i])));
            heard.push_back(std::make_unique<Heard>(channel));
            epochs.push_back(channel.rxBridge()->nextEpoch());
            audio.push_back(over(modes[i], stations[size_t(i)]));
            append(audio.back(), noise(2.0));
            longest = std::max(longest, audio.back().size());
        }
        for (size_t block = 0; block * kBlockFrames < longest; ++block) {
            for (size_t i = 0; i < channels.size(); ++i) {
                const std::shared_ptr<RadeRxBridge> bridge = channels[i]->rxBridge();
                const QByteArray iq = blockOf(audio[i], block);
                QVERIFY(bridge->pushInput(epochs[i], quint32(block),
                                          reinterpret_cast<const float*>(iq.constData()),
                                          kBlockFrames, bridge->receiveRevision()));
                RadeRxWorker::wake(*bridge);
            }
            // A step's worth at a time, so that the rings never fill.
            if (block % 90 == 89) {
                for (const auto& channel : channels) {
                    QVERIFY(channel->waitRxIdleForTest(30000));
                }
                QCoreApplication::processEvents();
            }
        }
        for (const auto& channel : channels) {
            QVERIFY(channel->waitRxIdleForTest(30000));
        }
        QCoreApplication::processEvents();
        for (size_t i = 0; i < channels.size(); ++i) {
            QCOMPARE(heard[i]->callsigns(), QStringList{stations[i].first});
            QVERIFY(!heard[i]->snrs.empty());
        }
    }

    // Read as the over ends, with the signal already gone.
    void aCallsignInTheLastPieceIsHeard()
    {
        const auto script = std::make_shared<Script>();
        script->onStep = [](int step, std::vector<float>&, VoiceStatus& status) {
            status.sync = step < 3;
            if (step == 3) {
                status.callsign = kW1aw.first;
                status.grid = kW1aw.second;
            }
        };
        openScripts(script);
        NeuralVoiceChannel channel(DSPMode::NORA2);
        QVERIFY(openAndWait(channel, QStringLiteral("model")));
        Heard heard(channel);
        listen(channel, std::vector<float>(24000 * 2));
        QCOMPARE(heard.syncs, (std::vector<bool>{true, false}));
        QCOMPARE(heard.stations, std::vector<Station>{kW1aw});
    }

    void openingIsInTheBackgroundOneAtATime()
    {
        QSemaphore entered;
        QSemaphore release;
        std::atomic<int> running{0};
        std::atomic<int> most{0};
        QStringList paths;  // background thread; read after the last has opened
        const auto script = std::make_shared<Script>();
        NeuralVoiceChannel::setOpenerForTest(
            [&, script](DSPMode, const QString& path) -> std::unique_ptr<VoiceCodec> {
                most = std::max(most.load(), ++running);
                paths.append(path);
                entered.release();
                release.acquire();
                --running;
                if (path == QLatin1String("damaged")) {
                    return nullptr;
                }
                return std::make_unique<ScriptedCodec>(script);
            });

        int fromClosed = 0;
        auto closing = std::make_unique<NeuralVoiceChannel>(DSPMode::NORA2);
        auto waiting = std::make_unique<NeuralVoiceChannel>(DSPMode::PACE);
        for (NeuralVoiceChannel* channel : {closing.get(), waiting.get()}) {
            connect(channel, &NeuralVoiceChannel::opened, this, [&] { ++fromClosed; });
            connect(channel, &NeuralVoiceChannel::openFailed, this, [&] { ++fromClosed; });
        }
        NeuralVoiceChannel damaged(DSPMode::MONDRIAN);
        NeuralVoiceChannel last(DSPMode::NORA2);
        QSignalSpy failed(&damaged, &NeuralVoiceChannel::openFailed);
        QSignalSpy opened(&last, &NeuralVoiceChannel::opened);

        // Every call returns while the first opening is held.
        closing->openAsync(QStringLiteral("closing"));
        QVERIFY(entered.tryAcquire(1, 10000));
        waiting->openAsync(QStringLiteral("waiting"));
        damaged.openAsync(QStringLiteral("damaged"));
        last.openAsync(QStringLiteral("replaced"));
        last.openAsync(QStringLiteral("last"));
        QVERIFY(!closing->isActive());
        // Closed in the middle of its opening, and before its turn.
        closing.reset();
        waiting.reset();
        release.release(10);

        QVERIFY(failed.count() == 1 || failed.wait(10000));
        QVERIFY(opened.count() == 1 || opened.wait(10000));
        QCoreApplication::processEvents();
        QCOMPARE(failed.count(), 1);
        QCOMPARE(opened.count(), 1);
        QVERIFY(!damaged.isActive());
        QVERIFY(last.isActive());
        QCOMPARE(most.load(), 1);
        QCOMPARE(paths, (QStringList{QStringLiteral("closing"), QStringLiteral("damaged"),
                                     QStringLiteral("last")}));
        QCOMPARE(fromClosed, 0);
        // The closed channel's model is gone; the open one is still held.
        QTRY_COMPARE(script->alive.load(), 1);
    }

    void aMissingModelFails()
    {
        for (DSPMode mode : {DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN}) {
            NeuralVoiceChannel channel(mode);
            QSignalSpy failed(&channel, &NeuralVoiceChannel::openFailed);
            // Another mode's model is no better than none.
            channel.openAsync(mode == DSPMode::PACE ? ModelPaths::nora2Bin() : QString());
            QVERIFY(failed.wait(10000));
            QVERIFY(!channel.isActive());
        }
    }

    // The main thread does not wait for the decoder or the encoder.
    void closingDuringADecodeAndAnEncodeDoesNotWait()
    {
        const auto script = std::make_shared<Script>();
        QSemaphore entered;
        QSemaphore release;
        std::atomic<bool> hold{true};
        const auto held = [&] {
            if (hold.load()) {
                entered.release();
                release.acquire();
            }
        };
        script->beforeDecode = held;
        script->onStep = [](int, std::vector<float>&, VoiceStatus& status) { status.sync = true; };
        openScripts(script);
        auto channel = std::make_unique<NeuralVoiceChannel>(DSPMode::PACE);
        std::atomic<int> arrived{0};
        connect(channel.get(), &DigitalVoiceChannel::rxSpeechReady, this,
                [&] { ++arrived; }, Qt::DirectConnection);
        connect(channel.get(), &DigitalVoiceChannel::syncChanged, this, [&] { ++arrived; });
        connect(channel.get(), &DigitalVoiceChannel::txModemReady, this, [&] { ++arrived; });
        channel->startRxWorker();
        QVERIFY(openAndWait(*channel, QStringLiteral("model")));
        const std::shared_ptr<RadeRxBridge> bridge = channel->rxBridge();
        const std::vector<float> pairs(2 * 1024);
        // Until enough has gone in to come out of the resampler.
        bool decoding = false;
        for (quint32 seq = 0; seq < 50 && !decoding; ++seq) {
            QVERIFY(bridge->pushInput(1, seq, pairs.data(), 1024, bridge->receiveRevision()));
            RadeRxWorker::wake(*bridge);
            decoding = entered.tryAcquire(1, 200);
        }
        QVERIFY(decoding);
        QCoreApplication::processEvents();
        arrived = 0;
        // The encoder now waits for the codec, which the decoder holds.
        channel->txEncode(QByteArray(3840, '\0'));
        QVERIFY(channel->queueEndOfOver(QString(), [&] { ++arrived; }));
        channel->resetRx();
        channel->setRxGated(true);
        channel->setRxGated(false);
        channel.reset();  // would never return if it waited
        hold = false;
        release.release(10);
        // The threads end by themselves and let go of the codec.
        QTRY_COMPARE(script->alive.load(), 0);
        QCoreApplication::processEvents();
        QCOMPARE(arrived.load(), 0);
    }

    void aLongStoredPieceIsCutToItsEnd_data()
    {
        QTest::addColumn<int>("stored");
        QTest::addColumn<int>("played");
        QTest::newRow("500 ms: all of it") << 8000 << 8000;
        QTest::newRow("more: the last 300 ms") << 8001 << 4800;
        QTest::newRow("seconds: the last 300 ms") << 40000 << 4800;
    }
    void aLongStoredPieceIsCutToItsEnd()
    {
        QFETCH(int, stored);
        QFETCH(int, played);
        const auto script = std::make_shared<Script>();
        script->onStep = [stored](int step, std::vector<float>& speech16k, VoiceStatus& status) {
            status.sync = step == 1;
            if (step == 1) {
                // Older speech is quieter, so that it can be told apart.
                speech16k.assign(size_t(stored), 0.2f);
                std::fill(speech16k.end() - 4800, speech16k.end(), 0.5f);
            }
        };
        openScripts(script);
        NeuralVoiceChannel channel(DSPMode::NORA2);
        QVERIFY(openAndWait(channel, QStringLiteral("model")));
        const std::vector<float> out = listen(channel, std::vector<float>(24000 * 3));
        const auto older = std::count_if(out.begin(), out.end(), [](float sample) {
            return sample > 0.15f && sample < 0.25f;
        });
        const auto newer = std::count_if(out.begin(), out.end(), [](float sample) {
            return sample > 0.45f;
        });
        QVERIFY2(std::abs(newer - 7200) < 100, qPrintable(QString::number(newer)));
        const int expectedOlder = (played - 4800) * 3 / 2;
        QVERIFY2(std::abs(older - expectedOlder) < 100, qPrintable(QString::number(older)));
    }

    void resetRxAndTheGateStartTheReceiverOver()
    {
        const auto script = std::make_shared<Script>();
        script->onStep = [](int, std::vector<float>&, VoiceStatus& status) { status.sync = true; };
        openScripts(script);
        NeuralVoiceChannel channel(DSPMode::PACE);
        channel.startRxWorker();
        QVERIFY(openAndWait(channel, QStringLiteral("model")));
        const std::shared_ptr<RadeRxBridge> bridge = channel.rxBridge();
        const std::vector<float> pairs(2 * 1500);
        quint32 seq = 0;
        const auto feed = [&](quint32 revision) {
            QVERIFY(bridge->pushInput(1, seq++, pairs.data(), 1500, revision));
            RadeRxWorker::wake(*bridge);
            QVERIFY(channel.waitRxIdleForTest(10000));
            QCoreApplication::processEvents();
        };
        const auto feedUntilSync = [&] {
            for (int i = 0; i < 20 && !channel.isSynced(); ++i) {
                feed(bridge->receiveRevision());
            }
            QVERIFY(channel.isSynced());
        };
        feedUntilSync();
        const int before = script->rxResets.load();
        const quint32 old = bridge->receiveRevision();
        channel.resetRx();
        QVERIFY(!channel.isSynced());
        QVERIFY(bridge->receiveRevision() != old);
        QCOMPARE(bridge->receivePolicy(), 0);
        // A block from before is not decoded.
        const int steps = script->steps.load();
        for (int i = 0; i < 4; ++i) {
            feed(old);
        }
        QCOMPARE(script->steps.load(), steps);
        QVERIFY(!channel.isSynced());
        feedUntilSync();
        QCOMPARE(script->rxResets.load(), before + 1);

        // The slice transmits, then listens again.
        channel.setRxGated(true);
        const int gatedSteps = script->steps.load();
        for (int i = 0; i < 4; ++i) {
            feed(bridge->receiveRevision());
        }
        QCOMPARE(script->steps.load(), gatedSteps);
        channel.setRxGated(false);
        feedUntilSync();
        QCOMPARE(script->rxResets.load(), before + 2);
    }

    // 100 ms of work for each 120 ms step, and once 200 ms, on a clock that
    // counts the mixer's blocks (64 frames at 48 kHz, 4/3 ms).
    void aSlowDecoderPlaysWithoutAGap()
    {
        QCOMPARE(RadeRxBridge().lateBoundBlocks(64), 105);  // RADE: 140 ms
        QCOMPARE(RadeRxBridge(kNeuralVoiceLateLimit8k).lateBoundBlocks(64), 180);  // 240 ms

        // The slots that found nothing, and what was played.
        const auto run = [](int lateLimit8k, std::vector<float>& played, quint64& inputDrops) {
            const auto script = std::make_shared<Script>();
            script->onStep = [](int, std::vector<float>& speech16k, VoiceStatus& status) {
                status.sync = true;
                speech16k.assign(1920, 0.5f);
            };
            openScripts(script);
            NeuralVoiceChannel channel(DSPMode::NORA2);
            if (!openAndWait(channel, QStringLiteral("model"))) {
                return -1;
            }
            RadeRxBridge bridge(lateLimit8k);
            const quint32 epoch = bridge.nextEpoch();
            const int bound = bridge.lateBoundBlocks(64);
            struct Done {
                int at;
                RadeRxBridge::Header header;
                QByteArray speech;
            };
            std::deque<Done> working;
            int busyUntil = 0;
            int missed = 0;
            const QByteArray iq = level(0.1f);
            for (int now = 0; now < 3000; ++now) {
                bridge.pushInput(epoch, quint32(now),
                                 reinterpret_cast<const float*>(iq.constData()), kBlockFrames);
                RadeRxBridge::Header header;
                std::vector<float> in;
                while (busyUntil <= now && bridge.popInput(header, in)) {
                    const int before = script->steps.load();
                    const QByteArray speech = channel.decodeRxBlockForTest(QByteArray(
                        reinterpret_cast<const char*>(in.data()),
                        qsizetype(in.size() * sizeof(float))));
                    if (script->steps.load() > before) {
                        busyUntil = now + (before == 15 ? 150 : 75);
                    }
                    working.push_back({busyUntil, header, speech});
                }
                while (!working.empty() && working.front().at <= now) {
                    const Done& done = working.front();
                    bridge.pushOutput(done.header,
                                      reinterpret_cast<const float*>(done.speech.constData()),
                                      int(done.speech.size() / kFrameBytes));
                    working.pop_front();
                }
                if (now >= bound) {
                    std::vector<float> due;
                    if (bridge.takeDue(epoch, quint32(now - bound), due) != kBlockFrames) {
                        ++missed;
                        due.assign(size_t(2 * kBlockFrames), 0.0f);
                    }
                    for (int i = 0; i < kBlockFrames; ++i) {
                        played.push_back(due[size_t(2 * i)]);
                    }
                }
            }
            inputDrops = bridge.inputDrops() + bridge.outputDrops();
            return missed;
        };

        std::vector<float> played;
        quint64 drops = 0;
        QCOMPARE(run(kNeuralVoiceLateLimit8k, played, drops), 0);
        QCOMPARE(drops, quint64(0));
        // Once it has begun, the speech never stops.
        const auto begun = std::find_if(played.begin(), played.end(),
                                        [](float sample) { return sample > 0.45f; });
        QVERIFY(played.end() - begun > 24000);
        QVERIFY(std::all_of(begun, played.end(), [](float sample) { return sample > 0.45f; }));

        // RADE's limit would have dropped some of it.
        played.clear();
        QVERIFY(run(kRadeNinMax8k, played, drops) > 0);
    }

    void theEncoderHasItsOwnThread()
    {
        const auto script = std::make_shared<Script>();
        openScripts(script);
        NeuralVoiceChannel channel(DSPMode::PACE);
        std::vector<float> sent;
        int ends = 0;
        size_t sentAtEnd = 0;
        connect(&channel, &DigitalVoiceChannel::txModemReady, &channel, [&](const QByteArray& iq) {
            QCOMPARE(QThread::currentThread(), qApp->thread());
            const auto* samples = reinterpret_cast<const float*>(iq.constData());
            for (qsizetype i = 0; i < iq.size() / kFrameBytes; ++i) {
                sent.push_back(samples[2 * i]);
            }
        });
        const auto onSent = [&] {
            ++ends;
            sentAtEnd = sent.size();
        };
        const QByteArray voice(3200 * int(sizeof(int16_t)), '\0');  // 200 ms

        QVERIFY(!channel.queueEndOfOver(QString(), onSent));  // not open yet
        QVERIFY(openAndWait(channel, QStringLiteral("model")));
        channel.setTxId(QStringLiteral(" w1aw"), QStringLiteral("fn31"));
        channel.setTxSelected(false);
        channel.txEncode(voice);
        channel.setTxSelected(true);
        channel.txEncode(voice);
        channel.txEncode(voice);
        QVERIFY(channel.queueEndOfOver(QString(), onSent));
        channel.txEncode(voice);  // the over is ending: not taken
        QTRY_COMPARE(ends, 1);
        // 400 ms of voice and the 500 ms end, all of both.
        QVERIFY2(std::abs(int(sentAtEnd) - 21600) < 50, qPrintable(QString::number(sentAtEnd)));
        const auto voicePart = std::count_if(sent.begin(), sent.end(), [](float sample) {
            return std::abs(sample - 0.25f) < 0.01f;
        });
        const auto endPart = std::count_if(sent.begin(), sent.end(), [](float sample) {
            return std::abs(sample - 0.75f) < 0.01f;
        });
        QVERIFY(std::abs(voicePart - 9600) < 200);
        QVERIFY(std::abs(endPart - 12000) < 200);
        QVERIFY(script->encodedOn.load() != nullptr);
        QVERIFY(script->encodedOn.load() != QThread::currentThreadId());
        QCOMPARE(script->txResets.load(), 1);
        QCOMPARE(script->ids, std::vector<Station>{kW1aw});

        // A dropped over sends nothing more, and its end is not reported.
        sent.clear();
        channel.dropTxAudio();
        channel.txEncode(voice);
        QVERIFY(channel.queueEndOfOver(QString(), onSent));
        channel.dropTxAudio();
        channel.txEncode(voice);
        QVERIFY(channel.queueEndOfOver(QString(), onSent));
        QTRY_COMPARE(ends, 2);
        QVERIFY2(std::abs(int(sent.size()) - 16800) < 50, qPrintable(QString::number(sent.size())));
        QCOMPARE(channel.txDrops(), quint64(0));
    }

    // Microphone audio in at one channel, the station out at another.
    void whatOneChannelSendsAnotherHears()
    {
        NeuralVoiceChannel sender(DSPMode::MONDRIAN);
        QVERIFY(openAndWait(sender, modelOf(DSPMode::MONDRIAN)));
        sender.setTxId(kW1aw.first, kW1aw.second);
        std::vector<float> air = noise(0.5);
        connect(&sender, &DigitalVoiceChannel::txModemReady, &sender, [&](const QByteArray& iq) {
            const auto* samples = reinterpret_cast<const float*>(iq.constData());
            for (qsizetype i = 0; i < iq.size() / kFrameBytes; ++i) {
                air.push_back(samples[2 * i]);
            }
        });
        // A quarter of a second at a time, each once all but 700 ms has come
        // out: the encoder and the resampler hold back less than that, and a
        // second may wait.
        const int before = int(air.size());
        constexpr int kPiece = 4000;
        for (int piece = 0; piece < 24; ++piece) {
            QByteArray voice(kPiece * int(sizeof(int16_t)), Qt::Uninitialized);
            auto* pcm = reinterpret_cast<int16_t*>(voice.data());
            for (int i = 0; i < kPiece; ++i) {
                pcm[i] = int16_t(std::lround(speech()[size_t(piece * kPiece + i)] * 32767.0f));
            }
            sender.txEncode(voice);
            QTRY_VERIFY_WITH_TIMEOUT(int(air.size()) - before >= (piece + 1) * kPiece * 3 / 2 - 16800, 30000);
        }
        bool ended = false;
        QVERIFY(sender.queueEndOfOver(QString(), [&] { ended = true; }));
        QTRY_VERIFY_WITH_TIMEOUT(ended, 30000);
        QCOMPARE(sender.txDrops(), quint64(0));
        append(air, noise(1.5));

        NeuralVoiceChannel receiver(DSPMode::MONDRIAN);
        QVERIFY(openAndWait(receiver, modelOf(DSPMode::MONDRIAN)));
        Heard heard(receiver);
        listen(receiver, air);
        QCOMPARE(heard.stations, std::vector<Station>{kW1aw});
    }
};

QTEST_GUILESS_MAIN(TestNeuralVoiceChannel)
#include "tst_neural_voice_channel.moc"
