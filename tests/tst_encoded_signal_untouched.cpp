// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test.
// =================================================================
// tests/tst_encoded_signal_untouched.cpp  (NereusSDR)
// =================================================================
//
// In a digital voice mode the operator's microphone gain, EQ and leveler act
// on the voice before the encoder, and nothing in the transmitter reshapes
// the encoded signal (R-DV-08). Everything here runs the transmit worker
// into a real WDSP transmitter, offline, and looks at two places: the
// microphone samples the encoder is handed, and the I/Q that would go to the
// radio (caught by a connection that sends nothing).
//
//   mutedMicIsSilentToTheEncoder       a mute reaches the encoder as exact
//                                 zeros, from every microphone.
//   aMutedMicStaysSilentIntoRade       keyed in USB and muted, then switched
//                                 to RADE: nothing of the microphone leaves.
//   settingsLeaveTheEncodedSignalAlone the same encoded signal with every
//                                 processor off and with all of them on.
//   theMuteControlSilencesTheEncoder   the operator's mute, here and from a
//                                 remote session, to exact zeros.
//   theVoiceIsShapedOnce               the same settings do reach the voice,
//                                 by the decibels set and no more.
//   leavingPutsEverythingBack          USB after RADE is USB with the
//                                 operator's settings, also through
//                                 captureState / applyState.
//   metersShowTheVoice                 which reading comes from where.
//   tuneAndTwoToneAreAsInUsb           made after the held stages.
//   theEncodedSignalSitsJustUnderTheLimiter  a minute of speech and the end
//                                 of the over through the real encoder.
//   aKeyPressWithNoEncoderSendsSilence  NORA V2, PACE V1 and MONDRIAN whose
//                                 model does not open, keyed past the check
//                                 that refuses it: never the microphone.
//
// Modification history (NereusSDR):
//   2026-12-31 - Created by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/MoxController.h"
#include "core/RadeChannel.h"
#include "core/RadioConnection.h"
#include "core/Resampler.h"
#include "core/TxChannel.h"
#include "core/TxWorkerThread.h"
#include "core/WdspEngine.h"
#include "core/WdspTypes.h"
#include "core/audio/TxMicSource.h"
#include "core/dsp/VoiceTxChain.h"
#include "core/session/StateMirror.h"
#include "core/session/media/RemoteMicReceiver.h"
#include "core/voice/NeuralVoiceChannel.h"
#include "core/voice/VoiceEncodeWorker.h"
#include "core/wdsp_api.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include "fakes/FakeAudioBus.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <functional>
#include <memory>
#include <numbers>
#include <vector>

using namespace NereusSDR;

namespace {

constexpr int kBlock = TxWorkerThread::kBlockFrames;  // 64
constexpr int kRate = 48000;
constexpr int kChannel = WdspEngine::kTxChannelId;
constexpr int kBlocksPerSecond = kRate / kBlock;
constexpr int kConverterBlocks = 90;  // 120 ms

// What would go to the radio.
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
    void setMox(bool) override {}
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
    void sendTxIq(const float* iq, int n) override
    {
        for (int i = 0; i < n; ++i) { sent.emplace_back(iq[2 * i], iq[2 * i + 1]); }
    }
    std::vector<std::complex<float>> sent;
};

using Iq = std::vector<std::complex<float>>;

double rms(const Iq& iq, std::size_t from)
{
    double sum = 0.0;
    for (std::size_t i = from; i < iq.size(); ++i) { sum += double(std::norm(iq[i])); }
    return iq.size() > from ? std::sqrt(sum / double(iq.size() - from)) : 0.0;
}

double peak(const Iq& iq, std::size_t from = 0)
{
    double most = 0.0;
    for (std::size_t i = from; i < iq.size(); ++i) { most = std::max(most, double(std::abs(iq[i]))); }
    return most;
}

// How far `a` is from `b`, in dB relative to `b`, from sample `from` on.
double differenceDb(const Iq& a, const Iq& b, std::size_t from)
{
    if (a.size() != b.size() || a.size() <= from) { return 999.0; }
    double sum = 0.0;
    for (std::size_t i = from; i < a.size(); ++i) { sum += double(std::norm(a[i] - b[i])); }
    const double reference = rms(b, from);
    return reference > 0.0
        ? 20.0 * std::log10(std::sqrt(sum / double(a.size() - from)) / reference + 1e-30)
        : 999.0;
}

double rms(const std::vector<float>& audio, std::size_t from)
{
    double sum = 0.0;
    for (std::size_t i = from; i < audio.size(); ++i) { sum += double(audio[i]) * double(audio[i]); }
    return audio.size() > from ? std::sqrt(sum / double(audio.size() - from)) : 0.0;
}

double db(double ratio) { return 20.0 * std::log10(ratio + 1e-30); }

std::vector<float> readInt16(const QString& name)
{
    QFile file(QStringLiteral(NEREUS_SOURCE_DIR "/third_party/rade/") + name);
    if (!file.open(QIODevice::ReadOnly)) { return {}; }
    const QByteArray bytes = file.readAll();
    constexpr qsizetype kHeader = 44;
    if (bytes.size() <= kHeader) { return {}; }
    std::vector<float> out(std::size_t(bytes.size() - kHeader) / 2);
    for (std::size_t i = 0; i < out.size(); ++i) {
        qint16 v = 0;
        std::memcpy(&v, bytes.constData() + kHeader + qsizetype(2 * i), sizeof v);
        out[i] = float(v) / 32768.0f;
    }
    return out;
}

// Real speech at 48 kHz with its peak at `level`, from the RADE recordings.
std::vector<float> speech(int seconds, float level)
{
    std::vector<float> at16k = readInt16(QStringLiteral("wav/long_qso.wav"));
    at16k.resize(std::min(at16k.size(), std::size_t(16000 * (seconds + 1))));
    Resampler up(16000.0, 48000.0, 1600);
    std::vector<float> out;
    for (std::size_t at = 0; at + 1600 <= at16k.size(); at += 1600) {
        const QByteArray part = up.process(at16k.data() + at, 1600);
        const auto* samples = reinterpret_cast<const float*>(part.constData());
        out.insert(out.end(), samples, samples + part.size() / qsizetype(sizeof(float)));
    }
    out.resize(std::size_t(seconds * kRate));
    float most = 1e-9f;
    for (const float v : out) { most = std::max(most, std::abs(v)); }
    for (float& v : out) { v *= level / most; }
    return out;
}

std::vector<float> tone(int blocks, float amplitude, double hz)
{
    std::vector<float> out(std::size_t(blocks * kBlock));
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = amplitude * float(std::sin(2.0 * std::numbers::pi * hz * double(i) / kRate));
    }
    return out;
}

// A fixed signal with the shape of an encoded one: 28 carriers across RADE
// V2's passband, under the limiter.
std::vector<float> encodedSignal(int blocks)
{
    std::vector<double> sum(std::size_t(blocks * kBlock), 0.0);
    for (int c = 0; c < 28; ++c) {
        const double hz = 1080.0 + 29.0 * c;
        const double phase = std::numbers::pi * double(c * c) / 28.0;
        for (std::size_t i = 0; i < sum.size(); ++i) {
            sum[i] += std::sin(2.0 * std::numbers::pi * hz * double(i) / kRate + phase);
        }
    }
    double most = 0.0;
    for (const double v : sum) { most = std::max(most, std::abs(v)); }
    std::vector<float> out(sum.size());
    std::transform(sum.begin(), sum.end(), out.begin(), [most](double v) { return float(0.8 * v / most); });
    return out;
}

// Case (a) of the acceptance: 0 dB and every processor off.
void everythingOff(TxChannel& tx)
{
    tx.setMicPreamp(1.0);
    tx.setTxEqRunning(false);
    tx.setTxLevelerOn(false);
    tx.setTxCpdrOn(false);
    tx.setTxCessbOn(false);
    tx.setTxCfcRunning(false);
    tx.setTxCfcPostEqRunning(false);
    tx.setStageRunning(TxChannel::Stage::PhRot, false);
    tx.setStageRunning(TxChannel::Stage::AmSq, false);
    tx.setDexpRun(false);
    tx.setTxAlcMaxGainDb(0.0);
}

// Case (b): +10 dB and every processor on.
void everythingOn(TxChannel& tx)
{
    tx.setMicPreamp(std::pow(10.0, 10.0 / 20.0));
    tx.setTxEqProfile({32, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000},
                      {0, 12, 12, 12, 12, 12, 12, 12, 12, 12, 12});
    tx.setTxEqRunning(true);
    tx.setTxLevelerOn(true);
    tx.setTxLevelerTopDb(15.0);
    tx.setTxCpdrOn(true);
    tx.setTxCpdrGainDb(6.0);
    tx.setTxCessbOn(true);
    tx.setTxCfcRunning(true);
    tx.setTxCfcPostEqRunning(true);
    tx.setTxCfcPrecompDb(6.0);
    tx.setStageRunning(TxChannel::Stage::PhRot, true);
    tx.setStageRunning(TxChannel::Stage::AmSq, true);
    tx.setDexpRun(true);
    tx.setTxAlcMaxGainDb(10.0);
}

void bandpassFor(TxChannel& tx, DSPMode mode)
{
    if (isDigitalVoiceDspMode(mode)) {
        const auto [low, high] = SliceModel::defaultFilterForMode(mode);
        tx.setTxBandpass(low, high);
    } else {
        tx.setTxBandpass(100, 2900);
    }
}

void addDigitalVoiceModes()
{
    QTest::addColumn<DSPMode>("mode");
    QTest::newRow("RADE_U") << DSPMode::RADE_U;
    QTest::newRow("RADE_L") << DSPMode::RADE_L;
    QTest::newRow("RADE2_U") << DSPMode::RADE2_U;
    QTest::newRow("RADE2_L") << DSPMode::RADE2_L;
    QTest::newRow("NORA2") << DSPMode::NORA2;
    QTest::newRow("PACE") << DSPMode::PACE;
    QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN;
}

}  // namespace

class TestEncodedSignalUntouched : public QObject {
    Q_OBJECT

    // The transmit worker into a real WDSP transmitter that is on the air
    // into a connection that sends nothing.
    struct Transmitter {
        WdspEngine engine;
        CatchingConnection connection;
        TxWorkerThread worker;
        TxChannel* tx{nullptr};
        std::unique_ptr<QSignalSpy> toEncoder;

        Transmitter()
        {
            engine.m_initialized = true;  // friend access (NEREUS_BUILD_TESTS)
            tx = engine.createTxChannel(kChannel, kBlock, WdspEngine::kTxDspBufferSize, kRate,
                                        WdspEngine::kTxDspSampleRate, kRate);
#ifdef HAVE_WDSP
            TXASetSipMode(kChannel, 0);  // no display analyzer here
#endif
            tx->setConnection(&connection);
            worker.setTxChannel(tx);
            toEncoder = std::make_unique<QSignalSpy>(&worker, &TxWorkerThread::radeMicBlockReady);
        }
        ~Transmitter()
        {
            tx->setRunning(false);
            worker.setTxChannel(nullptr);
            engine.destroyTxChannel(kChannel);
        }

        void enter(DSPMode mode)
        {
            tx->setTxMode(mode);
            bandpassFor(*tx, mode);
            // RadioModel latches the path when the key goes down.
            worker.setCurrentTxPath(isDigitalVoiceDspMode(mode) ? TxWorkerThread::TxPath::Rade
                                                                : TxWorkerThread::TxPath::Wdsp);
        }
        void key()
        {
            tx->setRunning(true);
            worker.setRadeMicKeyed(true);
        }
        // Every block of `voice` from the radio's microphone, with the same
        // span of `encoded` waiting as the encoder's output.
        void run(const std::vector<float>& voice, const std::vector<float>& encoded = {})
        {
            for (std::size_t at = 0; at + kBlock <= voice.size(); at += kBlock) {
                if (at + kBlock <= encoded.size()) {
                    worker.setRadeAudioBlock(QByteArray(reinterpret_cast<const char*>(encoded.data() + at),
                                                        kBlock * qsizetype(sizeof(float))));
                }
                worker.dispatchBlockForTest(voice.data() + at);
            }
        }
        // What the encoder was handed since the last call, at 16 kHz.
        std::vector<float> heard()
        {
            std::vector<float> out;
            for (const QList<QVariant>& call : std::as_const(*toEncoder)) {
                const QByteArray bytes = call.first().toByteArray();
                for (qsizetype at = 0; at < bytes.size(); at += 2) {
                    qint16 v = 0;
                    std::memcpy(&v, bytes.constData() + at, sizeof v);
                    out.push_back(float(v) / 32768.0f);
                }
            }
            toEncoder->clear();
            return out;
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

    void mutedMicIsSilentToTheEncoder_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::addColumn<QString>("source");
        for (const QString& source : {QStringLiteral("local"), QStringLiteral("radio"), QStringLiteral("remote")}) {
            QTest::addRow("RADE_U, %s microphone", qPrintable(source)) << DSPMode::RADE_U << source;
            QTest::addRow("RADE2_L, %s microphone", qPrintable(source)) << DSPMode::RADE2_L << source;
            QTest::addRow("NORA2, %s microphone", qPrintable(source)) << DSPMode::NORA2 << source;
            QTest::addRow("PACE, %s microphone", qPrintable(source)) << DSPMode::PACE << source;
            QTest::addRow("MONDRIAN, %s microphone", qPrintable(source)) << DSPMode::MONDRIAN << source;
        }
    }

    void mutedMicIsSilentToTheEncoder()
    {
        QFETCH(DSPMode, mode);
        QFETCH(QString, source);
        AudioEngine audio;
        RemoteMicFeed feed;
        FakeAudioBus* pcMic = nullptr;
        Transmitter t;
        everythingOn(*t.tx);
        if (source == QLatin1String("local")) {
            AudioFormat format{};
            format.sample = AudioFormat::Sample::Float32;
            format.channels = 2;
            format.sampleRate = kRate;
            auto bus = std::make_unique<FakeAudioBus>(QStringLiteral("FakeMic"));
            QVERIFY(bus->open(format));
            pcMic = bus.get();
            audio.setTxInputBusForTest(std::move(bus));
            audio.onMicSourceChanged(/*selectedSourceIsPc=*/true);
            t.worker.setAudioEngine(&audio);
        } else if (source == QLatin1String("remote")) {
            t.worker.setRemoteMicFeed(&feed);
            feed.setInUse(true);
        } else {
            t.worker.setRemoteRadioMicActive(true);
        }
        t.enter(mode);
        t.key();

        const std::vector<float> voice = tone(4 * kBlocksPerSecond, 0.3f, 1000.0);
        std::size_t at = 0;
        const auto talk = [&](int blocks) {
            for (int b = 0; b < blocks; ++b, at += kBlock) {
                if (pcMic != nullptr) {
                    QByteArray pcm(kBlock * 2 * qsizetype(sizeof(float)), Qt::Uninitialized);
                    auto* out = reinterpret_cast<float*>(pcm.data());
                    for (int i = 0; i < kBlock; ++i) { out[2 * i] = out[2 * i + 1] = voice[at + std::size_t(i)]; }
                    pcMic->setPullData(pcm);
                } else if (source == QLatin1String("remote") && (at / kBlock) % 15 == 0) {
                    QVERIFY(feed.write(voice.data() + at, 960));
                }
                // The radio's own microphone is always there too.
                t.worker.dispatchBlockForTest(voice.data() + at);
            }
        };
        talk(kBlocksPerSecond);
        std::vector<float> heard = t.heard();
        QVERIFY2(rms(heard, heard.size() / 2) > 0.05, qPrintable(QString::number(rms(heard, heard.size() / 2))));

        t.tx->setMicPreamp(0.0);  // what a mute sends
        // The voice stops in the very next block. What was said before it is
        // still on its way through the rate converter, whose filter is 120 ms
        // long: exact zeros from 50 ms after that has emptied.
        talk(kConverterBlocks + 38);
        t.heard();
        talk(kBlocksPerSecond);
        heard = t.heard();
        QVERIFY(heard.size() > 15000);
        QVERIFY(std::all_of(heard.begin(), heard.end(), [](float v) { return v == 0.0f; }));

        t.tx->setMicPreamp(1.0);
        talk(kBlocksPerSecond);
        heard = t.heard();
        QVERIFY(rms(heard, heard.size() / 2) > 0.05);
    }

    void theMuteControlSilencesTheEncoder_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::addColumn<bool>("remote");
        for (const DSPMode mode : {DSPMode::RADE_U, DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN}) {
            const QByteArray name = digitalVoiceDisplayName(mode).toUtf8();
            QTest::addRow("%s, this computer", name.constData()) << mode << false;
            QTest::addRow("%s, a remote session", name.constData()) << mode << true;
        }
    }

    // The operator's own control, through RadioModel's wiring: the mute on
    // this computer, and the one a window or a phone writes over the link.
    void theMuteControlSilencesTheEncoder()
    {
        QFETCH(DSPMode, mode);
        QFETCH(bool, remote);
        Transmitter t;
        RadioModel model;
        model.wireTransmitChainForTest(t.tx);
        const auto detach = qScopeGuard([&] { model.injectTxChannelForTest(nullptr); });
        StateMirror mirror;
        // As the Core's session server watches it (StationServer).
        QVERIFY(mirror.watch(QByteArrayLiteral("transmit"), &model.transmitModel()));
        const auto setMuted = [&](bool muted) {
            if (remote) {
                return mirror.applyInbound(QByteArrayLiteral("transmit"), "micMuted", muted).accepted;
            }
            model.transmitModel().setMicMute(!muted);  // true: the microphone is in use
            return true;
        };
        t.worker.setRemoteRadioMicActive(true);
        t.enter(mode);
        t.key();
        const std::vector<float> voice = tone(kBlocksPerSecond, 0.3f, 1000.0);
        t.run(voice);
        std::vector<float> heard = t.heard();
        QVERIFY(rms(heard, heard.size() / 2) > 0.05);

        QVERIFY(setMuted(true));
        QVERIFY(model.transmitModel().micMuted());
        t.run(tone(kConverterBlocks + 38, 0.3f, 1000.0));  // as in mutedMicIsSilentToTheEncoder
        t.heard();
        t.run(voice);
        heard = t.heard();
        QVERIFY(heard.size() > 15000);
        QVERIFY(std::all_of(heard.begin(), heard.end(), [](float v) { return v == 0.0f; }));

        QVERIFY(setMuted(false));
        t.run(voice);
        heard = t.heard();
        QVERIFY(rms(heard, heard.size() / 2) > 0.05);
    }

    // The transmit path is chosen when the key goes down, so a mode change
    // while keyed still has the microphone going into the transmitter.
    void aMutedMicStaysSilentIntoRade()
    {
        Transmitter t;
        everythingOff(*t.tx);
        t.enter(DSPMode::USB);
        t.key();
        t.tx->setMicPreamp(0.0);
        const std::vector<float> voice = tone(kBlocksPerSecond / 3, 0.5f, 1500.0);
        t.run(voice);
        t.tx->setTxMode(DSPMode::RADE_U);
        t.run(voice);
        t.tx->setTxMode(DSPMode::USB);
        t.run(voice);
        QVERIFY(t.connection.sent.size() > 10000);
        QVERIFY2(peak(t.connection.sent) < 1e-9, qPrintable(QString::number(peak(t.connection.sent))));
    }

    void settingsLeaveTheEncodedSignalAlone_data() { addDigitalVoiceModes(); }

    void settingsLeaveTheEncodedSignalAlone()
    {
        QFETCH(DSPMode, mode);
        constexpr int kBlocks = 3 * kBlocksPerSecond;
        const std::vector<float> encoded = encodedSignal(kBlocks);
        const std::vector<float> voice = tone(kBlocks, 0.2f, 700.0);
        const auto transmit = [&](const std::function<void(TxChannel&)>& settings, bool modeFirst) {
            Transmitter t;
            // A setting made in RADE is held like one made before it.
            if (modeFirst) { t.enter(mode); }
            settings(*t.tx);
            t.enter(mode);
            t.key();
            t.run(voice, encoded);
            return t.connection.sent;
        };
        const Iq off = transmit(everythingOff, false);
        QVERIFY(rms(off, kRate) > 0.05);
        const Iq on = transmit(everythingOn, false);
        const Iq onLater = transmit(everythingOn, true);
        const double first = differenceDb(on, off, kRate);
        const double later = differenceDb(onLater, off, kRate);
        QVERIFY2(first < -80.0, qPrintable(QString::number(first)));
        QVERIFY2(later < -80.0, qPrintable(QString::number(later)));
    }

    void theVoiceIsShapedOnce_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::newRow("RADE V1") << DSPMode::RADE_U;
        QTest::newRow("NORA V2") << DSPMode::NORA2;
        QTest::newRow("PACE V1") << DSPMode::PACE;
        QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN;
    }

    // Once, by what was set: a stage that ran twice would double its decibels.
    void theVoiceIsShapedOnce()
    {
        QFETCH(DSPMode, mode);
        constexpr int kSeconds = 4;
        // Tones at the EQ's own bands, and what the EQ is set to there.
        const std::vector<std::pair<double, double>> curve{
            {250.0, -6.0}, {500.0, 0.0}, {1000.0, 6.0}, {2000.0, 12.0}, {4000.0, 12.0}};
        std::vector<float> voice(std::size_t(kSeconds * kRate), 0.0f);
        for (const auto& [hz, gain] : curve) {
            const std::vector<float> one = tone(kSeconds * kBlocksPerSecond, 0.01f, hz);
            std::transform(voice.begin(), voice.end(), one.begin(), voice.begin(), std::plus<float>());
        }
        const std::vector<float> encoded = encodedSignal(kSeconds * kBlocksPerSecond);
        struct Result { std::vector<float> encoder; Iq iq; };
        const auto transmit = [&](double gainDb, bool eq, bool leveler) {
            Transmitter t;
            everythingOff(*t.tx);
            t.tx->setMicPreamp(std::pow(10.0, gainDb / 20.0));
            t.tx->setTxEqProfile({32, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000},
                                 {0, -12, -12, -12, -6, 0, 6, 12, 12, 0, 0});
            t.tx->setTxEqRunning(eq);
            t.tx->setTxLevelerTopDb(6.0);
            t.tx->setTxLevelerOn(leveler);
            t.enter(mode);
            t.key();
            t.run(voice, encoded);
            Result r{t.heard(), t.connection.sent};
            return r;
        };
        // The level of `hz` over the last second the encoder was handed.
        const auto level = [](const Result& r, double hz) {
            constexpr int kEncoderRate = 16000;
            std::complex<double> sum;
            for (std::size_t i = r.encoder.size() - kEncoderRate; i < r.encoder.size(); ++i) {
                sum += double(r.encoder[i])
                    * std::polar(1.0, -2.0 * std::numbers::pi * hz * double(i) / kEncoderRate);
            }
            return db(std::abs(sum));
        };
        const Result plain = transmit(0.0, false, false);
        const Result louder = transmit(6.0, false, false);
        const Result shaped = transmit(0.0, true, false);
        // Far under the leveler's target, so it gives all the 6 dB it may.
        const Result leveled = transmit(0.0, false, true);
        QVERIFY(plain.encoder.size() > 16000);
        for (const auto& [hz, want] : curve) {
            const double gain = level(louder, hz) - level(plain, hz);
            const double eq = level(shaped, hz) - level(plain, hz);
            const double raised = level(leveled, hz) - level(plain, hz);
            const QString seen = QStringLiteral("%1 Hz: gain %2 dB, EQ %3 dB, leveler %4 dB")
                                     .arg(hz).arg(gain).arg(eq).arg(raised);
            QVERIFY2(std::abs(gain - 6.0) <= 0.2, qPrintable(seen));
            QVERIFY2(std::abs(eq - want) <= 1.0, qPrintable(seen));
            QVERIFY2(std::abs(raised - 6.0) <= 0.2, qPrintable(seen));
        }
        for (const Result* const changed : {&louder, &shaped, &leveled}) {
            QVERIFY(differenceDb(changed->iq, plain.iq, kRate) < -80.0);
        }
    }

    void leavingPutsEverythingBack_data()
    {
        QTest::addColumn<bool>("rebuilt");
        QTest::newRow("the same transmitter") << false;
        QTest::newRow("through captureState and applyState") << true;
    }

    void leavingPutsEverythingBack()
    {
        QFETCH(bool, rebuilt);
        const std::vector<float> before(std::size_t(256 * kBlock), 0.0f);
        const std::vector<float> voice = speech(5, 0.3f);
        const auto settle = [&](Transmitter& t) {
            t.connection.sent.clear();
            t.run(voice);
            return t.connection.sent;
        };
        // The operator's settings, the last of them made while in RADE in
        // one transmitter and in USB in the other.
        const auto change = [](TxChannel& tx) {
            tx.setMicPreamp(std::pow(10.0, -4.0 / 20.0));
            tx.setTxCpdrGainDb(3.0);
            tx.setTxAlcMaxGainDb(3.0);
            tx.setStageRunning(TxChannel::Stage::AmSq, false);
        };
        Iq never;
        Iq unchanged;
        {
            Transmitter t;
            everythingOn(*t.tx);
            t.tx->setDexpRun(false);
            change(*t.tx);
            t.enter(DSPMode::USB);
            t.key();
            t.run(before);
            never = settle(t);
        }
        {
            Transmitter t;
            everythingOff(*t.tx);
            t.enter(DSPMode::USB);
            t.key();
            t.run(before);
            unchanged = settle(t);
        }
        TxChannelState state;
        Iq after;
        {
            Transmitter t;
            everythingOn(*t.tx);
            t.tx->setDexpRun(false);
            t.enter(DSPMode::RADE_U);
            change(*t.tx);
            t.key();
            t.run(before);
            state = t.tx->captureState();
            t.enter(DSPMode::USB);
            after = settle(t);
        }
        if (rebuilt) {
            Transmitter t;
            t.tx->applyState(state);
            t.enter(DSPMode::USB);
            t.key();
            t.run(before);
            after = settle(t);
        }
        QVERIFY(rms(never, 2 * kRate) > 0.01);
        // The settings are heard in USB at all.
        QVERIFY(differenceDb(unchanged, never, 2 * kRate) > -40.0);
        const double difference = differenceDb(after, never, 2 * kRate);
        QVERIFY2(difference < -80.0, qPrintable(QString::number(difference)));
    }

    void metersShowTheVoice()
    {
        const std::vector<float> voice = tone(2 * kBlocksPerSecond, 0.1f, 1000.0);
        const std::vector<float> encoded = encodedSignal(2 * kBlocksPerSecond);
        Transmitter t;
        everythingOn(*t.tx);
        t.tx->setMicPreamp(1.0);
        t.enter(DSPMode::RADE_U);
        t.key();
        t.run(voice, encoded);
        const auto read = [&t](TxMeterType type) { return t.tx->txMeter(type); };
        const auto close = [](double value, double want, double within) {
            return std::abs(value - want) <= within;
        };
        QVERIFY2(close(read(TxMeterType::MicPeak), -20.0, 0.3), qPrintable(QString::number(read(TxMeterType::MicPeak))));
        QVERIFY2(close(read(TxMeterType::EqPeak), -8.0, 0.5), qPrintable(QString::number(read(TxMeterType::EqPeak))));
        QVERIFY2(close(read(TxMeterType::LevelerPeak), -9.0, 0.5),
                 qPrintable(QString::number(read(TxMeterType::LevelerPeak))));
        QVERIFY2(close(read(TxMeterType::LevelerGain), -1.0, 0.5),
                 qPrintable(QString::number(read(TxMeterType::LevelerGain))));
        QVERIFY(close(double(t.tx->getTxMicMeter()), read(TxMeterType::MicPeak), 0.01));
        QVERIFY(close(t.tx->getTxMicMeterDb(), read(TxMeterType::MicAvg), 0.01));
        // The transmitted signal, near full scale and not limited.
        QVERIFY2(read(TxMeterType::AlcPeak) > -6.0, qPrintable(QString::number(read(TxMeterType::AlcPeak))));
        QCOMPARE(read(TxMeterType::AlcGain), 0.0);

        t.tx->setMicPreamp(2.0);
        t.run(voice, encoded);
        QVERIFY(close(read(TxMeterType::MicPeak), -14.0, 0.3));

        // CFC and compressor as when they are switched off.
        const double cfc = read(TxMeterType::CfcPeak);
        const double comp = read(TxMeterType::CompPeak);
        t.tx->setTxCfcRunning(false);
        t.tx->setTxCpdrOn(false);
        t.enter(DSPMode::USB);
        t.run(voice);
        QCOMPARE(read(TxMeterType::CfcPeak), cfc);
        QCOMPARE(read(TxMeterType::CompPeak), comp);
    }

    void tuneAndTwoToneAreAsInUsb_data()
    {
        QTest::addColumn<bool>("twoTone");
        QTest::newRow("TUNE") << false;
        QTest::newRow("two-tone") << true;
    }

    void tuneAndTwoToneAreAsInUsb()
    {
        QFETCH(bool, twoTone);
        const auto transmit = [twoTone](DSPMode mode) {
            Transmitter t;
            everythingOn(*t.tx);
            t.enter(mode);
            t.tx->setTxBandpass(100, 2900);
            if (twoTone) {
                t.tx->setTxPostGenMode(1);
                t.tx->setTxPostGenTTFreq1(700.0);
                t.tx->setTxPostGenTTFreq2(1900.0);
                t.tx->setTxPostGenTTMag1(0.49);
                t.tx->setTxPostGenTTMag2(0.49);
                t.tx->setTxPostGenRun(true);
            } else {
                t.tx->setTuneTone(true, 600.0, 0.99999);
            }
            t.key();
            t.run(std::vector<float>(std::size_t(2 * kRate), 0.0f));
            return t.connection.sent;
        };
        const Iq usb = transmit(DSPMode::USB);
        const Iq rade = transmit(DSPMode::RADE_U);
        QVERIFY(rms(usb, kRate) > 0.3);
        QVERIFY(differenceDb(rade, usb, kRate) < -120.0);
    }

    void theEncodedSignalSitsJustUnderTheLimiter_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::newRow("RADE V1") << DSPMode::RADE_U;
        QTest::newRow("RADE V2") << DSPMode::RADE2_U;
        QTest::newRow("NORA V2") << DSPMode::NORA2;
        QTest::newRow("PACE V1") << DSPMode::PACE;
        QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN;
    }

    // RadioModel's own path from the encoder to the transmitter, with a
    // minute of real speech and the end of the over.
    void theEncodedSignalSitsJustUnderTheLimiter()
    {
        QFETCH(DSPMode, mode);
        Transmitter t;
        AudioEngine audio;
        TxMicSource microphone;
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/false);
        model.injectConnectionForTest(&t.connection);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.injectTxChannelForTest(t.tx);
        model.wireTxChannelKeyingForTest();
        auto owned = std::make_unique<TxWorkerThread>();
        TxWorkerThread* const worker = owned.get();
        worker->setTxChannel(t.tx);
        worker->setAudioEngine(&audio);
        worker->setMicSource(&microphone);
        worker->setRemoteRadioMicActive(true);
        microphone.start();
        model.installTxWorkerForTest(std::move(owned));
        const auto detach = qScopeGuard([&] {
            microphone.stop();
            model.injectTxChannelForTest(nullptr);
            model.injectConnectionForTest(nullptr);
        });
        model.addSlice();
        QVERIFY(model.activeSlice() != nullptr);
        model.activeSlice()->setFrequency(14'236'000.0);
        model.activeSlice()->setDspMode(mode);
        QCoreApplication::processEvents();
        t.tx->setTxMode(mode);
        bandpassFor(*t.tx, mode);
        t.tx->setTxAlcMaxGainDb(3.0);
        QVERIFY(t.tx->carriesEncodedSignal());
        const VoiceEncodeWorker* const encoder = model.voiceEncoderForTest();
        QCOMPARE(encoder != nullptr, isNeuralVoiceDspMode(mode));
        if (encoder != nullptr) {
            QTRY_VERIFY_WITH_TIMEOUT(model.voiceModeReady(model.activeSlice()->sliceIndex()), 30000);
        }

        const std::vector<float> voice = speech(60, 0.3f);
        model.moxController()->setMox(true);
        for (int i = 0; i < 8; ++i) { QCoreApplication::processEvents(); }
        QVERIFY(model.mox());
        QCOMPARE(worker->currentTxPathForTest(), TxWorkerThread::TxPath::Rade);
        double lowestAlcGain = 0.0;
        double highestAlcGain = 0.0;
        const auto block = [&](const float* samples) {
            microphone.inbound(samples, kBlock);
            worker->tickForTest();
            QCoreApplication::processEvents();
            if (encoder != nullptr) {
                // The encoder keeps up, whatever this computer's load.
                while (!encoder->idleForTest()) { QThread::yieldCurrentThread(); }
                QCoreApplication::processEvents();
                QCoreApplication::processEvents();
            }
            const double gain = t.tx->txMeter(TxMeterType::AlcGain);
            if (gain > -300.0) {  // -400 before the first reading
                lowestAlcGain = std::min(lowestAlcGain, gain);
                highestAlcGain = std::max(highestAlcGain, gain);
            }
        };
        for (std::size_t at = 0; at + kBlock <= voice.size(); at += kBlock) { block(voice.data() + at); }
        const double speaking = peak(t.connection.sent);
        const std::vector<float> silence(kBlock, 0.0f);
        model.moxController()->setMox(false);
        QVERIFY(model.endOfOverTailActive());
        const std::size_t released = t.connection.sent.size();
        for (int i = 0; i < 3 * kBlocksPerSecond && model.endOfOverTailActive(); ++i) { block(silence.data()); }
        QVERIFY(!model.endOfOverTailActive());
        const double most = peak(t.connection.sent);
        qInfo() << "envelope peak: speaking" << speaking << "from the release on"
                << peak(t.connection.sent, released) << "ALC gain" << lowestAlcGain << "to" << highestAlcGain
                << "level" << rms(t.connection.sent, kRate);
        QVERIFY2(most >= 0.93 && most <= 0.97, qPrintable(QString::number(most)));
        QVERIFY(std::abs(lowestAlcGain) < 1e-6 && std::abs(highestAlcGain) < 1e-6);
    }

    void aKeyPressWithNoEncoderSendsSilence_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::newRow("NORA2") << DSPMode::NORA2;
        QTest::newRow("PACE") << DSPMode::PACE;
        QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN;
    }

    // RadioModel's own key-down with a voice at the microphone.
    void aKeyPressWithNoEncoderSendsSilence()
    {
        QFETCH(DSPMode, mode);
        NeuralVoiceChannel::setOpenerForTest(
            [](DSPMode, const QString&) { return std::unique_ptr<VoiceCodec>(); });
        Transmitter t;
        AudioEngine audio;
        TxMicSource microphone;
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/false);
        model.injectConnectionForTest(&t.connection);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.injectTxChannelForTest(t.tx);
        model.wireTxChannelKeyingForTest();
        auto owned = std::make_unique<TxWorkerThread>();
        TxWorkerThread* const worker = owned.get();
        worker->setTxChannel(t.tx);
        worker->setAudioEngine(&audio);
        worker->setMicSource(&microphone);
        worker->setRemoteRadioMicActive(true);
        microphone.start();
        model.installTxWorkerForTest(std::move(owned));
        const auto detach = qScopeGuard([&] {
            microphone.stop();
            model.injectTxChannelForTest(nullptr);
            model.injectConnectionForTest(nullptr);
        });
        model.addSlice();
        SliceModel* const slice = model.activeSlice();
        QVERIFY(slice != nullptr);
        slice->setFrequency(14'236'000.0);
        const std::vector<float> voice = tone(kBlocksPerSecond / 2, 0.3f, 1500.0);
        const auto talkIn = [&](DSPMode in) {
            slice->setDspMode(in);
            QCoreApplication::processEvents();
            t.tx->setTxMode(in);
            bandpassFor(*t.tx, in);
            t.connection.sent.clear();
            model.moxController()->setMox(true);
            for (int i = 0; i < 8; ++i) { QCoreApplication::processEvents(); }
            const bool keyed = model.mox();
            for (std::size_t at = 0; at + kBlock <= voice.size(); at += kBlock) {
                microphone.inbound(voice.data() + at, kBlock);
                worker->tickForTest();
                QCoreApplication::processEvents();
            }
            return keyed;
        };
        // First in the new mode, so nothing of an earlier over is left.
        QVERIFY(talkIn(mode));
        QCOMPARE(worker->currentTxPathForTest(), TxWorkerThread::TxPath::Rade);
        QVERIFY(t.connection.sent.size() > 10000);
        QCOMPARE(peak(t.connection.sent), 0.0);
        // There is no modem to finish an over with.
        model.moxController()->setMox(false);
        QVERIFY(!model.endOfOverTailActive());
        QTRY_VERIFY(!model.mox());
        // The same microphone is heard in USB.
        QVERIFY(talkIn(DSPMode::USB));
        QVERIFY(peak(t.connection.sent) > 0.05);
        model.moxController()->setMox(false);
        QTRY_VERIFY(!model.mox());
    }
};

QTEST_MAIN(TestEncodedSignalUntouched)
#include "tst_encoded_signal_untouched.moc"
