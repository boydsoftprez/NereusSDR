// =================================================================
// tests/tst_tune_pulse_envelope.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original test.
//
// What a real WDSP transmit channel sends for TUNE: the pulse's rate, on time
// and ramp, nothing left after it stops, and a steady TUNE that is sample for
// sample the one from before pulsed TUNE existed. The shortest ramp does not
// overshoot, and a pulsed TUNE goes steady without a step in level or phase.
// No radio, no RF.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written by J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - The 1 ms ramp, and going steady. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25 - TUNE pressed again after going steady. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <algorithm>
#include <cmath>
#include <functional>
#include <memory>
#include <numbers>
#include <vector>

#include "core/DspControlThread.h"
#include "core/RadioConnection.h"
#include "core/TxAnalyzer.h"
#include "core/TxChannel.h"
#include "core/WdspEngine.h"
#include "core/MoxController.h"
#include "core/PaProfileManager.h"
#include "core/wdsp_api.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

constexpr int kTxId = WdspEngine::kTxChannelId;
constexpr int kRateHz = 48000;
constexpr int kTxInSize = 64;
constexpr int kLaneIdleTimeoutMs = 600000;

class MockConnection : public RadioConnection {
public:
    MockConnection() { setState(ConnectionState::Connected); }
    std::vector<float> iq;
    int protocol = 1;    // 2 turns WDSP's transmit CIC filter on
    int protocolVersion() const override { return protocol; }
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
    void sendTxIq(const float* samples, int n) override
    {
        iq.insert(iq.end(), samples, samples + 2 * n);
    }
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
};

#ifdef HAVE_WDSP
constexpr int kP2RateHz = 192000;    // the I/Q a Protocol 2 radio is sent

struct ChannelRig {
    DspControlThread lane{DspLane::Transmit};
    WdspEngine engine;
    MockConnection conn;
    std::unique_ptr<TxAnalyzer> analyzer;
    TxChannel* tx = nullptr;

    bool up(const std::function<void(WdspEngine&)>& markInitialized)
    {
        lane.start();
        // The TX siphon feeds display 5, so it must exist before any block.
        analyzer = std::make_unique<TxAnalyzer>(TxAnalyzer::kTxDispId, nullptr, &lane);
        analyzer->setSampleRate(96000.0);
        analyzer->setOutputFps(15);
        analyzer->start();
        markInitialized(engine);
        engine.setTransmitLane(&lane);
        tx = engine.createTxChannel(kTxId, kTxInSize, WdspEngine::kTxDspBufferSize, kRateHz,
                                    WdspEngine::kTxDspSampleRate,
                                    conn.protocol == 2 ? kP2RateHz : kRateHz);
        if (tx == nullptr || !lane.waitIdleForTest(kLaneIdleTimeoutMs)) { return false; }
        analyzer->setBlockSize(tx->dspBlockFrames());
        tx->setConnection(&conn);
        tx->onModeChanged(DSPMode::USB);
        const quint64 sequence = tx->setRunningAsync(true);
        return lane.waitIdleForTest(kLaneIdleTimeoutMs)
            && QTest::qWaitFor([this, sequence] { return tx->isRfGateOpenForSequence(sequence); },
                               kLaneIdleTimeoutMs);
    }
    ~ChannelRig()
    {
        if (tx != nullptr) {
            tx->setConnection(nullptr);
            tx->setRunningAsync(false);
            lane.waitIdleForTest(kLaneIdleTimeoutMs);
        }
        engine.shutdown();
        analyzer.reset();
        lane.waitIdleForTest(kLaneIdleTimeoutMs);
        engine.setTransmitLane(nullptr);
        lane.stop();
    }
    bool settle() { return lane.waitIdleForTest(kLaneIdleTimeoutMs); }
    // The I/Q sent for `ms` of silence at the microphone.
    std::vector<float> send(int ms)
    {
        conn.iq.clear();
        const std::vector<double> silence(2 * kTxInSize, 0.0);
        for (int n = 0; n < ms * kRateHz / 1000; n += kTxInSize) {
            tx->driveOneTxBlockFromInterleaved(silence.data());
        }
        return conn.iq;
    }
};

std::vector<double> envelope(const std::vector<float>& iq)
{
    std::vector<double> out(iq.size() / 2);
    for (std::size_t i = 0; i < out.size(); ++i) {
        out[i] = std::hypot(double(iq[2 * i]), double(iq[2 * i + 1]));
    }
    return out;
}
#endif

} // namespace

class TestTunePulseEnvelope : public QObject {
    Q_OBJECT

private slots:
#ifdef HAVE_WDSP
    void thePulseHasItsRateOnTimeAndRamp()
    {
        ChannelRig rig;
        QVERIFY(up(rig));
        rig.tx->setTuneTone(true, 600.0);
        QVERIFY(rig.settle());
        rig.send(400);
        const std::vector<double> steady = envelope(rig.send(200));
        const double full = *std::max_element(steady.begin(), steady.end());
        QVERIFY(full > 0.5);

        rig.tx->setTunePulse(600.0, TxChannel::kMaxToneMag, 10, 0.25, 0.009);
        QVERIFY(rig.settle());
        rig.send(400);
        const std::vector<double> e = envelope(rig.send(2000));
        // Where each pulse crosses half power up and down.
        const auto up = [&e](double level) {
            std::vector<double> at;
            for (std::size_t i = 1; i < e.size(); ++i) {
                if (e[i - 1] < level && e[i] >= level) { at.push_back(1000.0 * double(i) / kRateHz); }
            }
            return at;
        };
        const auto msAbove = [&e](double level) {
            return 1000.0 * double(std::count_if(e.begin(), e.end(),
                                                 [level](double v) { return v >= level; }))
                / kRateHz / 20.0;
        };
        const std::vector<double> rises = up(0.5 * full);
        QCOMPARE(int(rises.size()), 20);
        for (std::size_t i = 1; i < rises.size(); ++i) {
            QVERIFY(std::abs(rises[i] - rises[i - 1] - 100.0) < 0.5);
        }
        // 25 ms on and half of each 9 ms ramp above half; the whole pulse is
        // 43 ms, so nothing is sent for the rest.
        qInfo("above half %.2f ms, above 1%% %.2f ms, peak %.4f of steady", msAbove(0.5 * full),
              msAbove(0.01 * full), *std::max_element(e.begin(), e.end()) / full);
        QVERIFY(std::abs(msAbove(0.5 * full) - 34.0) < 1.0);
        QVERIFY(msAbove(0.01 * full) < 46.0);
        QVERIFY(std::abs(*std::max_element(e.begin(), e.end()) / full - 1.0) < 0.05);
        // 10% to 90% of a 9 ms raised cosine ramp is 5.3 ms.
        const std::vector<double> low = up(0.1 * full);
        const std::vector<double> high = up(0.9 * full);
        QVERIFY(low.size() >= 19 && high.size() >= 19);
        const double from = low[5];
        const double to = *std::upper_bound(high.begin(), high.end(), from);
        QVERIFY2(std::abs(to - from - 5.3) < 1.0, qPrintable(QString::number(to - from)));

        // Off leaves nothing on the air.
        rig.tx->setTuneTone(false);
        QVERIFY(rig.settle());
        rig.send(400);
        const std::vector<double> after = envelope(rig.send(300));
        QVERIFY(*std::max_element(after.begin(), after.end()) < 1e-4 * full);
    }

    void theShortestRampDoesNotOvershoot()
    {
        for (const int protocol : {1, 2}) {
            ChannelRig rig;
            rig.conn.protocol = protocol;
            QVERIFY(up(rig));
            rig.tx->setTuneTone(true, 600.0);
            QVERIFY(rig.settle());
            rig.send(400);
            const std::vector<double> steady = envelope(rig.send(200));
            const double full = *std::max_element(steady.begin(), steady.end());
            QVERIFY(full > 0.5);
            rig.tx->setTunePulse(600.0, TxChannel::kMaxToneMag, 10, 0.25, 0.001);
            QVERIFY(rig.settle());
            rig.send(400);
            const std::vector<double> e = envelope(rig.send(2000));
            const double peak = *std::max_element(e.begin(), e.end()) / full;
            qInfo("Protocol %d, 1 ms ramp: peak %.5f of steady", protocol, peak);
            QVERIFY2(peak > 0.999 && peak < 1.005, qPrintable(QString::number(peak, 'f', 5)));
        }
    }

    // At any point of a pulse: no overshoot, no faster change than the ramp's
    // own, no jump in phase, and full power without a break from the next
    // pulse on.
    void goingSteadyIsSmooth()
    {
        for (const double rampMs : {1.0, 9.0}) {
            ChannelRig rig;
            QVERIFY(up(rig));
            rig.tx->setTuneTone(true, 600.0);
            QVERIFY(rig.settle());
            rig.send(400);
            const std::vector<double> steady = envelope(rig.send(200));
            const double full = *std::max_element(steady.begin(), steady.end());
            double peak = 0.0;
            double fastest = 0.0;
            double phaseError = 0.0;
            for (int atMs = 0; atMs < 100; atMs += 6) {
                rig.tx->setTunePulse(600.0, TxChannel::kMaxToneMag, 10, 0.25, rampMs / 1000.0);
                QVERIFY(rig.settle());
                rig.send(300 + atMs);
                std::vector<float> iq = rig.send(20);
                rig.tx->holdTunePulse();
                QVERIFY(rig.settle());
                const std::vector<float> after = rig.send(300);
                iq.insert(iq.end(), after.begin(), after.end());
                const std::vector<double> e = envelope(iq);
                peak = std::max(peak, *std::max_element(e.begin(), e.end()) / full);
                for (std::size_t i = 1; i < e.size(); ++i) {
                    fastest = std::max(fastest, std::abs(e[i] - e[i - 1]) / full);
                    if (e[i] < 0.5 * full || e[i - 1] < 0.5 * full) { continue; }
                    // The turn from one sample to the next is 600 Hz's.
                    const double cross = double(iq[2 * i - 2]) * iq[2 * i + 1]
                        - double(iq[2 * i - 1]) * iq[2 * i];
                    const double dot = double(iq[2 * i - 2]) * iq[2 * i]
                        + double(iq[2 * i - 1]) * iq[2 * i + 1];
                    phaseError = std::max(phaseError, std::abs(std::abs(std::atan2(cross, dot))
                                              - 2.0 * std::numbers::pi * 600.0 / kRateHz));
                }
                // The next pulse is at full power 100 ms later at the most,
                // and there is some delay in the channel.
                const auto tail = e.end() - 150 * kRateHz / 1000;
                QVERIFY(*std::min_element(tail, e.end()) > 0.999 * full);
            }
            const double ramp = std::numbers::pi / 2.0 / (rampMs * kRateHz / 1000.0);
            qInfo("%.0f ms ramp: peak %.5f of steady, fastest change %.2f of the ramp's, "
                  "phase within %.5f rad", rampMs, peak, fastest / ramp, phaseError);
            QVERIFY(peak < 1.005);
            QVERIFY(fastest < 1.1 * ramp);
            QVERIFY(phaseError < 0.002);
            rig.tx->setTuneTone(false);
            QVERIFY(rig.settle());
            rig.send(400);
            const std::vector<double> off = envelope(rig.send(300));
            QVERIFY(*std::max_element(off.begin(), off.end()) < 1e-4 * full);
        }
    }

    // Why TUNE pressed again needs its tone put on again: a held pulse that the
    // unkey has stopped waits out the hold before it sends anything.
    void aHeldPulseSendsNothingWhenKeyedAgain()
    {
        ChannelRig rig;
        QVERIFY(up(rig));
        const auto peak = [&rig](int ms) {
            const std::vector<double> e = envelope(rig.send(ms));
            return e.empty() ? 0.0 : *std::max_element(e.begin(), e.end());
        };
        rig.tx->setTunePulse(600.0, TxChannel::kMaxToneMag, 10, 0.25, 0.009);
        QVERIFY(rig.settle());
        rig.send(400);
        rig.tx->holdTunePulse();
        QVERIFY(rig.settle());
        rig.send(400);
        QVERIFY(peak(100) > 0.5);
        rig.tx->setRunningAsync(false);
        QTRY_VERIFY((rig.send(5), !rig.tx->isRfGateOpen()));
        QVERIFY(rig.settle());
        rig.tx->setRunningAsync(true);
        QTRY_VERIFY(rig.tx->isRfGateOpen());
        QVERIFY(rig.settle());
        rig.send(400);
        QVERIFY(peak(500) < 1e-3);
        rig.tx->setTuneTone(true, 600.0);
        QVERIFY(rig.settle());
        rig.send(400);
        QVERIFY(peak(100) > 0.5);
    }

    // TUNE went steady; then Pulsed tune is unticked and TUNE goes off and on
    // again before it has wound down. The new TUNE is on the air.
    void pressedAgainAfterGoingSteadyItIsOnTheAir()
    {
        ChannelRig rig;
        QVERIFY(up(rig));
        rig.tx->setRunningAsync(false);
        QVERIFY(rig.settle());
        RadioModel model;
        const auto undo = qScopeGuard([&] {
            model.injectTxChannelForTest(nullptr);
            model.injectConnectionForTest(nullptr);
        });
        model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
        model.injectConnectionForTest(&rig.conn);
        model.setConnectionStateForTest(ConnectionState::Connected);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.moxController()->setMoxCheck({});
        // The wait after the unkey: long, so the second press is always in it.
        model.setTuneOffSettleMsForTest(600000);
        model.addSlice(QStringLiteral("pan-0"));
        model.activeSlice()->setFrequency(14200000.0);
        model.activeSlice()->setDspMode(DSPMode::USB);
        model.paProfileManager()->setMacAddress(QStringLiteral("AA:BB:CC:DD:EE:01"));
        model.paProfileManager()->load(HPSDRModel::ANAN_G2);
        model.injectTxChannelForTest(rig.tx);
        model.wireTxChannelKeyingForTest();
        QVERIFY(model.applySwrProtectionSetting(QStringLiteral("SwrProtectionEnabled"),
                                                QStringLiteral("True")));
        TransmitModel& tx = model.transmitModel();
        const auto peak = [&rig](int ms) {
            const std::vector<double> e = envelope(rig.send(ms));
            return e.empty() ? 0.0 : *std::max_element(e.begin(), e.end());
        };

        model.setPaTelemetryNowNsForTest(0);
        tx.setPulsedTune(true);
        model.setTune(true);
        QTRY_VERIFY(rig.tx->isRfGateOpen());
        QVERIFY(tx.tunePulsing());
        for (int ms = 0; ms < 1000; ++ms) {
            model.setPaTelemetryNowNsForTest(qint64(ms) * 1000 * 1000);
            model.handlePaTelemetryForTest(0, 0, 0, 0, 0, 0);
        }
        QVERIFY(!tx.tunePulsing());
        QVERIFY(rig.settle());
        rig.send(400);
        const double before = peak(200);
        QVERIFY(before > 0.0);

        tx.setPulsedTune(false);
        model.setTune(false);
        QTRY_VERIFY((rig.send(5), !rig.tx->isRfGateOpen()));
        QTRY_VERIFY(model.moxController()->state() == MoxState::Rx);
        QCoreApplication::processEvents();
        model.setTune(true);
        QTRY_VERIFY(rig.tx->isRfGateOpen());
        QVERIFY(!tx.tunePulsing());
        QVERIFY(rig.settle());
        rig.send(400);
        const double after = peak(200);
        qInfo("peak %.4f, pressed again %.4f", before, after);
        QVERIFY(std::abs(after / before - 1.0) < 0.01);
        model.setTuneOffSettleMsForTest(0);
        model.setTune(false);
        QTRY_VERIFY(!model.isTune());
        QVERIFY(rig.settle());
    }

    // The same calls TUNE made before pulsed TUNE, and TUNE's now.
    void aSteadyTuneIsSampleForSampleTheSame()
    {
        const auto capture = [this](bool before, std::vector<float>& out) {
            ChannelRig rig;
            QVERIFY(up(rig));
            if (before) {
                SetTXAMode(kTxId, 1);
                SetTXABandpassFreqs(kTxId, 150.0, 2850.0);
                SetTXAPostGenMode(kTxId, 0);
                SetTXAPostGenToneFreq(kTxId, 600.0);
                SetTXAPostGenToneMag(kTxId, TxChannel::kMaxToneMag);
                SetTXAPostGenRun(kTxId, 1);
            } else {
                rig.tx->setTuneTone(true, 600.0);
            }
            QVERIFY(rig.settle());
            out = rig.send(1000);
        };
        std::vector<float> before;
        std::vector<float> now;
        capture(true, before);
        capture(false, now);
        QVERIFY(!before.empty());
        QVERIFY(*std::max_element(now.begin(), now.end()) > 0.5f);
        QVERIFY(before == now);
    }

private:
    static bool up(ChannelRig& rig)
    {
        return rig.up([](WdspEngine& engine) { engine.m_initialized = true; });
    }
#endif
};

QTEST_MAIN(TestTunePulseEnvelope)
#include "tst_tune_pulse_envelope.moc"
