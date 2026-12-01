// no-port-check: NereusSDR-original. Unit tests for the slow power servo.
// Modification history (NereusSDR):
//   2026-11-29 - Written for 2026.11.29: deadband, steps, limits, target
//                 change, sensor loss and unkey reset. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
#include <QtTest>

#include "core/PowerServo.h"

using namespace NereusSDR;

namespace {

PowerServo::Config fastConfig()
{
    PowerServo::Config config;
    config.deadbandWatts = 0.2;
    config.stepDb = 0.3;
    config.stepMs = 100;
    config.confirmPolls = 2;
    config.maxTrimDb = 6.0;
    config.smoothing = 1.0;
    return config;
}

// Prime the filter, then confirm one side and make a step.
void primeAndConfirm(PowerServo& servo, double measured, double target)
{
    QVERIFY(!servo.step(measured, target, true, true, 0));    // prime
    QVERIFY(!servo.step(measured, target, true, true, 100)); // first confirm
}

} // namespace

class TstPowerServo : public QObject {
    Q_OBJECT

private slots:
    void stepsUpWhenLow()
    {
        PowerServo servo;
        servo.setConfig(fastConfig());
        primeAndConfirm(servo, 3.0, 5.0);
        QVERIFY(servo.step(3.0, 5.0, true, true, 200));
        QCOMPARE(servo.trimDb(), 0.3);
        QCOMPARE(servo.state(), PowerServo::State::Correcting);
    }

    void stepsDownWhenHigh()
    {
        PowerServo servo;
        servo.setConfig(fastConfig());
        primeAndConfirm(servo, 7.0, 5.0);
        QVERIFY(servo.step(7.0, 5.0, true, true, 200));
        QCOMPARE(servo.trimDb(), -0.3);
    }

    void deadbandHolds()
    {
        PowerServo servo;
        servo.setConfig(fastConfig());
        QVERIFY(!servo.step(5.1, 5.0, true, true, 0));   // prime
        QVERIFY(!servo.step(5.1, 5.0, true, true, 100));
        QCOMPARE(servo.trimDb(), 0.0);
        QCOMPARE(servo.state(), PowerServo::State::Holding);
    }

    void stopsAtMaxTrim()
    {
        PowerServo servo;
        auto config = fastConfig();
        config.maxTrimDb = 0.6;
        servo.setConfig(config);
        QVERIFY(!servo.step(3.0, 5.0, true, true, 0));
        qint64 now = 100;
        for (int i = 0; i < 20; ++i) {
            servo.step(3.0, 5.0, true, true, now);
            now += 100;
        }
        QCOMPARE(servo.trimDb(), 0.6);
        QCOMPARE(servo.state(), PowerServo::State::AtLimit);
    }

    void unkeyResetsTrim()
    {
        PowerServo servo;
        servo.setConfig(fastConfig());
        primeAndConfirm(servo, 3.0, 5.0);
        QVERIFY(servo.step(3.0, 5.0, true, true, 200));
        QVERIFY(servo.step(0.0, 5.0, false, true, 300));
        QCOMPARE(servo.trimDb(), 0.0);
        QCOMPARE(servo.state(), PowerServo::State::Idle);
    }

    void targetChangeResetsTrim()
    {
        PowerServo servo;
        servo.setConfig(fastConfig());
        primeAndConfirm(servo, 3.0, 5.0);
        QVERIFY(servo.step(3.0, 5.0, true, true, 200));
        QCOMPARE(servo.trimDb(), 0.3);
        QVERIFY(!servo.step(3.0, 10.0, true, true, 300)); // new target: re-prime
        QCOMPARE(servo.trimDb(), 0.0);
    }

    void staleSensorHoldsTrim()
    {
        PowerServo servo;
        servo.setConfig(fastConfig());
        primeAndConfirm(servo, 3.0, 5.0);
        QVERIFY(servo.step(3.0, 5.0, true, true, 200));
        QCOMPARE(servo.trimDb(), 0.3);
        QVERIFY(!servo.step(3.0, 5.0, true, false, 300));
        QCOMPARE(servo.trimDb(), 0.3);
        QCOMPARE(servo.state(), PowerServo::State::NoSensor);
    }

    void zeroReadingWaits()
    {
        PowerServo servo;
        servo.setConfig(fastConfig());
        QVERIFY(!servo.step(0.0, 5.0, true, true, 0));
        QCOMPARE(servo.trimDb(), 0.0);
        QCOMPARE(servo.state(), PowerServo::State::NoSensor);
    }

    void throttleBetweenSteps()
    {
        PowerServo servo;
        servo.setConfig(fastConfig());
        primeAndConfirm(servo, 3.0, 5.0);
        QVERIFY(servo.step(3.0, 5.0, true, true, 200));
        QCOMPARE(servo.trimDb(), 0.3);
        // Two more hot polls before the 100 ms step interval: no movement.
        QVERIFY(!servo.step(3.0, 5.0, true, true, 250));
        QVERIFY(!servo.step(3.0, 5.0, true, true, 280));
        QCOMPARE(servo.trimDb(), 0.3);
    }
};

QTEST_MAIN(TstPowerServo)
#include "tst_power_servo.moc"
