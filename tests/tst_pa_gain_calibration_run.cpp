// no-port-check: test-only. Thetis file names appear only in source-cite
// comments that document which upstream line each assertion verifies.
// No Thetis logic is ported here; this file is NereusSDR-original.
//
// =================================================================
// PaGainCalibrationRun against a fake PA (FakePaGainCalibrationHost.h).
// The procedure follows Thetis CalibratePAGain (console.cs:10241-10400
// [v2.10.3.15]) with operator prompts, a sweep from low to high power and
// its own safety stops. Timings are a few milliseconds, so a run finishes in a few
// event loop turns. The fake checks the run's decisions; real telemetry
// timing is checked on the bench.
// =================================================================

#include <QRegularExpression>
#include <QtTest/QtTest>

#include <algorithm>
#include <array>
#include <cmath>

#include "FakePaGainCalibrationHost.h"
#include "core/PaGainCalibrationRun.h"
#include "models/Band.h"

using namespace NereusSDR;
using namespace NereusSDR::PaGainCalTest;

using State = PaGainCalibrationRun::State;
using Status = PaGainCalibrationRun::BandStatus;
using Outcome = PaGainCalibrationHost::CopyOutcome;

namespace {

constexpr int kWait = 5000;

PaGainCalibrationRun::Timings fastTimings()
{
    PaGainCalibrationRun::Timings t;
    t.pollMs = 1;
    t.capMs = 40;
    t.pauseMs = 0;
    t.agreement = 0.02;
    return t;
}

int bi(Band b)
{
    return int(b);
}

bool waitState(PaGainCalibrationRun& run, State s)
{
    QElapsedTimer timer;
    timer.start();
    while (run.state() != s && timer.elapsed() < kWait) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
    return run.state() == s;
}

bool waitPrompt(PaGainCalibrationRun& run, State s, Band band)
{
    QElapsedTimer timer;
    timer.start();
    while (!(run.state() == s && run.currentBand() == band) && timer.elapsed() < kWait) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
    }
    return run.state() == s && run.currentBand() == band;
}

// Go at both prompts of a one-band run, until it is done.
bool runOneBand(PaGainCalibrationRun& run, Band band)
{
    run.setTimings(fastTimings());
    if (!run.start({band}).isEmpty()) {
        return false;
    }
    run.go();
    if (!waitState(run, State::AwaitFull)) {
        return false;
    }
    run.go();
    return waitState(run, State::Done);
}

// The steps must never ask for less drive at a higher power, and each must
// give its power on the fake PA.
void verifySteps(const FakePaHost& h, Band band)
{
    double lastDrive = -1000.0;
    const int full = int(h.maxPower[bi(band)]);
    for (int watts = 10; watts <= full; watts += 10) {
        const double out = h.uncapped(band, watts);
        QVERIFY2(std::abs(out - watts) <= PaGainCalibrationRun::tolerance(watts) + 0.05,
                 qPrintable(QStringLiteral("%1 W step gives %2 W").arg(watts).arg(out)));
        const double drive = h.driveDbm(band, watts);
        QVERIFY2(drive > lastDrive,
                 qPrintable(QStringLiteral("%1 W step has less drive").arg(watts)));
        lastDrive = drive;
    }
}

// The PA of one bench Anvelina PRO III 100 W: `base` is the gain that gave
// 100 W and `oneShot` the 10 .. 90 W adjusts an earlier calibration wrote
// after one reading at that gain. Each adjust is target minus reading in dB,
// so it gives back the reading at that drive.
QVector<std::pair<double, double>> benchCurve(double base, const std::array<double, 9>& oneShot)
{
    QVector<std::pair<double, double>> points;
    for (int k = 0; k < 9; ++k) {
        const double commanded = PaGainCalibrationRun::wattsToDbm((k + 1) * 10);
        points.append({commanded - base, commanded - oneShot[size_t(k)]});
    }
    points.append({50.0 - base, 50.0});
    return points;
}

} // namespace

class TestPaGainCalibrationRun : public QObject {
    Q_OBJECT

private slots:
    void bandFrequencies()
    {
        // Thetis band_freqs (console.cs:10281 [v2.10.3.15]).
        QCOMPARE(PaGainCalibrationRun::bandFrequencyHz(Band::Band160m), 1850000.0);
        QCOMPARE(PaGainCalibrationRun::bandFrequencyHz(Band::Band60m), 5371500.0);
        QCOMPARE(PaGainCalibrationRun::bandFrequencyHz(Band::Band40m), 7150000.0);
        QCOMPARE(PaGainCalibrationRun::bandFrequencyHz(Band::Band6m), 50400000.0);
        QCOMPARE(PaGainCalibrationRun::bandFrequencyHz(Band::GEN), 0.0);
    }

    void toleranceIsMinOfTwoWattsAndFivePercent()
    {
        QCOMPARE(PaGainCalibrationRun::tolerance(100.0), 2.0);
        QCOMPARE(PaGainCalibrationRun::tolerance(75.0), 2.0);
        QCOMPARE(PaGainCalibrationRun::tolerance(20.0), 1.0);
    }

    void powerLimitRisesWithTheStep()
    {
        QCOMPARE(PaGainCalibrationRun::powerLimit(10.0, 100.0), 50.0);
        QCOMPARE(PaGainCalibrationRun::powerLimit(50.0, 100.0), 90.0);
        QCOMPARE(PaGainCalibrationRun::powerLimit(90.0, 100.0), 1.1 * 100.0);
        QCOMPARE(PaGainCalibrationRun::powerLimit(100.0, 100.0), 1.1 * 100.0);
    }

    void startWaitsAtFirstPromptAndKeysNothing()
    {
        FakePaHost h;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        QCOMPARE(run.start({Band::Band160m, Band::Band20m}), QString());
        QCoreApplication::processEvents();
        QCOMPARE(run.state(), State::AwaitSteps);
        QCOMPARE(run.currentBand(), Band::Band160m);
        QCOMPARE(run.targetWatts(), 10);
        QCOMPARE(h.keyCount, 0);
        QCOMPARE(h.calls, QStringList{QStringLiteral("prepare")});
    }

    void startRefusals()
    {
        FakePaHost h;
        PaGainCalibrationRun run(&h);
        QVERIFY(!run.start({}).isEmpty());
        QVERIFY(!run.start({Band::GEN}).isEmpty());
        h.live = false;
        QVERIFY(!run.start({Band::Band20m}).isEmpty());
        h.live = true;
        h.prepareRefusal = QStringLiteral("Transmit is not allowed.");
        QCOMPARE(run.start({Band::Band20m}), QStringLiteral("Transmit is not allowed."));
        QCOMPARE(run.state(), State::Idle);
    }

    // The first carrier has the drive of 10 W at 49.0 dB (Thetis
    // SetBypassGain(b, 49.0f), console.cs:10291 [v2.10.3.15], which keys
    // Max Power with it), whatever the source's gain and adjusts.
    void firstCarrierIsTheTenWattStepAtFortyNineDb()
    {
        FakePaHost h;
        h.gain[bi(Band::Band20m)] = 45.0f;
        h.adjustCells[bi(Band::Band20m)].fill(9.0f);
        h.frozenSample = true;
        PaGainCalibrationRun::Timings t = fastTimings();
        t.capMs = 100000;
        PaGainCalibrationRun run(&h);
        run.setTimings(t);
        run.start({Band::Band20m});
        QCOMPARE(run.results().at(0).gainBefore, 45.0f);
        run.go();
        QCOMPARE(run.state(), State::StepsKeying);
        QCOMPARE(h.gain[bi(Band::Band20m)], 59.0f);
        QCOMPARE(h.tuneWatts, 100);
        for (float cell : h.adjustCells[bi(Band::Band20m)]) {
            QCOMPARE(cell, 0.0f);
        }
        QVERIFY(std::abs(h.output() - 10.0) < 0.01);
    }

    void sweepRisesFromTenWattsToMaxPower()
    {
        FakePaHost h;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        QCOMPARE(run.start({Band::Band20m}), QString());
        run.go();
        QVERIFY(waitState(run, State::AwaitFull));
        QVERIFY(!h.keyed);
        QCOMPARE(run.targetWatts(), 100);
        // Full power is not keyed before the second Go.
        QVERIFY2(h.maxForward < 92.0, qPrintable(QString::number(h.maxForward)));
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY(std::is_sorted(h.keyPeaks.begin(), h.keyPeaks.end()));
        QVERIFY(h.keyPeaks.front() < 11.0);
        QVERIFY(h.maxForward <= 102.0);

        const auto& r = run.results().at(0);
        QCOMPARE(r.status, Status::Complete);
        QVERIFY(std::abs(r.fullDriveWatts - 100.0) <= 2.0);
        QCOMPARE(r.gainBefore, 49.0f);
        QCOMPARE(r.gainAfter, h.gain[bi(Band::Band20m)]);
        QVERIFY(std::abs(r.gainAfter - 49.0f) < 0.1f);
        verifySteps(h, Band::Band20m);
        QVERIFY(h.restored);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Keep));
        QVERIFY(!h.keyed);
    }

    void highGainPaStaysWithinMaxPower_data()
    {
        QTest::addColumn<double>("trueGain");
        QTest::addColumn<double>("slope");
        // Full power first keyed 141 W on the first of these, 251 W on the
        // second and 398 W on the third.
        QTest::newRow("50.5 dB") << 50.5 << 1.0;
        QTest::newRow("53 dB") << 53.0 << 1.0;
        QTest::newRow("55 dB") << 55.0 << 1.0;
        QTest::newRow("50.5 dB, 1.74 dB per dB") << 50.5 << 1.74;
        QTest::newRow("53 dB, 3 dB per dB") << 53.0 << 3.0;
        QTest::newRow("46 dB, 1.74 dB per dB") << 46.0 << 1.74;
        QTest::newRow("41 dB") << 41.0 << 1.0;
    }
    void highGainPaStaysWithinMaxPower()
    {
        QFETCH(double, trueGain);
        QFETCH(double, slope);
        FakePaHost h;
        h.trueGain[bi(Band::Band20m)] = trueGain;
        h.slope[bi(Band::Band20m)] = slope;
        PaGainCalibrationRun run(&h);
        QVERIFY2(runOneBand(run, Band::Band20m), qPrintable(run.message()));
        QCOMPARE(run.results().at(0).status, Status::Complete);
        QVERIFY2(h.maxForward <= 102.0, qPrintable(QString::number(h.maxForward)));
        QVERIFY(h.keyPeaks.front() <= 50.0);
        QVERIFY(std::abs(h.gain[bi(Band::Band20m)] - trueGain) < 0.15);
        verifySteps(h, Band::Band20m);
    }

    void benchPaIsCalibrated_data()
    {
        QTest::addColumn<double>("base");
        QTest::addColumn<QVector<double>>("oneShot");
        QTest::newRow("160 m") << 46.3 << QVector<double>{4.0, 1.5, 0.2, -0.5, -0.6, -0.6, -0.6, -0.3, -0.3};
        QTest::newRow("20 m") << 47.6 << QVector<double>{13.0, 7.1, 4.3, 2.6, 1.3, 0.8, 0.3, -0.1, -0.1};
        QTest::newRow("17 m") << 47.1 << QVector<double>{14.7, 8.8, 5.2, 2.9, 1.9, 1.1, 0.2, 0.0, -0.1};
        QTest::newRow("15 m") << 44.7 << QVector<double>{10.5, 4.1, 1.2, -0.7, -0.9, -0.8, -0.6, -0.4, -0.1};
        QTest::newRow("10 m") << 44.4 << QVector<double>{5.0, 3.1, 2.2, 1.5, 1.1, 0.7, 0.4, 0.2, 0.1};
    }
    void benchPaIsCalibrated()
    {
        QFETCH(double, base);
        QFETCH(QVector<double>, oneShot);
        std::array<double, 9> cells{};
        std::copy(oneShot.begin(), oneShot.end(), cells.begin());
        FakePaHost h;
        h.curve[bi(Band::Band20m)] = benchCurve(base, cells);
        PaGainCalibrationRun run(&h);
        QVERIFY2(runOneBand(run, Band::Band20m), qPrintable(run.message()));
        QCOMPARE(run.results().at(0).status, Status::Complete);
        QVERIFY2(h.maxForward <= 102.0, qPrintable(QString::number(h.maxForward)));
        QVERIFY(std::abs(h.gain[bi(Band::Band20m)] - base) < 0.4);
        for (float cell : h.adjustCells[bi(Band::Band20m)]) {
            QVERIFY(std::abs(cell) < 6.0f);
        }
        verifySteps(h, Band::Band20m);
    }

    void gainFloorEndsTheBandWithTheWattsReached()
    {
        // Thetis console.cs:10339-10346 [v2.10.3.15] computes the clamped
        // gain and writes the old one; the run writes 38.8 dB.
        FakePaHost h;
        h.trueGain[bi(Band::Band20m)] = 37.0;  // 66 W at 38.8 dB
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        const auto& r = run.results().at(0);
        QCOMPARE(r.status, Status::HeadroomReached);
        QCOMPARE(h.gain[bi(Band::Band20m)], 38.8f);
        QVERIFY(std::abs(r.fullDriveWatts - 66.1) < 0.1);
        QVERIFY(std::abs(h.uncapped(Band::Band20m, 50) - 50.0) <= 2.0);
    }

    void headroomBelowTheLastStepRecordsWattsReached()
    {
        // Full drive gives 85 W, less than the 90 W step.
        FakePaHost h;
        h.ceiling[bi(Band::Band10m)] = 85.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band10m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        const auto& r = run.results().at(0);
        QCOMPARE(r.status, Status::HeadroomReached);
        QCOMPARE(r.fullDriveWatts, 85.0);
        QCOMPARE(h.adjustCells[bi(Band::Band10m)][8], 0.0f);
        QVERIFY(std::abs(h.uncapped(Band::Band10m, 40) - 40.0) <= 2.0);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Keep));
    }

    void headroomAtFullPowerRecordsWattsReached()
    {
        FakePaHost h;
        h.ceiling[bi(Band::Band10m)] = 95.0;
        PaGainCalibrationRun run(&h);
        QVERIFY(runOneBand(run, Band::Band10m));
        QCOMPARE(run.results().at(0).status, Status::HeadroomReached);
        QCOMPARE(run.results().at(0).fullDriveWatts, 95.0);
    }

    void readingLimitMovesOnAndIsReported()
    {
        // The 10 W step reads 11.5 W and 8.5 W in turn, two samples each.
        FakePaHost h;
        for (int i = 0; i < PaGainCalibrationRun::kMaxReadings; ++i) {
            h.script.insert(h.script.end(), 2, (i % 2) ? 8.5 : 11.5);
        }
        PaGainCalibrationRun run(&h);
        QVERIFY2(runOneBand(run, Band::Band20m), qPrintable(run.message()));
        QCOMPARE(run.results().at(0).status, Status::OutsideTolerance);
        QVERIFY(std::abs(h.uncapped(Band::Band20m, 100) - 100.0) <= 2.0);
        QVERIFY(std::abs(h.uncapped(Band::Band20m, 20) - 20.0) <= 1.05);
    }

    // Bench case, 60 m: at the 80 W step the meter read 82.3 W, then 0.02 W
    // with TUNE still keyed, and the drive was raised by 3 dB.
    void dropoutWhileKeyedStops()
    {
        FakePaHost h;
        h.dropAtWatts = 75.0;
        h.meterRest = 0.02;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY2(run.message().contains(QStringLiteral("to 0.0 W while keyed")),
                 qPrintable(run.message()));
        // Nothing was keyed after the dropout, with more drive or without.
        QCOMPARE(h.keyPeaks.back(), h.maxActual);
        QVERIFY2(h.maxActual < 83.0, qPrintable(QString::number(h.maxActual)));
        QVERIFY(!h.keyed);
        QCOMPARE(h.gain[bi(Band::Band20m)], 49.0f);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Delete));
    }

    void powerGoneAtTheNextKeyStops()
    {
        // Two good samples end the 10 W reading, then the output is gone.
        FakePaHost h;
        h.script = {10.0, 10.0};
        h.meterThreshold = 5000.0;
        h.meterRest = 0.02;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY2(run.message().contains(QStringLiteral("no forward power")),
                 qPrintable(run.message()));
        QCOMPARE(h.keyCount, 2);
    }

    void readingFarBelowTheLastOneStops()
    {
        FakePaHost h;
        h.script = {10.0, 10.0, 4.0, 4.0};
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY2(run.message().contains(QStringLiteral("between two readings")),
                 qPrintable(run.message()));
        QCOMPARE(h.keyCount, 2);
    }

    void restingMeterIsNoPower()
    {
        // A meter that rests at 0.02 W is silent: two raises, then a stop.
        FakePaHost h;
        h.meterThreshold = 5000.0;
        h.meterRest = 0.02;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY2(run.message().contains(QStringLiteral("no forward power")),
                 qPrintable(run.message()));
        QCOMPARE(h.keyCount, 1 + PaGainCalibrationRun::kMaxSilentRaises);
        QVERIFY2(h.maxActual < 41.0, qPrintable(QString::number(h.maxActual)));
    }

    void stuckMeterDoesNotRaiseTheDrive()
    {
        FakePaHost h;
        h.script.assign(4000, 5.0);
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY2(run.message().contains(QStringLiteral("Check the power meter")),
                 qPrintable(run.message()));
        QVERIFY2(h.maxActual < 25.0, qPrintable(QString::number(h.maxActual)));
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Delete));
    }

    void saturatedPaIsHeadroom()
    {
        // Flat at 80 W although the drive can still rise.
        FakePaHost h;
        h.curve[bi(Band::Band20m)] = {{-9.0, 40.0}, {0.0, 49.03}, {20.0, 49.04}};
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QCOMPARE(run.results().at(0).status, Status::HeadroomReached);
        QVERIFY(std::abs(run.results().at(0).fullDriveWatts - 80.0) < 1.0);
    }

    void staleCellsAreReplaced()
    {
        // Bench case: a +11.5 dB cell left at the 10 W step keyed 140.8 W.
        FakePaHost h;
        h.adjustCells[bi(Band::Band20m)][0] = 11.5f;
        h.adjustCells[bi(Band::Band20m)][3] = -4.0f;
        PaGainCalibrationRun run(&h);
        QVERIFY(runOneBand(run, Band::Band20m));
        QVERIFY(h.maxForward <= 102.0);
        QCOMPARE(run.results().at(0).status, Status::Complete);
        verifySteps(h, Band::Band20m);
    }

    void stepsStopBelowMaxPower()
    {
        FakePaHost h;  // 6 m Max Power is 75 W
        const int b = bi(Band::Band6m);
        h.slope[b] = 1.5;
        h.adjustCells[b][7] = 5.0f;
        h.adjustCells[b][8] = 5.0f;
        PaGainCalibrationRun run(&h);
        QVERIFY(runOneBand(run, Band::Band6m));
        QCOMPARE(run.results().at(0).status, Status::Complete);
        QVERIFY(h.maxForward <= 77.0);
        QCOMPARE(h.tuneWatts, 75);
        QCOMPARE(h.adjustCells[b][7], 0.0f);
        QCOMPARE(h.adjustCells[b][8], 0.0f);
        verifySteps(h, Band::Band6m);
        // 75 W lies between two cells, so half the 70 W cell applies there.
        QVERIFY(std::abs(h.uncapped(Band::Band6m, 75) - 75.0) <= 3.0);
    }

    void lowPowerBandHasOnlyTheFullPowerStep()
    {
        FakePaHost h;
        h.maxPower[bi(Band::Band20m)] = 10.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        QCOMPARE(run.state(), State::AwaitFull);
        run.go();
        QVERIFY(waitState(run, State::Done));
        QCOMPARE(h.keyCount, 1);
        QCOMPARE(h.gain[bi(Band::Band20m)], 49.0f);
        QCOMPARE(run.results().at(0).status, Status::Complete);
    }

    void stableReadingNeedsTwoAgreeingSamples()
    {
        {
            FakePaHost h;
            h.maxPower[bi(Band::Band20m)] = 10.0;
            h.script = {0.0, 0.0, 10.0, 10.15};
            PaGainCalibrationRun run(&h);
            run.setTimings(fastTimings());
            run.start({Band::Band20m});
            run.go();
            QVERIFY(waitState(run, State::Done));
            QCOMPARE(run.results().at(0).fullDriveWatts, 10.15);
        }
        {
            // 10.0 then 10.6 disagree; the model's 10 W samples then agree.
            FakePaHost h;
            h.maxPower[bi(Band::Band20m)] = 10.0;
            h.script = {10.0, 10.6};
            PaGainCalibrationRun run(&h);
            run.setTimings(fastTimings());
            run.start({Band::Band20m});
            run.go();
            QVERIFY(waitState(run, State::Done));
            QVERIFY(std::abs(run.results().at(0).fullDriveWatts - 10.0) < 0.001);
        }
    }

    // Below a few watts one ADC count is more than 2 %.
    void smallReadingsAgreeWithinATenthOfAWatt()
    {
        FakePaHost h;
        h.script = {0.30, 0.38};
        PaGainCalibrationRun::Timings t = fastTimings();
        t.pauseMs = 100000;
        PaGainCalibrationRun run(&h);
        run.setTimings(t);
        run.start({Band::Band20m});
        run.go();
        QElapsedTimer timer;
        timer.start();
        while (run.readingCount() == 0 && timer.elapsed() < kWait) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        }
        QCOMPARE(run.readingCount(), 1);
        QCOMPARE(h.keyCount, 1);
        // 14 dB low, but one step raises the drive by at most 3 dB.
        QCOMPARE(h.gain[bi(Band::Band20m)], 56.0f);
    }

    void unsettledReadingStopsTheRun()
    {
        FakePaHost h;
        for (int i = 0; i < 200; ++i) {
            h.script.push_back((i % 2) ? 12.0 : 10.0);
        }
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY(run.message().contains(QStringLiteral("did not settle")));
        QCOMPARE(run.results().at(0).status, Status::Stopped);
        QCOMPARE(run.results().at(0).stopReason, run.message());
        QVERIFY(!h.keyed);
    }

    void repeatedSampleIsNotAgreement()
    {
        // One telemetry sample read on every poll: without new samples the
        // run must not accept, however steady the value looks.
        FakePaHost h;
        h.frozenSample = true;
        h.lastForward = 10.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY(run.message().contains(QStringLiteral("did not settle")));
    }

    void noForwardPowerStopsAfterTwoRaises()
    {
        FakePaHost h;
        h.gain[bi(Band::Band20m)] = 45.0f;
        h.meterThreshold = 5000.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY(run.message().contains(QStringLiteral("no forward power")));
        QCOMPARE(h.keyCount, 1 + PaGainCalibrationRun::kMaxSilentRaises);
        // With a dead meter a 49 dB PA makes 10, 20, then 40 W.
        QVERIFY2(h.maxActual < 41.0, qPrintable(QString::number(h.maxActual)));
        QVERIFY(!h.keyed);
        QCOMPARE(h.gain[bi(Band::Band20m)], 45.0f);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Delete));
    }

    // No new telemetry while keyed is a dead link, not low power.
    void noTelemetryStopsWithoutARaise()
    {
        FakePaHost h;
        h.frozenSample = true;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY(run.message().contains(QStringLiteral("no forward power")));
        QCOMPARE(h.keyCount, 1);
    }

    void firstCarrierBelowTheMeterIsRaised()
    {
        // The bench 15 m curve starts near 0.04 W.
        FakePaHost h;
        h.curve[bi(Band::Band15m)] = benchCurve(
            44.7, {10.5, 4.1, 1.2, -0.7, -0.9, -0.8, -0.6, -0.4, -0.1});
        h.meterThreshold = 0.1;
        PaGainCalibrationRun run(&h);
        QVERIFY2(runOneBand(run, Band::Band15m), qPrintable(run.message()));
        QCOMPARE(h.keyPeaks.front(), 0.0);
        QCOMPARE(run.results().at(0).status, Status::Complete);
        QVERIFY(h.maxForward <= 102.0);
        verifySteps(h, Band::Band15m);
    }

    void highSwrStopsAndPutsTheBandBack()
    {
        const QVector<Band> bands{Band::Band160m, Band::Band20m, Band::Band17m};
        FakePaHost h;
        h.trueGain[bi(Band::Band160m)] = 48.0;
        h.gain[bi(Band::Band20m)] = 47.0f;
        h.adjustCells[bi(Band::Band20m)][2] = 0.4f;
        h.tripBand = bi(Band::Band20m);
        h.tripAtWatts = 55.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start(bands);
        run.go();
        QVERIFY(waitPrompt(run, State::AwaitFull, Band::Band160m));
        run.go();
        QVERIFY(waitPrompt(run, State::AwaitSteps, Band::Band20m));
        run.go();
        QVERIFY(waitState(run, State::AskKeep));
        QVERIFY(!h.keyed);
        QVERIFY(h.restored);
        QVERIFY(run.message().contains(QStringLiteral("SWR protection")));
        QCOMPARE(run.results().at(0).status, Status::Complete);
        QVERIFY(std::abs(h.gain[bi(Band::Band160m)] - 48.0f) < 0.1f);
        QCOMPARE(run.results().at(1).status, Status::Stopped);
        QCOMPARE(h.gain[bi(Band::Band20m)], 47.0f);
        QCOMPARE(h.adjustCells[bi(Band::Band20m)][0], 0.0f);
        QCOMPARE(h.adjustCells[bi(Band::Band20m)][2], 0.4f);
        QCOMPARE(run.results().at(2).status, Status::NotReached);
        QVERIFY(!h.outcome.has_value());
        run.answerKeep(false);
        QCOMPARE(run.state(), State::Done);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Revert));
    }

    void swrAboveLimitStopsEvenWithProtectionBypassed()
    {
        FakePaHost h;
        h.reflectedRatio = 0.25;  // SWR 3.0
        h.limit = 2.0;
        h.protect = 1.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY(run.message().contains(QStringLiteral("SWR limit")));
        QCOMPARE(h.keyCount, 1);
        QVERIFY(!h.keyed);
    }

    void protectFactorBelowOneStops()
    {
        FakePaHost h;
        h.protect = 0.5;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY(run.message().contains(QStringLiteral("SWR protection")));
    }

    void overPowerStops()
    {
        FakePaHost h;  // 6 m at 75 W; 83 W is above 82.5 W
        h.script = {83.0, 83.0};
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band6m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QCOMPARE(run.message(),
                 QStringLiteral("Stopped: forward power 83.0 W is above the 82.5 W limit."));
    }

    void stopLogsItsReasonAndSamples()
    {
        FakePaHost h;
        h.trueGain[bi(Band::Band20m)] = 57.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        QTest::ignoreMessage(
            QtWarningMsg,
            QRegularExpression(QStringLiteral(
                "target 10 W, gain 59\\.00 dB, drive 0, Stopped: forward power 63\\.1 W is above.*"
                "Keyed, meter 63\\.1 W forward.*\\[fwd/rev W@ms PA V A: 63\\.")));
        run.go();
        QVERIFY(waitState(run, State::Done));
    }

    void powerAboveTheStepLimitStops()
    {
        FakePaHost h;  // 57 dB gives 63 W at the 10 W step, limited to 50 W
        h.trueGain[bi(Band::Band20m)] = 57.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QCOMPARE(h.keyCount, 1);
        QCOMPARE(run.message(),
                 QStringLiteral("Stopped: forward power 63.1 W is above the 50.0 W limit of "
                                "the 10 W step."));
    }

    void openAntennaStops()
    {
        FakePaHost h;
        h.script = {12.0, 12.0};
        h.reflectedRatio = 11.5 / 12.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::Done));
        QVERIFY(run.message().contains(QStringLiteral("open antenna")));
    }

    void activeProfileChangedStopsBeforeKeying()
    {
        FakePaHost h;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QVERIFY(waitState(run, State::AwaitFull));
        const int keys = h.keyCount;
        h.active = false;
        run.go();
        QCOMPARE(h.keyCount, keys);
        QCOMPARE(run.state(), State::Done);
        QVERIFY(run.message().contains(QStringLiteral("no longer the active")));
    }

    void activeProfileChangedWhileKeyedUnkeys()
    {
        FakePaHost h;
        h.frozenSample = true;
        PaGainCalibrationRun::Timings t = fastTimings();
        t.capMs = 100000;
        PaGainCalibrationRun run(&h);
        run.setTimings(t);
        run.start({Band::Band20m});
        run.go();
        QVERIFY(h.keyed);
        h.active = false;
        QVERIFY(waitState(run, State::Done));
        QVERIFY(!h.keyed);
        QVERIFY(run.message().contains(QStringLiteral("no longer the active")));
    }

    // R21: a band that is not finished keeps its source values.
    void skipAtEitherPromptKeepsTheSourceValues()
    {
        FakePaHost h;
        h.gain[bi(Band::Band40m)] = 45.0f;
        h.adjustCells[bi(Band::Band40m)][2] = 0.4f;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band160m, Band::Band40m, Band::Band30m});
        run.skip();
        QCOMPARE(run.state(), State::AwaitSteps);
        QCOMPARE(run.currentBand(), Band::Band40m);
        QCOMPARE(run.results().at(0).status, Status::Skipped);
        QCOMPARE(h.keyCount, 0);
        run.go();
        QVERIFY(waitPrompt(run, State::AwaitFull, Band::Band40m));
        run.skip();
        QCOMPARE(run.state(), State::AwaitSteps);
        QCOMPARE(run.currentBand(), Band::Band30m);
        QCOMPARE(run.results().at(1).status, Status::Skipped);
        QCOMPARE(h.gain[bi(Band::Band40m)], 45.0f);
        QCOMPARE(h.adjustCells[bi(Band::Band40m)][0], 0.0f);
        QCOMPARE(h.adjustCells[bi(Band::Band40m)][2], 0.4f);
        run.skip();
        QCOMPARE(run.state(), State::Done);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Delete));
    }

    void refusedKeyReturnsToThePrompt()
    {
        FakePaHost h;
        h.keyRefusalText = QStringLiteral("Transmit is inhibited.");
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QCOMPARE(run.state(), State::AwaitSteps);
        QCOMPARE(run.message(), QStringLiteral("Transmit is inhibited."));
        QVERIFY(!h.keyed);
        h.keyRefusalText.clear();
        run.go();
        QVERIFY(waitState(run, State::AwaitFull));
        // A refusal at full power does not move the gain either.
        const float gain = h.gain[bi(Band::Band20m)];
        h.keyRefusalText = QStringLiteral("Transmit is inhibited.");
        run.go();
        QCOMPARE(run.state(), State::AwaitFull);
        QCOMPARE(h.gain[bi(Band::Band20m)], gain);
        h.keyRefusalText.clear();
        run.go();
        QVERIFY(waitState(run, State::Done));
        QCOMPARE(run.results().at(0).status, Status::Complete);
    }

    void stopAfterAFinishedBandAsksToKeep()
    {
        FakePaHost h;
        h.trueGain[bi(Band::Band20m)] = 48.0;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m, Band::Band17m, Band::Band15m});
        run.go();
        QVERIFY(waitState(run, State::AwaitFull));
        run.go();
        QVERIFY(waitPrompt(run, State::AwaitSteps, Band::Band17m));
        run.stop();
        QCOMPARE(run.state(), State::AskKeep);
        QCOMPARE(h.restoreCount, 1);
        QCOMPARE(run.results().at(0).status, Status::Complete);
        QCOMPARE(run.results().at(1).status, Status::Stopped);
        QCOMPARE(run.results().at(2).status, Status::NotReached);
        QVERIFY(std::abs(h.gain[bi(Band::Band20m)] - 48.0f) < 0.1f);
        run.answerKeep(true);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Keep));
    }

    void stopBeforeAnyBandIsFinishedDeletesTheCopy()
    {
        FakePaHost h;
        h.gain[bi(Band::Band160m)] = 45.0f;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        QSignalSpy done(&run, &PaGainCalibrationRun::finished);
        run.start({Band::Band160m});
        run.go();
        QVERIFY(waitState(run, State::AwaitFull));
        run.stop();
        QCOMPARE(run.state(), State::Done);
        QCOMPARE(h.gain[bi(Band::Band160m)], 45.0f);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Delete));
        QCOMPARE(done.count(), 1);
    }

    void stopWhileKeyedUnkeysFirst()
    {
        FakePaHost h;
        h.frozenSample = true;
        h.lastForward = 10.0;
        PaGainCalibrationRun::Timings t = fastTimings();
        t.capMs = 100000;
        PaGainCalibrationRun run(&h);
        run.setTimings(t);
        run.start({Band::Band20m});
        run.go();
        QCOMPARE(run.state(), State::StepsKeying);
        QVERIFY(h.keyed);
        run.stop();
        QVERIFY(!h.keyed);
        const int unkey = int(h.calls.indexOf(QStringLiteral("unkey")));
        const int restore = int(h.calls.indexOf(QStringLiteral("restore")));
        QVERIFY(unkey >= 0 && restore > unkey);
    }

    void destroyingAnActiveRunRestores()
    {
        FakePaHost h;
        h.gain[bi(Band::Band17m)] = 45.0f;
        {
            PaGainCalibrationRun run(&h);
            run.setTimings(fastTimings());
            run.start({Band::Band20m, Band::Band17m});
            run.go();
            QVERIFY(waitState(run, State::AwaitFull));
            run.go();
            QVERIFY(waitPrompt(run, State::AwaitSteps, Band::Band17m));
            run.go();
            QVERIFY(waitState(run, State::AwaitFull));
        }
        QVERIFY(h.restored);
        QCOMPARE(h.gain[bi(Band::Band17m)], 45.0f);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Revert));
    }

    // R10: a key-down lasts at most about 1.5 s.
    void defaultKeyDownCapIsOnePointFiveSeconds()
    {
        QCOMPARE(PaGainCalibrationRun::Timings{}.capMs, 1500);
    }

    void destroyingAKeyedRunUnkeysRestoresAndDeletes()
    {
        FakePaHost h;
        h.frozenSample = true;
        {
            PaGainCalibrationRun::Timings t = fastTimings();
            t.capMs = 100000;
            PaGainCalibrationRun run(&h);
            run.setTimings(t);
            run.start({Band::Band20m});
            run.go();
            QVERIFY(h.keyed);
        }
        QVERIFY(!h.keyed);
        QVERIFY(h.restored);
        QCOMPARE(h.gain[bi(Band::Band20m)], 49.0f);
        QCOMPARE(h.outcome, std::optional<Outcome>(Outcome::Delete));
    }

    void radioLostWhileKeyedStops()
    {
        FakePaHost h;
        h.frozenSample = true;
        PaGainCalibrationRun::Timings t = fastTimings();
        t.capMs = 100000;
        PaGainCalibrationRun run(&h);
        run.setTimings(t);
        run.start({Band::Band20m});
        run.go();
        QVERIFY(h.keyed);
        h.live = false;
        QVERIFY(waitState(run, State::Done));
        QVERIFY(!h.keyed);
        QVERIFY(h.restored);
        QVERIFY(run.message().contains(QStringLiteral("disconnected")));
    }

    void stopDuringThePauseKeysNothingMore()
    {
        FakePaHost h;
        h.trueGain[bi(Band::Band20m)] = 45.0;
        PaGainCalibrationRun::Timings t = fastTimings();
        t.pauseMs = 200;
        PaGainCalibrationRun run(&h);
        run.setTimings(t);
        run.start({Band::Band20m});
        run.go();
        QElapsedTimer timer;
        timer.start();
        while (run.readingCount() == 0 && timer.elapsed() < kWait) {
            QCoreApplication::processEvents(QEventLoop::AllEvents, 5);
        }
        QCOMPARE(run.readingCount(), 1);
        QVERIFY(!h.keyed);
        const int keys = h.keyCount;
        run.stop();
        QTest::qWait(400);
        QCOMPARE(h.keyCount, keys);
        QCOMPARE(run.state(), State::Done);
    }

    void sliceThatCannotMoveStopsBeforeKeying()
    {
        FakePaHost h;
        h.selectOk = false;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        run.start({Band::Band20m});
        run.go();
        QCOMPARE(h.keyCount, 0);
        QCOMPARE(run.state(), State::Done);
        QVERIFY(run.message().contains(QStringLiteral("calibration frequency")));
    }

    // Asked before every key-down: a refusal moves and keys nothing, and
    // the next Go asks again.
    void aBlockedKeyChangesNothing()
    {
        FakePaHost h;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        h.blockedText = QStringLiteral("The radio is on the air.");
        QCOMPARE(run.start({Band::Band20m}), QString());
        run.go();
        QCOMPARE(run.state(), State::AwaitSteps);
        QCOMPARE(run.message(), h.blockedText);
        QCOMPARE(h.keyCount, 0);
        QCOMPARE(h.selected, Band::GEN);
        h.blockedText.clear();
        run.go();
        QCOMPARE(h.keyCount, 1);
        run.stop();
    }

    // Stops cut the RF; good readings end as the TUNE button does.
    void stopsCutAndTuneOffEndsTheRun()
    {
        FakePaHost h;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        QCOMPARE(run.start({Band::Band20m}), QString());
        run.go();
        QVERIFY(h.keyed);
        h.tuneDropped = true;
        QTRY_VERIFY(!run.isActive());
        QCOMPARE(h.cutCount, 1);
        QVERIFY(h.restored);
        QVERIFY(run.message().contains(QStringLiteral("TUNE ended")));
        QTest::qWait(20);
        QCOMPARE(h.keyCount, 1);
    }

    // A stop that lands inside the key-down itself: the run stays ended, and
    // a TUNE that keyed all the same is cut.
    void aStopInsideTheKeyDownStaysStopped_data()
    {
        QTest::addColumn<QString>("refusal");
        QTest::newRow("TUNE refused") << QStringLiteral("TUNE was refused.");
        QTest::newRow("TUNE keyed") << QString();
    }
    void aStopInsideTheKeyDownStaysStopped()
    {
        QFETCH(QString, refusal);
        FakePaHost h;
        PaGainCalibrationRun run(&h);
        run.setTimings(fastTimings());
        h.duringKey = [&]() {
            run.stopFor(QStringLiteral("Stopped at the bench."));
            return refusal;
        };
        QCOMPARE(run.start({Band::Band20m}), QString());
        run.go();
        QCOMPARE(run.state(), State::Done);
        QCOMPARE(run.message(), QStringLiteral("Stopped at the bench."));
        QVERIFY(!h.keyed);
        const int keys = h.keyCount;
        h.duringKey = nullptr;
        run.go();
        QTest::qWait(20);
        QCOMPARE(h.keyCount, keys);
        QCOMPARE(h.restoreCount, 1);
        QCOMPARE(run.state(), State::Done);
    }
};

QTEST_MAIN(TestPaGainCalibrationRun)
#include "tst_pa_gain_calibration_run.moc"
