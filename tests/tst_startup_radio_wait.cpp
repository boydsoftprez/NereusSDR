// no-port-check: NereusSDR-original test.
// =================================================================
// tests/tst_startup_radio_wait.cpp  (NereusSDR)
// =================================================================
// Auto-connect at startup keeps looking for a radio that is still booting:
// it finds a late one, gives up when its time is over, ends silently when
// the operator stops it, and never takes another radio for this one. A fake
// radio on the loopback; nothing keys.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code. Idea by Joe Torrey (WD5Y).
// =================================================================

#include <QScopeGuard>
#include <QSignalSpy>
#include <QtTest>

#include "core/AppSettings.h"
#include "core/StartupRadioWait.h"
#include "fakes/P1FakeRadio.h"

using namespace NereusSDR;

namespace {

SavedRadio savedAt(const Test::P1FakeRadio& fake, const QString& mac)
{
    SavedRadio saved;
    saved.info.name = QStringLiteral("Shack radio");
    saved.info.address = fake.localAddress();
    saved.info.port = fake.localPort();
    saved.info.macAddress = mac;
    saved.info.protocol = ProtocolVersion::Protocol1;
    saved.autoConnect = true;
    return saved;
}

const QString kTyped = QStringLiteral("MANUAL:127.0.0.1:1024");

} // namespace

class TstStartupRadioWait : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        RadioDiscovery::clearHoldOffForTest();
    }
    void cleanup()
    {
        StartupRadioWait::setTimingForTest(StartupRadioWait::kWaitMs, StartupRadioWait::kPauseMs);
    }

    void waitsOneMinute()
    {
        QCOMPARE(StartupRadioWait::kWaitMs, 60000);
    }

    void aRadioThatBootsLateIsFound()
    {
        StartupRadioWait::setTimingForTest(20000, 20);
        Test::P1FakeRadio fake;
        fake.start();
        fake.goSilent();
        RadioDiscovery discovery;
        StartupRadioWait wait(&discovery, savedAt(fake, kTyped));
        QSignalSpy found(&wait, &StartupRadioWait::found);
        QSignalSpy timedOut(&wait, &StartupRadioWait::timedOut);
        QSignalSpy probesMissed(&discovery, &RadioDiscovery::probeFailed);
        QVERIFY(wait.tryAgain());
        QTRY_VERIFY_WITH_TIMEOUT(probesMissed.count() >= 1, 10000);
        QCOMPARE(found.count(), 0);
        fake.resume();
        QTRY_COMPARE_WITH_TIMEOUT(found.count(), 1, 10000);
        QCOMPARE(found.first().at(0).value<RadioInfo>().macAddress, kTyped);
        QCOMPARE(timedOut.count(), 0);
        // Found, but its connect got no answer either: it looks again.
        QVERIFY(wait.tryAgain());
        QTRY_COMPARE_WITH_TIMEOUT(found.count(), 2, 10000);
    }

    void itGivesUpWhenItsTimeIsOver()
    {
        StartupRadioWait::setTimingForTest(300, 20);
        Test::P1FakeRadio fake;
        fake.start();
        fake.goSilent();
        RadioDiscovery discovery;
        StartupRadioWait wait(&discovery, savedAt(fake, kTyped));
        QSignalSpy found(&wait, &StartupRadioWait::found);
        QSignalSpy timedOut(&wait, &StartupRadioWait::timedOut);
        QVERIFY(wait.tryAgain());
        QTRY_COMPARE_WITH_TIMEOUT(timedOut.count(), 1, 10000);
        QCOMPARE(found.count(), 0);
        QVERIFY(!wait.tryAgain());
    }

    void stoppedItSaysNothingMore()
    {
        StartupRadioWait::setTimingForTest(300, 20);
        Test::P1FakeRadio fake;
        fake.start();
        RadioDiscovery discovery;
        StartupRadioWait wait(&discovery, savedAt(fake, kTyped));
        QSignalSpy found(&wait, &StartupRadioWait::found);
        QSignalSpy timedOut(&wait, &StartupRadioWait::timedOut);
        QVERIFY(wait.tryAgain());
        wait.stop();
        QTest::qWait(600);   // past the time it had
        QCOMPARE(found.count(), 0);
        QCOMPARE(timedOut.count(), 0);
        QVERIFY(!wait.tryAgain());
    }

    void aDifferentRadioEndsIt()
    {
        StartupRadioWait::setTimingForTest(20000, 20);
        Test::P1FakeRadio fake;
        fake.start();
        RadioDiscovery discovery;
        StartupRadioWait wait(&discovery, savedAt(fake, QStringLiteral("02:00:00:00:00:77")));
        QSignalSpy found(&wait, &StartupRadioWait::found);
        QSignalSpy different(&wait, &StartupRadioWait::differentRadio);
        QVERIFY(wait.tryAgain());
        QTRY_COMPARE_WITH_TIMEOUT(different.count(), 1, 10000);
        QVERIFY(different.first().at(0).toString().startsWith(QStringLiteral("A different radio")));
        QCOMPARE(found.count(), 0);
        QVERIFY(!wait.tryAgain());
    }
};

QTEST_MAIN(TstStartupRadioWait)
#include "tst_startup_radio_wait.moc"
