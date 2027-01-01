// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_tx_drive_after_band_change.cpp  (NereusSDR)
// =================================================================
//
// The drive after a band change on the air or while a key is released: the
// next key goes out on the new band's power, limit and PA gain, never on the
// band's that was left.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27: original implementation for NereusSDR by J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QScopeGuard>
#include <QSignalSpy>

#include "TransmitStation.h"


using namespace NereusSDR;
using namespace NereusSDR::TransmitStationTest;

class TestTxDriveAfterBandChange : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    // Tuned to another band with the key down: the drive holds while keyed,
    // as Thetis's does, and the new band's is set at the unkey.
    void aBandChangeOnTheAirTakesItsDriveAtTheUnkey()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        QVERIFY(s.key());
        s.connection.drives.clear();
        s.slice->setFrequency(k10mHz);
        pump();
        QVERIFY(s.model.moxController()->isMox());
        QVERIFY(s.connection.drives.isEmpty());
        QCOMPARE(s.model.transmitModel().power(), k20mWatts);
        QVERIFY(s.unkey());
        QVERIFY(s.settled());
        QVERIFY(s.driveIs(s.drive10m()));
        QVERIFY2(s.connection.log.lastIndexOf(QStringLiteral("drive"))
                     > s.connection.log.lastIndexOf(QStringLiteral("mox 0")),
                 qPrintable(s.sent()));
        QCOMPARE(s.model.transmitModel().power(), k10mWatts);
        QCOMPARE(s.model.transmitModel().powerForBand(Band::Band20m), k20mWatts);
        s.connection.log.clear();
        QVERIFY(s.key());
        QVERIFY(s.driveIs(s.drive10m()));
        QVERIFY(s.unkey());
    }

    // The new band's power limit comes with it.
    void theNewBandsLimitIsSetAtTheUnkeyToo()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        s.model.transmitModel().setLimitPowerForBand(Band::Band10m, 10);
        QVERIFY(s.key());
        s.slice->setFrequency(k10mHz);
        pump();
        QVERIFY(s.unkey());
        QVERIFY(s.settled());
        QVERIFY2(s.driveIs(s.driveOn(Band::Band10m, 10)),
                 qPrintable(QString::number(s.connection.drives.value(0, -1))));
    }

    // Momentary commands settle the drive immediately. Radio PTT and VOX
    // are levels, retried at receive only if they are still asserted.
    void aBriefLevelDuringReleaseDoesNotKeyLater()
    {
        for (const bool vox : {false, true}) {
            Station s;
            QVERIFY(s.slice);
            MoxController* const mox = s.model.moxController();
            mox->onModeChanged(DSPMode::USB);
            s.setPowers();
            QVERIFY(s.key());
            QVERIFY(s.releaseHalfway());
            s.slice->setFrequency(k10mHz);
            s.connection.log.clear();
            if (vox) {
                mox->onVoxActive(true);
                mox->onVoxActive(false);
            } else {
                mox->onMicPttFromRadio(true);
                mox->onMicPttFromRadio(false);
            }
            QVERIFY(!mox->isMox());
            QVERIFY(s.settled());
            pump();
            QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
            QVERIFY(s.driveIs(s.drive10m()));
        }
    }

    void aKeyDuringTheReleaseTakesTheNewBandsDrive_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<bool>("radioStillKeyed");
        for (const char* const source : {"button", "tci", "cat", "space", "device", "tune", "radio PTT", "VOX"}) {
            QTest::newRow(source) << QString::fromLatin1(source) << false;
        }
        QTest::newRow("tci, before the radio is off") << QStringLiteral("tci") << true;
    }
    void aKeyDuringTheReleaseTakesTheNewBandsDrive()
    {
        QFETCH(QString, source);
        QFETCH(bool, radioStillKeyed);
        Station s;
        QVERIFY(s.slice);
        MoxController* const mox = s.model.moxController();
        mox->onModeChanged(DSPMode::USB);
        s.model.transmitModel().setTuneDrivePowerSource(DrivePowerSource::DriveSlider);
        s.setPowers();
        QVERIFY(s.key());
        if (radioStillKeyed) {
            mox->setTimerIntervals(0, 0, 0, kReleaseMs, kReleaseMs, 0);
            s.model.setMoxFromButton(false);
            QCOMPARE(mox->state(), MoxState::TxToRxInFlight);
        } else {
            QVERIFY(s.releaseHalfway());
        }
        s.slice->setFrequency(k10mHz);
        pump();
        s.connection.log.clear();
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        KeyerIdentity device;
        device.deviceId = QByteArrayLiteral("phone");
        if (source == QLatin1String("button")) {
            s.model.setMoxFromButton(true);
        } else if (source == QLatin1String("tci")) {
            s.model.setMox(true);
        } else if (source == QLatin1String("cat")) {
            mox->onCatPtt(true);
        } else if (source == QLatin1String("space")) {
            s.model.setHoldToTalk(true);
        } else if (source == QLatin1String("device")) {
            mox->setMox(true, device);
        } else if (source == QLatin1String("radio PTT")) {
            mox->onMicPttFromRadio(true);
        } else if (source == QLatin1String("VOX")) {
            mox->onVoxActive(true);
        } else {
            s.model.setTune(true);
        }
        const bool level = source == QLatin1String("radio PTT") || source == QLatin1String("VOX");
        QCOMPARE(mox->isMox(), !level);
        QCOMPARE(rejected.size(), level ? 1 : 0);
        QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
        QVERIFY(mox->isMox());
        QVERIFY(s.at(QStringLiteral("drive")) >= 0);
        QVERIFY(s.at(QStringLiteral("drive")) < s.at(QStringLiteral("mox 1")));
        QVERIFY2(s.driveIs(s.drive10m()),
                 qPrintable(QString::number(s.connection.drives.value(0, -1))));
        QCOMPARE(s.model.transmitModel().powerForBand(Band::Band20m), k20mWatts);
        QCOMPARE(s.model.transmitModel().powerForBand(Band::Band10m), k10mWatts);
        mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
        if (source == QLatin1String("tune")) {
            s.model.setTune(false);
        } else if (source == QLatin1String("radio PTT")) {
            mox->onMicPttFromRadio(false);
        } else if (source == QLatin1String("VOX")) {
            mox->onVoxActive(false);
        } else {
            mox->setMox(false, mox->currentKeyer());
        }
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!s.model.isTune());
    }

    void aRetuneInsideTheBandIsNeverRefused()
    {
        Station s;
        QVERIFY(s.slice);
        MoxController* const mox = s.model.moxController();
        s.setPowers();
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        for (const bool held : {false, true}) {
            mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
            QVERIFY(s.key());
            QVERIFY(s.releaseHalfway());
            s.slice->setFrequency(s.slice->frequency() + 5000.0);
            pump();
            s.connection.log.clear();
            if (held) { mox->onMicPttFromRadio(true); } else { s.model.setMoxFromButton(true); }
            QVERIFY(mox->isMox());
            QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
            mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
            if (held) { mox->onMicPttFromRadio(false); } else { s.model.setMoxFromButton(false); }
            QTRY_COMPARE(mox->state(), MoxState::Rx);
        }
        QCOMPARE(rejected.size(), 0);
        QVERIFY(s.connection.drives.isEmpty() || s.driveIs(s.drive20m()));
    }

    // The radio's own keyer sends without asking, so it is off until then.
    void theKeyerWaitsForTheNewBandsDrive()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        s.slice->setDspMode(DSPMode::CWU);
        pump();
        QVERIFY(s.keyerOn());
        QVERIFY(s.key());
        QVERIFY(s.releaseHalfway());
        s.slice->setFrequency(14060000.0);
        pump();
        QVERIFY(s.keyerOn());
        s.connection.log.clear();
        s.slice->setFrequency(28050000.0);
        pump();
        QVERIFY(!s.keyerOn());
        QVERIFY(s.at(QStringLiteral("keyer 0")) < s.at(QStringLiteral("freq 28050000")));
        QVERIFY(s.settled());
        QVERIFY(s.keyerOn());
        QVERIFY(s.driveIs(s.drive10m()));
        QVERIFY(s.at(QStringLiteral("drive")) < s.at(QStringLiteral("keyer 1")));
    }
};

QTEST_MAIN(TestTxDriveAfterBandChange)
#include "tst_tx_drive_after_band_change.moc"
