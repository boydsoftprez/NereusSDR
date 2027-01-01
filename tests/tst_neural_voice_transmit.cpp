// no-port-check: NereusSDR-original.
// tests/tst_neural_voice_transmit.cpp  (NereusSDR)
//
// R-DV-05, R-DV-08 to R-DV-10: transmitting in NORA V2, PACE V1 and MONDRIAN.
// Blocks from a microphone go through RadioModel and its transmit worker to
// the encoder and into a real WDSP transmitter, offline. What would go to the
// radio is caught by a connection that sends nothing. Real encoders and
// decoders are used where they matter, a stand-in elsewhere: it sends 1000 Hz
// for speech and 1500 Hz for the end of an over.
//
// Time is counted in blocks of 64 samples at 48 kHz, so the load on this
// computer does not change a result.

#include <QSignalSpy>
#include <QtTest>

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/EncodedDrive.h"
#include "core/MoxController.h"
#include "core/RadioConnection.h"
#include "core/Resampler.h"
#include "core/TxChannel.h"
#include "core/TxSliceArbiter.h"
#include "core/TxWorkerThread.h"
#include "core/WdspEngine.h"
#include "core/audio/TxMicSource.h"
#include "core/safety/TxRefusal.h"
#include "core/voice/NeuralVoiceChannel.h"
#include "core/voice/VoiceEncodeWorker.h"
#include "core/wdsp_api.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "voice/VoiceOvers.h"

#include <QElapsedTimer>
#include <QSemaphore>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <mutex>
#include <numbers>
#include <vector>

using namespace NereusSDR;
using namespace voicetest;

namespace {

constexpr int kBlock = TxWorkerThread::kBlockFrames;
constexpr int kRate = 48000;

int blocksIn(double ms) { return int(std::ceil(ms * kRate / 1000.0 / kBlock)); }
double msOf(int blocks) { return blocks * kBlock * 1000.0 / kRate; }

class CatchingConnection : public RadioConnection {
public:
    CatchingConnection() { setState(ConnectionState::Connected); }
    void init() override {}
    void connectToRadio(const NereusSDR::RadioInfo&) override {}
    void disconnect() override {}
    void setReceiverFrequency(int, quint64) override {}
    void setTxFrequency(quint64) override {}
    void setActiveReceiverCount(int) override {}
    void setSampleRate(int) override {}
    void setAttenuator(int) override {}
    void setPreamp(bool) override {}
    void setTxDrive(int) override {}
    void setWatchdogEnabled(bool) override {}
    void setAntennaRouting(AntennaRouting) override {}
    void setMox(bool on) override { mox.push_back(on); }
    void setTrxRelay(bool) override {}
    void setMicBoost(bool) override {}
    void setLineIn(bool) override {}
    void setMicTipRing(bool) override {}
    void setMicBias(bool) override {}
    void setLineInGain(int) override {}
    void setUserDigOut(quint8) override {}
    void setPuresignalRun(bool) override {}
    void setMicPTTDisabled(bool) override {}
    void setMicXlr(bool) override {}
    // The audio of an upper sideband signal is its real part.
    void sendTxIq(const float* iq, int n) override
    {
        for (int i = 0; i < n; ++i) {
            sent.push_back(iq[2 * i]);
        }
    }
    std::vector<float> sent;  // 48 kHz
    std::vector<bool> mox;
};

// ── The stand-in encoder ────────────────────────────────────────────────────

constexpr int kEndSamples8k = 4800;  // 600 ms

struct Bench {
    // Before each full step and before the end, on the encoder's thread.
    std::function<void()> onStep;
    std::function<void()> onEnd;
    std::mutex mutex;
    std::vector<Qt::HANDLE> threads;
    std::vector<QString> names;
    std::vector<DSPMode> modes;
    std::vector<Station> ids;
    void encodedIn(DSPMode mode)
    {
        const std::lock_guard<std::mutex> lock(mutex);
        threads.push_back(QThread::currentThreadId());
        names.push_back(QThread::currentThread()->objectName());
        modes.push_back(mode);
    }
};

class ToneCodec : public VoiceCodec {
public:
    ToneCodec(DSPMode mode, std::shared_ptr<Bench> bench)
        : m_mode(mode)
        , m_bench(std::move(bench))
    {
    }
    bool setTxId(const QString& callsign, const QString& grid) override
    {
        const std::lock_guard<std::mutex> lock(m_bench->mutex);
        m_bench->ids.push_back({callsign, grid});
        return callsign != QLatin1String("W4/KG4VCF");
    }
    void resetTx() override { m_waiting = 0; }
    void encode(const float*, int n, std::vector<float>& modem8k) override
    {
        modem8k.clear();
        m_waiting += n;
        while (m_waiting >= kStepSpeech16k) {
            m_waiting -= kStepSpeech16k;
            m_bench->encodedIn(m_mode);
            if (m_bench->onStep) {
                m_bench->onStep();
            }
            tone(1000.0, kStepModem8k, modem8k);
        }
    }
    void encodeEnd(std::vector<float>& modem8k) override
    {
        modem8k.clear();
        m_bench->encodedIn(m_mode);
        if (m_bench->onEnd) {
            m_bench->onEnd();
        }
        if (m_waiting > 0) {
            tone(1000.0, kStepModem8k, modem8k);
            m_waiting = 0;
        }
        tone(1500.0, kEndSamples8k, modem8k);
    }
    void resetRx() override {}
    void decode(const float*, int, std::vector<float>& speech16k) override { speech16k.clear(); }
    VoiceStatus status() const override { return {}; }

private:
    static void tone(double hz, int samples, std::vector<float>& out)
    {
        for (int i = 0; i < samples; ++i) {
            out.push_back(0.5f * float(std::sin(2.0 * std::numbers::pi * hz * i / kModemRate)));
        }
    }
    DSPMode m_mode;
    std::shared_ptr<Bench> m_bench;
    int m_waiting{0};
};

void openBench(const std::shared_ptr<Bench>& bench)
{
    NeuralVoiceChannel::setOpenerForTest([bench](DSPMode mode, const QString&) {
        return std::make_unique<ToneCodec>(mode, bench);
    });
}

// 16 kHz speech as the microphone gives it.
std::vector<float> mic(const std::vector<float>& speech16k)
{
    Resampler up(16000, 48000, 16384);
    const QByteArray out = up.process(speech16k.data(), int(speech16k.size()));
    const auto* samples = reinterpret_cast<const float*>(out.constData());
    std::vector<float> at48k(samples, samples + out.size() / qsizetype(sizeof(float)));
    at48k.resize(speech16k.size() * 3);
    return at48k;
}

std::vector<float> speechFor(double ms, double from = 0.0)
{
    const auto at = speech().begin() + qsizetype(from * 16.0);
    return mic(std::vector<float>(at, at + qsizetype(ms * 16.0)));
}

struct Heard {
    std::vector<Station> stations;
    std::vector<float> speech;
    int overs{0};
};

// What a station with the same mode hears of 48 kHz audio.
Heard hear(DSPMode mode, const std::vector<float>& sent)
{
    Heard heard;
    const std::unique_ptr<VoiceCodec> codec = VoiceCodec::open(mode, modelOf(mode));
    if (!codec) {
        return heard;
    }
    std::vector<float> air(size_t(kRate / 2), 0.0f);
    air.insert(air.end(), sent.begin(), sent.end());
    air.resize(air.size() + size_t(2 * kRate));
    std::mt19937 random(7);
    std::normal_distribution<float> level(0.0f, 0.01f);
    std::transform(air.begin(), air.end(), air.begin(), [&](float v) { return v + level(random); });
    Resampler down(48000, 8000, 16384);
    const QByteArray out = down.process(air.data(), int(air.size()));
    const auto* modem = reinterpret_cast<const float*>(out.constData());
    const int samples = int(out.size() / qsizetype(sizeof(float)));
    std::vector<float> piece;
    bool sync = false;
    Station last;
    for (int at = 0; at < samples; at += VoiceCodec::kStepModem8k) {
        codec->decode(modem + at, std::min(VoiceCodec::kStepModem8k, samples - at), piece);
        heard.speech.insert(heard.speech.end(), piece.begin(), piece.end());
        const VoiceStatus now = codec->status();
        heard.overs += now.sync && !sync ? 1 : 0;
        sync = now.sync;
        const Station station{now.callsign, now.grid};
        if (station != last && !now.callsign.isEmpty()) {
            heard.stations.push_back(station);
        }
        last = station;
    }
    return heard;
}

double rms(const std::vector<float>& audio, size_t from, size_t to)
{
    double sum = 0.0;
    for (size_t i = from; i < to; ++i) {
        sum += double(audio[i]) * double(audio[i]);
    }
    return to > from ? std::sqrt(sum / double(to - from)) : 0.0;
}

// What the stand-in sent, in pieces of 5 ms: 's'peech, the 'e'nd, or '.'.
QString tones(const std::vector<float>& sent)
{
    constexpr int kWindow = 240;
    const auto power = [&](size_t at, double hz) {
        double re = 0.0;
        double im = 0.0;
        for (int i = 0; i < kWindow; ++i) {
            const double phase = 2.0 * std::numbers::pi * hz * i / kRate;
            re += sent[at + size_t(i)] * std::cos(phase);
            im += sent[at + size_t(i)] * std::sin(phase);
        }
        return std::hypot(re, im) / kWindow;
    };
    QString out;
    for (size_t at = 0; at + kWindow <= sent.size(); at += kWindow) {
        const double speaking = power(at, 1000.0);
        const double ending = power(at, 1500.0);
        out += std::max(speaking, ending) < 0.02 ? QLatin1Char('.')
               : speaking > ending               ? QLatin1Char('s')
                                                 : QLatin1Char('e');
    }
    return out;
}

// "s120 e600" for 120 ms of speech and 600 ms of end.
QStringList runs(const QString& tones)
{
    QStringList out;
    for (qsizetype at = 0; at < tones.size();) {
        qsizetype to = at;
        while (to < tones.size() && tones[to] == tones[at]) {
            ++to;
        }
        out.append(QStringLiteral("%1%2").arg(tones[at]).arg((to - at) * 5));
        at = to;
    }
    return out;
}

void setStation(const QString& callsign, const QString& grid)
{
    AppSettings::instance().setValue(QStringLiteral("User/Callsign"), callsign);
    AppSettings::instance().setValue(QStringLiteral("User/GridSquare"), grid);
}

void addModes()
{
    QTest::addColumn<DSPMode>("mode");
    QTest::newRow("NORA V2") << DSPMode::NORA2;
    QTest::newRow("PACE V1") << DSPMode::PACE;
    QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN;
}

}  // namespace

class TestNeuralVoiceTransmit : public QObject {
    Q_OBJECT

    // The station.
    struct Rig {
        WdspEngine engine;  // the transmitter's
        CatchingConnection connection;
        AudioEngine audio;
        TxMicSource microphone;
        TxChannel* tx{nullptr};
        RadioModel model;
        TxWorkerThread* worker{nullptr};
        SliceModel* slice{nullptr};
        qint64 longestEncodeNs{0};

        Rig()
        {
            engine.m_initialized = true;  // friend access (NEREUS_BUILD_TESTS)
            tx = engine.createTxChannel(WdspEngine::kTxChannelId, kBlock, WdspEngine::kTxDspBufferSize,
                                        kRate, WdspEngine::kTxDspSampleRate, kRate);
#ifdef HAVE_WDSP
            TXASetSipMode(WdspEngine::kTxChannelId, 0);  // no display analyzer here
#endif
            tx->setConnection(&connection);
            model.setCapsForTest(/*hasAlex=*/false);
            model.injectConnectionForTest(&connection);
            model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
            model.setTuneOffSettleMsForTest(0);
            model.injectTxChannelForTest(tx);
            model.wireTxChannelKeyingForTest();
            auto owned = std::make_unique<TxWorkerThread>();
            worker = owned.get();
            worker->setTxChannel(tx);
            worker->setAudioEngine(&audio);
            worker->setMicSource(&microphone);
            worker->setRemoteRadioMicActive(true);
            microphone.start();
            model.installTxWorkerForTest(std::move(owned));
            model.transmitModel().setMicSource(MicSource::Radio);
            model.addSlice();
            slice = model.activeSlice();
            slice->setFrequency(14'236'000.0);
            model.installBandPlanMoxCheckForTest();
        }
        ~Rig()
        {
            microphone.stop();
            if (TxWorkerThread* const left = model.txWorkerMutableForTest()) {
                left->setTxChannel(nullptr);
            }
            model.injectTxChannelForTest(nullptr);
            model.injectConnectionForTest(nullptr);
            engine.destroyTxChannel(WdspEngine::kTxChannelId);
        }

        void enter(DSPMode mode)
        {
            slice->setDspMode(mode);
            QCoreApplication::processEvents();
            const auto [low, high] = SliceModel::defaultFilterForMode(mode);
            tx->setTxMode(mode);
            tx->setTxBandpass(low, high);
        }
        bool ready() const { return model.voiceModeReady(slice->sliceIndex()); }
        MoxController& mox() { return *model.moxController(); }

        // Everything the last block led to, however long the encoder takes.
        void settle()
        {
            QCoreApplication::processEvents();
            if (const VoiceEncodeWorker* const encoder = model.voiceEncoderForTest()) {
                QElapsedTimer timer;
                timer.start();
                while (!encoder->idleForTest()) {
                    QThread::yieldCurrentThread();
                }
                longestEncodeNs = std::max(longestEncodeNs, timer.nsecsElapsed());
            }
            QCoreApplication::processEvents();
            QCoreApplication::processEvents();
        }
        void tick(const float* samples)
        {
            microphone.inbound(samples, kBlock);
            worker->tickForTest();
        }
        void talk(const std::vector<float>& voice48k)
        {
            for (size_t at = 0; at + kBlock <= voice48k.size(); at += kBlock) {
                tick(voice48k.data() + at);
                settle();
            }
        }
        void silence(int blocks) { talk(std::vector<float>(size_t(blocks) * kBlock, 0.0f)); }
        bool key()
        {
            mox().setMox(true);
            settle();
            return model.mox() && mox().state() == MoxState::Tx;
        }
        // The blocks from the release until the radio starts to unkey, or -1.
        int release(int most = blocksIn(5000))
        {
            mox().setMox(false);
            if (!model.endOfOverTailActive()) {
                return -1;
            }
            const std::vector<float> nothing(size_t(kBlock), 0.0f);
            int blocks = 0;
            while (model.endOfOverTailActive() && blocks < most) {
                tick(nothing.data());
                settle();
                ++blocks;
            }
            return model.endOfOverTailActive() ? -1 : blocks;
        }
        bool received()
        {
            return QTest::qWaitFor([this] { return mox().state() == MoxState::Rx; }, 5000);
        }
    };

private slots:
    void init()
    {
        AppSettings::instance().clear();
        // The full MONDRIAN model, without measuring this computer.
        AppSettings::instance().setValue(QStringLiteral("MondrianModel"), QStringLiteral("Full"));
        AppSettings::instance().setValue(QStringLiteral("MondrianModelVersion"),
                                         QStringLiteral(NEREUSSDR_VERSION));
    }
    void cleanup()
    {
        NeuralVoiceChannel::setOpenerForTest({});
        AppSettings::instance().clear();
    }

    // ── Refusals ────────────────────────────────────────────────────────────

    void nothingKeysBeforeTheEncoderIsReady_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::addColumn<bool>("damaged");
        QTest::addColumn<QString>("text");
        QTest::newRow("NORA V2 starting") << DSPMode::NORA2 << false << QStringLiteral("NORA V2 is still starting.");
        QTest::newRow("PACE V1 starting") << DSPMode::PACE << false << QStringLiteral("PACE V1 is still starting.");
        QTest::newRow("MONDRIAN starting") << DSPMode::MONDRIAN << false << QStringLiteral("MONDRIAN is still starting.");
        QTest::newRow("NORA V2 damaged") << DSPMode::NORA2 << true
            << QStringLiteral("NORA V2 could not start. Its model file is missing or damaged.");
        QTest::newRow("MONDRIAN damaged") << DSPMode::MONDRIAN << true
            << QStringLiteral("MONDRIAN could not start. Its model file is missing or damaged.");
    }
    void nothingKeysBeforeTheEncoderIsReady()
    {
        QFETCH(DSPMode, mode);
        QFETCH(bool, damaged);
        QFETCH(QString, text);
        const auto bench = std::make_shared<Bench>();
        const auto opens = std::make_shared<QSemaphore>();
        NeuralVoiceChannel::setOpenerForTest(
            [bench, opens, damaged](DSPMode opened, const QString&) -> std::unique_ptr<VoiceCodec> {
                if (damaged) {
                    return nullptr;
                }
                opens->acquire();
                return std::make_unique<ToneCodec>(opened, bench);
            });
        Rig rig;
        rig.enter(mode);
        if (damaged) {
            QTRY_VERIFY(!rig.slice->radeReason().isEmpty());
        }
        QVERIFY(!rig.ready());
        rig.connection.mox.clear();

        MoxController& mox = rig.mox();
        QSignalSpy refused(&mox, &MoxController::moxRefused);
        KeyerIdentity phone;
        phone.deviceId = QByteArrayLiteral("phone");
        phone.session = QStringLiteral("station:1");
        const std::vector<std::pair<const char*, std::function<void(bool)>>> keys{
            {"the desktop's MOX", [&](bool on) { rig.model.setMoxFromButton(on); }},
            {"a phone", [&](bool on) { mox.setMox(on, phone); }},
            {"the radio's PTT", [&](bool on) { mox.onMicPttFromRadio(on); }},
            {"CAT", [&](bool on) { mox.onCatPtt(on); }},
            {"TCI", [&](bool on) { mox.onTciPtt(on); }},
        };
        for (const auto& [name, press] : keys) {
            refused.clear();
            press(true);
            rig.settle();
            QVERIFY2(refused.count() == 1, name);
            const TxRefusal answer = refused.at(0).at(0).value<TxRefusal>();
            QCOMPARE(answer.text, text);
            QCOMPARE(answer.code, QByteArray("notReady"));
            QVERIFY2(!mox.isMox() && mox.state() == MoxState::Rx, name);
            press(false);
            rig.settle();
        }

        if (!damaged) {
            // A key still held when the encoder comes does not key by itself.
            mox.onMicPttFromRadio(true);
            opens->release(10);
            QTRY_VERIFY(rig.ready());
            for (int i = 0; i < 5; ++i) {
                mox.onCatPtt(false);  // every source is looked at again
                rig.settle();
            }
            QVERIFY(!mox.isMox());
            QVERIFY(rig.connection.mox.empty());
            mox.onMicPttFromRadio(false);
            mox.onMicPttFromRadio(true);
            rig.settle();
            QVERIFY(mox.isMox());
            mox.onMicPttFromRadio(false);
            rig.release();
            QVERIFY(rig.received());
        } else {
            QVERIFY(rig.connection.mox.empty());
        }
    }

    // TUNE does not use the encoder.
    void tuneKeysBeforeTheEncoderIsReady()
    {
        NeuralVoiceChannel::setOpenerForTest(
            [](DSPMode, const QString&) { return std::unique_ptr<VoiceCodec>(); });
        Rig rig;
        rig.enter(DSPMode::PACE);
        QVERIFY(!rig.ready());
        rig.model.setTune(true);
        rig.settle();
        QVERIFY(rig.model.mox());
        rig.model.setTune(false);
        QVERIFY(rig.received());
        QVERIFY(!rig.model.endOfOverTailActive());
    }

    // ── The limit ───────────────────────────────────────────────────────────

    void theLimitIsTheModes_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::addColumn<int>("limit");
        QTest::newRow("NORA V2") << DSPMode::NORA2 << 1000;
        QTest::newRow("PACE V1") << DSPMode::PACE << 2000;
        QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN << 1000;
        QTest::newRow("RADE") << DSPMode::RADE_U << 1000;
    }
    void theLimitIsTheModes()
    {
        QFETCH(DSPMode, mode);
        QFETCH(int, limit);
        QCOMPARE(endOfOverLimitMs(mode), limit);
        openBench(std::make_shared<Bench>());
        Rig rig;
        // PACE V1 first: its limit does not stay for the next mode.
        for (const DSPMode in : {DSPMode::PACE, mode}) {
            rig.enter(in);
            QTRY_VERIFY(rig.ready());
            QVERIFY(rig.key());
            rig.talk(speechFor(200));
            const int most = endOfOverLimitMs(in);
            rig.mox().setMox(false);
            QVERIFY(rig.model.endOfOverTailActive());
            const int left = rig.mox().txToRxRemainingMaxMs();
            QVERIFY2(left >= most && left < most + 500, qPrintable(QString::number(left)));
            rig.mox().abortEndOfOverTail();
            QVERIFY(rig.received());
        }
    }

    // The encoder never hands over the end.
    void theRadioUnkeysAtTheLimit()
    {
        const auto bench = std::make_shared<Bench>();
        const auto go = std::make_shared<QSemaphore>();
        bench->onEnd = [go] { go->acquire(); };
        openBench(bench);
        const auto letGo = qScopeGuard([&] { go->release(100); });
        Rig rig;
        rig.mox().setEndOfOverTailMaxMsForTest(80);
        rig.enter(DSPMode::NORA2);
        QTRY_VERIFY(rig.ready());
        QVERIFY(rig.key());
        rig.talk(speechFor(200));
        rig.connection.mox.clear();
        QElapsedTimer timer;
        timer.start();
        rig.mox().setMox(false);
        QVERIFY(rig.model.endOfOverTailActive());
        const std::vector<float> nothing(size_t(kBlock), 0.0f);
        while (rig.model.endOfOverTailActive() && timer.elapsed() < 10000) {
            rig.tick(nothing.data());
            QCoreApplication::processEvents();
        }
        QVERIFY(!rig.model.endOfOverTailActive());
        QVERIFY2(timer.elapsed() >= 60, qPrintable(QString::number(timer.elapsed())));
        QVERIFY(rig.received());
        QTRY_COMPARE(rig.connection.mox, std::vector<bool>{false});
    }

    void aStopDuringTheEndUnkeysAtOnce_data()
    {
        QTest::addColumn<int>("what");
        QTest::newRow("Stop") << 0;
        QTest::newRow("mode change") << 1;
        QTest::newRow("transmit inhibited") << 2;
        QTest::newRow("lost radio") << 3;
        QTest::newRow("band edge") << 4;
    }
    void aStopDuringTheEndUnkeysAtOnce()
    {
        QFETCH(int, what);
        openBench(std::make_shared<Bench>());
        Rig rig;
        rig.enter(DSPMode::MONDRIAN);
        QTRY_VERIFY(rig.ready());
        QVERIFY(rig.key());
        rig.talk(speechFor(300));
        rig.mox().setMox(false);
        rig.silence(blocksIn(40));
        QVERIFY(rig.model.endOfOverTailActive());
        switch (what) {
        case 0: rig.model.stopAllTx(QStringLiteral("test")); break;
        case 1: rig.slice->setDspMode(DSPMode::USB); break;
        case 2: rig.mox().setTxInhibited(true); break;
        case 3: rig.model.disconnectFromRadio(); break;
        default: rig.model.stopTransmitNow(QStringLiteral("band edge")); break;
        }
        QVERIFY(!rig.model.endOfOverTailActive());
        QVERIFY(rig.received());
        rig.settle();
        // A lost radio takes the worker with it.
        if (TxWorkerThread* const left = rig.model.txWorkerMutableForTest()) {
            QCOMPARE(left->radeAudioQueuedSamplesForTest(), 0);
        }
    }

    void anOverCutShort_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::addColumn<DSPMode>("next");  // the same: the phone that keyed is lost
        QTest::newRow("NORA V2 to PACE V1") << DSPMode::NORA2 << DSPMode::PACE;
        QTest::newRow("PACE V1 to MONDRIAN") << DSPMode::PACE << DSPMode::MONDRIAN;
        QTest::newRow("MONDRIAN to NORA V2") << DSPMode::MONDRIAN << DSPMode::NORA2;
        QTest::newRow("PACE V1 to RADE") << DSPMode::PACE << DSPMode::RADE_U;
        QTest::newRow("NORA V2, lost phone") << DSPMode::NORA2 << DSPMode::NORA2;
        QTest::newRow("PACE V1, lost phone") << DSPMode::PACE << DSPMode::PACE;
        QTest::newRow("MONDRIAN, lost phone") << DSPMode::MONDRIAN << DSPMode::MONDRIAN;
    }
    // Keyed, and the mode changes or the phone's link is lost: no end of an
    // over is started, the radio unkeys, and the next over has nothing of it.
    void anOverCutShort()
    {
        QFETCH(DSPMode, mode);
        QFETCH(DSPMode, next);
        openBench(std::make_shared<Bench>());
        Rig rig;
        rig.enter(mode);
        QTRY_VERIFY(rig.ready());
        KeyerIdentity phone;
        phone.deviceId = QByteArrayLiteral("phone");
        phone.session = QStringLiteral("station:1");
        rig.mox().setMox(true, phone);
        rig.settle();
        QVERIFY(rig.model.mox());
        rig.talk(speechFor(400));
        QVERIFY(tones(rig.connection.sent).contains(QLatin1Char('s')));
        QElapsedTimer timer;
        if (next != mode) {
            rig.enter(next);
            QTRY_VERIFY(rig.ready());
            QVERIFY(rig.model.mox());
            rig.talk(speechFor(300));
            timer.start();
            rig.mox().setMox(false, phone);
        } else {
            timer.start();
            // What the Core does when it loses the device that keyed.
            rig.model.stopAllTx(QStringLiteral("link lost"));
        }
        QVERIFY(!rig.model.endOfOverTailActive());
        QVERIFY(rig.received());
        QTRY_VERIFY(!rig.connection.mox.empty() && !rig.connection.mox.back());
        QVERIFY(timer.elapsed() < endOfOverLimitMs(mode));
        QVERIFY(!tones(rig.connection.sent).contains(QLatin1Char('e')));
        QCOMPARE(rig.worker->radeAudioQueuedSamplesForTest(), 0);

        // Before the first step of the next over is encoded, nothing goes out.
        rig.settle();
        rig.connection.sent.clear();
        QVERIFY(rig.key());
        rig.silence(blocksIn(100));
        QVERIFY(rig.connection.sent.size() > 3000);
        QCOMPARE(rms(rig.connection.sent, 0, rig.connection.sent.size()), 0.0);
        rig.mox().abortEndOfOverTail();
        rig.mox().setMox(false);
        rig.mox().abortEndOfOverTail();
        QVERIFY(rig.received());
    }

    // ── The encoder ─────────────────────────────────────────────────────────

    void oneEncoderFollowsTheTransmitSlice()
    {
        const auto bench = std::make_shared<Bench>();
        openBench(bench);
        setStation(kW1aw.first, kW1aw.second);
        Rig rig;
        rig.enter(DSPMode::NORA2);
        const int secondId = rig.model.addSlice();
        SliceModel* const second = rig.model.sliceById(secondId);
        QVERIFY(second != nullptr && second != rig.slice);
        second->setFrequency(14'240'000.0);
        second->setDspMode(DSPMode::MONDRIAN);
        QTRY_VERIFY(rig.ready() && rig.model.voiceModeReady(secondId));

        QVERIFY(rig.key());
        rig.talk(speechFor(500));
        QVERIFY(rig.release() > 0);
        QVERIFY(rig.received());
        QVERIFY(rig.model.txSliceArbiter()->requestHandoff(secondId));
        rig.settle();
        const size_t first = bench->modes.size();
        QVERIFY(first >= 4);
        QVERIFY(rig.key());
        rig.talk(speechFor(500));
        QVERIFY(rig.release() > 0);
        QVERIFY(rig.received());

        for (size_t i = 0; i < bench->modes.size(); ++i) {
            QCOMPARE(bench->modes[i], i < first ? DSPMode::NORA2 : DSPMode::MONDRIAN);
            QCOMPARE(bench->threads[i], bench->threads.front());
            QCOMPARE(bench->names[i], QStringLiteral("VoiceTx"));
        }
        QVERIFY(bench->modes.size() > first);
        QVERIFY(bench->threads.front() != QThread::currentThreadId());
        for (const Station& id : bench->ids) {
            QCOMPARE(id, kW1aw);
        }
    }

    // Each step takes 100 ms of the 120 it covers, on a counted clock.
    void aSlowEncoderLeavesNoGap()
    {
        const auto bench = std::make_shared<Bench>();
        const auto entered = std::make_shared<QSemaphore>();
        const auto go = std::make_shared<QSemaphore>();
        bench->onStep = [entered, go] {
            entered->release();
            go->acquire();
        };
        bench->onEnd = bench->onStep;
        openBench(bench);
        Rig rig;
        const auto letGo = qScopeGuard([&] { go->release(1000); });
        rig.enter(DSPMode::NORA2);
        QTRY_VERIFY(rig.ready());
        rig.mox().setMox(true);
        QCoreApplication::processEvents();
        QVERIFY(rig.model.mox());

        const VoiceEncodeWorker* const encoder = rig.model.voiceEncoderForTest();
        QVERIFY(encoder != nullptr);
        int now = 0;
        int due = -1;  // when the step in hand is done
        const auto follow = [&] {
            for (;;) {
                QCoreApplication::processEvents();
                if (due >= 0) {
                    if (now < due) {
                        return;
                    }
                    due = -1;
                    go->release();
                }
                while (!encoder->idleForTest()) {
                    if (entered->tryAcquire()) {
                        due = now + blocksIn(100);
                        break;
                    }
                    QThread::yieldCurrentThread();
                }
                QCoreApplication::processEvents();
                if (due < 0) {
                    return;
                }
            }
        };
        const std::vector<float> voice = speechFor(4000);
        for (size_t at = 0; at + kBlock <= voice.size(); at += kBlock, ++now) {
            rig.tick(voice.data() + at);
            follow();
        }
        rig.mox().setMox(false);
        const int released = now;
        const std::vector<float> nothing(size_t(kBlock), 0.0f);
        while (rig.model.endOfOverTailActive() && now < released + blocksIn(3000)) {
            rig.tick(nothing.data());
            follow();
            ++now;
        }
        QVERIFY(!rig.model.endOfOverTailActive());
        qInfo() << "the end took" << msOf(now - released) << "ms";
        QCOMPARE(rig.worker->encodedGapsForTest(), 0);
        QStringList sent = runs(tones(rig.connection.sent));
        qInfo() << sent;
        while (!sent.isEmpty() && sent.first().startsWith(QLatin1Char('.'))) {
            sent.removeFirst();
        }
        QVERIFY(sent.size() >= 2);
        // 4 s of speech is 33.3 steps: 34 are sent.
        QVERIFY(std::abs(sent.at(0).mid(1).toInt() - 4080) <= 15);
        QVERIFY(sent.at(0).startsWith(QLatin1Char('s')));
        QVERIFY(std::abs(sent.at(1).mid(1).toInt() - 600) <= 15);
        QVERIFY(sent.at(1).startsWith(QLatin1Char('e')));
    }

    void keyedAgainDuringTheEnd_data()
    {
        QTest::addColumn<int>("after");
        QTest::newRow("at once") << 0;
        QTest::newRow("after 50 ms") << blocksIn(50);
        QTest::newRow("after 300 ms") << blocksIn(300);
    }
    // The end of the first over is sent whole, and the second follows it.
    void keyedAgainDuringTheEnd()
    {
        QFETCH(int, after);
        openBench(std::make_shared<Bench>());
        Rig rig;
        rig.enter(DSPMode::NORA2);
        QTRY_VERIFY(rig.ready());
        QVERIFY(rig.key());
        rig.connection.mox.clear();
        rig.talk(speechFor(1200));
        rig.mox().setMox(false);
        rig.silence(after);
        QVERIFY(rig.model.endOfOverTailActive());
        QVERIFY(rig.key());
        rig.talk(speechFor(1200));
        // The radio stayed keyed throughout.
        QVERIFY(std::find(rig.connection.mox.begin(), rig.connection.mox.end(), false)
                == rig.connection.mox.end());
        QVERIFY(rig.release() > 0);
        QVERIFY(rig.received());
        QStringList sent = runs(tones(rig.connection.sent));
        qInfo() << sent;
        sent.erase(std::remove_if(sent.begin(), sent.end(),
                                  [](const QString& run) { return run.startsWith(QLatin1Char('.')); }),
                   sent.end());
        QCOMPARE(sent.size(), 4);
        QVERIFY(sent.at(0).startsWith(QLatin1Char('s')) && sent.at(2).startsWith(QLatin1Char('s')));
        for (const int end : {1, 3}) {
            QVERIFY(sent.at(end).startsWith(QLatin1Char('e')));
            QVERIFY(std::abs(sent.at(end).mid(1).toInt() - 600) <= 15);
        }
        QVERIFY(sent.at(0).mid(1).toInt() >= 1150);
        QVERIFY(sent.at(2).mid(1).toInt() >= 1150);
    }

    // ── The callsign ────────────────────────────────────────────────────────

    void theOperatorIsToldWhenTheCallsignCannotBeSent_data() { addModes(); }
    void theOperatorIsToldWhenTheCallsignCannotBeSent()
    {
        QFETCH(DSPMode, mode);
        const QString notice =
            digitalVoiceDisplayName(mode) + QStringLiteral(" cannot send your callsign.");
        setStation(QStringLiteral("W4/KG4VCF"), QStringLiteral("EM73"));
        Rig rig;
        QCOMPARE(rig.slice->digitalVoiceNotice(), QString());
        QSignalSpy changes(rig.slice, &SliceModel::digitalVoiceNoticeChanged);
        rig.enter(mode);
        QCOMPARE(rig.slice->digitalVoiceNotice(), QString());
        QTRY_VERIFY_WITH_TIMEOUT(rig.ready(), 30000);
        QTRY_COMPARE(rig.slice->digitalVoiceNotice(), notice);
        QCOMPARE(changes.count(), 1);
        setStation(QStringLiteral("KG4VCF"), QStringLiteral("EM73"));
        QTRY_COMPARE(rig.slice->digitalVoiceNotice(), QString());
        setStation(QStringLiteral("W4/KG4VCF"), QStringLiteral("EM73"));
        QTRY_COMPARE(rig.slice->digitalVoiceNotice(), notice);
        // None at all is no reason for a notice.
        setStation(QString(), QString());
        QTRY_COMPARE(rig.slice->digitalVoiceNotice(), QString());
        setStation(QStringLiteral("KG4VCF/P"), QStringLiteral("EM73"));
        rig.settle();
        rig.settle();
        QCOMPARE(rig.slice->digitalVoiceNotice(), mode == DSPMode::PACE ? QString() : notice);
        setStation(QStringLiteral("W4/KG4VCF"), QStringLiteral("EM73"));
        QTRY_COMPARE(rig.slice->digitalVoiceNotice(), notice);
        rig.slice->setDspMode(DSPMode::USB);
        QCOMPARE(rig.slice->digitalVoiceNotice(), QString());
        QTest::qWait(50);
        QCOMPARE(rig.slice->digitalVoiceNotice(), QString());
    }

    void anOverIsHeardWithItsStation_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::addColumn<QString>("callsign");
        QTest::addColumn<QString>("heard");
        QTest::newRow("NORA V2") << DSPMode::NORA2 << "KG4VCF" << "KG4VCF";
        QTest::newRow("PACE V1") << DSPMode::PACE << "KG4VCF" << "KG4VCF";
        QTest::newRow("PACE V1, portable") << DSPMode::PACE << "KG4VCF/P" << "KG4VCF/P";
        QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN << "KG4VCF" << "KG4VCF";
        QTest::newRow("NORA V2, no callsign") << DSPMode::NORA2 << "" << "";
        QTest::newRow("PACE V1, no callsign") << DSPMode::PACE << "" << "";
        QTest::newRow("MONDRIAN, no callsign") << DSPMode::MONDRIAN << "" << "";
        QTest::newRow("MONDRIAN, cannot be sent") << DSPMode::MONDRIAN << "W4/KG4VCF" << "";
    }
    // Microphone to encoder to transmitter to another station's decoder.
    void anOverIsHeardWithItsStation()
    {
        QFETCH(DSPMode, mode);
        QFETCH(QString, callsign);
        QFETCH(QString, heard);
        setStation(callsign, QStringLiteral("EM73"));
        Rig rig;
        rig.enter(mode);
        QTRY_VERIFY_WITH_TIMEOUT(rig.ready(), 30000);
        // PACE V1 sends the grid square only in every third pause, from 10 s
        // into an over on.
        std::vector<float> said(speech().begin(), speech().begin() + 6 * 16000);
        if (mode == DSPMode::PACE) {
            said.assign(speech().begin(), speech().begin() + 12 * 16000);
            said.insert(said.end(), 28 * 16000, 0.0f);
            said.insert(said.end(), speech().begin(), speech().begin() + 4 * 16000);
        }
        QVERIFY(rig.key());
        rig.talk(mic(said));
        const int end = rig.release();
        QVERIFY(end > 0);
        QVERIFY(rig.received());
        QCOMPARE(rig.worker->encodedGapsForTest(), 0);
        const std::vector<float>& sent = rig.connection.sent;
        const double level = rms(sent, sent.size() / 4, sent.size() / 2);
        const double last = rms(sent, sent.size() - kRate / 200, sent.size());
        const Heard other = hear(mode, sent);
        double most = 0.0;
        for (const float v : other.speech) {
            most = std::max(most, double(std::abs(v)));
        }
        qInfo() << "end" << msOf(end) << "ms, level" << level << "last 5 ms" << last << "heard"
                << other.stations << "speech" << double(other.speech.size()) / 16000.0 << "s of"
                << double(said.size()) / 16000.0 << "peak" << most;
        // The end marker is out of the transmitter before the radio unkeys.
        QVERIFY(last < 0.02 * level);
        QVERIFY(most > 0.05);
        QVERIFY(double(other.speech.size()) > 0.85 * double(said.size()));
        if (heard.isEmpty()) {
            QVERIFY(other.stations.empty());
        } else {
            QVERIFY(!other.stations.empty());
            QCOMPARE(other.stations.back(), (Station{heard, QStringLiteral("EM73")}));
        }
    }

    // ── Twenty overs ────────────────────────────────────────────────────────

    void theEndIsShort_data() { addModes(); }
    void theEndIsShort()
    {
        QFETCH(DSPMode, mode);
        setStation(QStringLiteral("KG4VCF"), QStringLiteral("EM73"));
        Rig rig;
        rig.enter(mode);
        QTRY_VERIFY_WITH_TIMEOUT(rig.ready(), 30000);
        double shortest = 1e9;
        double longest = 0.0;
        double loudestEnd = 0.0;
        for (int over = 0; over < 20; ++over) {
            QVERIFY(rig.key());
            rig.connection.sent.clear();
            rig.talk(speechFor(150.0 + 137.0 * over, 1000.0));
            const int blocks = rig.release();
            QVERIFY(blocks > 0);
            shortest = std::min(shortest, msOf(blocks));
            longest = std::max(longest, msOf(blocks));
            const std::vector<float>& sent = rig.connection.sent;
            loudestEnd = std::max(loudestEnd, rms(sent, sent.size() - kRate / 200, sent.size()));
            QVERIFY(rig.received());
            rig.settle();
        }
        qInfo() << "from release to unkey:" << shortest << "to" << longest
                << "ms; the longest wait for the encoder" << double(rig.longestEncodeNs) / 1e6
                << "ms; the last 5 ms at" << loudestEnd;
        QVERIFY(longest < endOfOverLimitMs(mode));
        QVERIFY(loudestEnd < 0.01);
        QCOMPARE(rig.worker->encodedGapsForTest(), 0);
    }
};

QTEST_MAIN(TestNeuralVoiceTransmit)
#include "tst_neural_voice_transmit.moc"
