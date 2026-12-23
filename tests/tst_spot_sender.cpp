// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of sending spots. The cluster is a
// stand-in on this computer, and no page is opened.
#include "core/AppSettings.h"
#include "core/DxClusterClient.h"
#include "core/PotaClient.h"
#include "core/PskReporterClient.h"
#include "core/SpotCollectorClient.h"
#include "core/SpotSourceHost.h"
#include "core/WsjtxClient.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/SpotSender.h"
#include "fakes/FakeLogbookAccess.h"
#include "gui/logbook/SendSpotDialog.h"
#include "models/SpotModel.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest>

#include <optional>

using namespace NereusSDR;
using NereusSDR::Test::FakeLogbookAccess;

namespace {

constexpr int kWaitMs = 20000;

// Asks for a callsign and remembers each line it is sent.
class StandInCluster {
public:
    StandInCluster()
    {
        if (!m_server.listen(QHostAddress::LocalHost)) { qFatal("the stand-in cluster could not start"); }
        QObject::connect(&m_server, &QTcpServer::newConnection, &m_server, [this] {
            socket = m_server.nextPendingConnection();
            QObject::connect(socket, &QTcpSocket::readyRead, &m_server, [this] {
                m_bytes += socket->readAll();
                for (qsizetype end = m_bytes.indexOf('\n'); end >= 0; end = m_bytes.indexOf('\n')) {
                    lines << QString::fromLatin1(m_bytes.first(end)).trimmed();
                    m_bytes.remove(0, end + 1);
                    if (dropsAfter == lines.size()) { socket->abort(); }
                }
            });
            if (prompts) { socket->write("login: "); }
        });
    }
    quint16 port() const { return m_server.serverPort(); }
    void close() { m_server.close(); }

    QPointer<QTcpSocket> socket;
    QStringList lines;
    qsizetype dropsAfter{-1};
    bool prompts{true};

private:
    QTcpServer m_server;
    QByteArray m_bytes;
};

// A Core with no window: its logbook, its spot sources and the sender.
struct Core {
    QTemporaryDir folder;
    DxClusterClient dx, rbn;
    WsjtxClient wsjtx;
    SpotCollectorClient collector;
    PotaClient pota;
    PskReporterClient psk;
    SpotModel spots;
    SpotSourceHost sources{&dx, &rbn, &wsjtx, &collector, &pota, &psk, &spots};
    SpotSender sender{&sources};
    LogbookService logbook{LogbookPlaces::beside(folder.filePath("station.settings")), [] { return QDateTime::currentDateTime(); }};

    Core()
    {
        sender.setSettleMsForTest(300);
        logbook.setSpotSender(&sender);
    }
    QJsonObject send(const QString& call = "K1ABCD", qint64 hz = 14250000, const QString& comment = "US-0001",
                     const LogDevice& device = "Phone")
    {
        return ask({{"v", 2}, {"type", "spot"}, {"call", call}, {"hz", hz}, {"comment", comment}, {"to", QJsonArray{"cluster"}}},
                   device);
    }
    QJsonObject ask(const QJsonObject& request, const LogDevice& device = "Phone")
    {
        std::optional<QString> out;
        logbook.exchange(QString::fromUtf8(QJsonDocument(request).toJson()), device, {}, &logbook,
                         [&](const QString& reply, bool) { out = reply; });
        if (!QTest::qWaitFor([&] { return out.has_value(); }, kWaitMs)) { return {}; }
        return QJsonDocument::fromJson(out->toUtf8()).object();
    }
    static QJsonObject result(const QJsonObject& reply) { return reply.value("results").toArray().at(0).toObject(); }
};

const SendSpotDialog::Station kStation{"K1ABCD", 14250000, "USB", "US-0001"};

QLabel* label(const QWidget& in, const char* name) { return in.findChild<QLabel*>(QLatin1String(name)); }
QPushButton* button(const QWidget& in, const char* name) { return in.findChild<QPushButton*>(QLatin1String(name)); }
QLineEdit* edit(const QWidget& in, const char* name) { return in.findChild<QLineEdit*>(QLatin1String(name)); }

} // namespace

class TestSpotSender : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void theLineAndTheDetails()
    {
        QCOMPARE(SpotSender::clusterLine("k1abcd", 14250000, " cq US-0001 "), "DX 14250.0 K1ABCD cq US-0001");
        QCOMPARE(SpotSender::clusterLine("K1ABCD", 7030540, {}), "DX 7030.5 K1ABCD");
        QCOMPARE(SpotSender::pageDetails("pota", "k1abcd", 14250000, "usb", "US-0001", "CQ"),
                 "Callsign: K1ABCD\nPark: US-0001\nFrequency: 14250.0 kHz\nMode: USB\nComment: CQ");
        QCOMPARE(SpotSender::pageDetails("sota", "K1ABCD", 14285000, "CW", "W1/AM-001", {}),
                 "Callsign: K1ABCD\nSummit: W1/AM-001\nFrequency: 14.2850 MHz\nMode: CW");
        for (const char* const kind : {"pota", "sota"}) {
            QCOMPARE(QUrl(SpotSender::pageAddress(kind)).scheme(), "https");
        }
    }

    void whatIsRefused_data()
    {
        QTest::addColumn<QString>("call");
        QTest::addColumn<qint64>("hz");
        QTest::addColumn<QString>("comment");
        QTest::addColumn<bool>("goes");
        const qint64 hz = 14250000;
        QTest::newRow("fine") << "K1ABCD" << hz << QString(30, 'x') << true;
        QTest::newRow("portable") << "VP8/K1ABCD/P" << hz << "" << true;
        QTest::newRow("outside a band") << "K1ABCD" << qint64(14400000) << "" << false;
        QTest::newRow("no frequency") << "K1ABCD" << qint64(0) << "" << false;
        QTest::newRow("31 characters") << "K1ABCD" << hz << QString(31, 'x') << false;
        QTest::newRow("two lines") << "K1ABCD" << hz << "cq\r\nbye" << false;
        QTest::newRow("a line break at the end") << "K1ABCD" << hz << "cq\n" << false;
        QTest::newRow("a second command") << "K1ABCD" << hz << "cq;bye" << false;
        QTest::newRow("a control character") << "K1ABCD" << hz << QString("cq") + QChar(7) << false;
        QTest::newRow("what the cluster cannot take") << "K1ABCD" << hz << QString::fromUtf8("Zürich") << false;
        QTest::newRow("a line break in the callsign") << "K1ABCD\nDX" << hz << "" << false;
        QTest::newRow("a control character in the callsign") << QString("K1ABCD") + QChar(1) << hz << "" << false;
        QTest::newRow("a command in the callsign") << "K1ABCD;BYE" << hz << "" << false;
        QTest::newRow("words for a callsign") << "K1ABCD 14200" << hz << "" << false;
        QTest::newRow("no callsign") << "" << hz << "" << false;
    }
    void whatIsRefused()
    {
        QFETCH(QString, call);
        QFETCH(qint64, hz);
        QFETCH(QString, comment);
        QFETCH(bool, goes);
        QCOMPARE(SpotSender::problem(call, hz, comment).isEmpty(), goes);
        if (goes) { return; }
        // The Core says so itself, whatever asks it.
        Core core;
        const QJsonObject reply = core.send(call, hz, comment);
        QVERIFY(!reply.value("ok").toBool(true));
        QCOMPARE(reply.value("reason").toString(), SpotSender::problem(call, hz, comment));
    }

    void theCoreSendsItOnce()
    {
        StandInCluster cluster;
        Core core;
        core.dx.connectToCluster("127.0.0.1", cluster.port(), "K9TEST");
        QTRY_COMPARE_WITH_TIMEOUT(cluster.lines, QStringList("K9TEST"), kWaitMs);
        const QJsonObject reply = core.send();
        QCOMPARE(reply.value("type").toString(), "spot");
        QVERIFY(reply.value("ok").toBool());
        QCOMPARE(reply.value("results").toArray(), QJsonArray({QJsonObject{{"to", "cluster"}, {"ok", true}, {"text", ""}}}));
        QCOMPARE(cluster.lines, QStringList({"K9TEST", "DX 14250.0 K1ABCD US-0001"}));
        // Another place is not one that the Core sends to.
        const QJsonObject other = core.ask({{"v", 2}, {"type", "spot"}, {"call", "K1ABCD"}, {"hz", 14250000}, {"to", QJsonArray{"pota"}}});
        QVERIFY(!Core::result(other).value("ok").toBool(true));
        // Nor does a device that is no longer paired.
        LogDevice gone("Phone");
        gone.removed = std::make_shared<std::atomic<bool>>(true);
        QVERIFY(!core.send("K1ABCD", 14250000, {}, gone).value("ok").toBool());
        QCOMPARE(cluster.lines.size(), 2);
    }

    void notConnectedAndDropped()
    {
        StandInCluster cluster;
        cluster.prompts = false;
        Core core;
        QJsonObject result = Core::result(core.send());
        QVERIFY(!result.value("ok").toBool(true));
        QCOMPARE(result.value("text").toString(), "The DX cluster is not connected.");
        // Before the sign-in, the cluster would take the spot for a callsign.
        core.dx.connectToCluster("127.0.0.1", cluster.port(), "K9TEST");
        QTRY_VERIFY_WITH_TIMEOUT(core.dx.isConnected() && cluster.socket, kWaitMs);
        QCOMPARE(Core::result(core.send()).value("text").toString(), "The DX cluster is still signing in. Try again shortly.");
        cluster.socket->write("login: ");
        QTRY_COMPARE_WITH_TIMEOUT(cluster.lines, QStringList("K9TEST"), kWaitMs);
        cluster.dropsAfter = 2;
        cluster.prompts = true; // it asks again when the client comes back
        core.sender.setSettleMsForTest(kWaitMs / 2);
        result = Core::result(core.send());
        QVERIFY(!result.value("ok").toBool(true));
        QCOMPARE(result.value("text").toString(),
                 "The DX cluster's connection dropped while sending. The spot may have been sent.");
        // It is not sent again when the cluster is back.
        QTRY_COMPARE_WITH_TIMEOUT(cluster.lines.value(2), "K9TEST", kWaitMs);
        QTest::qWait(300);
        QCOMPARE(cluster.lines, QStringList({"K9TEST", "DX 14250.0 K1ABCD US-0001", "K9TEST"}));
    }

    void onlyThePressSends()
    {
        StandInCluster cluster;
        Core core;
        core.dx.connectToCluster("127.0.0.1", cluster.port(), "K9TEST");
        QTRY_COMPARE_WITH_TIMEOUT(cluster.lines.size(), 1, kWaitMs);
        FakeLogbookAccess log;
        log.holds = true;
        SendSpotDialog dialog({&log, &core.sources, nullptr, {}, {}, {}}, kStation, nullptr);
        dialog.show();
        QCOMPARE(label(dialog, "spotLine")->text(), "DX 14250.0 K1ABCD USB US-0001");
        for (const char* const field : {"spotCall", "spotMhz", "spotMode", "spotReference", "spotComment"}) {
            QTest::keyClick(edit(dialog, field), Qt::Key_Return);
        }
        QVERIFY(log.asked.isEmpty());
        QVERIFY(dialog.isVisible());
        edit(dialog, "spotComment")->setText(QString(31, 'x'));
        QVERIFY(!button(dialog, "clusterButton")->isEnabled());
        edit(dialog, "spotComment")->setText("cq");
        QCOMPARE(label(dialog, "spotLine")->text(), "DX 14250.0 K1ABCD cq");
        button(dialog, "clusterButton")->click();
        button(dialog, "clusterButton")->click(); // Off while it goes.
        QCOMPARE(log.asked.size(), 1);
        QCOMPARE(log.asked.first(), QJsonObject({{"type", "spot"}, {"call", "K1ABCD"}, {"hz", 14250000}, {"comment", "cq"},
                                                 {"to", QJsonArray{"cluster"}}}));
        log.held.takeFirst()({{"ok", true}, {"results", QJsonArray{QJsonObject{{"to", "cluster"}, {"ok", true}, {"text", ""}}}}});
        QCOMPARE(label(dialog, "spotStatus")->text(), "Spot of K1ABCD sent to the DX cluster.");
        QVERIFY(!button(dialog, "clusterButton")->isEnabled()); // Until something in it is different.
        edit(dialog, "spotComment")->setText("qsy");
        QVERIFY(button(dialog, "clusterButton")->isEnabled());
    }

    void whatBecomesOfIt_data()
    {
        QTest::addColumn<QJsonObject>("reply");
        QTest::addColumn<QString>("words");
        QTest::newRow("dropped") << QJsonObject{{"ok", true}, {"results", QJsonArray{QJsonObject{{"to", "cluster"}, {"ok", false},
            {"text", "It dropped."}}}}} << "It dropped.";
        QTest::newRow("no answer") << QJsonObject{{"ok", false}, {"reason", "The Core did not answer."}, {"unanswered", true}}
                                   << "The Core did not answer. The spot may have been sent.";
        QTest::newRow("never left") << QJsonObject{{"ok", false}, {"reason", "Connect to the Core to do this."}}
                                    << "Connect to the Core to do this.";
        QTest::newRow("an older Core") << QJsonObject{{"ok", false}, {"unknown", true}, {"reason", "?"}}
                                       << "This Core does not offer sending spots.";
    }
    void whatBecomesOfIt()
    {
        QFETCH(QJsonObject, reply);
        QFETCH(QString, words);
        StandInCluster cluster;
        Core core;
        core.dx.connectToCluster("127.0.0.1", cluster.port(), "K9TEST");
        QTRY_COMPARE_WITH_TIMEOUT(cluster.lines.size(), 1, kWaitMs);
        FakeLogbookAccess log;
        log.answer = reply;
        SendSpotDialog dialog({&log, &core.sources, nullptr, {}, {}, {}}, kStation, nullptr);
        dialog.show();
        button(dialog, "clusterButton")->click();
        QCOMPARE(label(dialog, "spotStatus")->text(), words);
        QCOMPARE(log.asked.size(), 1);

        // Closed before the answer: it is told all the same.
        log.holds = true;
        QStringList told;
        {
            SendSpotDialog closed({&log, &core.sources, nullptr, {}, [&told](const QString& out, bool) { told << out; }, {}},
                                  kStation, nullptr);
            closed.show();
            button(closed, "clusterButton")->click();
        }
        log.held.takeFirst()(reply);
        QCOMPARE(told, QStringList("Spot of K1ABCD: " + words));
    }

    void whyItIsOff()
    {
        Core core;
        FakeLogbookAccess log;
        SendSpotDialog dialog({&log, &core.sources, nullptr, {}, {}, {}}, kStation, nullptr);
        QVERIFY(!button(dialog, "clusterButton")->isEnabled());
        QCOMPARE(label(dialog, "clusterWords")->text(), "The DX cluster is not connected.");
        log.setState(LogbookAccess::State::NeedsNewerCore, "This Core needs an update to receive corrections.");
        QCOMPARE(label(dialog, "clusterWords")->text(), "This Core does not offer sending spots.");
        log.setState(LogbookAccess::State::NotConnected, "Connect to the Core to do this.");
        QCOMPARE(label(dialog, "clusterWords")->text(), "Connect to the Core to do this.");
    }

    void thePagesAreForTheOperator()
    {
        FakeLogbookAccess log;
        QList<QUrl> opened;
        SendSpotDialog dialog({&log, nullptr, nullptr, {}, {}, [&opened](const QUrl& url) { opened << url; return true; }},
                              kStation, nullptr);
        dialog.show();
        QVERIFY(!button(dialog, "sotaButton")->isEnabled());
        QCOMPARE(label(dialog, "sotaWords")->text(), "Needs a summit, such as W1/AM-001.");
        button(dialog, "potaButton")->click();
        QCOMPARE(opened, QList<QUrl>{QUrl("https://pota.app/#/")});
        QCOMPARE(QGuiApplication::clipboard()->text().replace("\r\n", "\n"),
                 "Callsign: K1ABCD\nPark: US-0001\nFrequency: 14250.0 kHz\nMode: USB\nComment: USB US-0001");
        QCOMPARE(label(dialog, "spotStatus")->text(), "Copied. Paste it on the POTA page.");
        edit(dialog, "spotReference")->setText("W1/AM-001");
        QVERIFY(!button(dialog, "potaButton")->isEnabled());
        button(dialog, "sotaButton")->click();
        QCOMPARE(opened.last(), QUrl("https://sotawatch.sota.org.uk/en/"));
        QCOMPARE(label(dialog, "spotStatus")->text(), "Copied. Paste it on the SOTAwatch page.");
        QVERIFY(log.asked.isEmpty());
    }
};

QTEST_MAIN(TestSpotSender)
#include "tst_spot_sender.moc"
