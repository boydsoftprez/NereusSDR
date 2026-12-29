// no-port-check: NereusSDR-original tests for the MMIO 4-character
// endpoint ID, direction, terminator and outbound queue.
// Modification history (NereusSDR):
//   2026-10-25: first version. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-12-25: XML readings are named without the outer tag, and a saved
//               name that has it keeps working. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
#include <QtTest>
#include <QHostAddress>
#include <QNetworkDatagram>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>

#include <QListWidget>
#include <QPushButton>
#include <QScrollBar>
#include <QTreeWidget>

#include "core/AppSettings.h"
#include "core/mmio/ExternalVariableEngine.h"
#include "core/mmio/FormatParser.h"
#include "core/mmio/FourChar.h"
#include "core/mmio/MmioEndpoint.h"
#include "core/mmio/TcpClientEndpointWorker.h"
#include "core/mmio/UdpEndpointWorker.h"
#include "gui/containers/MmioEndpointsDialog.h"

using namespace NereusSDR;

namespace {

const QUuid kGuid(QStringLiteral("3f2504e0-4f89-11d3-9a0c-0305e82c3301"));
const QUuid kLegacyGuid(QStringLiteral("8c0c8a52-5f8b-4b8e-9d0e-1a2b3c4d5e6f"));

QString legacyKey(const QString& prop)
{
    return QStringLiteral("MmioEndpoints/%1/%2")
        .arg(kLegacyGuid.toString(QUuid::WithoutBraces), prop);
}

// Writes an endpoint the way a build from before direction, terminator
// and IDs existed saved it.
void writeLegacyEndpoint()
{
    auto& s = AppSettings::instance();
    s.setValue(legacyKey(QStringLiteral("Name")), QStringLiteral("Legacy"));
    s.setValue(legacyKey(QStringLiteral("Transport")), QStringLiteral("UdpListener"));
    s.setValue(legacyKey(QStringLiteral("Format")), QStringLiteral("Json"));
    s.setValue(legacyKey(QStringLiteral("Host")), QStringLiteral("127.0.0.1"));
    // Port 0: the listener takes any free loopback port.
    s.setValue(legacyKey(QStringLiteral("Port")), QStringLiteral("0"));
    s.setValue(legacyKey(QStringLiteral("Device")), QString());
    s.setValue(legacyKey(QStringLiteral("Baud")), QStringLiteral("9600"));
}

} // namespace

class TestMmioFourChar : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        ExternalVariableEngine::instance().shutdown();
        AppSettings::instance().clear();
    }

    void cleanup()
    {
        ExternalVariableEngine::instance().shutdown();
        AppSettings::instance().clear();
    }

    void fourCharMatchesThetis_data()
    {
        QTest::addColumn<QString>("data1");
        QTest::addColumn<int>("data2");
        QTest::addColumn<QString>("expected");
        QTest::newRow("webimage") << QStringLiteral("webimage") << 0 << QStringLiteral("web4");
        QTest::newRow("ledindicator") << QStringLiteral("ledindicator") << 0 << QStringLiteral("tCyp");
        QTest::newRow("network") << QStringLiteral("127.0.0.1") << 9000 << QStringLiteral("pcWQ");
    }

    void fourCharMatchesThetis()
    {
        QFETCH(QString, data1);
        QFETCH(int, data2);
        QFETCH(QString, expected);
        QCOMPARE(fourChar(data1, data2, kGuid), expected);
    }

    void newEndpointDefaults()
    {
        MmioEndpoint ep;
        QCOMPARE(ep.direction(), MmioEndpoint::Direction::In);
        QCOMPARE(ep.terminator(), MmioEndpoint::Terminator::None);
        QCOMPARE(ep.host(), QStringLiteral("127.0.0.1"));
        QCOMPARE(ep.port(), quint16(9000));
        ep.setGuid(kGuid);
        QCOMPARE(ep.fourChar(), QStringLiteral("pcWQ"));
        // The ID stays once worked out; a host or port edit keeps it.
        ep.setPort(9001);
        QCOMPARE(ep.fourChar(), QStringLiteral("pcWQ"));
        // A new guid gives a new ID.
        ep.setGuid(kLegacyGuid);
        QCOMPARE(ep.fourChar(), fourChar(QStringLiteral("127.0.0.1"), 9001, kLegacyGuid));
    }

    void serialEndpointIdUsesDeviceAndBaud()
    {
        MmioEndpoint ep;
        ep.setGuid(kGuid);
        ep.setTransport(MmioEndpoint::Transport::Serial);
        ep.setSerialDevice(QStringLiteral("/dev/tty.usbserial"));
        ep.setSerialBaud(9600);
        QCOMPARE(ep.fourChar(), fourChar(QStringLiteral("/dev/tty.usbserial"), 9608, kGuid));
    }

    void legacyEndpointLoadsAsInWithStableId()
    {
        writeLegacyEndpoint();
        auto& engine = ExternalVariableEngine::instance();
        engine.init();

        MmioEndpoint* ep = engine.endpoint(kLegacyGuid);
        QVERIFY(ep);
        QCOMPARE(ep->direction(), MmioEndpoint::Direction::In);
        QCOMPARE(ep->terminator(), MmioEndpoint::Terminator::None);
        const QString id = ep->fourChar();
        QCOMPARE(id, fourChar(QStringLiteral("127.0.0.1"), 0, kLegacyGuid));
        QCOMPARE(AppSettings::instance().value(legacyKey(QStringLiteral("FourChar"))).toString(), id);

        engine.shutdown();
        engine.init();
        ep = engine.endpoint(kLegacyGuid);
        QVERIFY(ep);
        QCOMPARE(ep->fourChar(), id);
        QCOMPARE(ep->direction(), MmioEndpoint::Direction::In);
    }

    void settingsRoundTrip()
    {
        writeLegacyEndpoint();
        auto& engine = ExternalVariableEngine::instance();
        engine.init();
        MmioEndpoint* ep = engine.endpoint(kLegacyGuid);
        QVERIFY(ep);
        const QString id = ep->fourChar();
        ep->setDirection(MmioEndpoint::Direction::Both);
        ep->setTerminator(MmioEndpoint::Terminator::Custom);
        ep->setCustomTerminator(QStringLiteral(";\\r"));
        ep->setUdpTargetHost(QStringLiteral("127.0.0.1"));
        ep->setUdpTargetPort(10001);
        engine.updateEndpoint(ep);

        engine.shutdown();
        engine.init();
        ep = engine.endpoint(kLegacyGuid);
        QVERIFY(ep);
        QCOMPARE(ep->direction(), MmioEndpoint::Direction::Both);
        QCOMPARE(ep->terminator(), MmioEndpoint::Terminator::Custom);
        QCOMPARE(ep->customTerminator(), QStringLiteral(";\\r"));
        QCOMPARE(ep->outboundTerminatorString(), QStringLiteral(";\r"));
        QCOMPARE(ep->udpTargetPort(), quint16(10001));
        QCOMPARE(ep->fourChar(), id);
    }

    void enqueueOnInEndpointLeavesQueueEmpty()
    {
        writeLegacyEndpoint();
        auto& engine = ExternalVariableEngine::instance();
        engine.init();
        MmioEndpoint* ep = engine.endpoint(kLegacyGuid);
        QVERIFY(ep);
        engine.enqueueOutbound(kLegacyGuid, QStringLiteral("hello"));
        QCOMPARE(ep->outboundQueueSize(), 0);

        MmioEndpoint standalone;
        QVERIFY(!standalone.enqueueOutbound(QStringLiteral("hello")));
        QCOMPARE(standalone.outboundQueueSize(), 0);
    }

    void queueKeepsAtMostMaxOutbound()
    {
        MmioEndpoint ep;
        ep.setDirection(MmioEndpoint::Direction::Out);
        for (int i = 0; i < 1005; ++i) {
            ep.enqueueOutbound(QString::number(i));
        }
        QCOMPARE(ep.outboundQueueSize(), 1000);
        QCOMPARE(kMaxOutbound, 1000);
        // The oldest messages were dropped.
        QCOMPARE(ep.takeOutboundBatch(1), QStringList{QStringLiteral("5")});
    }

    void batchIsAtMostTwentyAndTerminated()
    {
        MmioEndpoint ep;
        ep.setDirection(MmioEndpoint::Direction::Out);
        for (int i = 0; i < 25; ++i) {
            ep.enqueueOutbound(QString::number(i));
        }
        QCOMPARE(kSendBatch, 20);
        const QStringList batch = ep.takeOutboundBatch();
        QCOMPARE(batch.size(), 20);
        QCOMPARE(batch.first(), QStringLiteral("0"));
        QCOMPARE(ep.takeOutboundBatch().size(), 5);

        QCOMPARE(MmioEndpoint::composeOutbound({QStringLiteral("a"), QStringLiteral("b")},
                                               QStringLiteral("\r\n")),
                 QByteArray("a\r\nb\r\n"));
        // .NET Encoding.ASCII writes '?' for anything above 0x7F.
        QCOMPARE(MmioEndpoint::composeOutbound({QStringLiteral("é")}, QString()),
                 QByteArray("?"));

        ep.setTerminator(MmioEndpoint::Terminator::Custom);
        QCOMPARE(ep.outboundTerminatorString(), QString(QChar(u'\0')));
    }

    void udpWorkerSendsBatchesJoinedWithCrLf()
    {
        QUdpSocket receiver;
        QVERIFY(receiver.bind(QHostAddress::LocalHost, 0));

        MmioEndpoint ep;
        ep.setGuid(kGuid);
        ep.setDirection(MmioEndpoint::Direction::Out);
        ep.setTerminator(MmioEndpoint::Terminator::CrLf);
        ep.setHost(QStringLiteral("127.0.0.1"));
        ep.setPort(0);
        ep.setUdpTargetHost(QStringLiteral("127.0.0.1"));
        ep.setUdpTargetPort(receiver.localPort());
        QStringList expected;
        for (int i = 0; i < 25; ++i) {
            ep.enqueueOutbound(QStringLiteral("m%1").arg(i));
            expected << QStringLiteral("m%1").arg(i);
        }

        UdpEndpointWorker worker(&ep);
        worker.start(); // sends what is queued

        QList<QByteArray> datagrams;
        const auto drain = [&receiver, &datagrams] {
            while (receiver.hasPendingDatagrams()) {
                datagrams.append(receiver.receiveDatagram().data());
            }
            return datagrams.size() >= 2;
        };
        QTRY_VERIFY_WITH_TIMEOUT(drain(), 5000);
        QCOMPARE(datagrams.size(), 2);
        QCOMPARE(datagrams.at(0), (expected.mid(0, 20).join(QStringLiteral("\r\n"))
                                   + QStringLiteral("\r\n")).toLatin1());
        QCOMPARE(datagrams.at(1), (expected.mid(20).join(QStringLiteral("\r\n"))
                                   + QStringLiteral("\r\n")).toLatin1());
        QCOMPARE(ep.outboundQueueSize(), 0);
        worker.stop();
    }

    void tcpClientWorkerSendsOnConnect()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));

        MmioEndpoint ep;
        ep.setGuid(kGuid);
        ep.setTransport(MmioEndpoint::Transport::TcpClient);
        ep.setDirection(MmioEndpoint::Direction::Both);
        ep.setTerminator(MmioEndpoint::Terminator::Lf);
        ep.setHost(QStringLiteral("127.0.0.1"));
        ep.setPort(server.serverPort());
        ep.enqueueOutbound(QStringLiteral("one"));
        ep.enqueueOutbound(QStringLiteral("two"));

        TcpClientEndpointWorker worker(&ep);
        worker.start();
        QTRY_VERIFY_WITH_TIMEOUT(server.hasPendingConnections(), 5000);
        QTcpSocket* peer = server.nextPendingConnection();
        QVERIFY(peer);
        QByteArray received;
        const auto drain = [peer, &received] {
            received.append(peer->readAll());
            return received.size() >= 8;
        };
        QTRY_VERIFY_WITH_TIMEOUT(drain(), 5000);
        QCOMPARE(received, QByteArray("one\ntwo\n"));
        worker.stop();
    }

    // Thetis's names: the outer tag is not part of them.
    void xmlNamesDropTheOuterTag()
    {
        MmioEndpoint ep;
        ep.setGuid(kGuid);
        ep.setFormat(MmioEndpoint::Format::Xml);
        ep.mergeBatch(FormatParser::parseXml(
            "<amp id='7'><power unit='W'><fwd>120</fwd><ref>3</ref></power><temp>41</temp></amp>",
            kGuid));
        QCOMPARE(ep.variableNames(),
                 (QStringList{QStringLiteral("id"), QStringLiteral("power.fwd"),
                              QStringLiteral("power.ref"), QStringLiteral("power.unit"),
                              QStringLiteral("temp")}));
        QCOMPARE(ep.valueForName(QStringLiteral("power.fwd")).toString(), QStringLiteral("120"));
        QCOMPARE(ep.valueForName(QStringLiteral("temp")).toString(), QStringLiteral("41"));

        // A binding saved with the outer tag still reads, and still knows
        // when it was last updated.
        for (const char* old : {"amp.power.fwd", "amp.temp", "amp.id", "amp.power.unit"}) {
            QVERIFY2(ep.valueForName(QLatin1String(old)).isValid(), old);
            QVERIFY2(ep.lastUpdate(QLatin1String(old)).isValid(), old);
        }
        QCOMPARE(ep.valueForName(QStringLiteral("amp.power.fwd")).toString(),
                 QStringLiteral("120"));

        // A payload that is one tag has only that tag to go by.
        ep.mergeBatch(FormatParser::parseXml("<swr>1.4</swr>", kGuid));
        QCOMPARE(ep.valueForName(QStringLiteral("swr")).toString(), QStringLiteral("1.4"));
        QVERIFY(ep.variableNames().contains(QStringLiteral("swr")));
    }

    // Two payloads whose inner tags match do not mix up an old binding, and
    // a real name always wins over an old one spelled the same.
    void xmlOldNamesDoNotMixOrHide()
    {
        MmioEndpoint ep;
        ep.setGuid(kGuid);
        ep.mergeBatch(FormatParser::parseXml("<amp><temp>41</temp></amp>", kGuid));
        ep.mergeBatch(FormatParser::parseXml("<tuner><temp>25</temp></tuner>", kGuid));
        QCOMPARE(ep.valueForName(QStringLiteral("amp.temp")).toString(), QStringLiteral("41"));
        QCOMPARE(ep.valueForName(QStringLiteral("tuner.temp")).toString(), QStringLiteral("25"));
        QCOMPARE(ep.variableNames(), QStringList{QStringLiteral("temp")});

        ep.mergeBatch(FormatParser::parseXml("<x><amp><temp>99</temp></amp></x>", kGuid));
        QCOMPARE(ep.valueForName(QStringLiteral("amp.temp")).toString(), QStringLiteral("99"));
    }

    // The whole way in: a datagram to a saved XML endpoint reaches it.
    void xmlDatagramReachesItsEndpoint()
    {
        quint16 port = 0;
        {
            QUdpSocket free;
            QVERIFY(free.bind(QHostAddress::LocalHost, 0));
            port = free.localPort();
        }
        writeLegacyEndpoint();
        AppSettings::instance().setValue(legacyKey(QStringLiteral("Format")), QStringLiteral("Xml"));
        AppSettings::instance().setValue(legacyKey(QStringLiteral("Port")), QString::number(port));
        auto& engine = ExternalVariableEngine::instance();
        engine.init();
        MmioEndpoint* ep = engine.endpoint(kLegacyGuid);
        QVERIFY(ep);
        QUdpSocket sender;
        const auto arrived = [&] {
            sender.writeDatagram("<amp><power><fwd>120</fwd></power></amp>",
                                 QHostAddress::LocalHost, port);
            return ep->valueForName(QStringLiteral("power.fwd")).isValid();
        };
        QTRY_VERIFY_WITH_TIMEOUT(arrived(), 5000);
        QCOMPARE(ep->valueForName(QStringLiteral("amp.power.fwd")).toString(),
                 QStringLiteral("120"));
    }

    // "Values received" follows the values while the window is open, and the
    // row picked and the place scrolled to stay.
    void theWindowsValuesFollowTheLiveOnes()
    {
        writeLegacyEndpoint();
        auto& engine = ExternalVariableEngine::instance();
        engine.init();
        MmioEndpoint* ep = engine.endpoint(kLegacyGuid);
        QVERIFY(ep);
        const auto key = [](const QString& name) {
            return kLegacyGuid.toString(QUuid::WithoutBraces) + QLatin1Char('.') + name;
        };
        QHash<QString, QVariant> values;
        for (int i = 0; i < 80; ++i) { values.insert(key(QStringLiteral("name%1").arg(i)), 50.5); }
        ep->mergeBatch(values);

        MmioEndpointsDialog dialog;
        dialog.show();
        // Remove is there for the source that is picked, and only then.
        auto* const remove = dialog.findChild<QPushButton*>(QStringLiteral("mmioRemove"));
        auto* const sources = dialog.findChild<QListWidget*>();
        QVERIFY(remove && sources && sources->currentRow() == 0);
        QVERIFY(remove->isEnabled());
        sources->setCurrentRow(-1);
        QVERIFY(!remove->isEnabled());
        sources->setCurrentRow(0);
        QVERIFY(remove->isEnabled());
        auto* tree = dialog.findChild<QTreeWidget*>();
        QVERIFY(tree);
        QTRY_COMPARE(tree->topLevelItemCount(), 80);
        const auto row = [tree](const QString& name) {
            return tree->findItems(name, Qt::MatchExactly).value(0);
        };
        QTreeWidgetItem* picked = row(QStringLiteral("name7"));
        QVERIFY(picked);
        QCOMPARE(picked->text(1), QStringLiteral("50.5"));
        tree->setCurrentItem(picked);
        tree->verticalScrollBar()->setValue(tree->verticalScrollBar()->maximum() / 2);
        const int place = tree->verticalScrollBar()->value();
        QVERIFY(place > 0);

        values[key(QStringLiteral("name7"))] = 58.5;
        ep->mergeBatch(values);
        QTRY_COMPARE(row(QStringLiteral("name7"))->text(1), QStringLiteral("58.5"));
        QCOMPARE(tree->currentItem(), picked);
        QCOMPARE(tree->verticalScrollBar()->value(), place);
        // A new name adds its row and moves nothing.
        values.insert(key(QStringLiteral("late")), 1);
        ep->mergeBatch(values);
        QTRY_VERIFY(row(QStringLiteral("late")));
        QCOMPARE(tree->findItems(QStringLiteral("late"), Qt::MatchExactly).size(), 1);
        QCOMPARE(tree->findItems(QStringLiteral("name7"), Qt::MatchExactly).size(), 1);
        QCOMPARE(tree->currentItem(), picked);
        QCOMPARE(tree->verticalScrollBar()->value(), place);
    }

    void lookupByFourChar()
    {
        writeLegacyEndpoint();
        auto& engine = ExternalVariableEngine::instance();
        engine.init();
        MmioEndpoint* ep = engine.endpoint(kLegacyGuid);
        QVERIFY(ep);
        QCOMPARE(engine.endpointByFourChar(ep->fourChar()), ep);
        const QString unknown = ep->fourChar() == QStringLiteral("zzzz")
            ? QStringLiteral("yyyy") : QStringLiteral("zzzz");
        QCOMPARE(engine.endpointByFourChar(unknown), nullptr);
        QCOMPARE(engine.endpointByFourChar(QString()), nullptr);
    }
};

QTEST_MAIN(TestMmioFourChar)
#include "tst_mmio_four_char.moc"
