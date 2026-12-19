// no-port-check: test file. Verifies NereusSDR's PA voltage/current display
// smoothing (PaReadingSmoother) and its integration in RadioModel.
#include <QtTest/QtTest>
#include <QSignalSpy>

#include "core/AppSettings.h"
#include "core/CalibrationController.h"
#include "core/ConnectionState.h"
#include "core/HpsdrModel.h"
#include "core/PaReadingSmoother.h"
#include "core/PaTelemetryScaling.h"
#include "models/RadioModel.h"

using namespace NereusSDR;

class TstPaReadingSmoother : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { AppSettings::instance().clear(); }
    void init()         { AppSettings::instance().clear(); }

    void firstSampleExactAndTimeWeightedResponse()
    {
        PaReadingSmoother s;
        constexpr qint64 kMs = 1000LL * 1000;
        const qint64 t0 = 1000 * kMs;

        QVERIFY(!s.initialized());
        QCOMPARE(s.smooth(10.0, t0), 10.0);
        QVERIFY(s.initialized());

        // One time constant (250 ms): 1 - 1/e of the step.
        const double afterTau = s.smooth(20.0, t0 + 250 * kMs);
        const double expected = 10.0 + (1.0 - std::exp(-1.0)) * 10.0;
        QVERIFY2(qAbs(afterTau - expected) < 1e-9,
                 qPrintable(QString::number(afterTau, 'f', 9)));

        // A steady input reads true (no bias).
        const double atTau = afterTau;
        const double steady = s.smooth(20.0, t0 + 500 * kMs);
        QVERIFY(steady > atTau);
        const double settled = s.smooth(20.0, t0 + 10000 * kMs);
        QVERIFY2(qAbs(settled - 20.0) < 1e-9,
                 qPrintable(QString::number(settled, 'f', 9)));
    }

    void sparseFramesSnapAndResetIsInstant()
    {
        PaReadingSmoother s;
        constexpr qint64 kMs = 1000LL * 1000;
        const qint64 t0 = 1000 * kMs;
        s.smooth(10.0, t0);
        s.smooth(20.0, t0 + 10 * kMs);

        // A gap longer than 50 ms has no dense stream to average (RX frames
        // are ~200 ms apart): snap so unkey never leaves a stale keyed value.
        QCOMPARE(s.smooth(3.0, t0 + 10 * kMs + 51 * kMs), 3.0);
        QCOMPARE(s.smooth(7.0, t0 + 10 * kMs + 102 * kMs), 7.0);

        s.reset();
        QVERIFY(!s.initialized());
        QCOMPARE(s.smooth(42.0, 1 * kMs), 42.0);
    }

    void radioModelSmoothsVoltsAndCurrentButSnapsOnGaps()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Saturn);
        model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
        model.setConnectionStateForTest(ConnectionState::Connected);
        auto& cal = model.calibrationControllerMutable();
        cal.setPaCurrentSensitivity(100.0);
        cal.setPaCurrentOffset(330.0);

        constexpr qint64 kMs = 1000LL * 1000;
        const qint64 t0 = 1000 * kMs;
        model.setPaTelemetryNowNsForTest(t0);
        model.handlePaTelemetryForTest(0, 0, 0, 558, 1000, 0);

        const double v0 = convertToVolts(558.0);
        const double a0 = convertToAmps(HPSDRModel::ANAN_G2, 1000.0, 330.0, 100.0);
        RadioModel::PaReadings readings = model.paReadings();
        QVERIFY(readings.paVolts && readings.paCurrentAmps);
        QVERIFY2(qAbs(*readings.paVolts - v0) < 1e-6,
                 qPrintable(QString::number(*readings.paVolts, 'f', 6)));
        QVERIFY2(qAbs(*readings.paCurrentAmps - a0) < 1e-6,
                 qPrintable(QString::number(*readings.paCurrentAmps, 'f', 6)));

        // Dense keyed stream: 1 ms later the display moves toward the new
        // sample by the EMA weight instead of jumping.
        QSignalSpy changed(&model, &RadioModel::paReadingsChanged);
        model.setPaTelemetryNowNsForTest(t0 + 1 * kMs);
        model.handlePaTelemetryForTest(0, 0, 0, 600, 1200, 0);
        const double alpha = 1.0 - std::exp(-1.0 / 250.0);
        const double v1Raw = convertToVolts(600.0);
        const double a1Raw = convertToAmps(HPSDRModel::ANAN_G2, 1200.0, 330.0, 100.0);
        const double v1 = v0 + alpha * (v1Raw - v0);
        const double a1 = a0 + alpha * (a1Raw - a0);
        readings = model.paReadings();
        QVERIFY(readings.paVolts && readings.paCurrentAmps);
        QVERIFY2(qAbs(*readings.paVolts - v1) < 1e-6,
                 qPrintable(QString::number(*readings.paVolts, 'f', 6)));
        QVERIFY2(qAbs(*readings.paCurrentAmps - a1) < 1e-6,
                 qPrintable(QString::number(*readings.paCurrentAmps, 'f', 6)));
        QVERIFY(changed.count() >= 1);
        changed.clear();

        // Sparse RX-style frame after a gap: true value immediately.
        model.setPaTelemetryNowNsForTest(t0 + 62 * kMs);
        model.handlePaTelemetryForTest(0, 0, 0, 540, 800, 0);
        readings = model.paReadings();
        QVERIFY(readings.paVolts && readings.paCurrentAmps);
        QVERIFY2(qAbs(*readings.paVolts - convertToVolts(540.0)) < 1e-6,
                 qPrintable(QString::number(*readings.paVolts, 'f', 6)));
        QVERIFY2(qAbs(*readings.paCurrentAmps
                      - convertToAmps(HPSDRModel::ANAN_G2, 800.0, 330.0, 100.0)) < 1e-6,
                 qPrintable(QString::number(*readings.paCurrentAmps, 'f', 6)));

        // Calibration edits reset the current EMA: next sample is exact.
        cal.setPaCurrentSensitivity(50.0);
        model.setPaTelemetryNowNsForTest(t0 + 63 * kMs);
        model.handlePaTelemetryForTest(0, 0, 0, 540, 800, 0);
        readings = model.paReadings();
        QVERIFY(readings.paCurrentAmps);
        const double calibrated = convertToAmps(HPSDRModel::ANAN_G2, 800.0, 330.0, 50.0);
        QVERIFY2(qAbs(*readings.paCurrentAmps - calibrated) < 1e-6,
                 qPrintable(QString::number(*readings.paCurrentAmps, 'f', 6)));
    }

    void voltageOnlyChangeAnnouncesPaReadingsChanged()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Saturn);
        model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
        model.setConnectionStateForTest(ConnectionState::Connected);
        auto& cal = model.calibrationControllerMutable();
        cal.setPaCurrentSensitivity(100.0);
        cal.setPaCurrentOffset(330.0);

        constexpr qint64 kMs = 1000LL * 1000;
        const qint64 t0 = 1000 * kMs;
        model.setPaTelemetryNowNsForTest(t0);
        model.handlePaTelemetryForTest(0, 0, 0, 558, 0, 0);
        QVERIFY(model.paReadings().paCurrentAmps);
        QCOMPARE(*model.paReadings().paCurrentAmps, 0.0);

        QSignalSpy changed(&model, &RadioModel::paReadingsChanged);
        model.setPaTelemetryNowNsForTest(t0 + 1 * kMs);
        model.handlePaTelemetryForTest(0, 0, 0, 600, 0, 0);
        QVERIFY(model.paReadings().paVolts);
        QVERIFY(*model.paReadings().paVolts > convertToVolts(558.0));
        QCOMPARE(*model.paReadings().paCurrentAmps, 0.0);
        QVERIFY(changed.count() >= 1);
    }
};

QTEST_GUILESS_MAIN(TstPaReadingSmoother)
#include "tst_pa_reading_smoother.moc"
