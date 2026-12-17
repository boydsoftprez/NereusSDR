// no-port-check: test file. Verifies RadioModel's home-built (DIY) voltage
// and current sensors; the conversions are Thetis's convertToVolts /
// convertToAmps (PaTelemetryScaling), cited there.
// =================================================================
// tests/tst_diy_pa_sensors.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-06: Created for the rework of PR 840 (DIY voltage and current
//               calibration, by DH1KLM). J.J. Boyd (KG4VCF), AI-assisted
//               via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>
#include <QSignalSpy>

#include "core/AppSettings.h"
#include "core/CalibrationController.h"
#include "core/ConnectionState.h"
#include "core/HpsdrModel.h"
#include "core/PaTelemetryScaling.h"
#include "core/RadioDiscovery.h"
#include "models/RadioModel.h"

using namespace NereusSDR;

namespace {

const QString kMac = QStringLiteral("00:1C:C0:A2:D1:40");

void connectAs(RadioModel& model, HPSDRHW board,
               HPSDRModel overrideModel = HPSDRModel::FIRST)
{
    model.setBoardForTest(board);
    RadioInfo info;
    info.macAddress = kMac;
    info.boardType = board;
    info.modelOverride = overrideModel;
    model.setLastRadioInfoForTest(info);
    model.setConnectionStateForTest(ConnectionState::Connected);
    model.calibrationControllerMutable().setMacAddress(kMac);
}

// A 3.3 V ADC with an 11:1 divider; a 100 mV/A current sensor with a
// 330 mV offset (Volts/Amps Calibration's Sensitivity and Offset).
void calibrate(CalibrationController& cal)
{
    cal.setDiyAdcReferenceVolts(3.3);
    cal.setDiyVoltageDivider(11.0);
    cal.setPaCurrentSensitivity(100.0);
    cal.setPaCurrentOffset(330.0);
}

} // namespace

class TstDiyPaSensors : public QObject {
    Q_OBJECT

private slots:
    void init()    { AppSettings::instance().clearHardwareValues(kMac); }
    void cleanup() { AppSettings::instance().clearHardwareValues(kMac); }

    // A Hermes has no PA sensing of its own: with DIY on, user ADC0 and
    // user ADC1 become volts and amps with the operator's calibration, and
    // the System tile's amps (paRowAmps) appear; off, they go.
    void hermesConvertsTheUserReadingsWithTheOperatorsCalibration()
    {
        RadioModel model;
        connectAs(model, HPSDRHW::Hermes, HPSDRModel::HERMES);
        QVERIFY(model.diySensorsUnavailableReason().isEmpty());
        CalibrationController& cal = model.calibrationControllerMutable();
        calibrate(cal);
        model.handlePaTelemetryForTest(0, 0, 0, /*userAdc0Raw*/ 2048,
                                       /*userAdc1Raw*/ 1241, 0);
        QVERIFY(!model.diySensorsActive());
        QVERIFY(!model.paRowAmps());
        QVERIFY(!model.paReadings().paCurrentAmps);

        QSignalSpy spy(&model, &RadioModel::paReadingsChanged);
        cal.setDiySensorsEnabled(true);
        QVERIFY(spy.count() >= 1);
        QVERIFY(model.diySensorsActive());
        const RadioModel::PaReadings r = model.paReadings();
        QVERIFY(r.paVolts && r.paCurrentAmps);
        // 2048 / 4095 * 3.3 * 11 = 18.1544 V; (1241 * 3300 / 4095 - 330) / 100 = 6.7007 A
        QVERIFY2(qAbs(*r.paVolts - 18.1544) < 1e-3, qPrintable(QString::number(*r.paVolts)));
        QVERIFY2(qAbs(*r.paCurrentAmps - 6.7007) < 1e-3,
                 qPrintable(QString::number(*r.paCurrentAmps)));
        QCOMPARE(*r.paVolts, convertToVolts(2048.0, 3.3, 11.0));
        QCOMPARE(*r.paCurrentAmps, convertToAmps(HPSDRModel::HERMES, 1241.0, 330.0, 100.0, 3300.0));
        QCOMPARE(model.paRowAmps(), r.paCurrentAmps);

        // A new reading is announced while DIY is on.
        spy.clear();
        model.handlePaTelemetryForTest(0, 0, 0, 2100, 1300, 0);
        QVERIFY(spy.count() >= 1);

        cal.setDiySensorsEnabled(false);
        QVERIFY(!model.paRowAmps());
        QVERIFY(!model.paReadings().paCurrentAmps);
    }

    void discoveredHermesIgnoresSavedDiyEnable()
    {
        RadioModel model;
        connectAs(model, HPSDRHW::Hermes);
        model.calibrationControllerMutable().setDiySensorsEnabled(true);
        model.handlePaTelemetryForTest(0, 0, 0, 2048, 1241, 0);
        QVERIFY(!model.diySensorSectionVisible());
        QVERIFY(!model.diySensorsActive());
        QVERIFY(!model.paReadings().paVolts);
        QVERIFY(!model.paReadings().paCurrentAmps);
    }

    void nativeCurrentBoardsShowAmpsWithDiyDisabled()
    {
        for (const HPSDRHW board : {HPSDRHW::OrionMKII, HPSDRHW::Saturn}) {
            RadioModel model;
            connectAs(model, board);
            QVERIFY(model.boardCapabilities().hasPaAmpsTelemetry);
            CalibrationController& cal = model.calibrationControllerMutable();
            calibrate(cal);
            cal.setDiySensorsEnabled(true);
            QCOMPARE(model.diySensorsUnavailableReason(),
                     QStringLiteral("This radio measures its own PA voltage and current."));
            QVERIFY(!model.diySensorsActive());
            model.handlePaTelemetryForTest(0, 0, 0, 2048, 1241, 0);
            const RadioModel::PaReadings r = model.paReadings();
            QVERIFY(r.paCurrentAmps);
            // The native current, with Thetis's 5000 mV reference.
            QCOMPARE(*r.paCurrentAmps, model.radioStatus().paCurrentAmps());
            QCOMPARE(*r.paCurrentAmps,
                     convertToAmps(model.hardwareProfile().model, 1241.0, 330.0, 100.0));
            QCOMPARE(model.paRowAmps(), r.paCurrentAmps);
        }
    }

    void hermesLite2AndNoRadioGiveTheirReasons()
    {
        RadioModel hl2;
        connectAs(hl2, HPSDRHW::HermesLite);
        hl2.calibrationControllerMutable().setDiySensorsEnabled(true);
        QCOMPARE(hl2.diySensorsUnavailableReason(),
                 QStringLiteral("The Hermes Lite 2 already uses its first sensor input for its "
                                "own PA current."));
        QVERIFY(!hl2.diySensorsActive());
        hl2.handlePaTelemetryForTest(0, 0, 942, 1000, 3000, 0);
        QVERIFY(!hl2.paRowAmps());

        RadioModel idle;
        idle.setBoardForTest(HPSDRHW::Hermes);
        idle.calibrationControllerMutable().setDiySensorsEnabled(true);
        QCOMPARE(idle.diySensorsUnavailableReason(),
                 QStringLiteral("Connect a radio to use home-built voltage and current sensors."));
        QVERIFY(!idle.diySensorsActive());
    }

    // A remote window's DIY edit lands in the Core's settings; the Core
    // applies it at once (not held for the air) through its controller.
    void theCoreAppliesAWindowsDiyChangeAtOnce()
    {
        RadioModel core;
        connectAs(core, HPSDRHW::Hermes, HPSDRModel::HERMES);
        QStringList reloads;
        core.setHardwareApplyObserverForTest([&reloads](const QString& name) { reloads << name; });
        const QString key = QStringLiteral("hardware/%1/cal/DiySensors").arg(kMac);
        AppSettings::instance().setValue(key, QStringLiteral("True"));
        core.scheduleRemoteHardwareApply(key);
        QTRY_COMPARE(reloads, QStringList{QStringLiteral("diy")});
        QVERIFY(core.calibrationController().diySensorsEnabled());
        QVERIFY(core.diySensorsActive());
    }
};

QTEST_MAIN(TstDiyPaSensors)
#include "tst_diy_pa_sensors.moc"
