// SPDX-License-Identifier: GPL-3.0-or-later
//
// no-port-check: This test contains fabricated FreeDV Reporter event
// fixtures (synthetic sids and callsigns inside Engine.IO / Socket.IO
// JSON envelopes). They are test fixtures, not ported station data.
// Precedent: B2 (commit f43582e), B3 (commit 9aa4202), B4 (commit
// fce661fd).
//
// NereusSDR - FreeDVReporterClient Engine.IO / Socket.IO parser tests
//
// Phase 3J-2 Task B5. Pins the wire-protocol contract that
// FreeDVReporterClient implements:
//   - Engine.IO Open ("0{...}") parses pingInterval and prompts the
//     client to send Socket.IO Connect with the view-only auth payload
//     `{"role":"view","protocol_version":2}`.
//   - Engine.IO Ping ("2") triggers a Pong ("3") reply.
//   - Socket.IO Connect ACK ("0...") marks the client connected.
//   - Socket.IO Event ("2[...]") `new_connection` updates the station
//     map and emits `stationAdded(sid, info)`.
//   - Socket.IO Event ("2[...]") `freq_change` updates the station map,
//     emits `stationUpdated(sid, info)`, AND (NereusSDR dual-feed)
//     emits `spotReceived(DxSpot)` synthesized from station state.
//   - Socket.IO Event ("2[...]") `rx_report` emits `spotReceived(DxSpot)`
//     for the reported transmitter (its sid, picked up from the
//     receiver's freq state).
//   - Socket.IO Event ("2[...]") `remove_connection` emits
//     `stationRemoved(sid)`.

#include <QtTest>
#include <QSignalSpy>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QPointer>
#include <QWebSocket>
#include <QWebSocketServer>

#include "core/FreeDVReporterClient.h"
#include "core/FreeDVStation.h"
#include "core/DxSpot.h"

using namespace NereusSDR;

// Wrap a Socket.IO Event in the on-the-wire form: Engine.IO type '4'
// (Message) + Socket.IO type '2' (Event) + JSON array
// `["event_name", {...}]`.
static QString makeSocketIoEvent(const QString& name, const QJsonObject& data) {
    QJsonArray arr;
    arr.append(name);
    arr.append(data);
    return QStringLiteral("42")
           + QString::fromUtf8(QJsonDocument(arr).toJson(QJsonDocument::Compact));
}

class TestFreeDVReporterSocketIo : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void engineIOOpenParsesPingIntervalAndSendsAuth();
    void engineIOPingTriggersPongReply();
    void socketIOConnectAckMarksConnected();
    void newConnectionEmitsStationAdded();
    void freqChangeEmitsStationUpdatedAndSpot();
    void dialAndQsyUseTheCurrentSideband();
    void qsyInvitationRequiresLiveValidFields();
    void txReportRefreshesWaveformOnlyWhenChanged();
    void rxReportUsesOnlyTheTransmittersSideband();
    void rxReportEmitsSpotForTransmitter();
    void removeConnectionEmitsStationRemoved();
    void theMessagesAreByteForByteTheSame();
    void aViewerSignsOnWithoutAnIdentity();
};

void TestFreeDVReporterSocketIo::initTestCase() {
    // qRegisterMetaType() is normally needed for QSignalSpy. Q_DECLARE_
    // METATYPE on DxSpot + FreeDVStation makes this automatic at first
    // use, but the explicit call documents the dependency.
    qRegisterMetaType<NereusSDR::DxSpot>("NereusSDR::DxSpot");
    qRegisterMetaType<NereusSDR::FreeDVStation>("NereusSDR::FreeDVStation");
}

void TestFreeDVReporterSocketIo::engineIOOpenParsesPingIntervalAndSendsAuth() {
    FreeDVReporterClient c;

    // Engine.IO Open: type '0' followed by JSON object with sid +
    // pingInterval + pingTimeout. Freedv-gui's qso.freedv.org server
    // sends pingInterval=25000 in production; we use 30000 here to
    // verify the value gets parsed (not a hard-coded default).
    QJsonObject openObj;
    openObj["sid"] = QStringLiteral("abc123");
    openObj["pingInterval"] = 30000;
    openObj["pingTimeout"] = 20000;
    QString openMsg = QStringLiteral("0")
        + QString::fromUtf8(QJsonDocument(openObj).toJson(QJsonDocument::Compact));

    c.handleEngineIOForTest(openMsg);

    QCOMPARE(c.pingIntervalMsForTest(), 30000);

    // The client must have responded with a Socket.IO Connect packet
    // ("40" prefix) carrying the view-only auth dict.
    QString sent = c.lastSentMessageForTest();
    QVERIFY2(sent.startsWith(QStringLiteral("40")),
             qPrintable(QStringLiteral("expected '40...' Socket.IO Connect, got: ") + sent));
    QString payload = sent.mid(2);
    QJsonDocument doc = QJsonDocument::fromJson(payload.toUtf8());
    QVERIFY(doc.isObject());
    QJsonObject auth = doc.object();
    QCOMPARE(auth.value("role").toString(), QStringLiteral("view"));
    QCOMPARE(auth.value("protocol_version").toInt(), 2);
}

void TestFreeDVReporterSocketIo::engineIOPingTriggersPongReply() {
    FreeDVReporterClient c;

    // Drive an Engine.IO Open first so the client is in the steady-state
    // (otherwise lastSentMessageForTest holds the prior auth string).
    QJsonObject openObj;
    openObj["sid"] = QStringLiteral("abc123");
    openObj["pingInterval"] = 25000;
    c.handleEngineIOForTest(QStringLiteral("0")
        + QString::fromUtf8(QJsonDocument(openObj).toJson(QJsonDocument::Compact)));

    c.handleEngineIOForTest(QStringLiteral("2"));  // Engine.IO Ping
    QCOMPARE(c.lastSentMessageForTest(), QStringLiteral("3"));  // Pong
}

void TestFreeDVReporterSocketIo::socketIOConnectAckMarksConnected() {
    FreeDVReporterClient c;
    QVERIFY(!c.isConnected());

    // Socket.IO Connect ACK: type '0' inside an Engine.IO Message.
    // Server sends "40{\"sid\":\"xyz\"}" on successful handshake.
    c.handleSocketIOForTest(QStringLiteral("0{\"sid\":\"xyz\"}"));
    QVERIFY(c.isConnected());
}

void TestFreeDVReporterSocketIo::newConnectionEmitsStationAdded() {
    FreeDVReporterClient c;
    QSignalSpy addSpy(&c, &FreeDVReporterClient::stationAdded);

    QJsonObject obj;
    obj["sid"] = QStringLiteral("sid-aaa");
    obj["callsign"] = QStringLiteral("VK5DGR");
    obj["grid_square"] = QStringLiteral("PF95");
    obj["version"] = QStringLiteral("freedv-gui 1.9.10");
    obj["rx_only"] = false;
    obj["connect_time"] = QStringLiteral("2026-05-10T14:00:00Z");
    obj["last_update"] = QStringLiteral("2026-05-10T14:00:00Z");

    c.handleSocketIOForTest(makeSocketIoEvent(QStringLiteral("new_connection"), obj).mid(1));

    QCOMPARE(addSpy.count(), 1);
    auto args = addSpy.first();
    QCOMPARE(args[0].toString(), QStringLiteral("sid-aaa"));
    auto info = args[1].value<FreeDVStation>();
    QCOMPARE(info.callsign, QStringLiteral("VK5DGR"));
    QCOMPARE(info.gridSquare, QStringLiteral("PF95"));
    QCOMPARE(info.version, QStringLiteral("freedv-gui 1.9.10"));
    QCOMPARE(info.rxOnly, false);

    QCOMPARE(c.stations().size(), 1);
    QVERIFY(c.stations().contains(QStringLiteral("sid-aaa")));
}

void TestFreeDVReporterSocketIo::freqChangeEmitsStationUpdatedAndSpot() {
    FreeDVReporterClient c;

    // First: a new_connection so we have a sid we can update.
    QJsonObject newConn;
    newConn["sid"] = QStringLiteral("sid-bbb");
    newConn["callsign"] = QStringLiteral("K6AQ");
    newConn["grid_square"] = QStringLiteral("CM87");
    newConn["version"] = QStringLiteral("freedv-gui 1.9.10");
    newConn["rx_only"] = false;
    newConn["connect_time"] = QStringLiteral("2026-05-10T14:00:00Z");
    newConn["last_update"] = QStringLiteral("2026-05-10T14:00:00Z");
    c.handleSocketIOForTest(makeSocketIoEvent(QStringLiteral("new_connection"), newConn).mid(1));

    // Now spy on the dual-feed signals.
    QSignalSpy updateSpy(&c, &FreeDVReporterClient::stationUpdated);
    QSignalSpy spotSpy(&c, &FreeDVReporterClient::spotReceived);

    QJsonObject freq;
    freq["sid"] = QStringLiteral("sid-bbb");
    freq["sideband"] = QStringLiteral("LSB");
    freq["callsign"] = QStringLiteral("K6AQ");
    freq["grid_square"] = QStringLiteral("CM87");
    freq["freq"] = qint64(14236000);  // 14.236 MHz, FreeDV calling
    freq["last_update"] = QStringLiteral("2026-05-10T14:01:00Z");
    c.handleSocketIOForTest(makeSocketIoEvent(QStringLiteral("freq_change"), freq).mid(1));

    // stationUpdated: rich-state feed for FreeDVStationModel
    QCOMPARE(updateSpy.count(), 1);
    auto upArgs = updateSpy.first();
    QCOMPARE(upArgs[0].toString(), QStringLiteral("sid-bbb"));
    auto info = upArgs[1].value<FreeDVStation>();
    QCOMPARE(info.frequencyHz, quint64(14236000));
    QCOMPARE(info.callsign, QStringLiteral("K6AQ"));

    // spotReceived: panadapter-overlay feed (NereusSDR dual-feed)
    QCOMPARE(spotSpy.count(), 1);
    auto spot = spotSpy.first().first().value<DxSpot>();
    QCOMPARE(spot.dxCall, QStringLiteral("K6AQ"));
    QCOMPARE(spot.spotterCall, QStringLiteral("K6AQ"));  // self-reported
    QCOMPARE(spot.freqMhz, 14.236);
    QCOMPARE(spot.source, QStringLiteral("FreeDV"));
    QCOMPARE(info.sideband, QStringLiteral("LSB"));
    QCOMPARE(spot.reportedSideband, info.sideband);
    for (const QString& value : {QStringLiteral("USB"), QStringLiteral("unknown"), QString()}) {
        if (value.isEmpty()) {
            freq.remove(QStringLiteral("sideband"));
        } else {
            freq["sideband"] = value;
        }
        c.handleSocketIOForTest(makeSocketIoEvent(QStringLiteral("freq_change"), freq).mid(1));
        const auto station = updateSpy.last()[1].value<FreeDVStation>();
        QCOMPARE(station.sideband, value == QStringLiteral("USB") ? value : QString());
        QCOMPARE(station.frequencyHz, quint64(14236000));
        QCOMPARE(spotSpy.last()[0].value<DxSpot>().reportedSideband, station.sideband);
    }
}

void TestFreeDVReporterSocketIo::dialAndQsyUseTheCurrentSideband()
{
    FreeDVReporterClient c;
    constexpr int kDial = 7'177'000;
    c.setFrequency(kDial, QStringLiteral("LSB"));
    QVERIFY(c.lastSentMessageForTest().isEmpty());
    const auto expectedDial = [kDial](const QString& sideband) {
        return makeSocketIoEvent(QStringLiteral("freq_change"),
                                 {{"freq", kDial}, {"sideband", sideband}});
    };
    const auto connectReporter = [&c]() {
        c.handleEngineIOForTest(QStringLiteral("40{}"));
        c.handleEngineIOForTest(makeSocketIoEvent(QStringLiteral("connection_successful"), {}));
    };
    connectReporter();
    QCOMPARE(c.lastSentMessageForTest(), expectedDial(QStringLiteral("LSB")));
    c.setHiddenFromView(true);
    c.setHiddenFromView(false);
    QCOMPARE(c.lastSentMessageForTest(), expectedDial(QStringLiteral("LSB")));

    for (const QString& sideband : {QStringLiteral("USB"), QStringLiteral("LSB"), QString()}) {
        c.setFrequency(kDial, sideband.isEmpty() ? QStringLiteral("invalid") : sideband);
        QCOMPARE(c.lastReportedSideband(), sideband);
        QCOMPARE(c.lastSentMessageForTest(), expectedDial(sideband));
        c.requestQSY(QStringLiteral("destination"), kDial + 500, QStringLiteral("hello"));
        QCOMPARE(c.lastSentMessageForTest(),
                 makeSocketIoEvent(QStringLiteral("qsy_request"),
                                   {{"dest_sid", QStringLiteral("destination")},
                                    {"message", QStringLiteral("hello")}, {"frequency", kDial + 500},
                                    {"sideband", sideband}}));
        c.handleEngineIOForTest(QStringLiteral("41"));
        c.clearLastSentForTest();
        connectReporter();
        QCOMPARE(c.lastSentMessageForTest(), expectedDial(sideband));
    }
    c.setFrequency(kDial, QStringLiteral("LSB"));
    c.setFrequency(kDial);
    QCOMPARE(c.lastSentMessageForTest(), expectedDial(QString()));
}

void TestFreeDVReporterSocketIo::qsyInvitationRequiresLiveValidFields()
{
    FreeDVReporterClient c;
    QSignalSpy spy(&c, &FreeDVReporterClient::qsyRequestReceived);
    const QString event = QStringLiteral("qsy_request");
    QJsonObject data{{"callsign", QStringLiteral("A1TEST")}, {"frequency", 7177000},
                     {"message", QStringLiteral("hello")}, {"sideband", QStringLiteral("LSB")}};
    const auto receive = [&]() { c.handleEngineIOForTest(makeSocketIoEvent(event, data)); };
    receive();
    QVERIFY(spy.isEmpty());
    c.handleEngineIOForTest(QStringLiteral("40{}"));
    c.clearLastSentForTest();
    receive();
    QCOMPARE(spy.size(), 1);
    QCOMPARE(spy.first().at(0).toString(), QStringLiteral("A1TEST"));
    QCOMPARE(spy.first().at(1).toULongLong(), quint64(7177000));
    QCOMPARE(spy.first().at(2).toString(), QStringLiteral("hello"));
    QCOMPARE(spy.first().at(3).toString(), QStringLiteral("LSB"));
    data.remove("sideband");
    receive();
    QCOMPARE(spy.size(), 2);
    QVERIFY(spy.last().at(3).toString().isEmpty());
    data["sideband"] = 42;
    receive();
    QCOMPARE(spy.size(), 3);
    QVERIFY(spy.last().at(3).toString().isEmpty());
    QVERIFY(c.lastSentMessageForTest().isEmpty());

    spy.clear();
    c.handleEngineIOForTest(QStringLiteral("42[\"bulk_update\",[[\"qsy_request\","
                                           "{\"callsign\":\"A1TEST\",\"frequency\":7177000,\"message\":\"\"}]]]"));
    const QJsonObject valid = data;
    for (const QJsonValue& value : QJsonArray{0, -1, 7.177, 1e10, QStringLiteral("7177000")}) {
        data["frequency"] = value;
        receive();
    }
    data = valid;
    data["callsign"] = QStringLiteral("A1TEST\nSpoof");
    receive();
    data["callsign"] = QString(65, QLatin1Char('A'));
    receive();
    data = valid;
    data["message"] = QString(1025, QLatin1Char('X'));
    receive();
    data.remove("message");
    receive();
    QVERIFY(spy.isEmpty());
}

void TestFreeDVReporterSocketIo::txReportRefreshesWaveformOnlyWhenChanged()
{
    FreeDVReporterClient c;
    QSignalSpy spots(&c, &FreeDVReporterClient::spotReceived);
    const QJsonObject station{{"sid", "tx"}, {"callsign", "A1TEST"}};
    c.handleEngineIOForTest(makeSocketIoEvent("new_connection", station));
    QJsonObject tx{{"sid", "tx"}, {"transmitting", false}, {"mode", "RADEV1"}};
    c.handleEngineIOForTest(makeSocketIoEvent("tx_report", tx));
    QVERIFY(spots.isEmpty());
    QJsonObject dial = station;
    dial["freq"] = 7177000;
    dial["sideband"] = QStringLiteral("LSB");
    c.handleEngineIOForTest(makeSocketIoEvent("freq_change", dial));
    QCOMPARE(spots.size(), 1);
    QCOMPARE(spots.last().first().value<DxSpot>().comment, QStringLiteral("RADEV1"));
    tx["mode"] = QStringLiteral("RADEV2");
    c.handleEngineIOForTest(makeSocketIoEvent("tx_report", tx));
    QCOMPARE(spots.size(), 2);
    const DxSpot refreshed = spots.last().first().value<DxSpot>();
    QCOMPARE(refreshed.comment, QStringLiteral("RADEV2"));
    QCOMPARE(refreshed.reportedSideband, QStringLiteral("LSB"));
    QCOMPARE(refreshed.freqMhz, 7.177);
    for (const bool transmitting : {true, false}) {
        tx["transmitting"] = transmitting;
        c.handleEngineIOForTest(makeSocketIoEvent("tx_report", tx));
    }
    QCOMPARE(spots.size(), 2);
}

void TestFreeDVReporterSocketIo::rxReportUsesOnlyTheTransmittersSideband()
{
    for (const QString& scenario : {QStringLiteral("exact"), QStringLiteral("off dial"),
                                   QStringLiteral("conflict"), QStringLiteral("missing")}) {
        FreeDVReporterClient c;
        const auto addDial = [&](const QString& sid, const QString& call,
                                 int hz, const QString& sideband) {
            c.handleEngineIOForTest(makeSocketIoEvent("freq_change",
                {{"sid", sid}, {"callsign", call}, {"freq", hz}, {"sideband", sideband}}));
        };
        addDial("rx", "A1TEST", 7177000, "USB");
        if (scenario != QStringLiteral("missing")) {
            addDial("tx", "B1TEST", scenario == QStringLiteral("off dial") ? 7177001 : 7177000, "LSB");
        }
        if (scenario == QStringLiteral("conflict")) {
            addDial("tx2", "B1TEST", 7177000, "USB");
        }
        QSignalSpy spots(&c, &FreeDVReporterClient::spotReceived);
        const QJsonObject rx{{"sid", "rx"}, {"receiver_callsign", "A1TEST"},
                             {"callsign", "B1TEST"}, {"mode", "RADEV2"}, {"snr", 7}};
        c.handleEngineIOForTest(makeSocketIoEvent("rx_report", rx));
        c.handleEngineIOForTest(makeSocketIoEvent("rx_report", rx));
        QCOMPARE(spots.size(), 1);
        const DxSpot spot = spots.first().first().value<DxSpot>();
        QCOMPARE(spot.reportedSideband, scenario == QStringLiteral("exact") ? QStringLiteral("LSB") : QString());
        QCOMPARE(spot.comment, QStringLiteral("RADEV2"));
    }
}

void TestFreeDVReporterSocketIo::rxReportEmitsSpotForTransmitter() {
    FreeDVReporterClient c;

    // Seed: receiver station "sid-rx" with frequency 14236000 set via
    // new_connection + freq_change. (No rx_report-only station has a
    // known frequency, so a spot cannot be synthesized without it.)
    QJsonObject newConn;
    newConn["sid"] = QStringLiteral("sid-rx");
    newConn["callsign"] = QStringLiteral("N6DRC");
    newConn["grid_square"] = QStringLiteral("CM87");
    newConn["version"] = QStringLiteral("freedv-gui 1.9.10");
    newConn["rx_only"] = true;
    newConn["connect_time"] = QStringLiteral("2026-05-10T14:00:00Z");
    newConn["last_update"] = QStringLiteral("2026-05-10T14:00:00Z");
    c.handleSocketIOForTest(makeSocketIoEvent(QStringLiteral("new_connection"), newConn).mid(1));

    QJsonObject freq;
    freq["sid"] = QStringLiteral("sid-rx");
    freq["callsign"] = QStringLiteral("N6DRC");
    freq["grid_square"] = QStringLiteral("CM87");
    freq["freq"] = qint64(14236000);
    freq["last_update"] = QStringLiteral("2026-05-10T14:01:00Z");
    c.handleSocketIOForTest(makeSocketIoEvent(QStringLiteral("freq_change"), freq).mid(1));

    // Spy AFTER seeding so we count only the rx_report's emission.
    QSignalSpy spotSpy(&c, &FreeDVReporterClient::spotReceived);

    QJsonObject rxRep;
    rxRep["sid"] = QStringLiteral("sid-rx");
    rxRep["receiver_callsign"] = QStringLiteral("N6DRC");
    rxRep["receiver_grid_square"] = QStringLiteral("CM87");
    rxRep["callsign"] = QStringLiteral("VK5DGR");  // the transmitter
    rxRep["snr"] = 7;
    rxRep["mode"] = QStringLiteral("700D");
    rxRep["last_update"] = QStringLiteral("2026-05-10T14:02:00Z");
    c.handleSocketIOForTest(makeSocketIoEvent(QStringLiteral("rx_report"), rxRep).mid(1));

    QCOMPARE(spotSpy.count(), 1);
    auto spot = spotSpy.first().first().value<DxSpot>();
    QCOMPARE(spot.dxCall, QStringLiteral("VK5DGR"));   // tx callsign
    QCOMPARE(spot.spotterCall, QStringLiteral("N6DRC"));  // rx callsign
    QCOMPARE(spot.freqMhz, 14.236);
    QCOMPARE(spot.snr, 7);
    QCOMPARE(spot.source, QStringLiteral("FreeDV"));
}

void TestFreeDVReporterSocketIo::removeConnectionEmitsStationRemoved() {
    FreeDVReporterClient c;

    QJsonObject newConn;
    newConn["sid"] = QStringLiteral("sid-ccc");
    newConn["callsign"] = QStringLiteral("VK5DGR");
    newConn["grid_square"] = QStringLiteral("PF95");
    newConn["version"] = QStringLiteral("freedv-gui 1.9.10");
    newConn["rx_only"] = false;
    newConn["connect_time"] = QStringLiteral("2026-05-10T14:00:00Z");
    newConn["last_update"] = QStringLiteral("2026-05-10T14:00:00Z");
    c.handleSocketIOForTest(makeSocketIoEvent(QStringLiteral("new_connection"), newConn).mid(1));
    QCOMPARE(c.stations().size(), 1);

    QSignalSpy remSpy(&c, &FreeDVReporterClient::stationRemoved);

    QJsonObject rem;
    rem["sid"] = QStringLiteral("sid-ccc");
    rem["callsign"] = QStringLiteral("VK5DGR");
    rem["grid_square"] = QStringLiteral("PF95");
    rem["version"] = QStringLiteral("freedv-gui 1.9.10");
    rem["rx_only"] = false;
    rem["last_update"] = QStringLiteral("2026-05-10T14:03:00Z");
    c.handleSocketIOForTest(makeSocketIoEvent(QStringLiteral("remove_connection"), rem).mid(1));

    QCOMPARE(remSpy.count(), 1);
    QCOMPARE(remSpy.first().first().toString(), QStringLiteral("sid-ccc"));
    QCOMPARE(c.stations().size(), 0);
}

namespace {

// A reporter server on 127.0.0.1 that keeps every text the client sends.
class Server : public QObject {
public:
    explicit Server(int pingIntervalMs)
        : m_server(QStringLiteral("freedv-baseline"), QWebSocketServer::NonSecureMode)
    {
        connect(&m_server, &QWebSocketServer::newConnection, this, [this, pingIntervalMs]() {
            socket = m_server.nextPendingConnection();
            socket->setParent(this);
            connect(socket, &QWebSocket::textMessageReceived, this, [this](const QString& text) {
                if (text == QStringLiteral("2")) {
                    ++clientPings;
                    return;
                }
                texts.append(text);
                if (text.startsWith(QStringLiteral("40"))) {
                    socket->sendTextMessage(QStringLiteral("40{\"sid\":\"session\"}"));
                    socket->sendTextMessage(QStringLiteral("42[\"connection_successful\",{}]"));
                }
            });
            socket->sendTextMessage(
                QStringLiteral("0{\"sid\":\"eio\",\"pingInterval\":%1}").arg(pingIntervalMs));
        });
    }
    bool listen() { return m_server.listen(QHostAddress::LocalHost, 0); }
    QString url() const
    {
        return QStringLiteral("ws://127.0.0.1:%1/socket.io/?EIO=4&transport=websocket")
            .arg(m_server.serverPort());
    }

    QPointer<QWebSocket> socket;
    QStringList texts;
    int clientPings{0};

private:
    QWebSocketServer m_server;
};

QString hostOs()
{
#if defined(Q_OS_MACOS)
    return QStringLiteral("macOS");
#elif defined(Q_OS_WIN)
    return QStringLiteral("Windows");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("Linux");
#else
    return QStringLiteral("Unknown");
#endif
}

} // namespace

// Everything a reporting station sends, as it was before its connection code
// was shared with the HamDV map.
void TestFreeDVReporterSocketIo::theMessagesAreByteForByteTheSame()
{
    Server server(300);
    QVERIFY(server.listen());
    FreeDVReporterClient c;
    c.setServerUrl(server.url());
    c.setIdentity(QStringLiteral("KG4VCF"), QStringLiteral("EM73"), QStringLiteral("QRV"),
                  QStringLiteral("NereusSDR test"));
    c.setFrequency(14236000, QStringLiteral("USB"));
    c.setTransmitting(false, QStringLiteral("RADEV1"));
    QSignalSpy lost(&c, &FreeDVReporterClient::connectionLost);
    c.startConnection();

    const QString freq =
        QStringLiteral("42[\"freq_change\",{\"freq\":14236000,\"sideband\":\"USB\"}]");
    const QString receiving =
        QStringLiteral("42[\"tx_report\",{\"mode\":\"RADEV1\",\"transmitting\":false}]");
    const QString qrv = QStringLiteral("42[\"message_update\",{\"message\":\"QRV\"}]");
    const QStringList signOn{
        QStringLiteral("40{\"callsign\":\"KG4VCF\",\"grid_square\":\"EM73\",\"os\":\"%1\","
                       "\"protocol_version\":2,\"role\":\"report\",\"rx_only\":false,"
                       "\"version\":\"NereusSDR test\"}").arg(hostOs()),
        qrv, freq, receiving, qrv};
    QTRY_COMPARE(server.texts, signOn);
    server.texts.clear();

    server.socket->sendTextMessage(QStringLiteral("2"));
    QTRY_COMPARE(server.texts.size(), 1);
    c.setFrequency(7177000, QStringLiteral("LSB"));
    c.setTransmitting(true, QStringLiteral("RADEV1"));
    c.sendRxReport(QString(), QStringLiteral("RADEV1"), -3);
    c.sendRxReport(QStringLiteral("W1AW"), QStringLiteral("RADEV2"), 7);
    c.updateMessage(QStringLiteral("CQ 40 m"));
    c.requestQSY(QStringLiteral("sid-1"), 14240000, QStringLiteral("Up 4"));
    c.setHiddenFromView(true);
    c.setHiddenFromView(false);
    const QString lsb =
        QStringLiteral("42[\"freq_change\",{\"freq\":7177000,\"sideband\":\"LSB\"}]");
    const QString sending =
        QStringLiteral("42[\"tx_report\",{\"mode\":\"RADEV1\",\"transmitting\":true}]");
    const QString cq = QStringLiteral("42[\"message_update\",{\"message\":\"CQ 40 m\"}]");
    const QStringList all{
        QStringLiteral("3"), lsb, sending,
        QStringLiteral("42[\"rx_report\",{\"callsign\":\"\",\"mode\":\"RADEV1\",\"snr\":-3}]"),
        QStringLiteral("42[\"rx_report\",{\"callsign\":\"W1AW\",\"mode\":\"RADEV2\",\"snr\":7}]"),
        cq,
        QStringLiteral("42[\"qsy_request\",{\"dest_sid\":\"sid-1\",\"frequency\":14240000,"
                       "\"message\":\"Up 4\",\"sideband\":\"LSB\"}]"),
        QStringLiteral("42[\"hide_self\"]"), QStringLiteral("42[\"show_self\"]"),
        lsb, sending, cq};
    QTRY_COMPARE(server.texts, all);
    // Its own keepalive, at the interval the server gave.
    QTRY_VERIFY(server.clientPings >= 2);

    // A dropped connection is retried after 5 s and says all of it again.
    server.texts.clear();
    server.socket->close();
    QTRY_COMPARE(lost.count(), 1);
    QCOMPARE(lost.first().first().toInt(), 5000);
    const QStringList again{signOn.first(), cq, lsb, sending, cq};
    QTRY_COMPARE_WITH_TIMEOUT(server.texts, again, 9000);
}

void TestFreeDVReporterSocketIo::aViewerSignsOnWithoutAnIdentity()
{
    Server server(60000);
    QVERIFY(server.listen());
    FreeDVReporterClient c;
    c.setServerUrl(server.url());
    c.startConnection();
    QTRY_COMPARE(server.texts,
                 QStringList{QStringLiteral("40{\"protocol_version\":2,\"role\":\"view\"}")});
}

QTEST_MAIN(TestFreeDVReporterSocketIo)
#include "tst_freedv_reporter_socketio.moc"
