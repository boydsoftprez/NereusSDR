// tests/tst_hamdv_reporter.cpp  (NereusSDR)
// no-port-check: NereusSDR-original. Synthetic callsigns and a stand-in server.
//
// R-DV-14: the reports to the HamDV map. Nothing here reaches another
// computer: a test build's client connects to this one only, and that comes
// first below.
//
// Modification history (NereusSDR):
//   2027-01-01: Receive only on the map (R-DV-20). J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2027-01-01: The map follows the slice last used. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-12-31: Created. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.

#include "HamDvStandIn.h"
#include "MultiDeviceHarness.h"

#include <QRegularExpression>
#include <QSignalSpy>
#include <QUdpSocket>

#include "core/FreeDVRadeReporterBridge.h"
#include "core/FreeDVReporterClient.h"
#include "core/HamDvReporterBridge.h"
#include "core/HamDvReporterClient.h"
#include "core/PskReporterClient.h"
#include "core/SpotSourceHost.h"
#include "core/WdspEngine.h"
#include "core/session/StationClient.h"
#include "core/settings/SettingsProxy.h"
#include "core/settings/SettingsScope.h"
#include "core/voice/DigitalVoiceChannel.h"

namespace {

const QString kWaitingForSlice =
    QStringLiteral("Waiting for a slice in NORA V2, PACE V1 or MONDRIAN");
const QString kNoIdentity =
    QStringLiteral("Enter your callsign and grid square in Spot Hub first.");

void setIdentity()
{
    auto& s = AppSettings::instance();
    s.setValue(QStringLiteral("User/Callsign"), QStringLiteral("KG4VCF"));
    s.setValue(QStringLiteral("User/GridSquare"), QStringLiteral("EM73"));
}

std::unique_ptr<RadioModel> makeCore(const StandIn& map)
{
    auto model = std::make_unique<RadioModel>();
    model->setBoardForTest(HPSDRHW::HermesLite);
    RadioInfo info;
    info.macAddress = QStringLiteral("AA:BB:CC:DD:EE:33");
    info.boardType = HPSDRHW::HermesLite;
    model->setLastRadioInfoForTest(info);
    model->setConnectionStateForTest(ConnectionState::Connected);
    model->addSlice(QStringLiteral("pan-0"));
    model->hamDvReporter()->setServerUrl(map.url());
    return model;
}

bool hears(RadioModel& core, int slice, const QString& callsign, float snr)
{
    DigitalVoiceChannel* const channel = core.wdspEngine()->voiceChannel(slice);
    if (channel == nullptr) {
        return false;
    }
    emit channel->syncChanged(true);
    emit channel->snrChanged(snr);
    emit channel->rxTextDecoded(callsign, QString());
    return true;
}

QString wire(const char* name, const char* data)
{
    return QStringLiteral("42[\"%1\",%2]").arg(QLatin1String(name), QLatin1String(data));
}

QJsonArray logOf(const SpotSourceHost& host)
{
    return QJsonDocument::fromJson(host.hamdvSentLog().toUtf8()).array();
}

// Every mode the map was told, in order, with "+" while on the air.
QStringList modesTold(const StandIn& map)
{
    QStringList out;
    for (const QJsonObject& report : map.events("tx_report")) {
        out.append(report.value("mode").toString()
                   + (report.value("transmitting").toBool() ? QStringLiteral("+") : QString()));
    }
    return out;
}

int lastHz(const StandIn& map)
{
    const QList<QJsonObject> told = map.events("freq_change");
    return told.isEmpty() ? 0 : told.constLast().value("freq").toInt();
}

// A bridge that looks at a station the test makes, with the test's clock.
struct Reports {
    StandIn map;
    qint64 now{100000};
    qint64 clientAhead{0};
    HamDvReporterClient client;
    HamDvReporterBridge::Station station;
    HamDvReporterBridge bridge{&client, [this] { return station; }};

    Reports()
    {
        client.setClockForTest([this] { return now + clientAhead; });
        bridge.setClockForTest([this] { return now; });
        client.setServerUrl(map.url());
        client.setIdentity(QStringLiteral("KG4VCF"), QStringLiteral("EM73"), QString(),
                           QStringLiteral("NereusSDR test"));
        station.radioConnected = true;
        station.sliceId = 0;
        station.hz = 14236000;
        station.mode = QStringLiteral("NORAV2");
    }
    bool connected()
    {
        bridge.start();
        return QTest::qWaitFor([this] { return map.events("tx_report").size() == 1; });
    }
    // The station `ms` later, in steps short enough for every report due.
    void pass(qint64 ms)
    {
        for (; ms > 0; ms -= 100) {
            now += 100;
            bridge.refresh();
        }
    }
    // What the server has once all that was sent has arrived.
    qsizetype heard()
    {
        const qsizetype before = map.texts.count(QStringLiteral("3"));
        // Room for the answer: the client's clock only, as the bridge's own
        // tick runs meanwhile and would report again.
        clientAhead += 3000;
        map.socket->sendTextMessage(QStringLiteral("2"));
        (void)QTest::qWaitFor([&] { return map.texts.count(QStringLiteral("3")) > before; });
        return map.events("rx_report").size();
    }
    void signal(float snr)
    {
        station.synced = true;
        station.callsign.clear();
        bridge.refresh();
        bridge.onSnr(0, snr);
    }
};

} // namespace

class TstHamDvReporter : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
    }
    void init() { AppSettings::instance().clear(); }

    void aTestBuildReachesOnlyThisComputer_data()
    {
        QTest::addColumn<QString>("url");
        QTest::addColumn<bool>("allowed");
        QTest::newRow("the map")
            << QStringLiteral("wss://hamdv.rfcake.com/socket.io/?EIO=4&transport=websocket")
            << false;
        QTest::newRow("another computer") << QStringLiteral("ws://192.168.1.20:8080/") << false;
        QTest::newRow("a look-alike name") << QStringLiteral("ws://127.0.0.1.example.com/") << false;
        QTest::newRow("this computer as the user")
            << QStringLiteral("ws://127.0.0.1@example.com/") << false;
        QTest::newRow("a name for this computer") << QStringLiteral("ws://localhost/") << false;
        QTest::newRow("no host") << QString() << false;
        QTest::newRow("this computer") << QStringLiteral("ws://127.0.0.1:8080/socket.io/") << true;
        QTest::newRow("this computer, IPv6") << QStringLiteral("ws://[::1]:8080/") << true;
    }
    void aTestBuildReachesOnlyThisComputer()
    {
        QFETCH(QString, url);
        QFETCH(bool, allowed);
        QCOMPARE(HamDvReporterClient::refusalToConnectTo(QUrl(url)).isEmpty(), allowed);
        HamDvReporterClient client;
        QCOMPARE(client.serverUrl(),
                 QStringLiteral("wss://hamdv.rfcake.com/socket.io/?EIO=4&transport=websocket"));
        if (!allowed) {
            client.setServerUrl(url);
            client.start();
            QCOMPARE(client.link(), HamDvReporterClient::Link::Error);
            client.retryNowForTest();
            QCOMPARE(client.link(), HamDvReporterClient::Link::Error);
            // Said once, however often the bridge asks.
            QTest::failOnWarning(QRegularExpression(QStringLiteral("reports only to a server")));
            client.start();
            QCOMPARE(client.link(), HamDvReporterClient::Link::Error);
        }
    }

    // A new install with FreeDV Reporter on and a slice in NORA V2.
    void nothingConnectsBeforeStart()
    {
        StandIn map;
        StandIn freedv;
        QVERIFY(map.ready() && freedv.ready());
        auto& s = AppSettings::instance();
        s.setValue(QStringLiteral("FreeDvReporter/ServerUrl"), freedv.url());
        s.setValue(QStringLiteral("FreeDvAutoStart"), QStringLiteral("True"));
        const std::unique_ptr<RadioModel> core = makeCore(map);
        SpotSourceHost* const host = core->spotSourceHost();
        core->sliceById(0)->setDspMode(DSPMode::NORA2);

        // Without a callsign and grid square Start is refused.
        QString reason;
        QVERIFY(!host->startHamdv(&reason));
        QCOMPARE(reason, kNoIdentity);
        s.setValue(QStringLiteral("User/Callsign"), QStringLiteral("KG4VCF"));
        reason.clear();
        QVERIFY(!host->startHamdv(&reason));
        QCOMPARE(reason, kNoIdentity);
        setIdentity();

        QVERIFY(!host->hamdvAutoStart());
        core->restoreStationSpotSources();
        QTRY_VERIFY(core->freeDvReporter()->isConnected());
        QTest::qWait(500);
        QCOMPARE(map.connections, 0);
        QCOMPARE(host->hamdvState(), QStringLiteral("off"));
        QCOMPARE(host->hamdvText(), QStringLiteral("Stopped"));
        QCOMPARE(host->hamdvSentLog(), QStringLiteral("[]"));
        // Not a source that spots.connect starts.
        QVERIFY(!host->connectSource(SpotSourceHost::kHamdv, &reason));

        QVERIFY(host->startHamdv(&reason));
        QTRY_COMPARE(host->hamdvState(), QStringLiteral("connected"));
        QCOMPARE(map.connections, 1);
    }

    // Slice A in NORA V2, slice B in RADE, both reporters and PSK Reporter
    // on: neither map hears of the other's slice.
    void nothingCrossesOver()
    {
        StandIn map;
        StandIn freedv;
        QUdpSocket pskServer;
        QVERIFY(map.ready() && freedv.ready());
        QVERIFY(pskServer.bind(QHostAddress::LocalHost, 0));
        setIdentity();
        auto& s = AppSettings::instance();
        s.setValue(QStringLiteral("FreeDvReporter/ServerUrl"), freedv.url());
        s.setValue(QStringLiteral("FreeDvAutoStart"), QStringLiteral("True"));
        s.setValue(QStringLiteral("HamDvAutoStart"), QStringLiteral("True"));
        const std::unique_ptr<RadioModel> core = makeCore(map);
        core->pskReporter()->setServerHost(QStringLiteral("127.0.0.1"), pskServer.localPort());
        core->pskReporter()->setIdentity(QStringLiteral("KG4VCF"), QStringLiteral("EM73"),
                                         QStringLiteral("test"));
        core->pskReporter()->setAutoSendIntervalSec(3600);
        SliceModel* const a = core->sliceById(0);
        a->setFrequency(14236000.0);
        a->setDspMode(DSPMode::NORA2);
        core->addSlice(QStringLiteral("pan-0"));
        SliceModel* const b = core->sliceById(1);
        QVERIFY(b);
        b->setFrequency(7177000.0);
        b->setDspMode(DSPMode::RADE_U);
        core->restoreStationSpotSources();
        QTRY_VERIFY(core->freeDvReporter()->isConnected());
        QTRY_COMPARE(core->spotSourceHost()->hamdvState(), QStringLiteral("connected"));

        QVERIFY(hears(*core, 0, QStringLiteral("W1AW"), 6.6f));
        QVERIFY(hears(*core, 1, QStringLiteral("K1JT"), 3.0f));
        QTRY_VERIFY(freedv.mentions(QStringLiteral("K1JT")));
        QTRY_VERIFY(map.mentions(QStringLiteral("W1AW")));
        QCOMPARE(map.events("rx_report").constLast(),
                 (QJsonObject{{"callsign", "W1AW"}, {"mode", "NORAV2"}, {"snr", 7}}));
        QTRY_COMPARE(freedv.events("freq_change").constLast().value("freq").toInt(), 7177000);
        for (const char* const theirs : {"K1JT", "7177000", "RADE"}) {
            QVERIFY2(!map.mentions(QLatin1String(theirs)), theirs);
        }
        for (const char* const ours : {"W1AW", "14236000", "NORA", "PACE", "MONDRIAN"}) {
            QVERIFY2(!freedv.mentions(QLatin1String(ours)), ours);
        }
        QVERIFY(core->pskReporter()->send());
        QTRY_VERIFY(pskServer.hasPendingDatagrams());
        QByteArray toPsk;
        while (pskServer.hasPendingDatagrams()) {
            QByteArray datagram(qsizetype(pskServer.pendingDatagramSize()), '\0');
            pskServer.readDatagram(datagram.data(), datagram.size());
            toPsk += datagram;
        }
        QVERIFY(toPsk.contains("K1JT"));
        QVERIFY(!toPsk.contains("W1AW"));

        // With only the RADE slice left there is nothing for the map.
        a->setDspMode(DSPMode::USB);
        QTRY_VERIFY(!map.isOpen());
        QCOMPARE(core->spotSourceHost()->hamdvState(), QStringLiteral("waiting"));
    }

    void connectedOnlyWhileItHasSomethingToReport()
    {
        StandIn map;
        setIdentity();
        const std::unique_ptr<RadioModel> core = makeCore(map);
        SpotSourceHost* const host = core->spotSourceHost();
        SliceModel* const a = core->sliceById(0);
        a->setDspMode(DSPMode::USB);
        QVERIFY(host->startHamdv(nullptr));
        QCOMPARE(host->hamdvState(), QStringLiteral("waiting"));
        QCOMPARE(host->hamdvText(), kWaitingForSlice);
        QTest::qWait(300);
        QCOMPARE(map.connections, 0);

        a->setDspMode(DSPMode::MONDRIAN);
        QTRY_COMPARE(host->hamdvState(), QStringLiteral("connected"));
        QCOMPARE(host->hamdvText(), QStringLiteral("Connected"));
        QTRY_COMPARE(map.events("tx_report").size(), 1);
        QCOMPARE(map.events("tx_report").constFirst().value("mode").toString(),
                 QStringLiteral("MONDRIAN1"));

        // The slice last used is the one reported, then the one before it.
        core->addSlice(QStringLiteral("pan-0"));
        core->sliceById(1)->setDspMode(DSPMode::PACE);
        a->setDspMode(DSPMode::NORA2);
        QTRY_VERIFY(map.mentions(QStringLiteral("NORAV2")));
        QVERIFY(!map.mentions(QStringLiteral("PACEV1")));
        a->setDspMode(DSPMode::USB);
        QTRY_VERIFY(map.mentions(QStringLiteral("PACEV1")));
        QCOMPARE(map.connections, 1);

        // No radio, then the radio again.
        core->setConnectionStateForTest(ConnectionState::Disconnected);
        QTRY_VERIFY(!map.isOpen());
        QCOMPARE(host->hamdvState(), QStringLiteral("waiting"));
        QCOMPARE(host->hamdvText(), QStringLiteral("Waiting for the radio to connect"));
        core->setConnectionStateForTest(ConnectionState::Connected);
        QTRY_COMPARE(host->hamdvState(), QStringLiteral("connected"));
        QCOMPARE(map.connections, 2);

        QVERIFY(host->stopHamdv(nullptr));
        QTRY_VERIFY(!map.isOpen());
        QCOMPARE(host->hamdvState(), QStringLiteral("off"));
        QCOMPARE(host->hamdvText(), QStringLiteral("Stopped"));
        a->setDspMode(DSPMode::NORA2);
        QTest::qWait(300);
        QCOMPARE(map.connections, 2);
    }

    // Rules 2 and 3 of 2027-01-01: the slice last tuned or changed in mode,
    // and the one used before it when that one leaves or closes.
    void theSliceLastUsedIsReported()
    {
        StandIn map;
        setIdentity();
        const std::unique_ptr<RadioModel> core = makeCore(map);
        core->addSlice(QStringLiteral("pan-0"));
        core->addSlice(QStringLiteral("pan-0"));
        SliceModel* const a = core->sliceById(0);
        SliceModel* const b = core->sliceById(1);
        SliceModel* const c = core->sliceById(2);
        QVERIFY(a && b && c);
        a->setFrequency(14236000.0);
        b->setFrequency(7177000.0);
        c->setFrequency(21313000.0);
        a->setDspMode(DSPMode::NORA2);
        QVERIFY(core->spotSourceHost()->startHamdv(nullptr));
        QStringList expected{QStringLiteral("NORAV2")};
        QTRY_COMPARE(modesTold(map), expected);
        // Entering one of the modes is use.
        b->setDspMode(DSPMode::PACE);
        expected << QStringLiteral("PACEV1");
        QTRY_COMPARE(modesTold(map), expected);
        QCOMPARE(lastHz(map), 7177000);
        c->setDspMode(DSPMode::MONDRIAN);
        expected << QStringLiteral("MONDRIAN1");
        QTRY_COMPARE(modesTold(map), expected);
        // So is tuning.
        a->setFrequency(14240000.0);
        expected << QStringLiteral("NORAV2");
        QTRY_COMPARE(modesTold(map), expected);
        QCOMPARE(lastHz(map), 14240000);
        // It leaves the modes: C was used before it. C closes: B is left.
        a->setDspMode(DSPMode::USB);
        expected << QStringLiteral("MONDRIAN1");
        QTRY_COMPARE(modesTold(map), expected);
        core->removeSlice(2);
        expected << QStringLiteral("PACEV1");
        QTRY_COMPARE(modesTold(map), expected);
        QCOMPARE(map.connections, 1);
        b->setDspMode(DSPMode::USB);
        QTRY_COMPARE(core->spotSourceHost()->hamdvState(), QStringLiteral("waiting"));
    }

    // Rule 4: slices that come back from the settings have not been used.
    void restoredSlicesAreNotUsed()
    {
        StandIn map;
        setIdentity();
        {
            const std::unique_ptr<RadioModel> before = makeCore(map);
            before->addSlice(QStringLiteral("pan-0"));
            SliceModel* const a = before->sliceById(0);
            SliceModel* const b = before->sliceById(1);
            QVERIFY(a && b);
            a->setFrequency(14236000.0);
            a->setDspMode(DSPMode::NORA2);
            a->saveToSettings(Band::Band20m);
            b->setFrequency(7177000.0);
            b->setDspMode(DSPMode::PACE);
            b->saveToSettings(Band::Band40m);
        }
        const std::unique_ptr<RadioModel> core = makeCore(map);
        core->addSlice(QStringLiteral("pan-0"));
        SliceModel* const a = core->sliceById(0);
        SliceModel* const b = core->sliceById(1);
        QVERIFY(a && b);
        QSignalSpy restored(b, &SliceModel::dspModeChanged);
        core->loadSliceStateForTest(a);
        core->loadSliceStateForTest(b);
        QCOMPARE(a->dspMode(), DSPMode::NORA2);
        QCOMPARE(b->dspMode(), DSPMode::PACE);
        QCOMPARE(restored.count(), 1);
        QVERIFY(core->spotSourceHost()->startHamdv(nullptr));
        QStringList expected{QStringLiteral("NORAV2")};
        QTRY_COMPARE(modesTold(map), expected);
        QCOMPARE(lastHz(map), 14236000);
        b->setFrequency(7178000.0);
        expected << QStringLiteral("PACEV1");
        QTRY_COMPARE(modesTold(map), expected);
    }

    // Rules 1 and 5: the keyed slice, and after the key until another is used.
    void theKeyedSliceIsReported()
    {
        StandIn map;
        setIdentity();
        const std::unique_ptr<RadioModel> core = makeCore(map);
        core->addSlice(QStringLiteral("pan-0"));
        SliceModel* const a = core->sliceById(0);
        SliceModel* const b = core->sliceById(1);
        QVERIFY(a && b);
        QCOMPARE(core->txBoundSlice(), a);
        a->setDspMode(DSPMode::NORA2);
        b->setFrequency(7177000.0);
        b->setDspMode(DSPMode::PACE);
        QVERIFY(core->spotSourceHost()->startHamdv(nullptr));
        QStringList expected{QStringLiteral("PACEV1")};
        QTRY_COMPARE(modesTold(map), expected);
        core->moxController()->setMox(true);
        expected << QStringLiteral("NORAV2+");
        QTRY_COMPARE(modesTold(map), expected);
        // Tuned meanwhile, B waits for its next use.
        b->setFrequency(7178000.0);
        core->moxController()->setMox(false);
        expected << QStringLiteral("NORAV2");
        QTRY_COMPARE(modesTold(map), expected);
        QTest::qWait(300);
        QCOMPARE(modesTold(map), expected);
        b->setFrequency(7179000.0);
        expected << QStringLiteral("PACEV1");
        QTRY_COMPARE(modesTold(map), expected);
    }

    // Rule 6: a key in USB changes nothing.
    void aKeyInAnotherModeChangesNothing()
    {
        StandIn map;
        setIdentity();
        const std::unique_ptr<RadioModel> core = makeCore(map);
        core->addSlice(QStringLiteral("pan-0"));
        core->addSlice(QStringLiteral("pan-0"));
        QVERIFY(core->sliceById(1) && core->sliceById(2));
        QCOMPARE(core->txBoundSlice(), core->sliceById(0));
        core->sliceById(0)->setDspMode(DSPMode::USB);
        core->sliceById(1)->setDspMode(DSPMode::NORA2);
        core->sliceById(2)->setDspMode(DSPMode::PACE);
        QVERIFY(core->spotSourceHost()->startHamdv(nullptr));
        const QStringList expected{QStringLiteral("PACEV1")};
        QTRY_COMPARE(modesTold(map), expected);
        core->moxController()->setMox(true);
        QTRY_VERIFY(core->isTransmitting());
        QTest::qWait(300);
        QCOMPARE(modesTold(map), expected);
        core->moxController()->setMox(false);
        QTRY_VERIFY(!core->isTransmitting());
        QTest::qWait(300);
        QCOMPARE(modesTold(map), expected);
    }

    void whatItSaysToTheServer()
    {
        StandIn map;
        setIdentity();
        AppSettings::instance().setValue(QStringLiteral("HamDvReporter/Message"),
                                         QString(140, QLatin1Char('m')));
        const std::unique_ptr<RadioModel> core = makeCore(map);
        SpotSourceHost* const host = core->spotSourceHost();
        QCOMPARE(host->hamdvMessage(), QString(100, QLatin1Char('m')));
        core->sliceById(0)->setFrequency(14236000.0);
        core->sliceById(0)->setDspMode(DSPMode::PACE);
        QVERIFY(host->startHamdv(nullptr));
#if defined(Q_OS_WIN)
        const QString os = QStringLiteral("Windows");
#elif defined(Q_OS_MACOS)
        const QString os = QStringLiteral("macOS");
#else
        const QString os = QStringLiteral("Linux");
#endif
        const QStringList expected{
            QStringLiteral("40{\"callsign\":\"KG4VCF\",\"grid_square\":\"EM73\",\"os\":\"%1\","
                           "\"protocol_version\":2,\"role\":\"report_wo\",\"rx_only\":false,"
                           "\"version\":\"%2\"}")
                .arg(os, SpotSourceHost::reporterVersion()),
            wire("freq_change", "{\"freq\":14236000,\"sideband\":\"USB\"}"),
            wire("tx_report", "{\"mode\":\"PACEV1\",\"transmitting\":false}"),
            wire("message_update", "{\"message\":\"%1\"}").arg(QString(100, QLatin1Char('m')))};
        QTRY_COMPARE(map.texts, expected);
        QVERIFY(SpotSourceHost::reporterVersion().startsWith(QStringLiteral("NereusSDR ")));

        // The key, through the station's own controller.
        core->moxController()->setMox(true);
        QTRY_COMPARE(map.events("tx_report").constLast(),
                     (QJsonObject{{"mode", "PACEV1"}, {"transmitting", true}}));
        core->moxController()->setMox(false);
        QTRY_COMPARE(map.events("tx_report").constLast(),
                     (QJsonObject{{"mode", "PACEV1"}, {"transmitting", false}}));

        // The message, saved and sent; then a new grid square signs on again.
        QVERIFY(host->setHamdvMessage(QStringLiteral(" QRV\n40 m "), nullptr));
        QCOMPARE(AppSettings::instance().value(QStringLiteral("HamDvReporter/Message")).toString(),
                 QStringLiteral("QRV 40 m"));
        QTRY_COMPARE(map.events("message_update").constLast().value("message").toString(),
                     QStringLiteral("QRV 40 m"));
        AppSettings::instance().setValue(QStringLiteral("User/GridSquare"), QStringLiteral("FN31"));
        QTRY_COMPARE(map.connections, 2);
        QTRY_VERIFY(map.mentions(QStringLiteral("\"grid_square\":\"FN31\"")));
        AppSettings::instance().setValue(QStringLiteral("User/GridSquare"), QString());
        QTRY_COMPARE(host->hamdvState(), QStringLiteral("off"));
        QCOMPARE(host->hamdvText(), kNoIdentity);

        // The list of what was sent: newest first, with the time.
        const QJsonArray log = logOf(*host);
        QStringList words;
        for (const QJsonValue& entry : log) {
            words.append(entry.toObject().value("text").toString());
            const QString utc = entry.toObject().value("utc").toString();
            QVERIFY2(utc.endsWith(QLatin1Char('Z'))
                         && QDateTime::fromString(utc, Qt::ISODate).isValid(), qPrintable(utc));
            QVERIFY2(OperatorWording::isPlain(words.constLast()), qPrintable(words.constLast()));
        }
        QCOMPARE(words.constLast(), QStringLiteral("Frequency 14.236000 MHz, USB"));
        QVERIFY(words.contains(QStringLiteral("PACE V1, transmitting")));
        QVERIFY(words.contains(QStringLiteral("PACE V1, receiving")));
        QVERIFY(words.contains(QStringLiteral("Message: QRV 40 m")));
    }

    // R-DV-20, through the station's own controller.
    void receiveOnlyNeverSaysTransmitting()
    {
        StandIn map;
        setIdentity();
        const std::unique_ptr<RadioModel> core = makeCore(map);
        SpotSourceHost* const host = core->spotSourceHost();
        QVERIFY(!host->hamdvReceiveOnly());
        QVERIFY(host->setHamdvReceiveOnly(true, nullptr));
        QCOMPARE(AppSettings::instance().value(QStringLiteral("HamDvReceiveOnly")).toString(),
                 QStringLiteral("True"));
        QCOMPARE(classifySettingsKey(QStringLiteral("HamDvReceiveOnly")), SettingsScope::Station);
        QVERIFY(host->setHamdvMessage(QStringLiteral("QRV"), nullptr));
        core->sliceById(0)->setFrequency(14236000.0);
        core->sliceById(0)->setDspMode(DSPMode::PACE);
        QVERIFY(host->startHamdv(nullptr));
        QTRY_COMPARE(map.events("message_update").size(), 1);
        QVERIFY(map.texts.constFirst().contains(QStringLiteral("\"rx_only\":true")));
        QCOMPARE(lastHz(map), 14236000);
        QStringList expected{QStringLiteral("PACEV1")};
        QCOMPARE(modesTold(map), expected);
        QVERIFY(hears(*core, 0, QStringLiteral("W1AW"), 6.0f));
        QTRY_VERIFY(map.mentions(QStringLiteral("W1AW")));

        core->moxController()->setMox(true);
        QTRY_VERIFY(core->isTransmitting());
        QTest::qWait(300);
        QCOMPARE(modesTold(map), expected);

        // Changed on the air: the map alone hears of it, by a new sign-on.
        AppSettings::instance().setValue(QStringLiteral("HamDvReceiveOnly"),
                                         QStringLiteral("False"));
        expected << QStringLiteral("PACEV1+");
        QTRY_COMPARE(modesTold(map), expected);
        QVERIFY(!host->hamdvReceiveOnly());
        QCOMPARE(map.connections, 2);
        QVERIFY(core->isTransmitting());
        QVERIFY(host->setHamdvReceiveOnly(true, nullptr));
        expected << QStringLiteral("PACEV1");
        QTRY_COMPARE(modesTold(map), expected);
        QCOMPARE(map.connections, 3);
        QVERIFY(core->isTransmitting());
        core->moxController()->setMox(false);
        QTRY_VERIFY(!core->isTransmitting());
        QTest::qWait(300);
        QCOMPARE(modesTold(map), expected);
    }

    void receiveOnlySignsOnAgainWithinTheLimit()
    {
        Reports r;
        r.client.setMessage(QStringLiteral("QRV"));
        QVERIFY(r.connected());
        QTRY_COMPARE(r.map.events("message_update").size(), 1);
        // The same value changes nothing.
        r.client.setReceiveOnly(false);
        QCOMPARE(r.map.connections, 1);
        // The window already holds four: the sign-on waits for room.
        r.map.texts.clear();
        r.client.setReceiveOnly(true);
        QTRY_COMPARE(r.map.connections, 2);
        QTest::qWait(300);
        QVERIFY(r.map.texts.isEmpty());
        // Changed again before it went out, it goes out once, as it is now.
        r.client.setReceiveOnly(false);
        r.client.setReceiveOnly(true);
        QCOMPARE(r.map.connections, 2);
        r.now += 1200;
        r.client.flushForTest();
        QTRY_COMPARE(r.map.events("message_update").size(), 1);
        QCOMPARE(r.map.texts.size(), 4);
        QVERIFY(r.map.texts.constFirst().contains(QStringLiteral("\"rx_only\":true")));
        QCOMPARE(lastHz(r.map), 14236000);
        QCOMPARE(modesTold(r.map), QStringList{QStringLiteral("NORAV2")});
        QCOMPARE(r.map.events("message_update").constFirst().value("message").toString(),
                 QStringLiteral("QRV"));
        // Stopped, a change connects nothing.
        r.bridge.stop();
        QTRY_VERIFY(!r.map.isOpen());
        r.client.setReceiveOnly(false);
        QTest::qWait(200);
        QCOMPARE(r.map.connections, 2);
    }

    void autoStartIsOffUntilChosen()
    {
        StandIn map;
        const std::unique_ptr<RadioModel> core = makeCore(map);
        SpotSourceHost* const host = core->spotSourceHost();
        core->sliceById(0)->setDspMode(DSPMode::NORA2);
        QVERIFY(!host->hamdvAutoStart());
        QVERIFY(host->setHamdvAutoStart(true, nullptr));
        QCOMPARE(AppSettings::instance().value(QStringLiteral("HamDvAutoStart")).toString(),
                 QStringLiteral("True"));
        QVERIFY(host->hamdvAutoStart());
        // No identity: the state says why.
        host->restoreAutoStart(SpotSourceHost::Placement::StationSources);
        QCOMPARE(host->hamdvState(), QStringLiteral("off"));
        QCOMPARE(host->hamdvText(), kNoIdentity);
        setIdentity();
        // A remote window's own sources never include it.
        host->restoreAutoStart(SpotSourceHost::Placement::WindowSources);
        QCOMPARE(host->hamdvState(), QStringLiteral("off"));
        host->restoreAutoStart(SpotSourceHost::Placement::StationSources);
        QTRY_COMPARE(host->hamdvState(), QStringLiteral("connected"));
        // A write from anywhere is followed.
        AppSettings::instance().setValue(QStringLiteral("HamDvAutoStart"), QStringLiteral("False"));
        QTRY_VERIFY(!host->hamdvAutoStart());
        QCOMPARE(SettingsScope::Station, classifySettingsKey(QStringLiteral("HamDvAutoStart")));
        QCOMPARE(SettingsScope::Station,
                 classifySettingsKey(QStringLiteral("HamDvReporter/Message")));
    }

    void theDialIsToldWhenItRests()
    {
        Reports r;
        QVERIFY(r.connected());
        QCOMPARE(r.map.events("freq_change").size(), 1);
        for (int step = 1; step <= 50; ++step) {
            r.station.hz = 14236000 + 100 * step;
            r.pass(200);
        }
        r.pass(6700);
        (void)r.heard();
        QCOMPARE(r.map.events("freq_change").size(), 1);
        r.pass(500);
        (void)r.heard();
        QCOMPARE(r.map.events("freq_change").size(), 2);
        QCOMPARE(r.map.events("freq_change").constLast().value("freq").toInt(), 14241000);
        // Another band at once; and keying says where at once.
        r.station.hz = 7177000;
        r.pass(100);
        (void)r.heard();
        QCOMPARE(r.map.events("freq_change").constLast().value("freq").toInt(), 7177000);
        r.station.hz = 7178000;
        r.pass(100);
        r.station.transmitting = r.station.sliceTransmitting = true;
        r.pass(100);
        (void)r.heard();
        QCOMPARE(r.map.events("freq_change").constLast().value("freq").toInt(), 7178000);
        QVERIFY(r.map.texts.constLast() == QStringLiteral("3"));
        QCOMPARE(r.map.events("tx_report").constLast().value("transmitting").toBool(), true);
    }

    // Receive only: keying does not hurry the dial, so the map can't tell.
    void receiveOnlyKeyingDoesNotHurryTheDial()
    {
        Reports r;
        r.client.setReceiveOnly(true);
        QVERIFY(r.connected());
        r.station.hz = 14237000;
        r.pass(100);
        r.station.transmitting = r.station.sliceTransmitting = true;
        r.pass(1000);
        (void)r.heard();
        QCOMPARE(r.map.events("freq_change").size(), 1);
        r.pass(7000);
        (void)r.heard();
        QCOMPARE(r.map.events("freq_change").size(), 2);
        QCOMPARE(r.map.events("freq_change").constLast().value("freq").toInt(), 14237000);
        QCOMPARE(r.map.events("tx_report").constLast().value("transmitting").toBool(), false);
    }

    void aStationHeard()
    {
        Reports r;
        QVERIFY(r.connected());
        r.signal(-2.5f);
        r.bridge.onSnr(1, 30.0f);  // another slice's
        r.pass(3000);
        qsizetype count = r.heard();
        QCOMPARE(count, 3);
        QCOMPARE(r.map.events("rx_report").constLast(),
                 (QJsonObject{{"callsign", ""}, {"mode", "NORAV2"}, {"snr", -3}}));
        r.station.callsign = QStringLiteral("W1AW");
        r.pass(100);
        count = r.heard();
        QCOMPARE(count, 4);
        QCOMPARE(r.map.events("rx_report").constLast().value("callsign").toString(),
                 QStringLiteral("W1AW"));
        // The signal goes; its callsign is not said again.
        r.station.synced = false;
        r.pass(3000);
        QCOMPARE(r.heard(), 4);

        // The next signal starts without a name, and is named as it ends.
        r.signal(4.0f);
        r.pass(100);
        r.station.synced = false;
        r.pass(100);
        r.station.callsign = QStringLiteral("K1JT");
        r.pass(3000);
        QCOMPARE(r.heard(), 6);
        QCOMPARE(r.map.events("rx_report").at(4).value("callsign").toString(), QString());
        QCOMPARE(r.map.events("rx_report").at(5).value("callsign").toString(),
                 QStringLiteral("K1JT"));

        // None while any slice transmits, nor for 2 s after.
        r.signal(4.0f);
        r.station.transmitting = true;
        r.pass(3000);
        r.station.transmitting = false;
        r.pass(2000);
        QCOMPARE(r.map.events("tx_report").size(), 1);
        QCOMPARE(r.map.events("rx_report").size(), 6);
        r.pass(200);
        QCOMPARE(r.heard(), 7);

        // None from a recording, nor before the map knows the frequency.
        r.station.live = false;
        r.pass(2000);
        r.station.live = true;
        r.station.hz += 1000;
        r.pass(6000);
        QCOMPARE(r.heard(), 7);
    }

    void neverMoreThanFiveInASecond()
    {
        StandIn map;
        HamDvReporterClient client;
        qint64 now = 0;
        client.setClockForTest([&now] { return now; });
        client.setServerUrl(map.url());
        client.setIdentity(QStringLiteral("KG4VCF"), QStringLiteral("EM73"), QString(),
                           QStringLiteral("NereusSDR test"));
        client.start();
        QTRY_VERIFY(client.isConnected());
        now += 2000;

        // Within one second: sixty changes, heard reports and server pings.
        map.texts.clear();
        for (int n = 1; n <= 60; ++n) {
            client.setFrequency(14000000 + 1000 * quint64(n));
            client.setMode(QStringLiteral("NORAV2"), n % 2 == 1);
            (void)client.sendRxReport(QStringLiteral("W1AW"), QStringLiteral("NORAV2"), 5);
            map.socket->sendTextMessage(QStringLiteral("2"));
        }
        QTest::qWait(400);
        QCOMPARE(map.texts.size(), HamDvReporterClient::kMaxPerSecond);
        QVERIFY(map.texts.contains(QStringLiteral("3")));
        // Then the newest frequency and state, and no heard report before them.
        map.texts.clear();
        QVERIFY(!client.sendRxReport(QStringLiteral("W1AW"), QStringLiteral("NORAV2"), 5));
        now += 1200;
        client.flushForTest();
        QTRY_VERIFY(!map.events("freq_change").isEmpty());
        QTest::qWait(200);
        QCOMPARE(map.events("freq_change").size(), 1);
        QCOMPARE(map.events("freq_change").constFirst().value("freq").toInt(), 14060000);
        QVERIFY(map.events("tx_report").size() <= 1);
        QVERIFY(map.events("rx_report").isEmpty());
        now += 1200;
        QVERIFY(client.sendRxReport(QStringLiteral("W1AW"), QStringLiteral("NORAV2"), 5));
    }

    void aLostConnectionIsTriedAgain()
    {
        StandIn map(StandIn::Manner::HangsUp);
        Reports r;
        r.client.setServerUrl(map.url());
        QSignalSpy lost(&r.client, &HamDvReporterClient::connectionLost);
        r.bridge.start();
        QList<int> delays;
        for (int attempt = 0; attempt < 6; ++attempt) {
            QTRY_COMPARE(lost.count(), attempt + 1);
            delays.append(lost.constLast().constFirst().toInt());
            QCOMPARE(r.bridge.state(), HamDvReporterBridge::State::Error);
            QCOMPARE(r.bridge.text(), QStringLiteral("Could not reach the HamDV map. Trying again "
                                                     "in %1 s.").arg(delays.constLast() / 1000));
            if (attempt == 5) {
                map.manner = StandIn::Manner::Accepts;
            }
            r.now += 2000;
            r.client.retryNowForTest();
        }
        QCOMPARE(delays, (QList<int>{5000, 10000, 20000, 40000, 60000, 60000}));

        // Connected: the wait starts over, and everything is said again.
        QTRY_COMPARE(map.events("tx_report").size(), 1);
        QCOMPARE(r.bridge.text(), QStringLiteral("Connected"));
        map.socket->close();
        QTRY_COMPARE(lost.count(), 7);
        QCOMPARE(lost.constLast().constFirst().toInt(), 5000);
        QCOMPARE(r.bridge.state(), HamDvReporterBridge::State::Connecting);
        QCOMPARE(r.bridge.text(), QStringLiteral("Lost the connection. Trying again in 5 s."));
        r.now += 2000;
        r.client.retryNowForTest();
        QTRY_COMPARE(map.events("tx_report").size(), 2);
        QCOMPARE(map.events("freq_change").size(), 2);
        // A server that falls silent is given up too.
        r.client.expireSilenceForTest();
        QCOMPARE(lost.count(), 8);
        QTRY_VERIFY(!map.isOpen());
        QCOMPARE(lost.count(), 8);
        // Stop ends the wait.
        r.bridge.stop();
        r.client.retryNowForTest();
        QCOMPARE(r.bridge.state(), HamDvReporterBridge::State::Off);
    }

    // What a stranger's server may send.
    void whatTheServerSendsIsOnlyData()
    {
        StandIn map(StandIn::Manner::Refuses);
        map.refusal = QStringLiteral("44{\"message\":\"Bad grid\\u0007 from 203.0.113.9 %1\"}")
                          .arg(QString(5000, QLatin1Char('x')));
        Reports r;
        r.client.setServerUrl(map.url());
        QTest::failOnWarning(QRegularExpression(QStringLiteral("203\\.0\\.113\\.9")));
        r.bridge.start();
        QTRY_VERIFY(r.bridge.text().startsWith(
            QStringLiteral("The HamDV map refused the connection: Bad grid  from")));
        QCOMPARE(r.bridge.state(), HamDvReporterBridge::State::Error);
        QVERIFY(r.bridge.text().size() < 200);

        map.manner = StandIn::Manner::Accepts;
        QTRY_VERIFY(!map.isOpen());
        r.now += 2000;
        r.client.retryNowForTest();
        QTRY_VERIFY(r.client.isConnected());
        QTRY_COMPARE(map.events("tx_report").size(), 1);
        const QStringList before = map.texts;
        for (const char* const odd :
             {"", "9", "4", "42", "42[]", "42[1]", "42{\"a\":1}", "42[\"qsy_request\",{\"frequency\":1}]",
              "42[\"bulk_update\",[[\"x\",7]]]", "42[\"connection_successful\",{}]", "0{}", "0",
              "0{\"pingInterval\":-5}", "42[\"message_update\",null]", "3", "6", "42[[[["}) {
            map.socket->sendTextMessage(QLatin1String(odd));
        }
        map.socket->sendBinaryMessage(QByteArray(2000, '\xff'));
        QTest::qWait(300);
        QCOMPARE(map.texts, before);
        QVERIFY(r.client.isConnected());
        // Too much at once ends the connection.
        map.socket->sendTextMessage(QStringLiteral("42") + QString(200000, QLatin1Char('x')));
        QTRY_VERIFY(!r.client.isConnected());
        QVERIFY(r.bridge.text().startsWith(QStringLiteral("Lost the connection.")));
    }

    void theListOfWhatWasSentIsShort()
    {
        StandIn map;
        setIdentity();
        const std::unique_ptr<RadioModel> core = makeCore(map);
        SpotSourceHost* const host = core->spotSourceHost();
        for (int n = 0; n < 50; ++n) {
            emit core->hamDvReporter()->sent(QStringLiteral("Entry %1").arg(n));
        }
        QCOMPARE(logOf(*host).size(), SpotSourceHost::kHamdvSentLogMax);
        QCOMPARE(logOf(*host).at(0).toObject().value("text").toString(), QStringLiteral("Entry 49"));
        // A signal held for a while is one entry for each name it has.
        Reports r;
        QVERIFY(r.connected());
        QSignalSpy sent(&r.client, &HamDvReporterClient::sent);
        r.signal(5.0f);
        r.pass(10000);
        r.station.callsign = QStringLiteral("W1AW");
        r.pass(10000);
        QCOMPARE(sent.count(), 2);
        QCOMPARE(sent.at(0).at(0).toString(),
                 QStringLiteral("Heard NORA V2, no callsign, SNR 5 dB"));
        QCOMPARE(sent.at(1).at(0).toString(), QStringLiteral("Heard W1AW in NORA V2, SNR 5 dB"));
    }

    void aRemoteWindowAsksTheCore()
    {
        StandIn map;
        Core core(true);
        core.model->hamDvReporter()->setServerUrl(map.url());
        core.model->sliceById(0)->setDspMode(DSPMode::NORA2);
        RadioModel window(RadioModel::Role::Remote);
        QVERIFY(window.hamDvReporter() == nullptr);
        SpotSourceHost* const host = window.spotSourceHost();
        QSignalSpy refused(host, &SpotSourceHost::sourceRefused);
        host->requestHamdvStart();
        QCOMPARE(refused.count(), 1);
        QCOMPARE(refused.at(0).at(0).toString(), SpotSourceHost::kHamdv);
        QCOMPARE(refused.at(0).at(1).toString(),
                 QStringLiteral("Not connected to the Core, so the HamDV request was not sent."));
        QCOMPARE(IStationLink::stationHamdvUnavailableReason(),
                 QStringLiteral("Update the Core to use HamDV."));

        SettingsProxy proxy;
        StationClient client(&window, &proxy);
        QPointer<LoopbackTransport> stationEnd =
            std::make_unique<LoopbackTransport>(QStringLiteral("core"), this).release();
        QPointer<LoopbackTransport> windowEnd =
            std::make_unique<LoopbackTransport>(QStringLiteral("window"), this).release();
        QSignalSpy completed(&client, &StationClient::handshakeComplete);
        stationEnd->linkTo(windowEnd);
        client.startSession(windowEnd, core.server->token());
        core.server->acceptTransport(stationEnd);
        QTRY_COMPARE_WITH_TIMEOUT(completed.count(), 1, kHarnessWaitMs);
        QCOMPARE(client.capabilities().stationHamdvVersion, 2);
        QTRY_COMPARE(host->hamdvText(), QStringLiteral("Stopped"));

        host->requestHamdvStart();
        QTRY_COMPARE(refused.count(), 2);
        QCOMPARE(refused.at(1).at(0).toString(), SpotSourceHost::kHamdv);
        QCOMPARE(refused.at(1).at(1).toString(), kNoIdentity);
        QCOMPARE(map.connections, 0);

        setIdentity();
        host->requestHamdvMessage(QStringLiteral("QRV"));
        host->requestHamdvAutoStart(true);
        host->requestHamdvStart();
        QTRY_COMPARE(host->hamdvState(), QStringLiteral("connected"));
        QTRY_COMPARE(host->hamdvMessage(), QStringLiteral("QRV"));
        QTRY_VERIFY(host->hamdvAutoStart());
        QVERIFY(!host->hamdvReceiveOnly());
        host->requestHamdvReceiveOnly(true);
        QTRY_VERIFY(host->hamdvReceiveOnly());
        QVERIFY(core.model->spotSourceHost()->hamdvReceiveOnly());
        QTRY_VERIFY(map.mentions(QStringLiteral("\"rx_only\":true")));
        QTRY_COMPARE(host->hamdvState(), QStringLiteral("connected"));
        QTRY_VERIFY(logOf(*host).size() >= 3);
        QCOMPARE(map.connections, 2);  // the Core's, signed on again
        host->requestHamdvStop();
        QTRY_COMPARE(host->hamdvState(), QStringLiteral("off"));
        QTRY_VERIFY(!map.isOpen());
        QCOMPARE(refused.count(), 2);
    }

    // An app from before this is sent no word of it and changes nothing.
    void anOlderAppKeepsItsSession()
    {
        StandIn map;
        setIdentity();
        Core core;
        core.settings->setValue(QStringLiteral("HamDvAutoStart"), QStringLiteral("True"));
        core.settings->setValue(QStringLiteral("HamDvReporter/Message"), QStringLiteral("QRV"));
        core.model->hamDvReporter()->setServerUrl(map.url());
        core.model->sliceById(0)->setDspMode(DSPMode::NORA2);
        Device older;
        Device newer(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(older);
        core.pair(newer);
        QHash<QByteArray, int> asks = kHolder;
        LoopbackTransport* const old = core.signIn(older, asks);
        asks.insert(QByteArrayLiteral("hamdv"), 1);
        LoopbackTransport* const app = core.signIn(newer, asks);
        QCOMPARE(capability(app->received(), QStringLiteral("stationHamdvVersion")), 1);
        QVERIFY(!capability(old->received(), QStringLiteral("stationHamdvVersion")).has_value());
        const QString kSources = QStringLiteral("spotSources");
        QCOMPARE(latest(app->received(), kSources, QStringLiteral("hamdvState")).toString(),
                 QStringLiteral("off"));

        QVERIFY(core.model->spotSourceHost()->startHamdv(nullptr));
        QTRY_COMPARE(latest(app->received(), kSources, QStringLiteral("hamdvState")).toString(),
                     QStringLiteral("connected"));
        for (QByteArray sent : old->received()) {
            // The Core's key path holds this test's own folder.
            sent = sent.toLower().replace("tst_hamdv_reporter", "");
            QVERIFY2(!sent.contains("hamdv"),
                     sent.mid(qMax(0, sent.indexOf("hamdv") - 200), 400).constData());
        }
        // Its other settings and the rest of the object still come.
        QCOMPARE(latest(old->received(), kSources, QStringLiteral("potaState")).toString(),
                 QStringLiteral("off"));
        const QJsonObject refused = core.invoke(old, "hamdv.stop");
        QCOMPARE(refused.value(QStringLiteral("accepted")).toBool(), false);
        QCOMPARE(refused.value(QStringLiteral("reason")).toString(),
                 QStringLiteral("Update this app to use HamDV."));
        QCOMPARE(core.model->spotSourceHost()->hamdvState(), QStringLiteral("connected"));
        QCOMPARE(core.invoke(app, "hamdv.stop").value(QStringLiteral("accepted")).toBool(), true);
        QCOMPARE(core.model->spotSourceHost()->hamdvState(), QStringLiteral("off"));
    }

    // An app with hamdv 1 is sent what it was, and no word of receive only.
    void aVersionOneAppKeepsItsSession()
    {
        StandIn map;
        setIdentity();
        Core core;
        core.settings->setValue(QStringLiteral("HamDvAutoStart"), QStringLiteral("True"));
        core.settings->setValue(QStringLiteral("HamDvReceiveOnly"), QStringLiteral("True"));
        core.model->hamDvReporter()->setServerUrl(map.url());
        Device first;
        Device second(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(first);
        core.pair(second);
        QHash<QByteArray, int> asks = kHolder;
        asks.insert(QByteArrayLiteral("hamdv"), 1);
        LoopbackTransport* const one = core.signIn(first, asks);
        asks.insert(QByteArrayLiteral("hamdv"), 2);
        LoopbackTransport* const two = core.signIn(second, asks);
        QCOMPARE(capability(one->received(), QStringLiteral("stationHamdvVersion")), 1);
        QCOMPARE(capability(two->received(), QStringLiteral("stationHamdvVersion")), 2);

        const QString kSources = QStringLiteral("spotSources");
        const QString kReceiveOnly = QStringLiteral("hamdvReceiveOnly");
        const MirrorUpdate on{0, "on", MirrorWireKind::Bool, true};
        QCOMPARE(core.invoke(two, "hamdv.setReceiveOnly", {on})
                     .value(QStringLiteral("accepted")).toBool(), true);
        QTRY_COMPARE(latest(two->received(), kSources, kReceiveOnly).toBool(), true);
        const QJsonObject refused = core.invoke(one, "hamdv.setReceiveOnly", {on});
        QCOMPARE(refused.value(QStringLiteral("accepted")).toBool(), false);
        QCOMPARE(refused.value(QStringLiteral("reason")).toString(),
                 QStringLiteral("Update this app to use HamDV."));
        // Its other HamDV values, settings and verbs still work.
        QCOMPARE(core.invoke(one, "hamdv.start").value(QStringLiteral("accepted")).toBool(), true);
        QTRY_COMPARE(latest(one->received(), kSources, QStringLiteral("hamdvState")).toString(),
                     QStringLiteral("waiting"));
        bool autoStartSent = false;
        for (const QByteArray& sent : one->received()) {
            autoStartSent = autoStartSent || sent.contains("HamDvAutoStart");
            QVERIFY2(sent.contains("command.result") || !sent.toLower().contains("receiveonly"),
                     sent.left(400).constData());
        }
        QVERIFY(autoStartSent);
    }
};

QTEST_MAIN(TstHamDvReporter)
#include "tst_hamdv_reporter.moc"
