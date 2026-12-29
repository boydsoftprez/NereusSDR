// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_tx_audio_check.cpp  (NereusSDR)
// =================================================================
//
// TX Audio Check with sound: the operator hears their processed audio while
// receiving, and it can never key the radio or put I/Q on the wire.
//
//   aCheckedBlockIsHeardAndNeverSent: a real WDSP transmit channel pumped
//     for the check sends no block to the connection and nothing to the MON
//     siphon, and the check's own signal carries sound.
//   ordinaryTransmitIsWdspsOutputSampleForSample: on the air, every sample
//     the connection and the MON siphon get equals what WDSP itself gives
//     (its output, and its monitor audio from before PureSignal)
//     for the same input, with the check off, and also with its flag left on.
//   theCheckPlaysAsMonDoes: the same block gives the same samples as MON,
//     at the monitor volume, with MON off; MON off alone stays silent.
//   theWholeCheckOnARadio: a full model on a loopback radio.
//   theWindowEndsTheCheck / aRemoteWindowShowsWhyItCannot: the check box.
//
// REALTIME (as tst_tx_rf_hold): a real transmit channel runs here. Loopback
// and fakes only; no physical device and no radio.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
// =================================================================

#include <QtTest/QtTest>
#include "RealtimeTestLoad.h"

#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QScopeGuard>
#include <QStackedWidget>
#include <QTimer>

#include <atomic>
#include <cmath>
#include <functional>
#include <memory>
#include <numbers>
#include <vector>

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/DspControlThread.h"
#include "core/MoxController.h"
#include "core/RadioConnection.h"
#include "core/TxAnalyzer.h"
#include "core/TxChannel.h"
#include "core/WdspEngine.h"
#include "core/wdsp_api.h"
#include "fakes/ConnectableRadioModel.h"
#include "fakes/FakeAudioBus.h"
#include "gui/applets/TxEqDialog.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/AudioTools.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

using namespace NereusSDR;

namespace {

constexpr int kTxId = WdspEngine::kTxChannelId;
constexpr int kRateHz = 48000;
constexpr int kTxInSize = 64;
constexpr int kMonitorFrames = kTxInSize * (TxChannel::kTxMonitorSampleRateHz / kRateHz);
constexpr int kBlocks = 600;
constexpr int kLaneIdleTimeoutMs = 600000;   // as tst_tx_rf_hold: FFT planning

// Keeps every transmit I/Q sample it is given. Never keys a real radio.
class RecordingConnection : public RadioConnection {
    Q_OBJECT
public:
    RecordingConnection() { setState(ConnectionState::Connected); }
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
    void sendTxIq(const float* iq, int n) override { sent.insert(sent.end(), iq, iq + 2 * n); }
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

    std::vector<float> sent;
};

float peakOf(const std::vector<float>& x)
{
    float p = 0.0f;
    for (float s : x) { p = std::max(p, std::fabs(s)); }
    return p;
}

#ifdef HAVE_WDSP
// A real transmit channel on its own lane, as tst_tx_rf_hold opens one.
struct ChannelRig {
    DspControlThread lane{DspLane::Transmit};
    WdspEngine engine;
    RecordingConnection conn;
    std::unique_ptr<TxAnalyzer> analyzer;
    TxChannel* tx{nullptr};
    std::vector<float> mon;
    std::vector<float> check;

    bool up(const std::function<void(WdspEngine&)>& markInitialized)
    {
        lane.start();
        analyzer = std::make_unique<TxAnalyzer>(TxAnalyzer::kTxDispId, nullptr, &lane);
        analyzer->setSampleRate(96000.0);
        analyzer->setOutputFps(15);
        analyzer->start();
        markInitialized(engine);
        engine.setTransmitLane(&lane);
        tx = engine.createTxChannel(kTxId, kTxInSize, WdspEngine::kTxDspBufferSize, kRateHz,
                                    WdspEngine::kTxDspSampleRate, kRateHz);
        if (tx == nullptr || !lane.waitIdleForTest(kLaneIdleTimeoutMs)) { return false; }
        analyzer->setBlockSize(tx->dspBlockFrames());
        tx->setConnection(&conn);
        tx->onModeChanged(DSPMode::USB);
        QObject::connect(tx, &TxChannel::sip1OutputReady, tx,
                         [this](const float* s, int n) { mon.insert(mon.end(), s, s + n); },
                         Qt::DirectConnection);
        QObject::connect(tx, &TxChannel::checkMonitorReady, tx,
                         [this](const float* s, int n) { check.insert(check.end(), s, s + n); },
                         Qt::DirectConnection);
        return lane.waitIdleForTest(kLaneIdleTimeoutMs);
    }
    bool key()
    {
        const quint64 sequence = tx->setRunningAsync(true);
        return lane.waitIdleForTest(kLaneIdleTimeoutMs)
            && QTest::qWaitFor([&] { return tx->isRfGateOpenForSequence(sequence); },
                               kLaneIdleTimeoutMs);
    }
    ~ChannelRig()
    {
        if (tx != nullptr) {
            tx->setConnection(nullptr);
            tx->setVoxListening(false);
            tx->setRunningAsync(false);
            lane.waitIdleForTest(kLaneIdleTimeoutMs);
        }
        engine.shutdown();
        analyzer.reset();
        lane.waitIdleForTest(kLaneIdleTimeoutMs);
        engine.setTransmitLane(nullptr);
        lane.stop();
    }
    // Hands `blocks` blocks of a two-tone voice-band signal to `sink`.
    static void feed(int blocks, const std::function<void(const double*)>& sink)
    {
        std::vector<double> block(2 * kTxInSize, 0.0);
        long n = 0;
        for (int b = 0; b < blocks; ++b) {
            for (int i = 0; i < kTxInSize; ++i, ++n) {
                const double t = static_cast<double>(n) / kRateHz;
                block[static_cast<size_t>(2 * i)] =
                    0.1 * std::sin(2.0 * std::numbers::pi * 700.0 * t)
                    + 0.05 * std::sin(2.0 * std::numbers::pi * 1900.0 * t);
            }
            sink(block.data());
        }
    }
    void pumpBlocks(int blocks)
    {
        feed(blocks, [this](const double* b) { tx->driveOneTxBlockFromInterleaved(b); });
    }
};
#endif

// A microphone that never runs out of a 1 kHz tone.
class ToneMic final : public FakeAudioBus {
public:
    ToneMic() : FakeAudioBus(QStringLiteral("Tone microphone")) {}
    qint64 pull(char* data, qint64 maxBytes) override
    {
        const int frames = static_cast<int>(maxBytes / qint64(2 * sizeof(float)));
        auto* out = reinterpret_cast<float*>(data);
        for (int i = 0; i < frames; ++i, ++m_n) {
            const float s = 0.1f * static_cast<float>(
                std::sin(2.0 * std::numbers::pi * 1000.0 * double(m_n) / kRateHz));
            out[2 * i] = s;
            out[2 * i + 1] = s;
        }
        return frames * qint64(2 * sizeof(float));
    }
private:
    long m_n{0};
};

// The loudest sample of this computer's mix since the last take().
class PeakTap final : public MasterMixAudioTap {
public:
    void consume(const float* samples, int frames, int) noexcept override
    {
        float p = m_peak.load();
        for (int i = 0; i < 2 * frames; ++i) { p = std::max(p, std::fabs(samples[i])); }
        m_peak.store(p);
        m_blocks.fetch_add(1);
    }
    float peak() const { return m_peak.load(); }
    int blocks() const { return m_blocks.load(); }
    void reset() { m_peak.store(0.0f); m_blocks.store(0); }
private:
    std::atomic<float> m_peak{0.0f};
    std::atomic<int> m_blocks{0};
};

std::unique_ptr<Test::ConnectableRadioModel> connectedWithTone()
{
    return Test::ConnectableRadioModel::create(10000, RadioModel::Role::Local, [](RadioModel& model) {
        model.audioEngine()->setStartInitializerForTest([](AudioEngine& engine) {
            AudioFormat format;
            format.sampleRate = kRateHz;
            format.channels = 2;
            format.sample = AudioFormat::Sample::Float32;
            auto speakers = std::make_unique<FakeAudioBus>(QStringLiteral("Fake speakers"));
            auto mic = std::make_unique<ToneMic>();
            speakers->open(format);
            mic->open(format);
            engine.setSpeakersBusForTest(std::move(speakers));
            engine.setTxInputBusForTest(std::move(mic));
        });
        model.transmitModel().setMicSource(MicSource::Pc);
    });
}

} // namespace

class TestTxAudioCheck : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

#ifdef HAVE_WDSP
    void aCheckedBlockIsHeardAndNeverSent()
    {
        ChannelRig rig;
        QVERIFY(rig.up([](WdspEngine& e) { e.m_initialized = true; }));
        // Listening without the check (VOX): pumped, not heard, not sent.
        rig.tx->setVoxListening(true);
        QVERIFY(rig.lane.waitIdleForTest(kLaneIdleTimeoutMs));
        rig.pumpBlocks(50);
        QVERIFY(rig.check.empty());

        rig.tx->setCheckMonitor(true);
        rig.pumpBlocks(kBlocks);
        QCOMPARE(rig.check.size(), size_t(kBlocks * kMonitorFrames));
        QVERIFY2(peakOf(rig.check) > 0.01f, qPrintable(QString::number(peakOf(rig.check))));
        QVERIFY(rig.conn.sent.empty());
        QVERIFY(rig.mon.empty());
        QVERIFY(!rig.tx->isRunning());

        rig.tx->setCheckMonitor(false);
        rig.check.clear();
        rig.pumpBlocks(50);
        QVERIFY(rig.check.empty());
        QVERIFY(rig.conn.sent.empty());
    }

    void ordinaryTransmitIsWdspsOutputSampleForSample()
    {
        struct Result { std::vector<float> iq; std::vector<float> mon; size_t check = 0; bool ok = false; };
        const auto transmit = [](bool flagLeftOn) {
            Result r;
            ChannelRig rig;
            if (!rig.up([](WdspEngine& e) { e.m_initialized = true; }) || !rig.key()) { return r; }
            rig.tx->setCheckMonitor(flagLeftOn);
            rig.pumpBlocks(kBlocks);
            r = {rig.conn.sent, rig.mon, rig.check.size(), true};
            return r;
        };
        // WDSP alone, with nothing of TxChannel's transmit pump in between.
        Result wdsp;
        {
            ChannelRig rig;
            QVERIFY(rig.up([](WdspEngine& e) { e.m_initialized = true; }));
            QVERIFY(rig.key());
            const int outN = kTxInSize;
            std::vector<double> in(2 * kTxInSize), out(2 * outN);
            std::vector<float> monitor(kMonitorFrames);
            ChannelRig::feed(kBlocks, [&](const double* b) {
                std::copy(b, b + 2 * kTxInSize, in.begin());
                std::fill(out.begin(), out.end(), 0.0);
                int error = 0;
                fexchange0(kTxId, in.data(), out.data(), &error);
                for (int i = 0; i < outN; ++i) {
                    wdsp.iq.push_back(static_cast<float>(out[size_t(2 * i)]));
                    wdsp.iq.push_back(static_cast<float>(out[size_t(2 * i + 1)]));
                }
                std::fill(monitor.begin(), monitor.end(), 0.0f);
                NereusTxMonitorBlock(kTxId, monitor.data(), kMonitorFrames);
                wdsp.mon.insert(wdsp.mon.end(), monitor.begin(), monitor.end());
            });
        }
        QVERIFY(peakOf(wdsp.iq) > 0.01f);
        QVERIFY(peakOf(wdsp.mon) > 0.01f);

        const Result off = transmit(false);
        QVERIFY(off.ok);
        QCOMPARE(off.iq.size(), size_t(kBlocks * kTxInSize * 2));
        QVERIFY(off.iq == wdsp.iq);
        QVERIFY(off.mon == wdsp.mon);
        QCOMPARE(off.check, size_t(0));

        const Result on = transmit(true);
        QVERIFY(on.ok);
        QVERIFY(on.iq == wdsp.iq);
        QVERIFY(on.mon == wdsp.mon);
        QCOMPARE(on.check, size_t(0));
    }
#endif

    void theCheckPlaysAsMonDoes()
    {
        const auto play = [](bool monOn, bool asCheck, float volume) {
            AudioEngine engine;
            engine.masterMixForTest().setRampFrames(1);
            engine.setTxMonitorSampleRate(192000);
            engine.setTxMonitorEnabled(monOn);
            engine.setTxMonitorVolume(volume);
            std::vector<float> heard;
            std::vector<float> out(512);
            for (int b = 0; b < 100; ++b) {
                std::vector<float> block(256);
                for (int i = 0; i < 256; ++i) {
                    block[size_t(i)] = 0.5f * static_cast<float>(std::sin(
                        2.0 * std::numbers::pi * 1000.0 * double(b * 256 + i) / 192000.0));
                }
                if (asCheck) { engine.txCheckMonitorBlockReady(block.data(), 256); }
                else { engine.txMonitorBlockReady(block.data(), 256); }
                engine.pumpTxMonitorForTest();
                const int n = engine.masterMixForTest().tryDrain(out.data(), 256);
                heard.insert(heard.end(), out.begin(), out.begin() + 2 * std::max(0, n));
            }
            return heard;
        };
        const auto mon = play(true, false, 1.0f);
        QVERIFY(peakOf(mon) > 0.4f);
        QVERIFY(play(false, true, 1.0f) == mon);
        QVERIFY(play(true, true, 1.0f) == mon);
        QCOMPARE(peakOf(play(false, false, 1.0f)), 0.0f);
        const float half = peakOf(play(false, true, 0.5f));
        QVERIFY(std::fabs(half - 0.5f * peakOf(mon)) < 1e-4f);
    }

#ifdef HAVE_WDSP
    void theWholeCheckOnARadio()
    {
        auto harness = connectedWithTone();
        QVERIFY(harness);
        RadioModel& model = harness->model();
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);
        QTRY_VERIFY_WITH_TIMEOUT(model.txChannel() && model.txChannel()->isWdspReady(), 10000);
        TxChannel* tx = model.txChannel();
        MoxController* mox = model.moxController();
        SliceModel* slice = model.activeSlice();
        QVERIFY(slice);
        // Only this test's slice, so the mix holds nothing but the check.
        slice->setMuted(true);
        QVERIFY(!model.transmitModel().monEnabled());

        PeakTap mix;
        model.audioEngine()->setMasterMixAudioTap(&mix);
        const auto untap = qScopeGuard([&] { model.audioEngine()->clearMasterMixAudioTap(&mix); });
        QTRY_VERIFY(mix.blocks() > 20);
        mix.reset();
        QTRY_VERIFY(mix.blocks() > 20);
        QCOMPARE(mix.peak(), 0.0f);

        QSignalSpy transmitting(&model, &RadioModel::transmittingChanged);
        QSignalSpy monSwitch(&model.transmitModel(), &TransmitModel::monEnabledChanged);
        std::atomic<int> monBlocks{0};
        connect(tx, &TxChannel::sip1OutputReady, tx, [&](const float*, int) { ++monBlocks; },
                Qt::DirectConnection);

        QVERIFY(tools->setCheck(true));
        QTRY_VERIFY_WITH_TIMEOUT(mix.peak() > 0.001f, 5000);
        // A key during the check is refused, as before, and the check runs on.
        QSignalSpy refused(mox, &MoxController::moxRejected);
        mox->setMox(true);
        QTRY_VERIFY(!refused.isEmpty());
        QVERIFY(!mox->isMox());
        QVERIFY(!tx->isRunning());
        QVERIFY(tools->checking());
        QVERIFY(slice->muted());
        QTest::qWait(200);

        QVERIFY(tools->setCheck(false));
        QVERIFY(!tx->checkMonitor());
        QTRY_VERIFY(!tx->voxListeningForTest());
        QTest::qWait(200);   // what was queued plays out
        mix.reset();
        QTRY_VERIFY(mix.blocks() > 20);
        QCOMPARE(mix.peak(), 0.0f);

        // A transmission, however it began, ends the check.
        QVERIFY(tools->setCheck(true));
        QVERIFY(tx->checkMonitor());
        emit model.transmittingChanged(true);
        QVERIFY(!tools->checking());
        QVERIFY(!tx->checkMonitor());
        emit model.transmittingChanged(false);
        transmitting.clear();

        // VOX refuses it and ends it.
        QVERIFY(tools->setCheck(true));
        model.transmitModel().setVoxEnabled(true);
        QVERIFY(!tools->checking());
        QVERIFY(!tx->checkMonitor());
        QVERIFY(!tools->setCheck(true));
        QVERIFY(!tx->checkMonitor());
        model.transmitModel().setVoxEnabled(false);

        QVERIFY(tools->setCheck(true));
        model.disconnectFromRadio();
        QVERIFY(!tools->checking());

        QCOMPARE(transmitting.count(), 0);
        QCOMPARE(monSwitch.count(), 0);
        QCOMPARE(monBlocks.load(), 0);
        QVERIFY(harness->fake().ep2FramesReceived() > 0);
        QVERIFY(!harness->fake().sawMoxBit());
        QCOMPARE(harness->fake().ep2TxIqPeak(), 0);
        // Nothing about it is kept.
        const QStringList keys = AppSettings::instance().allKeys();
        for (const QString& key : keys) {
            QVERIFY2(!key.contains(QStringLiteral("AudioCheck"), Qt::CaseInsensitive), qPrintable(key));
        }
    }

    void theWindowEndsTheCheck()
    {
        auto harness = connectedWithTone();
        QVERIFY(harness);
        RadioModel& model = harness->model();
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);
        QTRY_VERIFY_WITH_TIMEOUT(model.txChannel() && model.txChannel()->isWdspReady(), 10000);
        TxEqDialog dialog(&model);
        auto* check = dialog.findChild<QCheckBox*>(QStringLiteral("LocalTxAudioCheck"));
        QVERIFY(check);
        dialog.show();
        check->setChecked(true);
        QVERIFY(tools->checking());
        // A mic press is refused and this window says how to stop the check.
        auto* status = dialog.findChild<QLabel*>(QStringLiteral("EqSpectrumStatus"));
        QVERIFY(status);
        model.moxController()->onMicPttFromRadio(true);
        QVERIFY(status->text().contains(QStringLiteral("Clear TX Audio Check")));
        QTest::qWait(300);   // the live readings do not wipe it
        QVERIFY(status->text().contains(QStringLiteral("Clear TX Audio Check")));
        model.moxController()->onMicPttFromRadio(false);
        QVERIFY(tools->checking());
        QVERIFY(!model.moxController()->isMox());
        dialog.close();
        QVERIFY(!check->isChecked());
        QVERIFY(!tools->checking());
        QVERIFY(!model.txChannel()->checkMonitor());
        dialog.show();
        QVERIFY(!check->isChecked());
        // VOX on: refused.
        model.transmitModel().setVoxEnabled(true);
        check->setChecked(true);
        QVERIFY(!check->isChecked());
        QVERIFY(!tools->checking());
    }
#endif

    // Pictures for the eye, only when asked: NEREUS_CAPTURE_DIR.
    void capture()
    {
        const QString dir = qEnvironmentVariable("NEREUS_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("NEREUS_CAPTURE_DIR is not set"); }
#ifdef HAVE_WDSP
        WorkspacePreview::setEnabledForTest(true);
        // The look main.cpp sets at start, scroll bars included.
        qApp->setStyle(QStringLiteral("Fusion"));
        applyDarkPalette(*qApp);
        applyAppBaselineQss(*qApp);
        applyWorkspacePalette(*qApp);
        const auto back = qScopeGuard([] { WorkspacePreview::setEnabledForTest(false); });
        const auto save = [&dir](QWidget& w, const char* name) {
            QCoreApplication::processEvents();
            QPixmap picture(w.size() * 2);
            picture.setDevicePixelRatio(2.0);
            picture.fill(QColor(0x09, 0x09, 0x0b));
            w.render(&picture);
            QVERIFY(picture.save(dir + QLatin1Char('/') + QLatin1String(name)));
        };
        const auto parametric = [](TxEqDialog& dialog) {
            for (auto* button : dialog.findChildren<QPushButton*>()) {
                if (button->accessibleName() == QStringLiteral("Parametric EQ mode")) { button->click(); }
            }
        };
        auto harness = connectedWithTone();
        QVERIFY(harness);
        RadioModel& model = harness->model();
        QTRY_VERIFY_WITH_TIMEOUT(model.txChannel() && model.txChannel()->isWdspReady(), 10000);
        TxEqDialog dialog(&model);
        dialog.show();
        parametric(dialog);
        auto* check = dialog.findChild<QCheckBox*>(QStringLiteral("LocalTxAudioCheck"));
        QVERIFY(check);
        save(dialog, "eq-check-off.png");
        check->setChecked(true);
        QVERIFY(check->isChecked());
        // The fake radio alone sends about a fiftieth of a radio's microphone
        // samples, too few to fill a spectrum. Top it up to a radio's pace.
        QTimer pace;
        connect(&pace, &QTimer::timeout, &pace, [&harness] { harness->fake().sendEp6Frames(50); });
        pace.start(10);
        auto* status = dialog.findChild<QLabel*>(QStringLiteral("EqSpectrumStatus"));
        QVERIFY(status);
        QTRY_VERIFY_WITH_TIMEOUT(status->text().contains(QStringLiteral("live")), 5000);
        QTest::qWait(500);
        save(dialog, "eq-check-on.png");
        model.moxController()->onMicPttFromRadio(true);
        save(dialog, "eq-check-key-refused.png");
        model.moxController()->onMicPttFromRadio(false);
        dialog.close();

        RadioModel remote(RadioModel::Role::Remote);
        TxEqDialog remoteDialog(&remote);
        remoteDialog.show();
        parametric(remoteDialog);
        save(remoteDialog, "eq-check-remote-window.png");
#endif
    }

    void aRemoteWindowShowsWhyItCannot()
    {
        RadioModel remote(RadioModel::Role::Remote);
        TxEqDialog dialog(&remote);
        auto* check = dialog.findChild<QCheckBox*>(QStringLiteral("LocalTxAudioCheck"));
        QVERIFY(check);
        QVERIFY(!check->isEnabled());
        QVERIFY(check->toolTip().contains(QStringLiteral("only")));
    }
};

QTEST_MAIN(TestTxAudioCheck)
#include "tst_tx_audio_check.moc"
