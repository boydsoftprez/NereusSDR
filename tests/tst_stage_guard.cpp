// no-port-check: NereusSDR-original. Unit tests for the per-stage guard.
// Modification history (NereusSDR):
//   2026-11-29 - Written for 2026.11.29: attack confirm/step, release hold,
//                 range and one-stage-only behaviour. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
#include <QtTest>
#include <limits>

#include "core/StageGuard.h"

using namespace NereusSDR;

namespace {

StageGuard::Policy fastPolicy()
{
    StageGuard::Policy policy;
    policy.ceilingDb = -3.0;
    policy.attackStepDb = 1.0;
    policy.releaseStepDb = 1.0;
    policy.attackConfirmPolls = 2;
    policy.attackStepMs = 100;
    policy.releaseStepMs = 100;
    policy.releaseHoldMs = 500;
    policy.maxTrimDb = -12.0;
    policy.releaseHysteresisDb = 3.0;
    return policy;
}

} // namespace

class TstStageGuard : public QObject {
    Q_OBJECT

private slots:
    void attacksOnlyAfterConfirmation()
    {
        StageGuard guard;
        guard.setPolicy(fastPolicy());

        QVERIFY(!guard.step(-1.0, 0));      // one poll, not confirmed
        QVERIFY(guard.step(-1.0, 100));     // second poll: first 1 dB step
        QCOMPARE(guard.trimDb(), -1.0);
        QVERIFY(guard.hot());

        QVERIFY(!guard.step(-1.0, 200));    // not confirmed again yet
        QVERIFY(guard.step(-1.0, 300));     // second poll: second 1 dB step
        QCOMPARE(guard.trimDb(), -2.0);
    }

    void releaseNeedsHoldAndHysteresis()
    {
        StageGuard guard;
        guard.setPolicy(fastPolicy());

        QVERIFY(!guard.step(-1.0, 0));
        QVERIFY(guard.step(-1.0, 100));
        QVERIFY(!guard.step(-1.0, 200));
        QVERIFY(guard.step(-1.0, 300));
        QCOMPARE(guard.trimDb(), -2.0);

        // At the ceiling, no release and the hold is reset.
        QVERIFY(!guard.step(-3.0, 500));
        // Well below it: the hold starts, then the first release step.
        QVERIFY(!guard.step(-10.0, 600));
        QVERIFY(!guard.step(-10.0, 1000));
        QVERIFY(guard.step(-10.0, 1200));
        QCOMPARE(guard.trimDb(), -1.0);
        QVERIFY(guard.step(-10.0, 1400));
        QCOMPARE(guard.trimDb(), 0.0);
    }

    void trimsStopAtTheRange()
    {
        StageGuard guard;
        guard.setPolicy(fastPolicy());
        qint64 now = 0;
        for (int i = 0; i < 80; ++i) {
            guard.step(-1.0, now);
            now += 100;
        }
        QCOMPARE(guard.trimDb(), -12.0);
    }

    void adoptsAnExternalTrim()
    {
        StageGuard guard;
        guard.setPolicy(fastPolicy());
        guard.adoptTrimDb(-4.0, 100);
        QCOMPARE(guard.trimDb(), -4.0);
        QVERIFY(!guard.hot());

        QVERIFY(!guard.step(-1.0, 200));    // first hot poll after adopt
        QVERIFY(guard.step(-1.0, 300));     // confirmed, another 1 dB
        QCOMPARE(guard.trimDb(), -5.0);
    }

    void invalidDataClearsTheTrimAndConfirmationState()
    {
        StageGuard guard;
        guard.setPolicy(fastPolicy());
        QVERIFY(!guard.step(-1.0, 0));
        QVERIFY(!guard.step(std::numeric_limits<double>::infinity(), 100));
        QVERIFY(!guard.step(-1.0, 200));
        QVERIFY(guard.step(-1.0, 300));
        QVERIFY(guard.step(std::numeric_limits<double>::quiet_NaN(), 400));
        QCOMPARE(guard.trimDb(), 0.0);
        QVERIFY(!guard.hot());
        guard.adoptTrimDb(std::numeric_limits<double>::quiet_NaN(), 500);
        QCOMPARE(guard.trimDb(), 0.0);
    }

    void releaseCanStartAtClockOrigin()
    {
        StageGuard guard;
        guard.setPolicy(fastPolicy());
        guard.adoptTrimDb(-1.0, 0);
        QVERIFY(!guard.step(-12.0, 0));
        QVERIFY(!guard.step(-12.0, 499));
        QVERIFY(guard.step(-12.0, 500));
        QCOMPARE(guard.trimDb(), 0.0);
    }

    void onlyTheHotStageMoves()
    {
        StageGuard a;
        StageGuard b;
        a.setPolicy(fastPolicy());
        b.setPolicy(fastPolicy());

        QVERIFY(!b.step(-20.0, 0));
        QVERIFY(!b.step(-20.0, 100));
        QCOMPARE(b.trimDb(), 0.0);

        QVERIFY(!a.step(-1.0, 0));
        QVERIFY(a.step(-1.0, 100));
        QCOMPARE(a.trimDb(), -1.0);
        QCOMPARE(b.trimDb(), 0.0);
    }
};

QTEST_MAIN(TstStageGuard)
#include "tst_stage_guard.moc"
