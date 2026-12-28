// SPDX-License-Identifier: GPL-3.0-or-later
//
// no-port-check: This test contains fabricated WSJT-X message-text
// fixture strings (CQ / directed / RR73 forms with stand-in callsigns)
// that pre-commit's check-new-ports.py may flag. They are test
// fixtures, not ported callsigns. Precedent: B2 (commit f43582e),
// B3 (commit 9aa4202).
//
// NereusSDR - WsjtxClient binary protocol parser tests
//
// Phase 3J-2 Task B4. Pins the contract that WsjtxClient parses
// big-endian QDataStream Status (type 1) + Decode (type 2) messages
// per the WSJT-X UDP protocol, dispatches the right callsign from
// each WSJT-X message family, and computes spot frequency as
// dial + delta.

#include <QtTest>
#include <QDataStream>
#include <QSignalSpy>

#include "core/WsjtxClient.h"
#include "core/DxSpot.h"
#include "fakes/WsjtxPackets.h"
#include "models/LogEntry.h"

#include <QUdpSocket>

#include <limits>

using namespace NereusSDR;

// Write a QString in the WSJT-X wire format (the format
// WsjtxClient::readQString() expects): big-endian quint32 length
// followed by raw UTF-8 bytes. Qt's QDataStream operator<<(QString)
// emits UTF-16 with a different framing, so test packets must be
// hand-rolled to match the parser. See WsjtxClient.cpp readQString
// for the read side.
static void writeWsjtxString(QDataStream& ds, const QString& s) {
    QByteArray utf8 = s.toUtf8();
    ds << quint32(utf8.size());
    ds.writeRawData(utf8.constData(), utf8.size());
}

class TestWsjtxDecoder : public QObject {
    Q_OBJECT
private slots:
    void parsesStatusUpdatesDialFreq();
    void parsesDecodeEmitsSpot();
    void skipsNonNewDecodes();
    void skipsLowConfidence();
    void extractsCallsign_data();
    void extractsCallsign();
    void readsALoggedContact();
    void readsTheSameContactFromAdif();
    void readsTimesInOtherZones();
    void leavesOutWhatIsDamaged();
    void takesNothingElseFromAdif();
    void listensOnThisComputerOnly();
};

static QList<WsjtxLogged> contactsIn(const QList<QByteArray>& packets)
{
    WsjtxClient c;
    QList<WsjtxLogged> out;
    QObject::connect(&c, &WsjtxClient::contactLogged, &c, [&out](const WsjtxLogged& contact) { out.append(contact); });
    for (const QByteArray& packet : packets) { c.processPacketForTest(packet); }
    return out;
}

static QString extra(const LogEntry& entry, const char* name)
{
    for (const auto& field : entry.extras) {
        if (field.first == QLatin1String(name)) { return field.second; }
    }
    return {};
}

static int leftOutLines = 0;
static QtMessageHandler handlerBefore = nullptr;
static void countLeftOut(QtMsgType type, const QMessageLogContext& context, const QString& words)
{
    if (words.contains("left out a packet")) { ++leftOutLines; }
    else { handlerBefore(type, context, words); }
}

void TestWsjtxDecoder::parsesStatusUpdatesDialFreq() {
    QByteArray pkt;
    QDataStream out(&pkt, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::BigEndian);
    out << quint32(0xADBCCBDA);
    out << quint32(2);
    out << quint32(1);                       // type = Status
    writeWsjtxString(out, "WSJT-X");         // id
    out << quint64(14074000);                // dialFreqHz
    writeWsjtxString(out, "FT8");            // mode
    // Status has more fields after mode in upstream WSJT-X but the
    // first 3 (id/freq/mode) are what AetherSDR's parser reads.

    WsjtxClient c;
    QSignalSpy statusSpy(&c, &WsjtxClient::statusReceived);
    c.processPacketForTest(pkt);
    QCOMPARE(statusSpy.count(), 1);
    auto args = statusSpy.first();
    QCOMPARE(args[0].toString(), QStringLiteral("WSJT-X"));
    QCOMPARE(args[1].toDouble(), 14074000.0);
    QCOMPARE(args[2].toString(), QStringLiteral("FT8"));
}

void TestWsjtxDecoder::parsesDecodeEmitsSpot() {
    QByteArray pkt;
    QDataStream out(&pkt, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::BigEndian);
    out << quint32(0xADBCCBDA);
    out << quint32(2);
    out << quint32(2);                       // type = Decode
    writeWsjtxString(out, "WSJT-X");
    out << quint8(1);                        // isNew = true (quint8)
    out << quint32(61680000);                // timeMs (17:08:00 UTC)
    out << qint32(5);                        // snr
    out << double(0.4);                      // deltaTime
    out << quint32(1320);                    // deltaFreqHz
    writeWsjtxString(out, "~");              // mode (FT8 in JT proto)
    writeWsjtxString(out, "CQ JA1MZK PM95");
    out << quint8(0);                        // lowConfidence
    out << quint8(0);                        // offAir

    WsjtxClient c;
    c.setDialFreqForTest(14074000.0, QStringLiteral("FT8"));
    QSignalSpy spotSpy(&c, &WsjtxClient::spotReceived);
    c.processPacketForTest(pkt);

    QCOMPARE(spotSpy.count(), 1);
    auto spot = spotSpy.first().first().value<DxSpot>();
    QCOMPARE(spot.dxCall, QStringLiteral("JA1MZK"));
    QCOMPARE(spot.freqMhz, 14.075320);  // (14074000 + 1320) / 1e6
    QCOMPARE(spot.snr, 5);
    QCOMPARE(spot.source, QStringLiteral("WSJT-X"));
    QCOMPARE(spot.mode, QStringLiteral("FT8"));
}

void TestWsjtxDecoder::skipsNonNewDecodes() {
    QByteArray pkt;
    QDataStream out(&pkt, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::BigEndian);
    out << quint32(0xADBCCBDA);
    out << quint32(2);
    out << quint32(2);
    writeWsjtxString(out, "WSJT-X");
    out << quint8(0);                        // isNew = FALSE -> skip
    out << quint32(0);
    out << qint32(0);
    out << double(0);
    out << quint32(0);
    writeWsjtxString(out, "~");
    writeWsjtxString(out, "CQ JA1MZK PM95");
    out << quint8(0);
    out << quint8(0);

    WsjtxClient c;
    c.setDialFreqForTest(14074000.0, QStringLiteral("FT8"));
    QSignalSpy spotSpy(&c, &WsjtxClient::spotReceived);
    c.processPacketForTest(pkt);
    QCOMPARE(spotSpy.count(), 0);  // skipped
}

void TestWsjtxDecoder::skipsLowConfidence() {
    QByteArray pkt;
    QDataStream out(&pkt, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::BigEndian);
    out << quint32(0xADBCCBDA);
    out << quint32(2);
    out << quint32(2);
    writeWsjtxString(out, "WSJT-X");
    out << quint8(1);                        // isNew = true
    out << quint32(0);
    out << qint32(0);
    out << double(0);
    out << quint32(0);
    writeWsjtxString(out, "~");
    writeWsjtxString(out, "CQ JA1MZK PM95");
    out << quint8(1);                        // lowConfidence = TRUE -> skip
    out << quint8(0);

    WsjtxClient c;
    c.setDialFreqForTest(14074000.0, QStringLiteral("FT8"));
    QSignalSpy spotSpy(&c, &WsjtxClient::spotReceived);
    c.processPacketForTest(pkt);
    QCOMPARE(spotSpy.count(), 0);
}

void TestWsjtxDecoder::extractsCallsign_data() {
    QTest::addColumn<QString>("message");
    QTest::addColumn<QString>("expected");
    QTest::newRow("CQ basic")          << "CQ W1AW FN42"          << "W1AW";
    QTest::newRow("CQ DX")             << "CQ DX JA1ABC PM95"     << "JA1ABC";
    QTest::newRow("CQ POTA")           << "CQ POTA K1ABC FN42"    << "K1ABC";
    QTest::newRow("CQ continent NA")   << "CQ NA W1AW FN42"       << "W1AW";
    QTest::newRow("directed +report")  << "K3OTH W1AW +05"         << "W1AW";
    QTest::newRow("directed R-report") << "K3OTH W1AW R-10"        << "W1AW";
    QTest::newRow("directed RR73")     << "K3OTH W1AW RR73"        << "W1AW";
}

void TestWsjtxDecoder::extractsCallsign() {
    QFETCH(QString, message);
    QFETCH(QString, expected);
    WsjtxClient c;
    QCOMPARE(c.extractCallsignForTest(message), expected);
}

void TestWsjtxDecoder::readsALoggedContact()
{
    Test::WsjtxContact sent;
    sent.name = QStringLiteral("J\u00fcrgen\n");
    sent.comment = "Test";
    sent.power = "500 mW";
    sent.operatorCall = "n0oper";
    sent.exchangeSent = "559 CT";
    for (const quint32 schema : {2u, 3u}) {
        // More at the end is from a newer WSJT-X.
        const auto all = contactsIn({Test::wsjtxLogged(sent, schema) + QByteArray("more")});
        QCOMPARE(all.size(), 1);
        const LogEntry& entry = all.first().entry;
        QCOMPARE(all.first().id, "WSJT-X");
        QCOMPARE(entry.call, "K1ABCD");
        QCOMPARE(entry.timeOn, QDateTime(QDate(2026, 12, 20), QTime(18, 30, 15), QTimeZone::utc()));
        QCOMPARE(entry.freqMHz, 14.07532);
        QCOMPARE(entry.band, "20m");
        QCOMPARE(entry.mode, "FT8");
        QCOMPARE(entry.rstSent, "-10");
        QCOMPARE(entry.rstRcvd, "-12");
        QCOMPARE(entry.gridSquare, "FN31");
        QCOMPARE(entry.myGridSquare, "EM85");
        QCOMPARE(entry.name, QStringLiteral("J\u00fcrgen"));
        QCOMPARE(entry.comment, "Test");
        QCOMPARE(entry.txPowerW, 0.5);
        QCOMPARE(extra(entry, "TIME_OFF"), "183145");
        QCOMPARE(extra(entry, "OPERATOR"), "N0OPER");
        QCOMPARE(extra(entry, "STATION_CALLSIGN"), "N0TEST");
        QCOMPARE(extra(entry, "STX_STRING"), "559 CT");
    }
}

void TestWsjtxDecoder::readsTheSameContactFromAdif()
{
    for (const char* mode : {"FT8", "FT4", "Q65"}) {
        Test::WsjtxContact sent;
        sent.mode = mode;
        const auto all = contactsIn({Test::wsjtxLogged(sent), Test::wsjtxAdif(sent)});
        QCOMPARE(all.size(), 2);
        const LogEntry& a = all.at(0).entry;
        const LogEntry& b = all.at(1).entry;
        QCOMPARE(a.call, b.call);
        QCOMPARE(a.timeOn, b.timeOn);
        QCOMPARE(a.band, b.band);
        QCOMPARE(a.mode, b.mode);
        QCOMPARE(a.submode, b.submode);
        QCOMPARE(a.freqMHz, b.freqMHz);
        QCOMPARE(a.mode, sent.mode == "FT8" ? "FT8" : "MFSK");
    }
}

void TestWsjtxDecoder::readsTimesInOtherZones()
{
    const auto packet = [](const std::function<void(QDataStream&)>& on) {
        return Test::wsjtxPacket(5, [&on](QDataStream& out) {
            const Test::WsjtxContact c;
            Test::putTime(out, c.off);
            Test::putText(out, c.call);
            Test::putText(out, c.grid);
            out << c.hz;
            for (int i = 0; i < 6; ++i) { Test::putText(out, {}); }
            on(out);
            for (int i = 0; i < 6; ++i) { Test::putText(out, {}); }
        });
    };
    const qint64 day = QDate(2026, 12, 20).toJulianDay();
    const auto ahead = contactsIn({packet([&](QDataStream& out) { out << day << quint32(3600 * 1000) << quint8(2) << qint32(7200); })});
    QCOMPARE(ahead.size(), 1);
    QCOMPARE(ahead.first().entry.timeOn, QDateTime(QDate(2026, 12, 19), QTime(23, 0), QTimeZone::utc()));
    // Without a start, or with one that is no time, the end counts.
    for (const auto& [julian, ms] : {std::pair<qint64, quint32>{std::numeric_limits<qint64>::min(), 0xffffffff},
                                     {std::numeric_limits<qint64>::max(), 0}, {day, 86400000}}) {
        const auto none = contactsIn({packet([&](QDataStream& out) { out << julian << ms << quint8(1); })});
        QCOMPARE(none.size(), 1);
        QCOMPARE(none.first().entry.timeOn, Test::WsjtxContact().off);
    }
    QVERIFY(contactsIn({packet([&](QDataStream& out) { out << day << quint32(0) << quint8(3); })}).isEmpty());
}

void TestWsjtxDecoder::leavesOutWhatIsDamaged()
{
    const QByteArray whole = Test::wsjtxLogged({});
    const QByteArray adif = Test::wsjtxAdif({});
    QCOMPARE(contactsIn({whole, adif}).size(), 2);
    // The callsign's length is after the header, the program's name and a time.
    const qsizetype callAt = 12 + 4 + 6 + 13;
    const auto withLength = [&](quint32 length) {
        QByteArray packet = whole;
        for (int i = 0; i < 4; ++i) { packet[callAt + i] = char(length >> (24 - 8 * i)); }
        return packet;
    };
    QCOMPARE(contactsIn({withLength(6)}).size(), 1);
    Test::WsjtxContact noCall, badCall;
    noCall.call.clear();
    badCall.call = "HELLO THERE";
    QByteArray huge = whole;
    huge.append(8 * 1024 * 1024, 'x');
    QList<QPair<QString, QByteArray>> bad{
        {"length 4 GB", withLength(0xfffffffe)}, {"no callsign", withLength(0xffffffff)}, {"length 2 GB", withLength(0x7fffffff)},
        {"magic", Test::wsjtxLogged({}, 3, 0xadbccbdb)}, {"schema 1", Test::wsjtxLogged({}, 1)}, {"schema 9", Test::wsjtxLogged({}, 9)},
        {"adif schema 9", Test::wsjtxAdif({}, 9)}, {"8 MB", huge}, {"empty call", Test::wsjtxLogged(noCall)},
        {"not a call", Test::wsjtxLogged(badCall)}, {"adif not a call", Test::wsjtxAdif(badCall)},
        {"adif without contact", Test::wsjtxPacket(12, [](QDataStream& out) { Test::putText(out, "<EOH>"); })},
        {"adif with two", Test::wsjtxPacket(12, [](QDataStream& out) {
            Test::putText(out, QString("<call:4>K1AA<qso_date:8>20261220<time_on:6>120000<EOR>").repeated(2)); })}};
    for (qsizetype size = 0; size < whole.size(); ++size) { bad.append({"cut at " + QString::number(size), whole.first(size)}); }
    for (qsizetype size = 0; size < adif.size(); ++size) { bad.append({"adif cut at " + QString::number(size), adif.first(size)}); }
    handlerBefore = qInstallMessageHandler(countLeftOut);
    const auto back = qScopeGuard([] { qInstallMessageHandler(handlerBefore); });
    for (const auto& [name, packet] : std::as_const(bad)) {
        leftOutLines = 0;
        // However often it comes, it is said once.
        QVERIFY2(contactsIn({packet, packet, packet}).isEmpty(), qPrintable(name));
        QVERIFY2(leftOutLines == 1, qPrintable(name));
    }
    // A kind that is not known is no fault.
    leftOutLines = 0;
    QVERIFY(contactsIn({Test::wsjtxPacket(99), Test::wsjtxPacket(6)}).isEmpty());
    QCOMPARE(leftOutLines, 0);
}

void TestWsjtxDecoder::takesNothingElseFromAdif()
{
    Test::WsjtxContact sent;
    sent.moreAdif = "<LOTW_QSL_RCVD:1>Y<APP_NEREUS_LOCATION:4>home<APP_NEREUS_QRZUP:1>Y<CONTEST_ID:9>WW\x1b-DIGI\n<QTH:6>Bos\x07""to";
    const auto all = contactsIn({Test::wsjtxAdif(sent)});
    QCOMPARE(all.size(), 1);
    QVERIFY(extra(all.first().entry, "LOTW_QSL_RCVD").isEmpty());
    QVERIFY(extra(all.first().entry, "APP_NEREUS_LOCATION").isEmpty());
    QVERIFY(!all.first().entry.uploadedToQrz);
    QCOMPARE(extra(all.first().entry, "CONTEST_ID"), "WW-DIGI");
    QCOMPARE(all.first().entry.qth, "Bosto"); // Without the control character.
}

void TestWsjtxDecoder::listensOnThisComputerOnly()
{
    quint16 port = 0;
    {
        QUdpSocket free;
        QVERIFY(free.bind(QHostAddress::LocalHost, 0));
        port = free.localPort();
    }
    WsjtxClient c;
    QSignalSpy contacts(&c, &WsjtxClient::contactLogged);
    c.startListening("127.0.0.1", port);
    QVERIFY(c.isListening());
    const auto* socket = c.findChild<QUdpSocket*>();
    QCOMPARE(socket->localAddress(), QHostAddress(QHostAddress::LocalHost));
    QUdpSocket wsjtx;
    QVERIFY(wsjtx.bind(QHostAddress::LocalHost, 0));
    wsjtx.writeDatagram(QByteArray("hello"), QHostAddress::LocalHost, port);
    wsjtx.writeDatagram(QByteArray(), QHostAddress::LocalHost, port);
    wsjtx.writeDatagram(Test::wsjtxLogged({}), QHostAddress::LocalHost, port);
    QTRY_COMPARE(contacts.size(), 1);
}

QTEST_GUILESS_MAIN(TestWsjtxDecoder)
#include "tst_wsjtx_decoder.moc"
