// no-port-check: NereusSDR-original test.
// =================================================================
// tests/tst_p1_start_repeat.cpp  (NereusSDR)
// =================================================================
// A Protocol 1 connect sends its start again until the radio's first data,
// five times in all, unkeyed, and never after a stop (issue 936). A fake
// radio on the loopback.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
// =================================================================

#include <QSignalSpy>
#include <QtTest>

#include "core/P1RadioConnection.h"
#include "core/RadioDiscovery.h"
#include "fakes/P1FakeRadio.h"

using namespace NereusSDR;
using NereusSDR::Test::P1FakeRadio;

namespace {

constexpr int kNeverAnswers = 1000;

RadioInfo infoFor(const P1FakeRadio& fake)
{
    RadioInfo info;
    info.address = fake.localAddress();
    info.port = fake.localPort();
    info.boardType = HPSDRHW::HermesLite;
    info.protocol = ProtocolVersion::Protocol1;
    info.macAddress = QStringLiteral("aa:bb:cc:93:60:01");
    info.firmwareVersion = 72;
    info.name = QStringLiteral("FakeHL2");
    return info;
}

int startsIn(const P1FakeRadio& fake)
{
    int starts = 0;
    for (const QByteArray& command : fake.metisCommandsReceived()) {
        starts += command.at(3) == 0x01 ? 1 : 0;
    }
    return starts;
}

} // namespace

class TstP1StartRepeat : public QObject {
    Q_OBJECT

private slots:
    void aMissedStartIsSentAgain_data()
    {
        QTest::addColumn<int>("missed");
        QTest::newRow("1 missed") << 1;
        QTest::newRow("2 missed") << 2;
        QTest::newRow("4 missed") << 4;
    }

    void aMissedStartIsSentAgain()
    {
        QFETCH(int, missed);
        P1FakeRadio fake;
        fake.setStartsToIgnore(missed);
        fake.start();
        P1RadioConnection conn;
        conn.init();
        QSignalSpy failed(&conn, &RadioConnection::connectFailed);
        conn.connectToRadio(infoFor(fake));
        QTRY_VERIFY_WITH_TIMEOUT(conn.state() == ConnectionState::Connected || !failed.isEmpty(), 5000);
        QCOMPARE(conn.state(), ConnectionState::Connected);
        QTest::qWait(800);   // past two more sends
        QCOMPARE(startsIn(fake), missed + 1);
        QCOMPARE(fake.metisStopCount(), 0);
        QVERIFY(failed.isEmpty());
        QVERIFY(fake.ep2FramesReceived() > 0);
        QVERIFY(!fake.sawMoxBit());
        conn.disconnect();
    }

    void aRadioThatAnswersAtOnceGetsOneStart()
    {
        P1FakeRadio fake;
        fake.start();
        P1RadioConnection conn;
        conn.init();
        conn.connectToRadio(infoFor(fake));
        QTRY_COMPARE_WITH_TIMEOUT(conn.state(), ConnectionState::Connected, 3000);
        QTest::qWait(2200);   // past every send and the connect watchdog
        QCOMPARE(startsIn(fake), 1);
        QCOMPARE(conn.state(), ConnectionState::Connected);
        conn.disconnect();
    }

    void aRadioThatNeverAnswersGetsFiveStartsAndAStop()
    {
        P1FakeRadio fake;
        fake.setStartsToIgnore(kNeverAnswers);
        fake.start();
        P1RadioConnection conn;
        conn.init();
        QSignalSpy failed(&conn, &RadioConnection::connectFailed);
        conn.connectToRadio(infoFor(fake));
        QVERIFY(failed.wait(5000));
        QTRY_COMPARE(fake.metisStopCount(), 1);
        QTest::qWait(800);
        QCOMPARE(failed.count(), 1);
        QCOMPARE(startsIn(fake), 5);
        QCOMPARE(fake.metisCommandsReceived().size(), 6);
        QCOMPARE(int(fake.metisCommandsReceived().last().at(3)), 0);   // the stop is last
        QVERIFY(!fake.sawMoxBit());
    }

    void noStartFollowsADisconnect()
    {
        P1FakeRadio fake;
        fake.setStartsToIgnore(kNeverAnswers);
        fake.start();
        P1RadioConnection conn;
        conn.init();
        conn.connectToRadio(infoFor(fake));
        QTRY_COMPARE_WITH_TIMEOUT(startsIn(fake), 2, 3000);
        conn.disconnect();
        QTRY_COMPARE(fake.metisStopCount(), 1);
        const int sent = int(fake.metisCommandsReceived().size());
        QTest::qWait(1000);
        QCOMPARE(int(fake.metisCommandsReceived().size()), sent);
        QCOMPARE(int(fake.metisCommandsReceived().last().at(3)), 0);
    }

    // A key pressed before the radio answers: no start goes out while it is held.
    void noStartIsRepeatedWhileKeyed()
    {
        P1FakeRadio fake;
        fake.setStartsToIgnore(kNeverAnswers);
        fake.start();
        P1RadioConnection conn;
        conn.init();
        conn.connectToRadio(infoFor(fake));
        QMetaObject::invokeMethod(&conn, [&conn] { conn.setMox(true); }, Qt::QueuedConnection);
        QTRY_VERIFY(fake.sawMoxBit());
        const int starts = startsIn(fake);
        QTest::qWait(800);
        QCOMPARE(startsIn(fake), starts);
        QMetaObject::invokeMethod(&conn, [&conn] { conn.setMox(false); }, Qt::QueuedConnection);
        QTRY_VERIFY_WITH_TIMEOUT(startsIn(fake) > starts, 1000);
        conn.disconnect();
    }
};

QTEST_GUILESS_MAIN(TstP1StartRepeat)
#include "tst_p1_start_repeat.moc"
