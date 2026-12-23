// tst_radio_model_mox_hardware_flip.cpp
//
// no-port-check: Test file exercises NereusSDR API; Thetis behavior is
// cited in RadioModel.cpp via pre-code review §2.3 / §2.5 — no C# is
// translated here.
//
// Unit tests for RadioModel::onMoxHardwareFlipped(bool isTx) (3M-1a Task F.1).
// Exercises the three ordered side-effects:
//   1. applyAlexAntennaForBand(currentBand, isTx)  — Step 8 of §2.3
//   2. m_connection->setMox(isTx)                  — Step 12 of §1.4 / §2.3
//   3. m_connection->setTrxRelay(isTx)             — Step 10 of §2.3
//
// Test strategy:
//   - MockConnection records call order via a shared call-log vector.
//     Each entry is a tagged string ("alex", "setMox:1", "setTrxRelay:1").
//   - applyAlexAntennaForBand → setAntennaRouting() on the mock, so the
//     "alex" entry appears at the position Alex fires relative to setMox /
//     setTrxRelay.
//   - Band is read from m_activeSlice->frequency() when a slice exists, or
//     falls back to m_lastBand (Band::Band20m default). Tests confirm the
//     correct band is forwarded to Alex by checking the AntennaRouting
//     recorded by the mock.
//
// Modification history (NereusSDR):
// 2026-12-22: Transverters (VHF0-VHF13): the transverter state goes to the
// radio ahead of a key, all off on an ordinary band. J.J. Boyd (KG4VCF),
// AI-assisted via Claude Code.
// 2026-12-22: the return to receive routes the transmit slice's receive jack.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-12: Verify RX EQ edits across receiver stops on a mock connection.
// J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include <QtTest/QtTest>
#include <QScopeGuard>
#include <QSemaphore>
#include <memory>

#include "core/AppSettings.h"
#include "core/DspControlThread.h"
#include "core/RadioConnection.h"
#include "core/RxChannel.h"
#include "core/WdspEngine.h"
#include "models/AudioTools.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#ifdef HAVE_WDSP
extern "C" {
#include "../third_party/wdsp/src/comm.h"
#ifdef Q_OS_WIN
// As in tst_rx_channel_agc_fixed_seed, inspect the Core DLL's own table.
extern __declspec(dllimport) struct _rxa rxa[];
#endif
}
#undef min
#undef max
#endif

using namespace NereusSDR;

// ── SignalEmitter ─────────────────────────────────────────────────────────────
// Minimal QObject with a signal matching MoxController::hardwareFlipped.
// Used in test 8 to verify the slot is connectable via QObject::connect.
// Must be defined at file scope (Qt MOC limitation: Q_OBJECT not allowed in
// local classes).
class SignalEmitter : public QObject {
    Q_OBJECT
signals:
    void hardwareFlipped(bool isTx);
};

// ── MockConnection ────────────────────────────────────────────────────────────
// Records setMox, setTrxRelay, and setAntennaRouting calls with order stamps.
// Uses the same pattern as tst_antenna_routing_model.cpp.
class MockConnection : public RadioConnection {
    Q_OBJECT

public:
    // Ordered log of calls made by the slot.  Each entry is a one-word tag:
    //   "alex"           — setAntennaRouting() (Alex step, triggered by
    //                       applyAlexAntennaForBand → setAntennaRouting)
    //   "setMox:0"       — setMox(false)
    //   "setMox:1"       — setMox(true)
    //   "setTrxRelay:0"  — setTrxRelay(false)
    //   "setTrxRelay:1"  — setTrxRelay(true)
    QList<QString> callLog;

    // Each setTransverterTx, with the length of callLog when it came (it is
    // not a step of the three above).
    QList<QPair<TransverterTx, int>> transverterTx;
    void setTransverterTx(TransverterTx tx) override {
        transverterTx.append({tx, int(callLog.size())});
        RadioConnection::setTransverterTx(tx);
    }

    // Last routing struct received (for band/isTx assertion).
    AntennaRouting lastRouting;

    // Last values seen by setMox / setTrxRelay.
    bool lastSetMoxArg{false};
    bool lastSetTrxRelayArg{false};

    explicit MockConnection(QObject* parent = nullptr)
        : RadioConnection(parent)
    {
        // Mark as connected so applyAlexAntennaForBand passes its
        // !isConnected() early-return guard.
        setState(ConnectionState::Connected);
    }

    // ── Pure-virtual overrides ────────────────────────────────────────────────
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
    void sendTxIq(const float*, int) override {}
    void setWatchdogEnabled(bool) override {}

    void setAntennaRouting(AntennaRouting r) override {
        lastRouting = r;
        callLog.append(QStringLiteral("alex"));
    }

    void setMox(bool enabled) override {
        lastSetMoxArg = enabled;
        callLog.append(QStringLiteral("setMox:") + (enabled ? QStringLiteral("1") : QStringLiteral("0")));
    }

    void setTrxRelay(bool enabled) override {
        lastSetTrxRelayArg = enabled;
        callLog.append(QStringLiteral("setTrxRelay:") + (enabled ? QStringLiteral("1") : QStringLiteral("0")));
    }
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

// ── Test class ───────────────────────────────────────────────────────────────
class TestRadioModelMoxHardwareFlip : public QObject {
    Q_OBJECT

private:
    void clearAppSettings() {
        AppSettings::instance().clear();
    }

private slots:
    void initTestCase() { clearAppSettings(); }
    void init()          { clearAppSettings(); }
    void cleanup()       { clearAppSettings(); }

#ifdef HAVE_WDSP
    void activeReceiverTakesSavedEqAfterPendingOpen()
    {
        TransmitModel eq;
        eq.setTxEqUseLegacy(true);
        eq.setTxEqEnabled(true);
        eq.setTxEqBand(0, -3);
        AppSettings::instance().setValue(AudioTools::profileKey(-1), AudioTools::encode(eq));
        MockConnection mock;
        RadioModel model;
        model.configureStreamPool(1, 1, 48000);
        const int id = model.addSlice();
        QCOMPARE(id, 0);
        model.injectConnectionForTest(&mock);
        const auto detach = qScopeGuard([&model] { model.injectConnectionForTest(nullptr); });
        auto* tools = model.findChild<AudioTools*>();
        auto* lane = model.receiveLane();
        QVERIFY(tools && lane);
        auto* engine = model.wdspEngine();
        engine->m_initialized = true;

        // Keep OpenChannel queued until after the activation and its EQ
        // reload. This is the normal cold start ordering on a busy lane.
        auto gate = std::make_shared<QSemaphore>();
        lane->postBarrier([gate] { gate->acquire(); });
        {
            const auto release = qScopeGuard([gate] { gate->release(); });
            auto* rx = engine->createRxChannel(id);
            QVERIFY(rx);
            rx->setActive(true);
            QVERIFY(rx->isActive() && !rx->isWdspReady());
            tools->reload();
        }
        QVERIFY(model.waitForReceiveLaneForTest());
        QVERIFY(rxa[id].eqp.p);
        QCOMPARE(rxa[id].eqp.p->run, 1);
        QCOMPARE(rxa[id].eqp.p->G[1], -3.0);
    }

    void stoppedReceiverTakesLatestEqWhenReady()
    {
        MockConnection mock;
        RadioModel model;
        model.configureStreamPool(2, 2, 48000);
        const int a = model.addSlice();
        const int b = model.addSlice();
        QCOMPARE(a, 0);
        QCOMPARE(b, 1);
        model.setActiveSlice(a);
        QVERIFY(model.requestTxHandoffToSlice(b));
        auto* engine = model.wdspEngine();
        engine->m_initialized = true;
        auto* first = engine->createRxChannel(a);
        auto* bound = engine->createRxChannel(b);
        QVERIFY(first && bound);
        first->setActive(true);
        bound->setActive(true);
        QVERIFY(model.waitForReceiveLaneForTest());
        model.injectConnectionForTest(&mock);
        const auto detach = qScopeGuard([&model] { model.injectConnectionForTest(nullptr); });
        auto* tools = model.findChild<AudioTools*>();
        QVERIFY(tools);

        // SetRXAEQRun and NereusRxEqProfile store run and G in eqp.p
        // (third_party/wdsp/src/eq.c:656-660,706-713). Read them only
        // after the lane settles. No DSP worker or radio is attached.
        auto& settings = AppSettings::instance();
        const auto key = AudioTools::profileKey(b);
        TransmitModel eq;
        eq.setTxEqUseLegacy(true);
        eq.setTxEqEnabled(true);
        eq.setTxEqBand(0, -2);
        settings.setValue(AudioTools::profileKey(-1), AudioTools::encode(eq));
        QVERIFY(model.waitForReceiveLaneForTest());
        QVERIFY(rxa[a].eqp.p && rxa[b].eqp.p);
        QCOMPARE(rxa[a].eqp.p->run, 1);
        QCOMPARE(rxa[b].eqp.p->run, 1);
        QCOMPARE(rxa[b].eqp.p->G[1], -2.0);

        // Only B stops. Deliberately let every queued settings reload
        // finish while B is stopped, including the last profile revision.
        model.onMoxHardwareFlipped(true);
        QVERIFY(first->isActive() && !bound->isActive());
        settings.setValue(key + QStringLiteral("/Override"), QStringLiteral("True"));
        eq.setTxEqBand(0, -4);
        settings.setValue(key, AudioTools::encode(eq));
        QVERIFY(model.waitForReceiveLaneForTest());
        eq.setTxEqBand(0, -6);
        settings.setValue(key, AudioTools::encode(eq));
        QVERIFY(model.waitForReceiveLaneForTest());
        model.onMoxHardwareFlipped(false);
        QVERIFY(!bound->isActive());
        QCOMPARE(rxa[b].eqp.p->G[1], -2.0);
        QSignalSpy guards(tools, &AudioTools::guardChanged);
        model.onMoxRxReady();
        QVERIFY(model.waitForReceiveLaneForTest());
        QVERIFY(bound->isActive());
        QCOMPARE(rxa[b].eqp.p->G[1], -6.0);
        QCOMPARE(rxa[a].eqp.p->G[1], -2.0);
        QCOMPARE(guards.size(), 0);

        // Bypassing a stopped slice must turn off its previously running EQ.
        model.onMoxHardwareFlipped(true);
        settings.setValue(key + QStringLiteral("/Bypass"), QStringLiteral("True"));
        QVERIFY(model.waitForReceiveLaneForTest());
        QCOMPARE(rxa[b].eqp.p->run, 1);
        model.onMoxHardwareFlipped(false);
        model.onMoxRxReady();
        QVERIFY(model.waitForReceiveLaneForTest());
        QCOMPARE(rxa[b].eqp.p->run, 0);
        QCOMPARE(rxa[a].eqp.p->run, 1);
    }
#endif

    void txBoundNonzeroRxChannelIsStoppedAndRestored()
    {
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/true);
        model.configureStreamPool(/*userDdcCount=*/5, /*maxSlices=*/5,
                                  /*defaultRateHz=*/192000);
        model.addSlice();
        model.addSlice();
        const int c = model.addSlice();
        model.setActiveSlice(0);
        QVERIFY(model.requestTxHandoffToSlice(c));

        WdspEngine* const engine = model.wdspEngine();
        engine->m_initialized = true;
        RxChannel* const rx0 = engine->createRxChannel(0);
        RxChannel* const rx2 = engine->createRxChannel(c);
        QVERIFY(rx0 != nullptr);
        QVERIFY(rx2 != nullptr);
        rx0->setActive(true);
        rx2->setActive(true);

        QSignalSpy rx0States(rx0, &RxChannel::activeChanged);
        QSignalSpy rx2States(rx2, &RxChannel::activeChanged);

        auto* mock = new MockConnection();
        model.injectConnectionForTest(mock);

        model.onMoxHardwareFlipped(/*isTx=*/true);
        QCOMPARE(rx0States.count(), 0);
        QCOMPARE(rx2States.count(), 1);
        QCOMPARE(rx2States.takeFirst().at(0).toBool(), false);

        model.setActiveSlice(1);
        model.onMoxHardwareFlipped(/*isTx=*/false);
        // Task 33: the receiver stays off through the hardware flip; it
        // comes back on rxReady, after ptt_out_delay (Thetis
        // console.cs:29678-29680 [v2.10.3.15]).
        QCOMPARE(rx0States.count(), 0);
        QCOMPARE(rx2States.count(), 0);
        model.onMoxRxReady();
        QCOMPARE(rx0States.count(), 0);
        QCOMPARE(rx2States.count(), 1);
        QCOMPARE(rx2States.takeFirst().at(0).toBool(), true);

        model.injectConnectionForTest(nullptr);
        delete mock;
        engine->destroyRxChannel(c);
        engine->destroyRxChannel(0);
        engine->m_initialized = false;
    }

    // ── 1. isTx=true: call order is Alex → setMox → setTrxRelay ─────────────
    // Verifies the three-step side-effect order from pre-code review §2.3.
    // Alex fires first (step 8), then the MOX wire bit (step 12 / §1.4),
    // then the T/R relay (step 10).
    void rxToTx_callOrderIsAlexMoxRelay() {
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/true);
        model.addSlice();

        auto* mock = new MockConnection();
        model.injectConnectionForTest(mock);

        model.onMoxHardwareFlipped(/*isTx=*/true);

        // Verify call count: alex + setMox + setTrxRelay = 3.
        QCOMPARE(mock->callLog.size(), 3);
        // Ahead of them all: no transverter on this band.
        QCOMPARE(mock->transverterTx.size(), 1);
        QCOMPARE(mock->transverterTx.first().first, TransverterTx{});
        QCOMPARE(mock->transverterTx.first().second, 0);

        // Verify ORDER (index 0 = first call).
        QCOMPARE(mock->callLog.at(0), QStringLiteral("alex"));
        QCOMPARE(mock->callLog.at(1), QStringLiteral("setMox:1"));
        QCOMPARE(mock->callLog.at(2), QStringLiteral("setTrxRelay:1"));

        model.injectConnectionForTest(nullptr);
        delete mock;
    }

    // ── 2. isTx=false: same order, all three calls carry false ───────────────
    // TX→RX direction uses the same slot; verify the order is unchanged and
    // each call receives the correct (false) argument.
    void txToRx_callOrderIsAlexMoxRelay() {
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/true);

        auto* mock = new MockConnection();
        model.injectConnectionForTest(mock);

        model.onMoxHardwareFlipped(/*isTx=*/false);

        QCOMPARE(mock->callLog.size(), 3);
        QCOMPARE(mock->callLog.at(0), QStringLiteral("alex"));
        QCOMPARE(mock->callLog.at(1), QStringLiteral("setMox:0"));
        QCOMPARE(mock->callLog.at(2), QStringLiteral("setTrxRelay:0"));

        model.injectConnectionForTest(nullptr);
        delete mock;
    }

    // ── 3. isTx=true forwarded correctly to setMox ───────────────────────────
    void isTxTrue_setMoxReceivesTrue() {
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/true);
        model.addSlice();

        auto* mock = new MockConnection();
        model.injectConnectionForTest(mock);

        model.onMoxHardwareFlipped(true);

        QVERIFY(mock->lastSetMoxArg);
        QVERIFY(mock->lastSetTrxRelayArg);

        model.injectConnectionForTest(nullptr);
        delete mock;
    }

    // ── 4. isTx=false forwarded correctly to setMox ──────────────────────────
    void isTxFalse_setMoxReceivesFalse() {
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/true);

        auto* mock = new MockConnection();
        model.injectConnectionForTest(mock);

        model.onMoxHardwareFlipped(false);

        QVERIFY(!mock->lastSetMoxArg);
        QVERIFY(!mock->lastSetTrxRelayArg);

        model.injectConnectionForTest(nullptr);
        delete mock;
    }

    // ── 5. currentBand read from active slice frequency ────────────────────────
    // When an active slice exists, band is derived from its frequency.
    // Confirm by checking lastRouting.tx matches isTx (AlexController isTx
    // branch always writes AntennaRouting::tx = isTx in applyAlexAntennaForBand
    // line r.tx = isTx).
    void bandReadFromActiveSlice() {
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/true);

        model.addSlice();
        model.setActiveSlice(0);
        // Tune to 40m (7.1 MHz) — Band::Band40m.
        model.sliceById(0)->setFrequency(7100000.0);

        auto* mock = new MockConnection();
        model.injectConnectionForTest(mock);

        model.onMoxHardwareFlipped(/*isTx=*/true);

        // lastRouting.tx should be true (isTx=true propagated via r.tx = isTx).
        QVERIFY(mock->lastRouting.tx);

        // Alex was called (order check).
        QVERIFY(mock->callLog.size() == 3);
        QCOMPARE(mock->callLog.at(0), QStringLiteral("alex"));

        model.injectConnectionForTest(nullptr);
        delete mock;
    }

    // ── 6. No connection set — graceful no-op, no crash ───────────────────────
    // When m_connection is nullptr (no radio connected), the slot must
    // silently return without crashing.  The implementation guards with
    // "if (!m_connection) return;" BEFORE calling QMetaObject::invokeMethod,
    // because invokeMethod(nullptr, ...) asserts and would crash.
    // applyAlexAntennaForBand also has its own null guard; steps 2+3 are
    // never reached if the connection is null.
    void noConnection_doesNotCrash() {
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/true);
        // Do NOT inject a connection — m_connection stays null.
        model.onMoxHardwareFlipped(true);  // must not crash
        model.onMoxHardwareFlipped(false); // must not crash
        // If we get here without a segfault, the test passes.
        QVERIFY(true);
    }

    // ── 7. hasAlex=false: Alex still fires (zero routing), setMox, setTrxRelay ─
    // Even when hasAlex=false the slot must call all three steps — Alex sends
    // a zero-routing command, setMox and setTrxRelay still fire.
    void hasAlexFalse_allThreeStepsFire() {
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/false);
        model.addSlice();

        auto* mock = new MockConnection();
        model.injectConnectionForTest(mock);

        model.onMoxHardwareFlipped(true);

        // All three steps must still appear.
        QCOMPARE(mock->callLog.size(), 3);
        QCOMPARE(mock->callLog.at(0), QStringLiteral("alex"));
        QCOMPARE(mock->callLog.at(1), QStringLiteral("setMox:1"));
        QCOMPARE(mock->callLog.at(2), QStringLiteral("setTrxRelay:1"));

        // Zero-routing sent for hasAlex=false.
        QCOMPARE(mock->lastRouting.trxAnt, 0);
        QCOMPARE(mock->lastRouting.txAnt, 0);
        QCOMPARE(mock->lastRouting.rxOnlyAnt, 0);
        QVERIFY(!mock->lastRouting.rxOut);

        model.injectConnectionForTest(nullptr);
        delete mock;
    }

    // ── 8. Slot connectable via QObject::connect + compatible signal ──────────
    // The connect() call that actually wires the production path lands in G.1.
    // This test verifies the slot is valid as a connect target by using a
    // throwaway QObject (SignalEmitter, declared at file scope) to emit a
    // compatible signal and confirming the slot fires.
    // G.1 MUST use Qt::QueuedConnection in production; direct is fine here
    // (no thread boundary in unit tests).
    void slotConnectableViaQObjectConnect() {
        RadioModel model;
        model.setCapsForTest(/*hasAlex=*/true);
        model.addSlice();

        auto* mock = new MockConnection();
        model.injectConnectionForTest(mock);

        SignalEmitter emitter;
        QObject::connect(&emitter, &SignalEmitter::hardwareFlipped,
                         &model, &RadioModel::onMoxHardwareFlipped,
                         Qt::DirectConnection);

        emit emitter.hardwareFlipped(true);

        QCOMPARE(mock->callLog.size(), 3);
        QCOMPARE(mock->callLog.at(0), QStringLiteral("alex"));
        QCOMPARE(mock->callLog.at(1), QStringLiteral("setMox:1"));
        QCOMPARE(mock->callLog.at(2), QStringLiteral("setTrxRelay:1"));

        model.injectConnectionForTest(nullptr);
        delete mock;
    }

    // ── 9. The transmit routing does not depend on who holds the receive
    // antenna, and the return to receive goes to the slice that does ───────
    void returnToReceiveRoutesTheTransmitSlicesJack() {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::OrionMKII);
        model.addSlice(QStringLiteral("pan-0"));
        model.addSlice(QStringLiteral("pan-1"));
        QVERIFY(model.requestTxHandoffToSlice(1));
        MockConnection mock;
        model.injectConnectionForTest(&mock);
        const auto detach = qScopeGuard([&model] { model.injectConnectionForTest(nullptr); });
        const Band band = bandFromFrequency(model.sliceById(1)->frequency());
        model.alexControllerMutable().setTxAnt(band, 2);

        model.sliceById(1)->setRxJack(RxJack::RxOnly2);   // EXT1
        QCOMPARE(mock.lastRouting.rxOnlyAnt, 2);
        model.onMoxHardwareFlipped(true);
        QVERIFY(mock.lastRouting.tx);
        QCOMPARE(mock.lastRouting.trxAnt, 2);
        QCOMPARE(mock.lastRouting.txAnt, 2);
        QCOMPARE(mock.lastRouting.rxOnlyAnt, 0);
        QVERIFY(!mock.lastRouting.rxOut);

        mock.callLog.clear();
        model.onMoxHardwareFlipped(false);
        QCOMPARE(mock.callLog.size(), 3);
        QCOMPARE(mock.callLog.at(0), QStringLiteral("alex"));
        QVERIFY(!mock.lastRouting.tx);
        QCOMPARE(mock.lastRouting.rxOnlyAnt, 2);
        QCOMPARE(mock.lastRouting.trxAnt, 1);
        QVERIFY(mock.lastRouting.rxOut);
    }
};

QTEST_MAIN(TestRadioModelMoxHardwareFlip)
#include "tst_radio_model_mox_hardware_flip.moc"
