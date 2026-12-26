// no-port-check: test-only. No Thetis logic is ported here; this file is
// NereusSDR-original.
//
// =================================================================
// PaGainCalibrationService on a RadioModel with an injected mock
// connection: start refusals, the profile copy, keying through TUNE, and
// the radio state put back on every end. This checks state save and
// restore and keying order; real RF behaviour is checked on the bench.
// =================================================================

#include <QtTest/QtTest>
#include <QCoreApplication>
#include <QDate>
#include <QElapsedTimer>
#include <QObject>
#include <QScopeGuard>

#include "core/AppSettings.h"
#include "core/HpsdrModel.h"
#include "core/MoxController.h"
#include "core/PaGainCalibrationRun.h"
#include "core/PaGainCalibrationService.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/PaTelemetryScaling.h"
#include "core/PureSignal.h"
#include "core/RadioConnection.h"
#include "core/SliceOwnership.h"
#include "core/TwoToneController.h"
#include "core/TxChannel.h"
#include "core/TxSliceArbiter.h"
#include "core/cat/CatTxCoordinator.h"
#include "core/session/PureSignalSessionFacade.h"
#include "core/safety/BandPlanGuard.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

#include <utility>

using namespace NereusSDR;

using State = PaGainCalibrationRun::State;

class MockConnection : public RadioConnection {
    Q_OBJECT
public:
    explicit MockConnection(QObject* parent = nullptr)
        : RadioConnection(parent)
    {
        setState(ConnectionState::Connected);
    }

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
    void setAntennaRouting(AntennaRouting) override {}
    void setMox(bool on) override { mox.append(on); }
    QList<bool> mox;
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

namespace {

void pump()
{
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
}

PaGainCalibrationRun::Timings slowTimings()
{
    // Long cap: the mock radio sends no telemetry, and these tests stop the
    // run themselves.
    PaGainCalibrationRun::Timings t;
    t.pollMs = 5;
    t.capMs = 600000;
    t.pauseMs = 0;
    return t;
}

// A connected model on 20 m with one slice and the ANVELINAPRO3 profiles.
struct Fixture {
    RadioModel model;
    MockConnection* conn = nullptr;

    explicit Fixture(HPSDRModel hw = HPSDRModel::ANVELINAPRO3)
    {
        AppSettings::instance().clear();
        model.setHpsdrModelForTest(hw);
        conn = new MockConnection();
        model.injectConnectionForTest(conn);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.moxController()->setMoxCheck({});
        model.setTuneOffSettleMsForTest(0);
        model.addSlice();
        SliceModel* slice = model.activeSlice();
        slice->setFrequency(14200000.0);
        slice->setDspMode(DSPMode::USB);
        model.setLastBandForTest(Band::Band20m);
        if (PaProfileManager* pm = model.paProfileManager()) {
            pm->setMacAddress(QStringLiteral("AABBCCDDEEFF"));
            pm->load(hw);
        }
        pump();
    }

    ~Fixture()
    {
        // End a run still going while the profile store is intact.
        model.requestPaGainCalibrationStop();
        model.answerPaGainCalibrationKeep(false);
        model.injectConnectionForTest(nullptr);
        delete conn;
        AppSettings::instance().clear();
    }

    SliceModel* slice() { return model.txBoundSlice() ? model.txBoundSlice() : model.activeSlice(); }
    PaProfileManager* bank() { return model.paProfileManager(); }

    PaGainCalibrationService* service()
    {
        PaGainCalibrationService* s = model.paGainCalibrationService();
        s->setTimingsForTest(slowTimings());
        return s;
    }
};

QString expectedCopy(const QString& source)
{
    return QStringLiteral("AutoCal %1 %2")
        .arg(QDate::currentDate().toString(QStringLiteral("yyyy-MM-dd")), source);
}

// Finishes 20 m in one reading: on a 10 W radio (Fixture f(ANAN10)) the band
// has only its last step, and the meter reads 10 W. 17 m stays to do, so a
// stop has something to keep or revert. (This used to set the profile's Max W
// to 10, which no longer moves the run: the radio's own rating does.)
void finishTwentyMeters(Fixture& f, PaGainCalibrationService* s)
{
    QCOMPARE(s->start({Band::Band20m, Band::Band17m}), QString());
    QCOMPARE(s->run().state(), State::AwaitFull);
    s->go();
    pump();
    QVERIFY(f.model.isTune());
    quint16 raw = 0;
    while (raw < 4095 && scaleFwdPowerWatts(HPSDRModel::ANAN10, raw) < 10.0) {
        ++raw;
    }
    for (int i = 0; i < 6 && s->run().currentBand() == Band::Band20m; ++i) {
        f.model.handlePaTelemetryForTest(raw, 0, 0, 0, 0, 0);
        QTest::qWait(30);
    }
    QCOMPARE(s->run().currentBand(), Band::Band17m);
    QCOMPARE(s->run().results().at(0).status, PaGainCalibrationRun::BandStatus::Complete);
}

// A slice on 15 m beside the transmit slice.
int addSecondSlice(Fixture& f)
{
    const int id = f.model.addSlice();
    if (SliceModel* slice = f.model.sliceById(id)) {
        slice->setFrequency(21200000.0);
        slice->setDspMode(DSPMode::USB);
        pump();
        return id;
    }
    return -1;
}

} // namespace

class TestPaGainCalibrationService : public QObject {
    Q_OBJECT

private slots:
    void cleanup() { AppSettings::instance().clear(); }

    void copyNameIsUnique()
    {
        const QStringList existing{QStringLiteral("AutoCal 2026-12-08 Bench"),
                                   QStringLiteral("AutoCal 2026-12-08 Bench (2)")};
        QCOMPARE(PaGainCalibrationService::copyName(QStringLiteral("Bench"),
                                                    QStringLiteral("2026-12-08"), {}),
                 QStringLiteral("AutoCal 2026-12-08 Bench"));
        QCOMPARE(PaGainCalibrationService::copyName(QStringLiteral("Bench"),
                                                    QStringLiteral("2026-12-08"), existing),
                 QStringLiteral("AutoCal 2026-12-08 Bench (3)"));
        // A calibration copy as the source: one prefix, not one per run.
        const QString repeated = QStringLiteral(
            "AutoCal 2026-12-09 AutoCal 2026-12-09 AutoCal 2026-12-09 "
            "Default - ANVELINAPRO3 (2)");
        QCOMPARE(PaGainCalibrationService::copyName(repeated, QStringLiteral("2026-12-10"), {}),
                 QStringLiteral("AutoCal 2026-12-10 Default - ANVELINAPRO3"));
        QCOMPARE(PaGainCalibrationService::copyName(
                     QStringLiteral("AutoCal 2026-12-09 Bench"), QStringLiteral("2026-12-09"),
                     {QStringLiteral("AutoCal 2026-12-09 Bench")}),
                 QStringLiteral("AutoCal 2026-12-09 Bench (2)"));
        // A user profile keeps its own " (n)".
        QCOMPARE(PaGainCalibrationService::copyName(QStringLiteral("Bench (2)"),
                                                    QStringLiteral("2026-12-09"), {}),
                 QStringLiteral("AutoCal 2026-12-09 Bench (2)"));
    }

    void defaultMaxPower()
    {
        QCOMPARE(PaGainCalibrationService::defaultMaxPowerWatts(HPSDRModel::ANVELINAPRO3,
                                                                Band::Band20m), 100.0);
        QCOMPARE(PaGainCalibrationService::defaultMaxPowerWatts(HPSDRModel::ANVELINAPRO3,
                                                                Band::Band6m), 75.0);
        QCOMPARE(PaGainCalibrationService::defaultMaxPowerWatts(HPSDRModel::ANAN8000D,
                                                                Band::Band40m), 200.0);
    }

    void remoteModelRefusesAndHasNoService()
    {
        AppSettings::instance().clear();
        RadioModel remote(RadioModel::Role::Remote);
        QVERIFY(!remote.requestStartPaGainCalibration({Band::Band20m}).isEmpty());
        QVERIFY(remote.paGainCalibrationService() == nullptr);
        QVERIFY(remote.paGainCalibrationRun() == nullptr);
    }

    void hermesLiteAndReceiveOnlyRefuse()
    {
        {
            Fixture f(HPSDRModel::HERMESLITE);
            QVERIFY(f.model.requestStartPaGainCalibration({Band::Band20m})
                        .contains(QStringLiteral("Hermes Lite")));
        }
        {
            Fixture f;
            f.model.setReceiveOnlyStationPolicy(true);
            QVERIFY(!f.model.requestStartPaGainCalibration({Band::Band20m}).isEmpty());
            QVERIFY(!f.model.isTune());
        }
    }

    void lockedSliceRefusesAndChangesNothing()
    {
        Fixture f;
        QVERIFY(f.slice() != nullptr);
        const QStringList before = f.bank()->profileNames();
        const QString active = f.bank()->activeProfileName();
        f.slice()->setLocked(true);
        QVERIFY(f.service()->start({Band::Band20m}).contains(QStringLiteral("Unlock")));
        QCOMPARE(f.bank()->profileNames(), before);
        QCOMPARE(f.bank()->activeProfileName(), active);
    }

    void startCreatesAndActivatesTheCopy()
    {
        Fixture f;
        const QString source = f.bank()->activeProfileName();
        QCOMPARE(f.service()->start({Band::Band40m}), QString());
        QCOMPARE(f.bank()->activeProfileName(), expectedCopy(source));
        QCOMPARE(f.model.paGainCalibrationRun()->state(), State::AwaitSteps);
        QVERIFY(!f.model.isTune());
    }

    void firstGoMovesTheSliceAndKeysTune()
    {
        Fixture f;
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        s->go();
        pump();
        QCOMPARE(f.slice()->frequency(), 7150000.0);
        QCOMPARE(f.model.transmitModel().tunePowerForBand(Band::Band40m), 100);
        QCOMPARE(f.model.transmitModel().tuneDrivePowerSource(), DrivePowerSource::TuneSlider);
        QVERIFY(f.model.isTune());
        QCOMPARE(s->run().state(), State::StepsKeying);
        s->stop();
        QTRY_VERIFY(!f.model.isTune());
    }

    void sixMetersWithoutProfileMaxPowerUses75W()
    {
        Fixture f;
        QCOMPARE(f.bank()->activeProfile()->getMaxPower(Band::Band6m), 0.0f);
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band6m}), QString());
        s->go();
        pump();
        QCOMPARE(f.model.transmitModel().tunePowerForBand(Band::Band6m), 75);
        s->stop();
    }

    void radioStateIsRestoredAfterAStop()
    {
        Fixture f;
        TransmitModel& tx = f.model.transmitModel();
        SliceModel* slice = f.slice();
        slice->setXitHz(250);
        slice->setXitEnabled(true);
        tx.setTuneDrivePowerSource(DrivePowerSource::DriveSlider);
        tx.setTunePowerForBand(Band::Band40m, 30);
        tx.setLimitTunePowerForBand(Band::Band40m, 50);
        const int limitBefore = tx.tunePowerLimit();
        const double freqBefore = slice->frequency();
        const DSPMode modeBefore = slice->dspMode();

        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        QVERIFY(!slice->xitEnabled());
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        // The run lifts the limit in use, never the operator's own.
        QCOMPARE(tx.tunePowerLimit(), 100);
        QCOMPARE(tx.limitTunePowerForBand(Band::Band40m), 50);
        s->stop();
        QTRY_VERIFY(!f.model.isTune());

        // Put back once the radio has left transmit, never before.
        QTRY_COMPARE(slice->frequency(), freqBefore);
        QCOMPARE(slice->dspMode(), modeBefore);
        QVERIFY(slice->xitEnabled());
        QCOMPARE(slice->xitHz(), 250);
        QCOMPARE(tx.tuneDrivePowerSource(), DrivePowerSource::DriveSlider);
        QCOMPARE(tx.tunePowerForBand(Band::Band40m), 30);
        QCOMPARE(tx.limitTunePowerForBand(Band::Band40m), 50);
        QCOMPARE(tx.tunePowerLimit(), limitBefore);
    }

    void keysInUsbAndPutsTheModeBack()
    {
        // Thetis console.cs:10255: the run transmits in USB. LSB on 60 m is
        // refused in the United States region.
        Fixture f;
        SliceModel* slice = f.slice();
        slice->setDspMode(DSPMode::LSB);
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band60m}), QString());
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        QCOMPARE(slice->dspMode(), DSPMode::USB);
        s->stop();
        QTRY_VERIFY(!f.model.isTune());
        QTRY_COMPARE(slice->dspMode(), DSPMode::LSB);
    }

    void pureSignalIsOffDuringAndBackAfter()
    {
        Fixture f;
        PureSignal* ps = f.model.installPureSignalForTest(nullptr);
        QVERIFY(ps != nullptr);
        ps->setEnabled(true);
        ps->setAutoCalEnabled(true);
        const bool autoBefore = ps->isAutoCalEnabled();
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band20m}), QString());
        QVERIFY(!ps->isEnabled());
        QVERIFY(!ps->isAutoCalEnabled());
        s->stop();
        QVERIFY(ps->isEnabled());
        QCOMPARE(ps->isAutoCalEnabled(), autoBefore);
    }

    void stopBeforeAnyBandIsFinishedDeletesTheCopy()
    {
        Fixture f;
        const QString source = f.bank()->activeProfileName();
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band20m}), QString());
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        s->stop();
        QCOMPARE(s->run().state(), State::Done);
        QCOMPARE(f.bank()->activeProfileName(), source);
        QVERIFY(!f.bank()->profileNames().contains(expectedCopy(source)));
    }

    void declineToKeepRestoresTheSourceUnchanged()
    {
        Fixture f(HPSDRModel::ANAN10);
        const QString source = f.bank()->activeProfileName();
        PaGainCalibrationService* s = f.service();
        finishTwentyMeters(f, s);
        const QString sourceData = f.bank()->profileByName(source)->dataToString();
        const QString copy = expectedCopy(source);
        QCOMPARE(f.bank()->profileByName(copy)->getGainForBand(Band::Band20m), 49.0f);

        s->stop();
        pump();
        QCOMPARE(s->run().state(), State::AskKeep);
        // Only the question is left: the tune settings are the operator's.
        QVERIFY(!s->holdsTuneSettings());
        QCOMPARE(f.model.powerLimitUnavailableReason(true), QString());
        s->answerKeep(false);
        QCOMPARE(f.bank()->activeProfileName(), source);
        QVERIFY(f.bank()->profileNames().contains(copy));
        QCOMPARE(f.bank()->profileByName(source)->dataToString(), sourceData);
    }

    // The first carrier must be small whatever the profile holds: the copy
    // drives the radio as 10 W at 49.0 dB.
    void firstGoKeysAtTheTenWattDrive()
    {
        Fixture f;
        PaProfile source = *f.bank()->activeProfile();
        source.setGainForBand(Band::Band20m, 45.0f);
        source.setAdjust(Band::Band20m, 0, 9.0f);
        QVERIFY(f.bank()->saveProfile(f.bank()->activeProfileName(), source));
        PaProfile reference(QStringLiteral("reference"), HPSDRModel::FIRST, false);
        reference.setGainForBand(Band::Band20m, 49.0f);

        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band20m}), QString());
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        const TransmitModel& tx = f.model.transmitModel();
        const HPSDRModel model = HPSDRModel::ANVELINAPRO3;
        const double drive = tx.computeAudioVolume(*f.bank()->activeProfile(), Band::Band20m,
                                                   tx.tunePowerForBand(Band::Band20m), model);
        const double expected = tx.computeAudioVolume(reference, Band::Band20m, 10, model);
        QVERIFY2(std::abs(drive - expected) < 1e-4,
                 qPrintable(QStringLiteral("%1 against %2").arg(drive).arg(expected)));
        s->stop();
    }

    void bandPlanRefusalReachesThePrompt()
    {
        Fixture f;
        f.model.moxController()->setMoxCheck([]() {
            safety::BandPlanGuard::MoxCheckResult r{false, QStringLiteral("Out of band.")};
            return r;
        });
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band20m}), QString());
        s->go();
        pump();
        QCOMPARE(s->run().state(), State::AwaitSteps);
        QVERIFY(!s->run().message().isEmpty());
        QVERIFY(!f.model.isTune());
    }

    void disconnectStopsAndRestoresBeforeSave()
    {
        Fixture f;
        TransmitModel& tx = f.model.transmitModel();
        tx.setTunePowerForBand(Band::Band40m, 30);
        const QString source = f.bank()->activeProfileName();
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        // Stopped inside the disconnect, before the per-band tune power is
        // saved, not later by the meter poll.
        f.model.disconnectFromRadio();
        QVERIFY(!s->run().isActive());
        QCOMPARE(tx.tunePowerForBand(Band::Band40m), 30);
        QTRY_VERIFY(!f.model.isTune());
        QVERIFY(s->run().message().contains(QStringLiteral("disconnected")));
        QCOMPARE(tx.tunePowerForBand(Band::Band40m), 30);
        QCOMPARE(f.bank()->activeProfileName(), source);
    }

    // A stop while keyed puts the slice back only after the TX to RX walk
    // and the TUNE-off settle: never while the radio still transmits.
    void stopWhileKeyedMovesTheSliceOnlyAfterUnkey()
    {
        Fixture f;
        f.model.setTuneOffSettleMsForTest(50);
        SliceModel* slice = f.slice();
        const double freqBefore = slice->frequency();
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        s->go();
        pump();
        QVERIFY(f.model.isTune());

        bool movedWhileKeyed = false;
        int moves = 0;
        QObject::connect(slice, &SliceModel::frequencyChanged, &f.model, [&]() {
            ++moves;
            movedWhileKeyed = movedWhileKeyed || f.model.isTransmitting() || f.model.isTune();
        });
        s->stop();
        QTRY_COMPARE(slice->frequency(), freqBefore);
        QVERIFY(moves > 0);
        QVERIFY(!movedWhileKeyed);
    }

    // A disconnect after a finished band reverts while the PA profile bank
    // still has its radio: the next connect drives with the source profile.
    void disconnectAfterAFinishedBandRevertsToTheSource()
    {
        Fixture f(HPSDRModel::ANAN10);
        const QString source = f.bank()->activeProfileName();
        PaGainCalibrationService* s = f.service();
        finishTwentyMeters(f, s);

        f.model.disconnectFromRadio();
        QCOMPARE(s->run().state(), State::Done);
        f.bank()->setMacAddress(QStringLiteral("AABBCCDDEEFF"));
        f.bank()->load(HPSDRModel::ANAN10);
        QCOMPARE(f.bank()->activeProfileName(), source);
        QVERIFY(f.bank()->profileNames().contains(expectedCopy(source)));
    }

    // A key press from any source ends the run, unkeys and restores, and
    // itself transmits nothing, whether the run is keyed or at a prompt.
    void anotherKeyEndsTheRun_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<bool>("keyed");
        for (const char* source : {"MOX", "microphone PTT", "CAT", "TCI", "CW key line", "TUNE", "VOX"}) {
            for (const bool keyed : {true, false}) {
                // VOX is not looked at during TUNE; the CW line keys only in
                // CW, and the run is in USB.
                if ((keyed && qstrcmp(source, "VOX") == 0)
                    || (!keyed && qstrcmp(source, "CW key line") == 0)) {
                    continue;
                }
                QTest::addRow("%s, %s", source, keyed ? "keyed" : "at a prompt")
                    << QString::fromLatin1(source) << keyed;
            }
        }
    }
    void anotherKeyEndsTheRun()
    {
        QFETCH(QString, source);
        QFETCH(bool, keyed);
        Fixture f;
        const QString profile = f.bank()->activeProfileName();
        const double before = f.slice()->frequency();
        MoxController* mox = f.model.moxController();
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        if (keyed) {
            s->go();
            pump();
            QVERIFY(f.model.isTune());
        }
        const auto press = [&](bool down) {
            if (source == QLatin1String("MOX")) { mox->onMoxButton(down); }
            if (source == QLatin1String("microphone PTT")) { mox->onMicPttFromRadio(down); }
            if (source == QLatin1String("CAT")) { mox->onCatPtt(down); }
            if (source == QLatin1String("TCI")) { mox->onTciPtt(down); }
            if (source == QLatin1String("CW key line")) { mox->onCwPtt(down); }
            if (source == QLatin1String("VOX")) { mox->onVoxActive(down); }
            if (source == QLatin1String("TUNE")) { f.model.setTune(down); }
        };
        press(true);
        QVERIFY(!s->run().isActive());
        QVERIFY(s->run().message().contains(QStringLiteral("another transmit key")));
        QTRY_VERIFY(!f.model.isTune());
        QTRY_VERIFY(!mox->isMox());
        QTRY_COMPARE(f.slice()->frequency(), before);
        QCOMPARE(f.bank()->activeProfileName(), profile);
        // Still held: the level repeats and keys nothing.
        if (source == QLatin1String("microphone PTT")) {
            press(true);
            pump();
            QVERIFY(!mox->isMox());
        }
        // Pressed again after a release, it transmits as usual.
        press(false);
        pump();
        if (source != QLatin1String("CW key line")) {
            press(true);
            pump();
            QVERIFY(mox->isMox());
            press(false);
            QTRY_VERIFY(!mox->isMox());
        }
    }

    // 2-Tone turns an ordinary TUNE off, waits 300 ms and keys. Pressed over
    // a calibration it ends the calibration and never keys, whatever moment
    // it lands in and wherever it comes from. CAT's TX and TUNE, which the
    // carrier used to refuse, end it too.
    void twoToneOnlyStopsTheRun_data()
    {
        QTest::addColumn<QString>("from");
        QTest::addColumn<QString>("moment");
        for (const char* from : {"button", "PureSignal", "CAT two-tone", "CAT TUNE", "CAT TX"}) {
            for (const char* moment : {"carrier on", "between steps", "restoring", "at a prompt"}) {
                QTest::addRow("%s, %s", from, moment)
                    << QString::fromLatin1(from) << QString::fromLatin1(moment);
            }
        }
    }
    void twoToneOnlyStopsTheRun()
    {
        QFETCH(QString, from);
        QFETCH(QString, moment);
        TxChannel channel(1);
        Fixture f;
        f.model.injectTxChannelForTest(&channel);
        TwoToneController* tones = f.model.twoToneController();
        tones->setTxChannel(&channel);
        tones->setPowerOn(true);
        MoxController* mox = f.model.moxController();
        const double before = f.slice()->frequency();
        const int sliceId = f.slice()->sliceIndex();
        f.model.sliceOwnership()->setOwner(sliceId, SliceOwnership::stationDevice());
        CatTxCoordinator cat(f.model);
        // The PureSignal window's own 2-Tone button.
        PureSignal pureSignal(nullptr, &channel, nullptr, nullptr, nullptr, tones);
        pureSignal.setTimersEnabled(false);
        PureSignalSessionFacade window(&f.model, &pureSignal);

        PaGainCalibrationRun::Timings timings = slowTimings();
        timings.pauseMs = 600000;
        PaGainCalibrationService* s = f.service();
        s->setTimingsForTest(timings);
        QCOMPARE(s->start({Band::Band40m}), QString());
        if (moment != QLatin1String("at a prompt")) {
            s->go();
            pump();
            QVERIFY(f.model.isTune());
            QVERIFY(mox->isMox());
        }
        if (moment == QLatin1String("between steps")) {
            quint16 raw = 0;
            while (raw < 4095 && scaleFwdPowerWatts(HPSDRModel::ANVELINAPRO3, raw) < 10.0) {
                ++raw;
            }
            for (int i = 0; i < 40 && f.model.isTune(); ++i) {
                f.model.handlePaTelemetryForTest(raw, 0, 0, 0, 0, 0);
                QTest::qWait(20);
            }
            QVERIFY(!f.model.isTune());
            QTRY_VERIFY(!mox->isMox());
            QCOMPARE(s->run().state(), State::StepsKeying);
        } else if (moment == QLatin1String("restoring")) {
            f.model.setTuneOffSettleMsForTest(100);
            s->stop();
            QVERIFY(!s->isActive());
            QVERIFY(s->holdsTuneSettings());
        }

        QStringList said;
        QObject::connect(mox, &MoxController::moxRefused, &f.model,
                         [&said](const TxRefusal& refusal) { said.append(refusal.text); });
        QSignalSpy lit(tones, &TwoToneController::twoToneActiveChanged);
        QSignalSpy answered(&window, &PureSignalSessionFacade::actionResult);
        f.conn->mox.clear();
        const auto press = [&](bool on) {
            if (from == QLatin1String("button")) {
                f.model.setTwoTone(on);
            } else if (from == QLatin1String("PureSignal")) {
                QVERIFY(window.requestAction(
                            Ps3Action::SetTwoTone, QVariantMap{{QStringLiteral("enabled"), on}}) != 0);
                pump();
            } else {
                const CatTransmitKind kind = from == QLatin1String("CAT TX") ? CatTransmitKind::Ptt
                    : from == QLatin1String("CAT TUNE") ? CatTransmitKind::Tune
                                                        : CatTransmitKind::TwoTone;
                if (on) {
                    (void)cat.requestTransmit(1, sliceId, kind, [] {});
                } else {
                    cat.releaseTransmit(1, kind);
                }
            }
        };
        press(true);
        // Past the 300 ms and 200 ms waits: not one key reaches the radio.
        QTest::qWait(900);
        QVERIFY(!f.conn->mox.contains(true));
        QVERIFY(!s->run().isActive());
        QCOMPARE(said, QStringList{MoxController::stoppedCalibrationText()});
        QVERIFY(!tones->isActive());
        QVERIFY(!tones->isActivationInFlight());
        if (!from.startsWith(QLatin1String("CAT"))) {
            // The lit buttons go back to off.
            QCOMPARE(lit.count(), 1);
            QCOMPARE(lit.at(0).at(0).toBool(), false);
        }
        if (from == QLatin1String("PureSignal")) {
            QVERIFY(!answered.isEmpty());
            QCOMPARE(answered.last().at(2).toString(), MoxController::stoppedCalibrationText());
        }
        QVERIFY(!mox->isMox());
        QVERIFY(!f.model.isTune());
        QVERIFY(!tones->isActive());
        QVERIFY(!s->holdsTuneSettings());
        QCOMPARE(f.slice()->frequency(), before);

        // The next press works as always.
        press(true);
        QTRY_VERIFY(mox->isMox());
        QTRY_VERIFY(f.conn->mox.contains(true));
        press(false);
        QTRY_VERIFY(!mox->isMox());
        QTRY_VERIFY(!tones->isActive() && !tones->isActivationInFlight());
        QTRY_VERIFY(!f.model.isTune());
        f.model.injectTxChannelForTest(nullptr);
        tones->setTxChannel(nullptr);
    }

    // Over an ordinary TUNE, 2-Tone still turns TUNE off, waits and keys.
    void twoToneOverAnOrdinaryTuneStillKeys()
    {
        TxChannel channel(1);
        Fixture f;
        f.model.injectTxChannelForTest(&channel);
        TwoToneController* tones = f.model.twoToneController();
        tones->setTxChannel(&channel);
        tones->setPowerOn(true);
        QVERIFY(!f.service()->isActive());
        f.model.setTune(true);
        pump();
        QVERIFY(f.model.isTune());
        f.model.setTwoTone(true);
        QVERIFY(tones->isActivationInFlight());
        QTRY_VERIFY(tones->isActive());
        QVERIFY(!f.model.isTune());
        QVERIFY(f.model.moxController()->isMox());
        f.model.setTwoTone(false);
        QTRY_VERIFY(!tones->isActive());
        f.model.injectTxChannelForTest(nullptr);
        tones->setTxChannel(nullptr);
    }

    // A calibration that starts while 2-Tone still waits after turning an
    // ordinary TUNE off: at its question or with its carrier on, the waiting
    // 2-Tone ends it and never keys.
    void aCalibrationStartedInsideTheTwoToneWaitIsStopped_data()
    {
        QTest::addColumn<bool>("carrier");
        QTest::newRow("at its question") << false;
        QTest::newRow("carrier on") << true;
    }
    void aCalibrationStartedInsideTheTwoToneWaitIsStopped()
    {
        QFETCH(bool, carrier);
        TxChannel channel(1);
        Fixture f;
        f.model.injectTxChannelForTest(&channel);
        TwoToneController* tones = f.model.twoToneController();
        tones->setTxChannel(&channel);
        tones->setPowerOn(true);
        PaGainCalibrationService* s = f.service();
        f.model.setTune(true);
        pump();
        QVERIFY(f.model.isTune());
        f.model.setTwoTone(true);
        QVERIFY(tones->isActivationInFlight());
        MoxController* mox = f.model.moxController();
        QTRY_VERIFY_WITH_TIMEOUT(!f.model.isTune() && mox->state() == MoxState::Rx, 200);

        QCOMPARE(s->start({Band::Band40m}), QString());
        if (carrier) {
            s->go();
            pump();
            QVERIFY(f.model.isTune());
            QVERIFY(f.model.moxController()->isMox());
        }
        QVERIFY(s->run().isActive());
        QVERIFY(tones->isActivationInFlight());
        QStringList said;
        QObject::connect(f.model.moxController(), &MoxController::moxRefused, &f.model,
                         [&said](const TxRefusal& refusal) { said.append(refusal.text); });
        QSignalSpy lit(tones, &TwoToneController::twoToneActiveChanged);
        f.conn->mox.clear();
        QTest::qWait(1200);
        QVERIFY(!f.conn->mox.contains(true));
        QVERIFY(!s->run().isActive());
        QVERIFY(!s->holdsTuneSettings());
        QCOMPARE(said, QStringList{MoxController::stoppedCalibrationText()});
        QVERIFY(!tones->isActive() && !tones->isActivationInFlight());
        QVERIFY(!f.model.moxController()->isMox());
        QVERIFY(!f.model.isTune());
        // The lit button goes back to off.
        QVERIFY(!lit.isEmpty());
        QCOMPARE(lit.last().at(0).toBool(), false);
        f.model.injectTxChannelForTest(nullptr);
        tones->setTxChannel(nullptr);
    }

    // Any Stop All TX (the button, a protection, the watchdog) ends the run.
    void stopAllTxEndsTheRun()
    {
        for (const bool keyed : {true, false}) {
            Fixture f;
            const double before = f.slice()->frequency();
            PaGainCalibrationService* s = f.service();
            QCOMPARE(s->start({Band::Band40m}), QString());
            if (keyed) {
                s->go();
                pump();
                QVERIFY(f.model.isTune());
            }
            QSignalSpy stops(&f.model, &RadioModel::transmitStopped);
            f.model.stopAllTx(QStringLiteral("Stopped at the bench."));
            QCOMPARE(s->run().state(), State::Done);
            QCOMPARE(s->run().message(), QStringLiteral("Stopped at the bench."));
            QCOMPARE(stops.count(), keyed ? 1 : 0);
            QTRY_VERIFY(!f.model.isTune());
            QTRY_COMPARE(f.slice()->frequency(), before);
        }
    }

    // A stop turns the radio's transmit off before it returns.
    void aStopCutsTheRadioAtOnce()
    {
        Fixture f;
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        f.conn->mox.clear();
        s->stop();
        QVERIFY(f.conn->mox.contains(false));
        QVERIFY(!f.conn->mox.contains(true));
    }

    void tuneTurnedOffByHandEndsTheRun()
    {
        Fixture f;
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        f.model.setTune(false);
        QTRY_VERIFY(!s->run().isActive());
        QVERIFY(s->run().message().contains(QStringLiteral("TUNE ended")));
        QTRY_VERIFY(!f.model.isTune());
    }

    // The radio is already on the air: Go keys and moves nothing.
    void startIsRefusedWhileTheRadioIsOnTheAir()
    {
        Fixture f;
        const double before = f.slice()->frequency();
        f.model.moxController()->onMoxButton(true);
        pump();
        QVERIFY(f.model.isTransmitting());
        PaGainCalibrationService* s = f.service();
        const QStringList profiles = f.bank()->profileNames();
        QVERIFY(!s->start({Band::Band40m}).isEmpty());
        QVERIFY(!s->isActive());
        QCOMPARE(f.bank()->profileNames(), profiles);
        QVERIFY(!f.model.isTune());
        QCOMPARE(f.slice()->frequency(), before);
        f.model.moxController()->onMoxButton(false);
    }

    // Closing the program mid-run: the radio is off and set back before the
    // model is gone.
    void closingTheProgramUnkeysAndRestores()
    {
        auto f = std::make_unique<Fixture>();
        TransmitModel& tx = f->model.transmitModel();
        tx.setTunePowerForBand(Band::Band40m, 30);
        const QString source = f->bank()->activeProfileName();
        PaGainCalibrationService* s = f->service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        s->go();
        pump();
        QVERIFY(f->model.isTune());
        f->conn->mox.clear();
        // What ~RadioModel does first.
        f->model.closePaGainCalibrationForTest();
        QVERIFY(f->conn->mox.contains(false));
        QCOMPARE(tx.tunePowerForBand(Band::Band40m), 30);
        QCOMPARE(f->bank()->activeProfileName(), source);
        QCOMPARE(f->slice()->frequency(), 14200000.0);
    }

    // A 10 W radio is never asked for more than 10 W, whatever its profile
    // holds.
    void maxPowerIsHeldToTheRadiosRating()
    {
        Fixture f(HPSDRModel::ANAN10);
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        QCOMPARE(s->run().state(), State::AwaitFull);
        QCOMPARE(s->run().targetWatts(), 10);
        s->go();
        pump();
        QCOMPARE(f.model.transmitModel().tunePowerForBand(Band::Band40m), 10);
        s->stop();
    }

    // The profile's Max W, grayed while its box is clear, does not move the
    // run: a low one would leave the band's higher steps uncalibrated.
    void theProfilesMaxWattsDoesNotMoveTheRun()
    {
        Fixture f;
        PaProfile source = *f.bank()->activeProfile();
        source.setMaxPower(Band::Band20m, 30.0f);
        QVERIFY(f.bank()->saveProfile(f.bank()->activeProfileName(), source));
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band20m}), QString());
        QCOMPARE(s->run().state(), State::AwaitSteps);
        s->go();
        pump();
        // The tune power stays at the last step's.
        QCOMPARE(f.model.transmitModel().tunePowerForBand(Band::Band20m), 100);
        s->stop();
        // The words on the page say the same watts, for every radio.
        QCOMPARE(PaGainCalibrationService::fullStepWatts(HPSDRModel::ANAN8000D, Band::Band20m), 100.0);
        QCOMPARE(PaGainCalibrationService::fullStepWatts(HPSDRModel::ANAN10, Band::Band20m), 10.0);
        QCOMPARE(PaGainCalibrationService::fullStepWatts(HPSDRModel::ANVELINAPRO3, Band::Band6m), 75.0);
    }

    // Every band is calibrated where the operator's region may transmit.
    void calibrationFrequencyFollowsTheRegion()
    {
        const safety::BandPlanGuard plan;
        for (int r = int(safety::Region::Australia); r <= int(safety::Region::Germany); ++r) {
            const auto region = static_cast<safety::Region>(r);
            for (int b = int(Band::Band160m); b <= int(Band::Band6m); ++b) {
                const Band band = static_cast<Band>(b);
                const double hz =
                    PaGainCalibrationService::calibrationFrequencyHz(region, band, false);
                if (hz == 0.0) {
                    continue;
                }
                QVERIFY(plan.isValidTxFreq(region, qint64(hz), DSPMode::USB, false));
                QCOMPARE(bandFromFrequency(hz), band);
            }
        }
        using R = safety::Region;
        const auto at60 = [](R region) {
            return PaGainCalibrationService::calibrationFrequencyHz(region, Band::Band60m, false);
        };
        QCOMPARE(at60(R::UnitedStates), 5371500.0);   // Thetis's own
        QCOMPARE(at60(R::Germany), 5365500.0);        // 5351.5 to 5366.5 kHz
        QVERIFY(at60(R::UnitedKingdom) > 5330000.0);
        QCOMPARE(at60(R::Japan), 0.0);                // 4630 kHz is not this band's gain row
        QCOMPARE(PaGainCalibrationService::calibrationFrequencyHz(R::Germany, Band::Band20m, false),
                 14175000.0);
    }

    void sixtyMetersKeysOnTheRegionsFrequency()
    {
        Fixture f;
        AppSettings::instance().setValue(QStringLiteral("BandPlanRegion"),
                                         QString::number(int(safety::Region::Germany)));
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band60m}), QString());
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        QCOMPARE(f.slice()->frequency(), 5365500.0);
        s->stop();
    }

    // Stop All TX, or the transmit slice moving, while TUNE is keying: the
    // run is over, and Go keys nothing.
    void endedInsideTheKeyDown_data()
    {
        QTest::addColumn<bool>("moveSlice");
        QTest::addColumn<bool>("bandFinished");
        QTest::newRow("slice moved, no finished band") << true << false;
        QTest::newRow("slice moved, a finished band") << true << true;
        QTest::newRow("Stop All TX, no finished band") << false << false;
        QTest::newRow("Stop All TX, a finished band") << false << true;
    }
    void endedInsideTheKeyDown()
    {
        QFETCH(bool, moveSlice);
        QFETCH(bool, bandFinished);
        Fixture f(bandFinished ? HPSDRModel::ANAN10 : HPSDRModel::ANVELINAPRO3);
        TransmitModel& tx = f.model.transmitModel();
        SliceModel* slice = f.slice();
        const double before = slice->frequency();
        const int other = addSecondSlice(f);
        QVERIFY(other >= 0);
        QCOMPARE(f.slice(), slice);
        tx.setTuneDrivePowerSource(DrivePowerSource::DriveSlider);
        tx.setTunePowerForBand(Band::Band17m, 30);
        PaGainCalibrationService* s = f.service();
        if (bandFinished) {
            finishTwentyMeters(f, s);
        } else {
            QCOMPARE(s->start({Band::Band17m}), QString());
        }
        QTRY_VERIFY(!f.model.isTune());

        bool armed = true;
        QObject::connect(&tx, &TransmitModel::tuneChanged, &f.model, [&](bool on) {
            if (!on || !std::exchange(armed, false)) {
                return;
            }
            if (moveSlice) {
                QVERIFY(f.model.txSliceArbiter()->requestHandoff(other));
            } else {
                f.model.stopAllTx(QStringLiteral("Stopped at the bench."));
            }
        });
        s->go();
        QVERIFY(!armed);
        const State ended = bandFinished ? State::AskKeep : State::Done;
        QCOMPARE(s->run().state(), ended);
        QVERIFY(!s->run().message().contains(QStringLiteral("press Go")));
        QTRY_VERIFY(!f.model.isTune());
        QTRY_VERIFY(!f.model.moxController()->isMox());
        QTRY_COMPARE(slice->frequency(), before);
        QTRY_COMPARE(tx.tuneDrivePowerSource(), DrivePowerSource::DriveSlider);
        QCOMPARE(tx.tunePowerForBand(Band::Band17m), 30);

        f.conn->mox.clear();
        s->go();
        pump();
        QCOMPARE(s->run().state(), ended);
        QVERIFY(!f.model.isTune());
        QVERIFY(!f.conn->mox.contains(true));
    }

    // Another window changes the calibration profile's gain or the tune
    // power's source while the run waits: the next Go still keys at the
    // run's own drive.
    void everyKeyDownSetsTheDriveAgain_data()
    {
        QTest::addColumn<bool>("editGain");
        QTest::newRow("gain changed") << true;
        QTest::newRow("power source changed") << false;
    }
    void everyKeyDownSetsTheDriveAgain()
    {
        QFETCH(bool, editGain);
        Fixture f;
        TransmitModel& tx = f.model.transmitModel();
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band20m}), QString());
        // A refused Go: the band has its start gain, and the run waits.
        f.model.moxController()->setMoxCheck([]() {
            return safety::BandPlanGuard::MoxCheckResult{false, QStringLiteral("Out of band.")};
        });
        s->go();
        pump();
        QCOMPARE(s->run().state(), State::AwaitSteps);
        f.model.moxController()->setMoxCheck({});

        const HPSDRModel model = HPSDRModel::ANVELINAPRO3;
        PaProfile reference(QStringLiteral("reference"), HPSDRModel::FIRST, false);
        reference.setGainForBand(Band::Band20m, 49.0f);
        const double expected = tx.computeAudioVolume(reference, Band::Band20m, 10, model);
        if (editGain) {
            PaProfile edited = *f.bank()->activeProfile();
            edited.setGainForBand(Band::Band20m, 45.0f);
            QVERIFY(f.bank()->saveProfile(f.bank()->activeProfileName(), edited));
        } else {
            tx.setTuneDrivePowerSource(DrivePowerSource::DriveSlider);
        }

        double keyed = -1.0;
        QObject::connect(&tx, &TransmitModel::audioVolumeChanged, &f.model,
                         [&](double volume) { keyed = volume; });
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        QCOMPARE(tx.tuneDrivePowerSource(), DrivePowerSource::TuneSlider);
        const double drive = tx.computeAudioVolume(*f.bank()->activeProfile(), Band::Band20m,
                                                   tx.tunePowerForBand(Band::Band20m), model);
        QVERIFY2(std::abs(drive - expected) < 1e-4,
                 qPrintable(QStringLiteral("%1 against %2").arg(drive).arg(expected)));
        if (keyed >= 0.0) {
            QVERIFY2(std::abs(keyed - expected) < 1e-4,
                     qPrintable(QStringLiteral("%1 against %2").arg(keyed).arg(expected)));
        }
        s->stop();
    }

    // The operator locks the transmit slice during the run: it still goes
    // back to its frequency, and stays locked.
    void aSliceLockedDuringTheRunGoesBack()
    {
        Fixture f;
        SliceModel* slice = f.slice();
        const double before = slice->frequency();
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        s->go();
        pump();
        QVERIFY(f.model.isTune());
        slice->setLocked(true);
        s->stop();
        QTRY_COMPARE(slice->frequency(), before);
        QVERIFY(slice->locked());
    }

    // Transmit is on another slice and band when the radio is put back:
    // that band keeps its own Tune limit, and no stored limit has changed.
    void theTransmitBandInUseKeepsItsOwnTuneLimit()
    {
        Fixture f;
        TransmitModel& tx = f.model.transmitModel();
        QCOMPARE(f.model.requestPowerLimit(true, Band::Band20m, 60), QString());
        QCOMPARE(f.model.requestPowerLimit(true, Band::Band40m, 5), QString());
        QCOMPARE(f.model.requestPowerLimit(true, Band::Band15m, 33), QString());
        const int other = addSecondSlice(f);
        QVERIFY(other >= 0);
        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band40m}), QString());
        QVERIFY(f.model.txSliceArbiter()->requestHandoff(other));
        QTRY_COMPARE(tx.tunePowerLimit(), 33);
        s->stopFor(QStringLiteral("Stopped: Shack MacBook took the transmitter."));
        QVERIFY(!s->holdsTuneSettings());
        QCOMPARE(tx.tunePowerLimit(), 33);
        QCOMPARE(tx.limitTunePowerForBand(Band::Band20m), 60);
        QCOMPARE(tx.limitTunePowerForBand(Band::Band40m), 5);
        QCOMPARE(tx.limitTunePowerForBand(Band::Band15m), 33);
    }

    // The link of the device that started the run drops out, for a moment or
    // for longer: its transmit is held silent, so the missing power says
    // nothing about the PA and the drive is never raised for it.
    void aHeldRemoteTransmitEndsTheRunWithItsOwnReason_data()
    {
        QTest::addColumn<bool>("brief");
        QTest::newRow("held") << false;
        QTest::newRow("held between two meter checks") << true;
    }
    void aHeldRemoteTransmitEndsTheRunWithItsOwnReason()
    {
        QFETCH(bool, brief);
        Fixture f;
        PaGainCalibrationService* s = f.service();
        PaGainCalibrationRun::Timings timings = slowTimings();
        timings.capMs = 60;
        s->setTimingsForTest(timings);
        QCOMPARE(s->start({Band::Band20m}), QString());
        f.conn->mox.clear();
        s->go();
        QVERIFY(f.model.isTune());
        f.model.setRemoteRfHold(TxChannel::RfHold::Link, true);
        if (brief) {
            f.model.setRemoteRfHold(TxChannel::RfHold::Link, false);
        }
        QElapsedTimer waited;
        waited.start();
        while (s->run().isActive() && waited.elapsed() < 3000) {
            f.model.handlePaTelemetryForTest(0, 0, 0, 0, 0, 0);
            QTest::qWait(5);
        }
        QVERIFY(!s->run().isActive());
        QVERIFY2(s->run().message().contains(QStringLiteral("connection")),
                 qPrintable(s->run().message()));
        QTRY_VERIFY(!f.model.isTune());
        QCOMPARE(f.conn->mox.count(true), 1);
    }

    // The run judges SWR from the power as measured, as SWR protection does,
    // not from the forward power corrected by the watt meter's table.
    void swrIsWorkedOutBeforeTheMeterCorrection()
    {
        Fixture f;
        const auto rawFor = [](double watts) {
            quint16 raw = 0;
            while (raw < 4095 && scaleFwdPowerWatts(HPSDRModel::ANVELINAPRO3, raw) < watts) {
                ++raw;
            }
            return raw;
        };
        const quint16 forward = rawFor(8.0);
        const quint16 reflected = 300;
        CalibrationController& meter = f.model.calibrationControllerMutable();
        meter.setPaCalProfile(PaCalProfile::defaults(PaCalBoardClass::Anan100));
        f.model.handlePaTelemetryForTest(forward, reflected, 0, 0, 0, 0);
        const double swr = PaGainCalibrationRun::swrFrom(
            f.model.radioStatus().forwardPowerWatts(),
            f.model.radioStatus().reflectedPowerWatts());
        QVERIFY2(swr > 1.05 && swr < 2.0, qPrintable(QString::number(swr)));
        // The meter now shows twice the measured forward power.
        PaCalProfile doubled = PaCalProfile::defaults(PaCalBoardClass::Anan100);
        for (float& watts : doubled.watts) {
            watts /= 2.0f;
        }
        meter.setPaCalProfile(doubled);

        PaGainCalibrationService* s = f.service();
        QCOMPARE(s->start({Band::Band20m}), QString());
        s->go();
        pump();
        f.model.handlePaTelemetryForTest(forward, reflected, 0, 0, 0, 0);
        QTRY_VERIFY(s->run().liveForwardWatts() > 15.0);
        QVERIFY2(std::abs(s->run().liveSwr() - swr) < 0.001,
                 qPrintable(QStringLiteral("%1 against %2").arg(s->run().liveSwr()).arg(swr)));
        s->stop();
    }
};

QTEST_MAIN(TestPaGainCalibrationService)
#include "tst_pa_gain_calibration_service.moc"
