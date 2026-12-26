// no-port-check: NereusSDR-original CAT accepted-activation ownership tests.
// 2026-10-04 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-26: CW transmit, the TUNE mode-swap cut is seen on the TX channel's
//   mode (D6). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
#include <QtTest>
#include "core/cat/CatTxCoordinator.h"
#include "core/cat/CatService.h"
#include "core/RadioConnection.h"
#include "core/MoxController.h"
#include "core/SliceOwnership.h"
#include "core/TxSliceArbiter.h"
#include "core/TwoToneController.h"
#include "core/TxInterlockPolicy.h"
#include "core/TxChannel.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
using namespace NereusSDR;
class CatMockConnection : public RadioConnection {
    Q_OBJECT
public:
    // Ordered log of setTxDrive() argument values.
    QList<int> txDriveLog;
    // Ordered log of setTxFrequency() argument values (TUNE VFO offset).
    QList<quint64> txFreqLog;

    explicit CatMockConnection(QObject* parent = nullptr)
        : RadioConnection(parent)
    {
        setState(ConnectionState::Connected);
    }

    // ── Pure-virtual overrides ────────────────────────────────────────────────
    void init() override {}
    void connectToRadio(const NereusSDR::RadioInfo&) override {}
    void disconnect() override {}
    void setReceiverFrequency(int, quint64) override {}
    void setTxFrequency(quint64 hz) override { txFreqLog.append(hz); }
    void setActiveReceiverCount(int) override {}
    void setSampleRate(int) override {}
    void setAttenuator(int) override {}
    void setPreamp(bool) override {}
    void setTxDrive(int level) override { txDriveLog.append(level); }
    void sendTxIq(const float*, int) override {}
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


static ProgramStopWatch::Time g_now{std::chrono::hours(1)};
static ProgramStopWatch::Time testNow() { return g_now; }
static void pumpCat() { for (int i = 0; i < 5; ++i) { QCoreApplication::processEvents(); } }
class TstCatTxOwnership : public QObject {
    Q_OBJECT
    void setup(RadioModel& model, CatMockConnection& conn)
    {
        model.injectConnectionForTest(&conn);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.setTuneOffSettleMsForTest(0);
        model.addSlice(); model.addSlice();
        model.sliceOwnership()->setOwner(0, SliceOwnership::stationDevice());
        model.sliceOwnership()->setOwner(1, SliceOwnership::stationDevice());
        model.sliceById(0)->setFrequency(14'200'000);
        model.sliceById(1)->setFrequency(14'250'000);
        // PTT admission is exercised through real MOX/gate below; avoid unavailable mic fixture.
        model.moxController()->setMoxCheck([] { return safety::BandPlanGuard::MoxCheckResult{true, QString()}; });
    }
private slots:
    void newerGateCallbackIntentAbortsOlderCatAdmission_data()
    {
        QTest::addColumn<int>("kind");
        QTest::newRow("PTT") << static_cast<int>(CatTransmitKind::Ptt);
        QTest::newRow("tune") << static_cast<int>(CatTransmitKind::Tune);
        QTest::newRow("two-tone") << static_cast<int>(CatTransmitKind::TwoTone);
    }
    void newerGateCallbackIntentAbortsOlderCatAdmission()
    {
        QFETCH(int, kind);
        CatMockConnection conn; TxChannel channel(1); RadioModel model; setup(model, conn);
        model.injectTxChannelForTest(&channel);
        model.twoToneController()->setTxChannel(&channel); model.twoToneController()->setPowerOn(true);
        CatTxCoordinator tx(model);
        MoxController* mox = model.moxController();
        mox->setKeyingGate([mox](PttMode, const KeyerIdentity& keyer) {
            if (keyer.requestTag) { mox->setMox(true); }
            return KeyingAnswer{};
        });
        QVERIFY(!tx.requestTransmit(1, 0, static_cast<CatTransmitKind>(kind))); pumpCat();
        QVERIFY(mox->isMox()); QCOMPARE(mox->pttMode(), PttMode::None);
        QVERIFY(!model.isTune()); QVERIFY(!model.twoToneController()->isActive());
        mox->onVoxActive(false); tx.releasePtt(1); pumpCat(); QVERIFY(mox->isMox());
    }

    void newerIdleGateIntentAbortsToneAdmission_data()
    {
        QTest::addColumn<int>("kind");
        QTest::newRow("tune") << static_cast<int>(CatTransmitKind::Tune);
        QTest::newRow("two-tone") << static_cast<int>(CatTransmitKind::TwoTone);
    }
    void newerIdleGateIntentAbortsToneAdmission()
    {
        QFETCH(int, kind);
        CatMockConnection conn; TxChannel channel(1); RadioModel model; setup(model, conn);
        model.injectTxChannelForTest(&channel);
        model.twoToneController()->setTxChannel(&channel); model.twoToneController()->setPowerOn(true);
        CatTxCoordinator tx(model);
        MoxController* mox = model.moxController();
        mox->setKeyingGate([mox](PttMode, const KeyerIdentity& keyer) {
            if (keyer.requestTag) { mox->setMox(false); }
            return KeyingAnswer{};
        });
        QVERIFY(!tx.requestTransmit(1, 0, static_cast<CatTransmitKind>(kind))); pumpCat();
        QVERIFY(!mox->isMox()); QVERIFY(!model.isTune());
        QVERIFY(!model.twoToneController()->isActive());
        QVERIFY(!model.twoToneController()->isActivationInFlight());
        QVERIFY(!mox->isManualKey());
    }

    void cancellationDuringAdmission_data()
    {
        QTest::addColumn<int>("kind");
        QTest::newRow("PTT") << static_cast<int>(CatTransmitKind::Ptt);
        QTest::newRow("tune") << static_cast<int>(CatTransmitKind::Tune);
        QTest::newRow("two-tone") << static_cast<int>(CatTransmitKind::TwoTone);
    }
    void cancellationDuringAdmission()
    {
        QFETCH(int, kind);
        CatMockConnection conn; TxChannel channel(1); RadioModel model; setup(model, conn);
        model.injectTxChannelForTest(&channel);
        model.twoToneController()->setTxChannel(&channel); model.twoToneController()->setPowerOn(true);
        CatTxCoordinator tx(model);
        MoxController* mox = model.moxController();
        const quint64 stamp = mox->acceptedRequestGeneration();
        mox->setKeyingGate([&tx](PttMode, const KeyerIdentity&) { tx.cancelAll(); return KeyingAnswer{}; });
        QVERIFY(!tx.requestTransmit(1, 0, static_cast<CatTransmitKind>(kind))); pumpCat();
        QCOMPARE(mox->acceptedRequestGeneration(), stamp);
        QVERIFY(!mox->isMox()); QVERIFY(!model.isTune()); QVERIFY(!mox->isManualKey());
        QVERIFY(!model.twoToneController()->isActive());
        QVERIFY(!model.twoToneController()->isActivationInFlight());
    }

    void legacyExplicitCatRepeatSupersedesTaggedClaim()
    {
        CatMockConnection conn; RadioModel model; setup(model, conn); CatTxCoordinator tx(model);
        QVERIFY(tx.requestPtt(1, 0)); pumpCat();
        const quint64 stamp = model.moxController()->acceptedRequestGeneration();
        model.moxController()->onCatPtt(true);
        QVERIFY(model.moxController()->acceptedRequestGeneration() > stamp);
        tx.releasePtt(1); model.moxController()->onVoxActive(false); pumpCat();
        QVERIFY(model.moxController()->isMox());
        model.moxController()->onCatPtt(false); pumpCat(); QVERIFY(!model.moxController()->isMox());
    }

    void tuneAndTwoToneSupersession_data()
    {
        QTest::addColumn<bool>("twoTone"); QTest::addColumn<bool>("tci");
        QTest::newRow("tune/operator") << false << false;
        QTest::newRow("tune/TCI") << false << true;
        QTest::newRow("two-tone/operator") << true << false;
        QTest::newRow("two-tone/TCI") << true << true;
    }
    void tuneAndTwoToneSupersession()
    {
        QFETCH(bool, twoTone); QFETCH(bool, tci);
        CatMockConnection conn; TxChannel tc(1); RadioModel model; setup(model, conn);
        model.injectTxChannelForTest(&tc);
        model.twoToneController()->setTxChannel(&tc); model.twoToneController()->setPowerOn(true);
        model.twoToneController()->setSettleDelaysMs(0, 0);
        CatTxCoordinator tx(model);
        const CatTransmitKind kind = twoTone ? CatTransmitKind::TwoTone : CatTransmitKind::Tune;
        QVERIFY(tx.requestTransmit(1, 0, kind)); pumpCat();
        QVERIFY(!tx.requestTransmit(2, 0, kind)); QVERIFY(!tx.requestPtt(2, 0));
        if (tci) { model.setMox(true); }
        else if (twoTone) { model.twoToneController()->setActive(true); }
        else { model.setTune(true); }
        const int driveCount = conn.txDriveLog.size();
        tx.releaseTransmit(1); pumpCat();
        if (tci) {
            // Thetis TCIServer.cs:3671-3672 [v2.10.3.15]: a trx:true while MOX
            // is on is not passed on, so the CAT client still owns its cycle
            // and its release ends it.
            QTRY_VERIFY(!model.moxController()->isMox());
            QTRY_VERIFY(twoTone ? !model.twoToneController()->isActive() : !model.isTune());
            QVERIFY(!model.moxController()->isManualKey());
            return;
        }
        QVERIFY(model.moxController()->isMox());
        QCOMPARE(conn.txDriveLog.size(), driveCount);
    }
    void catTuneOffFinishesUnderAnotherKey_data()
    {
        QTest::addColumn<bool>("walkDone");
        QTest::newRow("during the TX-to-RX walk") << false;
        QTest::newRow("during the settle") << true;
    }
    void catTuneOffFinishesUnderAnotherKey()
    {
        // Review X1: a key from another source while a CAT TUNE is turning off
        // must not leave the tone, the mode, the power or the manual key behind.
        QFETCH(bool, walkDone);
        CatMockConnection conn; TxChannel tc(1); RadioModel model; setup(model, conn);
        model.injectTxChannelForTest(&tc);
        CatTxCoordinator tx(model);
        QVERIFY(tx.requestTransmit(1, 0, CatTransmitKind::Tune)); pumpCat();
        QVERIFY(model.isTune()); QVERIFY(model.moxController()->isMox());
        model.setTuneOffSettleMsForTest(walkDone ? 200 : 0);
        tx.releaseTransmit(1);
        if (walkDone) { pumpCat(); QVERIFY(!model.moxController()->isMox()); }
        QVERIFY(model.isTune());
        model.moxController()->setMox(true);
        QTRY_VERIFY(!model.isTune());
        QVERIFY(!model.moxController()->isManualKey());
        QVERIFY(!model.transmitModel().isTune());
    }
    void catTuneStartCutShortFinishesAsOff_data()
    {
        QTest::addColumn<bool>("atPower"); QTest::addColumn<bool>("keyed");
        QTest::newRow("mode swap/release") << false << false;
        QTest::newRow("mode swap/another key") << false << true;
        QTest::newRow("tune power/release") << true << false;
        QTest::newRow("tune power/another key") << true << true;
    }
    void catTuneStartCutShortFinishesAsOff()
    {
        // Review X5: a request from another source accepted while a CAT TUNE
        // is still setting up must not leave the tune, the CW-to-SSB swap,
        // the power or the power limit behind; another source's key stays.
        QFETCH(bool, atPower); QFETCH(bool, keyed);
        CatMockConnection conn; TxChannel tc(1); RadioModel model; setup(model, conn);
        model.injectTxChannelForTest(&tc);
        TransmitModel& txm = model.transmitModel();
        txm.setTuneDrivePowerSource(DrivePowerSource::Fixed);
        txm.setTunePower(10); txm.setPower(40);
        SliceModel* const slice = model.sliceById(0);
        slice->setDspMode(DSPMode::CWU);
        bool cut = false;
        const auto cutShort = [&model, &cut, keyed] {
            if (cut) { return; }
            cut = true;
            model.moxController()->setMox(keyed);
        };
        if (atPower) {
            connect(&txm, &TransmitModel::powerChanged, &model,
                    [cutShort](int watts) { if (watts == 10) { cutShort(); } });
        } else {
            // CW transmit (D6): TUNE from CW switches only the TX channel's
            // mode, so the swap is seen there, not on the slice.
            connect(&model, &RadioModel::txModeAndBandpassPushed, &model,
                    [cutShort](DSPMode mode, int, int) { if (mode == DSPMode::USB) { cutShort(); } });
        }
        CatTxCoordinator tx(model);
        tx.requestTransmit(1, 0, CatTransmitKind::Tune); pumpCat();
        QVERIFY(cut);
        QTRY_VERIFY(!model.isTune());
        QVERIFY(!txm.isTune());
        QCOMPARE(slice->dspMode(), DSPMode::CWU);
        QVERIFY(txm.powerSliderLimitEnabled());
        QCOMPARE(txm.power(), 40);
        QCOMPARE(model.moxController()->isMox(), keyed);
    }
    void cancellationBeforeTonePreparation_data()
    {
        QTest::addColumn<bool>("twoTone"); QTest::newRow("tune") << false; QTest::newRow("two-tone") << true;
    }
    void cancellationBeforeTonePreparation()
    {
        QFETCH(bool, twoTone);
        CatMockConnection conn; TxChannel tc(1); RadioModel model; setup(model, conn);
        model.injectTxChannelForTest(&tc); model.twoToneController()->setTxChannel(&tc);
        model.twoToneController()->setPowerOn(true);
        CatTxCoordinator tx(model);
        connect(model.moxController(), &MoxController::requestAccepted, &tx,
            [&tx](const KeyerIdentity& keyer, quint64, bool on) { if (on && keyer.requestTag) { tx.cancelAll(); } });
        QVERIFY(!tx.requestTransmit(1, 0, twoTone ? CatTransmitKind::TwoTone : CatTransmitKind::Tune));
        pumpCat(); QVERIFY(!model.moxController()->isMox());
        QVERIFY(!model.isTune()); QVERIFY(!model.twoToneController()->isActive());
    }
    void existingAdmissionGatesRefuseWithoutTaking()
    {
        CatMockConnection conn; RadioModel model; setup(model, conn); CatTxCoordinator tx(model);
        model.moxController()->setKeyingGate([](PttMode mode, const KeyerIdentity& keyer) {
            Q_ASSERT(mode == PttMode::Cat && keyer.isStation() && keyer.program && keyer.session.isEmpty());
            return KeyingAnswer{KeyingVerdict::Refuse, TxRefusals::changingHands()};
        });
        const quint64 before = model.moxController()->acceptedRequestGeneration();
        QVERIFY(!tx.requestPtt(1, 0));
        QCOMPARE(model.moxController()->acceptedRequestGeneration(), before);
        // Preserve that real gate; it still gets the next request.
        QVERIFY(!tx.requestPtt(2, 0));
        model.moxController()->setKeyingGate({});
        TxInterlockPolicy policy;
        policy.applyMirrored(TxInterlockPolicy::Mode::Block, 0, false, 3.0f);
        model.moxController()->setInterlockPolicy(&policy);
        model.moxController()->onAmpStateChanged(true, false);
        QVERIFY(!tx.requestPtt(1, 0));
        QCOMPARE(model.moxController()->acceptedRequestGeneration(), before);
        model.moxController()->setInterlockPolicy(nullptr);
        model.moxController()->setRxOnly(true);
        QVERIFY(!tx.requestPtt(1, 0));
        QCOMPARE(model.moxController()->acceptedRequestGeneration(), before);
    }
    void externalHandoffNeverQueuesCatKey()
    {
        CatMockConnection conn; RadioModel model; setup(model, conn); CatTxCoordinator tx(model);
        QVERIFY(tx.requestTxSelection(1, 1));
        QVERIFY(tx.requestPtt(1, 1)); pumpCat();
        QVERIFY(!tx.requestTxSelection(2, 0));
        QVERIFY(model.txSliceArbiter()->requestHandoff(0, SliceOwnership::stationDevice()));
        pumpCat(); QVERIFY(!model.moxController()->isMox());
        tx.releasePtt(1); model.moxController()->onVoxActive(false); pumpCat();
        QVERIFY(!model.moxController()->isMox());
    }
    // A CAT TX sent while the last over is still ending waits for receive. If
    // the whole program stopped meanwhile, it never keys, wherever the
    // release was when the program went on, and no stop is reported.
    void aStopOfTheProgramDropsATxHeldForReceive_data()
    {
        QTest::addColumn<int>("state"); QTest::addColumn<bool>("stopped");
        for (const bool stopped : {true, false}) {
            const char* const what = stopped ? "stopped" : "not stopped";
            QTest::addRow("releasing, %s", what) << int(MoxState::TxToRxInFlight) << stopped;
            QTest::addRow("ptt_out, %s", what) << int(MoxState::TxToRxFlush) << stopped;
        }
    }
    void aStopOfTheProgramDropsATxHeldForReceive()
    {
        QFETCH(int, state); QFETCH(bool, stopped);
        CatMockConnection conn; conn.setSendClockForTest(&testNow); conn.noteSending();
        RadioModel model; setup(model, conn);
        CatTxCoordinator tx(model);
        MoxController* const mox = model.moxController();
        const bool flush = state == int(MoxState::TxToRxFlush);
        mox->setTimerIntervals(0, 0, 0, flush ? 0 : 300, flush ? 300 : 0, 0);
        QVERIFY(tx.requestPtt(1, 0)); QTRY_COMPARE(mox->state(), MoxState::Tx);
        tx.releasePtt(1); QTRY_COMPARE(int(mox->state()), state);
        int replays = 0;
        QVERIFY(tx.requestTransmit(1, 0, CatTransmitKind::Ptt, [&] { ++replays; tx.requestPtt(1, 0); }));
        QVERIFY(tx.hasHeldTxForTest());
        QSignalSpy stops(&model, &RadioModel::transmitStopped);
        if (stopped) { g_now += std::chrono::milliseconds(2050); conn.noteSending(); QVERIFY(conn.transmitCut()); }
        QTRY_VERIFY(!conn.transmitCut());
        if (stopped) {
            QVERIFY(!tx.hasHeldTxForTest());
            QTRY_COMPARE(mox->state(), MoxState::Rx); QTest::qWait(50);
        } else { QTRY_VERIFY(mox->isMox()); }
        QCOMPARE(replays, stopped ? 0 : 1); QCOMPARE(mox->isMox(), !stopped);
        QCOMPARE(stops.count(), 0);
        tx.cancelAll();
    }
    void startupDoesNotKeyOrCreateSlice()
    {
        RadioModel model; CatTxCoordinator tx(model);
        const int count = model.slices().size();
        QVERIFY(!tx.requestPtt(1, 0)); model.catService()->startConfigured();
        QCOMPARE(model.slices().size(), count); QVERIFY(!model.moxController()->isMox());
    }

    void sharedTargetAndConflictingClaims()
    {
        CatMockConnection conn; RadioModel model; setup(model, conn);
        CatTxCoordinator tx(model);
        QVERIFY(tx.requestPtt(1, 0)); QVERIFY(tx.requestPtt(2, 0));
        QVERIFY(!tx.requestPtt(3, 1)); QVERIFY(!tx.requestTxSelection(3, 1));
        tx.cancelSession(1); QVERIFY(model.moxController()->isMox());
        tx.releasePtt(2); pumpCat(); QVERIFY(!model.moxController()->isMox());
        QVERIFY(tx.requestPtt(3, 1)); tx.cancelAll(); pumpCat();
        QVERIFY(!model.moxController()->isMox());
    }
    void operatorAndTciSupersede_data()
    {
        QTest::addColumn<bool>("tci"); QTest::newRow("operator") << false; QTest::newRow("TCI") << true;
    }
    void operatorAndTciSupersede()
    {
        QFETCH(bool, tci);
        CatMockConnection conn; RadioModel model; setup(model, conn);
        CatTxCoordinator tx(model);
        QVERIFY(tx.requestPtt(1, 0)); pumpCat();
        if (tci) { model.setMox(true); } else { model.moxController()->setMox(true); }
        tx.releasePtt(1);
        model.moxController()->onVoxActive(false); model.moxController()->onMicPttFromRadio(false);
        pumpCat();
        if (tci) {
            // Thetis TCIServer.cs:3671-3672 [v2.10.3.15]: trx:true while MOX is
            // on is not passed on, so the CAT release still unkeys.
            QVERIFY(!model.moxController()->isMox());
            return;
        }
        QVERIFY(model.moxController()->isMox());
        QVERIFY(!tx.requestPtt(2, 0));
    }
    void rejectionRetainsClaimsAndForeignOwnershipRefuses()
    {
        CatMockConnection conn; RadioModel model; setup(model, conn);
        CatTxCoordinator tx(model);
        model.moxController()->setKeyingGate([](PttMode, const KeyerIdentity& keyer) {
            if (keyer.requestTag == 0) { return KeyingAnswer{KeyingVerdict::Refuse, TxRefusals::changingHands()}; }
            return KeyingAnswer{};
        });
        QVERIFY(tx.requestPtt(1, 0));
        const quint64 stamp = model.moxController()->acceptedRequestGeneration();
        KeyerIdentity foreign; foreign.deviceId = "foreign";
        model.moxController()->setMox(true, foreign);
        QCOMPARE(model.moxController()->acceptedRequestGeneration(), stamp);
        tx.releasePtt(1); pumpCat(); QVERIFY(!model.moxController()->isMox());
        model.sliceOwnership()->setOwner(0, "foreign");
        QVERIFY(!tx.requestPtt(1, 0));
    }
    void lifecycleAndIncarnation()
    {
        CatMockConnection conn; RadioModel model; setup(model, conn);
        CatTxCoordinator tx(model);
        QVERIFY(tx.requestPtt(1, 0));
        model.removeSlice(0); pumpCat();
        QCOMPARE(model.addSlice(), 0);
        QVERIFY(!model.moxController()->isMox());
        tx.releasePtt(1); QVERIFY(!model.moxController()->isMox());
        model.injectConnectionForTest(nullptr);
        QVERIFY(!tx.requestPtt(1, 0));
    }
    void observationCancellationBeforeActivation()
    {
        CatMockConnection conn; RadioModel model; setup(model, conn);
        CatTxCoordinator tx(model);
        connect(model.moxController(), &MoxController::requestAccepted, &tx,
            [&tx](const KeyerIdentity& keyer, quint64, bool on) { if (on && keyer.requestTag) { tx.cancelAll(); } });
        QVERIFY(!tx.requestPtt(1, 0)); pumpCat(); QVERIFY(!model.moxController()->isMox());
    }
};
QTEST_MAIN(TstCatTxOwnership)
#include "tst_cat_tx_ownership.moc"
