// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_remote_spots.cpp  (NereusSDR)
// =================================================================
//
// Parity Task 19 (R-IOS-25, R-R3-49; acceptance B7.1 and B7.2): the Core's
// spots and spot sources in a remote window.
//
//   - A window subscribes after its snapshot: it gets the Core's spots
//     (the backlog), then new spots and removals, in its SpotModel (the
//     panadapter overlay) and its Spot List; a reset clears them.
//   - An unsubscribed window is sent nothing more.
//   - The Core's console lines reach the window's Spot Hub consoles; a
//     window's Connect reaches the Core, which connects from its own
//     settings, and the Core's refusals reach the window's tab.
//   - A remote window's click on a spot picks the mode a local window
//     picks for the same spot, and the Core's record carries that mode as
//     resolvedMode (recordStreamVersion 2) for the phone.
//   - The window never opens its own cluster login; its own WSJT-X
//     listener runs.
//   - The Core starts its station sources with no window (nereusd's
//     restore) and never listens for WSJT-X itself.
//   - In a real remote window the Spot Hub's Core settings are disabled
//     with "Connect to the Core to change these." until the session is up,
//     while the WSJT-X and SpotCollector ports stay editable.
//
// The in-process loopback and a local WebSocket only; the cluster points at
// 127.0.0.1 on a port nothing listens on. No RF, no audio device.
//
//   cmake --build build --target tst_remote_spots
//   QT_QPA_PLATFORM=offscreen ctest --test-dir build -R '^tst_remote_spots$' \
//       --output-on-failure
//
// =================================================================
// Modification history (NereusSDR):
//   2026-09-26: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-28: the spot's resolved mode, the same in a remote window as
//               in a local one and on the Core's record (R-IOS-25). J.J.
//               Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest>

#include <QCheckBox>
#include <QHash>
#include <QJsonObject>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTemporaryDir>

#include <chrono>
#include <iterator>

#include "core/AppSettings.h"
#include "core/DxClusterClient.h"
#include "core/RadioDiscovery.h"
#include "core/SpotSourceHost.h"
#include "core/SliceOwnership.h"
#include "UnusedLoopbackPort.h"
#include "models/StationTciModel.h"
#include "core/WsjtxClient.h"
#include "core/session/RecordStream.h"
#include "core/station/StationRadios.h"
#include "core/session/SessionMessages.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/RemoteWindowHarness.h"
#include "fakes/UpgradedCoreToken.h"
#include "gui/MainWindow.h"
#include "gui/SpectrumWidget.h"
#include "gui/SpotHubDialog.h"
#include "models/RadioModel.h"
#include "models/SpotModeResolver.h"
#include "models/SpotModel.h"
#include "models/SpotTableModel.h"

using namespace NereusSDR;
using NereusSDR::Test::LoopbackTransport;
using NereusSDR::Test::RemoteWindowHarness;

namespace {

std::unique_ptr<RadioModel> makeCore()
{
    auto model = std::make_unique<RadioModel>();
    model->setBoardForTest(HPSDRHW::HermesLite);
    RadioInfo info;
    info.macAddress = QStringLiteral("AA:BB:CC:DD:EE:19");
    info.name = QStringLiteral("Bench HL2");
    info.boardType = HPSDRHW::HermesLite;
    model->setLastRadioInfoForTest(info);
    model->setConnectionStateForTest(ConnectionState::Connected);
    model->addSlice(QStringLiteral("pan-0"));
    return model;
}

void addCoreSpot(RadioModel& core, int index, const QString& call, double mhz,
                 const QString& source = QStringLiteral("Cluster"))
{
    QMap<QString, QString> kvs;
    kvs[QStringLiteral("callsign")] = call;
    kvs[QStringLiteral("rx_freq")] = QString::number(mhz, 'f', 4);
    kvs[QStringLiteral("source")] = source;
    kvs[QStringLiteral("spotter_callsign")] = QStringLiteral("W3LPL");
    kvs[QStringLiteral("comment")] = QStringLiteral("CW");
    core.spotModel()->applySpotStatus(index, kvs);
}

QStringList calls(const SpotModel& model)
{
    QStringList out;
    for (const SpotData& spot : model.spots()) {
        out.append(spot.callsign);
    }
    out.sort();
    return out;
}

// The calls the window's panadapters hold as spot markers.
QStringList overlayCalls(const MainWindow& window)
{
    QStringList out;
    for (const SpectrumWidget* pan : window.findChildren<SpectrumWidget*>()) {
        for (const SpectrumWidget::SpotMarker& marker : pan->spotMarkersForTest()) {
            out.append(marker.callsign);
        }
    }
    out.sort();
    return out;
}

struct Session {
    Session(RadioModel* core, const QString& securityDir, QObject* parent)
        : settings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")))
        , coreModel(core)
    {
        server = std::make_unique<StationServer>(
            coreModel, settings, NereusSDR::Test::seedUpgradedCoreToken(securityDir));
        client = std::make_unique<StationClient>(&window, &proxy);
        coreEnd = new LoopbackTransport(QStringLiteral("station-end"), parent);
        windowEnd = new LoopbackTransport(QStringLiteral("client-end"), parent);
        coreEnd->linkTo(windowEnd);
    }
    bool connect()
    {
        QSignalSpy completed(client.get(), &StationClient::handshakeComplete);
        client->startSession(windowEnd, server->token());
        server->acceptTransport(coreEnd);
        return completed.wait(5000) || completed.count() == 1;
    }
    int batchesFor(const QString& stream) const
    {
        int n = 0;
        for (const QByteArray& wire : windowEnd->received()) {
            SessionMessage message;
            if (SessionMessages::decode(wire, &message)
                && message.kind == SessionMessageKind::RecordBatch
                && message.recordBatch.stream == stream) {
                ++n;
            }
        }
        return n;
    }

    QTemporaryDir settingsDir;
    AppSettings settings;
    RadioModel* coreModel = nullptr;
    std::unique_ptr<StationServer> server;
    RadioModel window{RadioModel::Role::Remote};
    SettingsProxy proxy;
    std::unique_ptr<StationClient> client;
    LoopbackTransport* coreEnd = nullptr;
    LoopbackTransport* windowEnd = nullptr;
};

} // namespace

class TstRemoteSpots : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QLoggingCategory::setFilterRules(QStringLiteral("nereus.*.debug=false"));
        QVERIFY(m_securityDir.isValid());
        QVERIFY(RemoteWindowHarness::useIsolatedProfile(QStringLiteral("remote-spots")));
    }

    void init() { QVERIFY(RemoteWindowHarness::clearIsolatedProfile()); }

    void cleanupTestCase() { QVERIFY(RemoteWindowHarness::removeIsolatedProfile()); }

#ifdef HAVE_WEBSOCKETS
    void onlyTheControllingWindowCanReportALiveCoreSpot()
    {
        QList<bool> answers;
        std::unique_ptr<RadioModel> core = makeCore();
        core->enableStationTci(QStringLiteral("127.0.0.1"));
        QString reason;
        QVERIFY(core->setStationTciForStation(true, unusedLoopbackPort(), &reason));
        addCoreSpot(*core, 712, QStringLiteral("JA1ABC"), 14.025);
        Session s(core.get(), m_securityDir.path(), this);
        s.window.attachStation(s.client.get());
        QVERIFY(s.connect());
        QTRY_COMPARE(s.client->capabilities().stationTciVersion, 3);
        QTRY_VERIFY(s.window.stationTciModel()->listening());
        connect(s.client.get(), &StationClient::commandResponse, &s.window,
                [&answers](const SessionMessage& result) {
            if (result.commandVerb == "notifyStationSpotClick") {
                answers.append(result.accepted);
            }
        });
        QTRY_COMPARE(s.window.spotModel()->spots().size(), 1);
        const int index = s.window.spotModel()->spots().firstKey();
        QVERIFY(index != 712);
        QSignalSpy clicks(core->spotModel(), &SpotModel::spotClicked);
        const QString call = QStringLiteral("JA1ABC");
        const QByteArray owner = core->sliceOwnership()->mark(0).owner;
        QVERIFY(!owner.isEmpty());
        core->sliceOwnership()->setOwner(0, QByteArrayLiteral("anotherStation"));
        s.client->notifyStationSpotClick(0, 712, call, 14025000);
        QTRY_COMPARE(answers, (QList<bool>{false}));
        core->sliceOwnership()->setOwner(0, owner);
        s.client->notifyStationSpotClick(0, 712, call, 14025001);
        s.client->notifyStationSpotClick(0, 712, QStringLiteral("K1ABC"), 14025000);
        QVERIFY(s.window.spotModel()->reportClick(0, index, call, 14025000));
        QTRY_COMPARE(answers, (QList<bool>{false, false, false, true}));
        QTRY_COMPARE(clicks.size(), 1);
        QCOMPARE(clicks.first().at(1).toInt(), 712);
        QCOMPARE(clicks.first().at(2).toString(), call);
        QCOMPARE(clicks.first().at(3).toLongLong(), 14025000);
        s.window.attachStation(nullptr);
    }
#endif

    void theWindowShowsTheCoresSpots()
    {
        std::unique_ptr<RadioModel> core = makeCore();
        addCoreSpot(*core, 1, QStringLiteral("JA1ABC"), 14.025);
        addCoreSpot(*core, 2, QStringLiteral("VK2XYZ"), 7.010);
        Session s(core.get(), m_securityDir.path(), this);
        QCOMPARE(s.server->recordStreamVersion(), 2);
        QVERIFY(s.connect());
        QCOMPARE(s.client->capabilities().recordStreamVersion, 2);

        // The backlog, then a new spot, a change and a removal.
        QTRY_COMPARE(calls(*s.window.spotModel()), (QStringList{"JA1ABC", "VK2XYZ"}));
        QCOMPARE(s.window.spotTableModel()->rowCount(), 2);
        const SpotData first = *s.window.spotModel()->spots().cbegin();
        QCOMPARE(first.source, QStringLiteral("Cluster"));
        addCoreSpot(*core, 3, QStringLiteral("G4ABC"), 3.510);
        QTRY_COMPARE(calls(*s.window.spotModel()),
                     (QStringList{"G4ABC", "JA1ABC", "VK2XYZ"}));
        QCOMPARE(s.window.spotTableModel()->rowCount(), 3);
        core->spotModel()->removeSpot(1);
        QTRY_COMPARE(calls(*s.window.spotModel()), (QStringList{"G4ABC", "VK2XYZ"}));
        // A spot the window holds at an index of its own stays beside the
        // Core's: its own WSJT-X decode.
        const int own = s.window.spotModel()->mintIndex();
        s.window.spotModel()->applySpotStatus(
            own, {{QStringLiteral("callsign"), QStringLiteral("K1JT")},
                  {QStringLiteral("rx_freq"), QStringLiteral("14.0740")},
                  {QStringLiteral("source"), QStringLiteral("WSJT-X")}});
        core->spotModel()->clear();
        QTRY_COMPARE(calls(*s.window.spotModel()), QStringList{QStringLiteral("K1JT")});
    }

    // Spot resolved mode (R-IOS-25, recordStreamVersion 2): for the same
    // spot, a remote window's left-click resolves the mode a local window
    // (the Core's own model) resolves, and the Core's record says that mode
    // as resolvedMode, the slice's dspMode number, or nothing.
    void theWindowResolvesTheSameModeAsTheCore()
    {
        std::unique_ptr<RadioModel> core = makeCore();
        struct Case {
            const char* call;
            const char* rxFreq;
            const char* mode;
            const char* comment;
            const char* source;
        };
        const Case cases[] = {
            {"JA1ABC", "14.0250", "CW", "", "Cluster"},
            {"VK2XYZ", "7.0100", "", "CW big signal", "Cluster"},
            {"G4ABC", "14.0740", "", "FT8 -12 dB", "PSK"},
            {"W1AW", "14.0699", "", "", "RBN"},
            // A Hz beyond the 100 Hz the local sources round to, either side
            // of the CW segment's edge: the window keeps the Core's hertz.
            {"K1EDGE", "14.069996", "", "", "Cluster"},
            {"K2EDGE", "14.070004", "", "", "Cluster"},
            {"N0PH", "14.2500", "", "", "POTA"},
            {"N1PH", "7.2000", "SSB", "", "POTA"},
            {"KF7DV", "7.1770", "", "", "FreeDV"},
            {"KG7DV", "14.2360", "", "", "FreeDV"},
            {"AA0NO", "14.2500", "OTHR", "", "Cluster"},
            {"AB0NO", "0.5000", "", "", "Cluster"},
        };
        int index = 100;
        for (const Case& c : cases) {
            QMap<QString, QString> kvs;
            kvs[QStringLiteral("callsign")] = QString::fromLatin1(c.call);
            kvs[QStringLiteral("rx_freq")] = QString::fromLatin1(c.rxFreq);
            kvs[QStringLiteral("tx_freq")] = QString::fromLatin1(c.rxFreq);
            if (*c.mode != '\0') {
                kvs[QStringLiteral("mode")] = QString::fromLatin1(c.mode);
            }
            kvs[QStringLiteral("comment")] = QString::fromLatin1(c.comment);
            kvs[QStringLiteral("source")] = QString::fromLatin1(c.source);
            core->spotModel()->applySpotStatus(index++, kvs);
        }
        Session s(core.get(), m_securityDir.path(), this);
        QVERIFY(s.connect());
        const int count = static_cast<int>(std::size(cases));
        QTRY_COMPARE(static_cast<int>(s.window.spotModel()->spots().size()), count);

        // The records the window was sent, by the Core's spot index.
        QHash<QString, QJsonObject> records;
        for (const QByteArray& wire : s.windowEnd->received()) {
            SessionMessage message;
            if (SessionMessages::decode(wire, &message)
                && message.kind == SessionMessageKind::RecordBatch
                && message.recordBatch.stream == QLatin1String("spots")) {
                for (const RecordUpsert& u : message.recordBatch.upserts) {
                    records.insert(u.id, u.fields);
                }
            }
        }
        QCOMPARE(records.size(), count);

        int resolved = 0;
        for (const SpotData& local : core->spotModel()->spots()) {
            const SpotData* remote = nullptr;
            for (const SpotData& w : s.window.spotModel()->spots()) {
                if (w.callsign == local.callsign) {
                    remote = &w;
                }
            }
            QVERIFY2(remote != nullptr, qPrintable(local.callsign));
            const std::optional<DSPMode> localMode = SpotModeResolver::dspModeForSpot(local);
            QCOMPARE(SpotModeResolver::dspModeForSpot(*remote), localMode);
            const QJsonObject fields = records.value(QString::number(local.index));
            if (localMode) {
                ++resolved;
                QCOMPARE(fields.value(QStringLiteral("resolvedMode")).toInt(-1),
                         static_cast<int>(*localMode));
            } else {
                QVERIFY2(!fields.contains(QStringLiteral("resolvedMode")),
                         qPrintable(local.callsign));
            }
        }
        QCOMPARE(resolved, count - 3);
        // The edge pair falls on either side of the CW segment's edge (the
        // digital segment above it has no mode, as on the desktop).
        for (const SpotData& w : s.window.spotModel()->spots()) {
            if (w.callsign == QLatin1String("K1EDGE")) {
                QCOMPARE(SpotModeResolver::dspModeForSpot(w), std::optional<DSPMode>(DSPMode::CWU));
            } else if (w.callsign == QLatin1String("K2EDGE")) {
                QCOMPARE(SpotModeResolver::dspModeForSpot(w), std::optional<DSPMode>());
            }
        }
    }

    void anUnsubscribedWindowIsSentNothingMore()
    {
        std::unique_ptr<RadioModel> core = makeCore();
        Session s(core.get(), m_securityDir.path(), this);
        QVERIFY(s.connect());
        QTRY_VERIFY(s.batchesFor(QStringLiteral("spots")) >= 1);
        s.windowEnd->sendText(SessionMessages::encode(SessionMessages::commandInvoke(
            "records.unsubscribe", 777,
            {MirrorUpdate{0, "stream", MirrorWireKind::Utf8, QStringLiteral("spots")}})));
        QTRY_VERIFY(!s.server->recordStreamForTest(QStringLiteral("spots"))
                         ->isSubscribed(s.coreEnd));
        const int before = s.batchesFor(QStringLiteral("spots"));
        addCoreSpot(*core, 5, QStringLiteral("JA1ABC"), 14.025);
        QTest::qWait(200);
        QCOMPARE(s.batchesFor(QStringLiteral("spots")), before);
        QVERIFY(s.window.spotModel()->spots().isEmpty());
    }

    void theCoresConsoleAndSourcesReachTheWindow()
    {
        std::unique_ptr<RadioModel> core = makeCore();
        Session s(core.get(), m_securityDir.path(), this);
        QVERIFY(s.connect());
        SpotSourceHost* windowHost = s.window.spotSourceHost();
        QVERIFY(windowHost->forwardsStationSources());
        QSignalSpy lines(windowHost, &SpotSourceHost::consoleLine);
        QSignalSpy refused(windowHost, &SpotSourceHost::sourceRefused);
        QTRY_VERIFY(s.batchesFor(QStringLiteral("spotConsole:dxCluster")) >= 1);

        emit core->dxCluster()->rawLineReceived(QStringLiteral("DX de W3LPL: 14025.0 JA1ABC"));
        QTRY_COMPARE(lines.count(), 1);
        QCOMPARE(lines.first().at(0).toString(), SpotSourceHost::kDxCluster);
        QCOMPARE(lines.first().at(1).toString(), QStringLiteral("DX de W3LPL: 14025.0 JA1ABC"));

        // No callsign on the Core: refused there, shown here.
        QSignalSpy windowDx(s.window.dxCluster(), &DxClusterClient::connectionError);
        windowHost->connectCluster(QStringLiteral("127.0.0.1"), 18491, QStringLiteral("KG4VCF"));
        QTRY_COMPARE(refused.count(), 1);
        QCOMPARE(refused.first().at(1).toString(),
                 QStringLiteral("Enter your callsign in Spot Hub first."));

        // With the Core's callsign and address, the Core connects: its
        // state reaches the window's tab. The window never dials.
        auto& settings = AppSettings::instance();
        settings.setValue(QStringLiteral("DxClusterHost"), QStringLiteral("127.0.0.1"));
        settings.setValue(QStringLiteral("DxClusterPort"), 18492);
        settings.setValue(QStringLiteral("DxClusterCallsign"), QStringLiteral("KG4VCF"));
        QSignalSpy coreDx(core->dxCluster(), &DxClusterClient::connectionError);
        windowHost->connectCluster(QStringLiteral("127.0.0.1"), 18492, QStringLiteral("KG4VCF"));
        QTRY_VERIFY_WITH_TIMEOUT(coreDx.count() > 0, 5000);
        QTRY_COMPARE(windowHost->dxClusterState(), SpotSourceHost::kError);
        QCOMPARE(windowDx.count(), 0);
        QVERIFY(!s.window.dxCluster()->isConnected());

        // A typed command to a cluster the Core has not connected.
        windowHost->typeCommand(SpotSourceHost::kDxCluster, QStringLiteral("sh/dx"));
        QTRY_COMPARE(refused.count(), 2);
        QCOMPARE(refused.last().at(1).toString(), QStringLiteral("The DX cluster is not connected."));
    }

    // Fix wave, I3 and M5: a `spots` reset leaves the Core's radio list
    // alone, and each console reset (a reconnect's backlog again) replaces
    // the Spot Hub's console rather than repeating it.
    void aSpotsResetKeepsTheRadiosAndTheBacklogIsNotRepeated()
    {
        RadioModel window{RadioModel::Role::Remote};
        QVERIFY(window.spotSourceHost()->forwardsStationSources());
        RecordBatch radios;
        radios.stream = QStringLiteral("stationRadios");
        radios.reset = true;
        StationRadioEntry hl2;
        hl2.id = hl2.mac = QStringLiteral("AA:BB:CC:00:00:01");
        hl2.name = QStringLiteral("HL2");
        hl2.model = 1;
        hl2.inUse = true;
        radios.upserts.append({hl2.id, hl2.toFields()});
        window.applyStationRecordBatch(radios);
        QCOMPARE(window.stationRadios().size(), 1);

        RecordBatch spots;
        spots.stream = QStringLiteral("spots");
        spots.reset = true;
        QSignalSpy radiosChanged(&window, &RadioModel::stationRadiosChanged);
        window.applyStationRecordBatch(spots);
        QCOMPARE(window.stationRadios().size(), 1);
        QCOMPARE(radiosChanged.count(), 0);

        SpotHubDialog hub(window.dxCluster(), window.rbn(), window.wsjtx(),
                          window.spotCollector(), window.pota(), window.freeDvReporter(),
                          window.pskReporter(), window.spotModel(), window.spotTableModel(),
                          window.dxccColorProvider());
        hub.setSourceHost(window.spotSourceHost());
        auto* console = hub.findChild<QPlainTextEdit*>(QStringLiteral("clusterConsole"));
        QVERIFY(console);
        RecordBatch backlog;
        backlog.stream = QStringLiteral("spotConsole:dxCluster");
        backlog.reset = true;
        backlog.upserts.append({QStringLiteral("1"),
                                QJsonObject{{QStringLiteral("line"), QStringLiteral("line one")}}});
        backlog.upserts.append({QStringLiteral("2"),
                                QJsonObject{{QStringLiteral("line"), QStringLiteral("line two")}}});
        window.applyStationRecordBatch(backlog);
        QCOMPARE(console->toPlainText(), QStringLiteral("line one\nline two"));
        // The window reconnects: the same backlog arrives again.
        window.applyStationRecordBatch(backlog);
        QCOMPARE(console->toPlainText(), QStringLiteral("line one\nline two"));
        // A live line adds to it.
        RecordBatch live;
        live.stream = backlog.stream;
        live.upserts.append({QStringLiteral("3"),
                             QJsonObject{{QStringLiteral("line"), QStringLiteral("line three")}}});
        window.applyStationRecordBatch(live);
        QCOMPARE(console->toPlainText(), QStringLiteral("line one\nline two\nline three"));
    }

    void theWindowRunsOnlyItsOwnListeners()
    {
        auto& settings = AppSettings::instance();
        settings.setValue(QStringLiteral("DxClusterAutoConnect"), QStringLiteral("True"));
        settings.setValue(QStringLiteral("DxClusterHost"), QStringLiteral("127.0.0.1"));
        settings.setValue(QStringLiteral("DxClusterPort"), 18493);
        settings.setValue(QStringLiteral("DxClusterCallsign"), QStringLiteral("KG4VCF"));
        settings.setValue(QStringLiteral("WsjtxAutoStart"), QStringLiteral("True"));
        settings.setValue(QStringLiteral("WsjtxAddress"), QStringLiteral("127.0.0.1"));
        settings.setValue(QStringLiteral("WsjtxPort"), 28493);

        RadioModel window{RadioModel::Role::Remote};
        QSignalSpy dx(window.dxCluster(), &DxClusterClient::connectionError);
        window.restoreSpotClientAutoStartState();
        QVERIFY(window.wsjtx()->isListening());
        window.wsjtx()->stopListening();
        QTest::qWait(300);
        QCOMPARE(dx.count(), 0);
        QVERIFY(!window.dxCluster()->isConnected());

        // The Core: the cluster, never WSJT-X.
        std::unique_ptr<RadioModel> core = makeCore();
        QSignalSpy coreDx(core->dxCluster(), &DxClusterClient::connectionError);
        core->restoreStationSpotSources();
        QTRY_VERIFY_WITH_TIMEOUT(coreDx.count() > 0, 5000);
        QVERIFY(!core->wsjtx()->isListening());
    }

    // B7.2 in a real remote window.
    void theSpotHubsCoreSettingsWaitForTheCore()
    {
        RemoteWindowHarness h;
        QVERIFY(h.start());
        QAction* spotHub = h.menuAction(QStringLiteral("&Tools"), QStringLiteral("Spot &Hub..."));
        QVERIFY(spotHub);
        spotHub->trigger();
        auto* hub = h.window()->findChild<SpotHubDialog*>();
        QVERIFY(hub);
        auto* host = hub->findChild<QLineEdit*>(QStringLiteral("clusterHostEdit"));
        auto* connectBtn = hub->findChild<QPushButton*>(QStringLiteral("clusterConnectBtn"));
        auto* wsjtxPort = hub->findChild<QSpinBox*>(QStringLiteral("wsjtxPortSpin"));
        auto* scPort = hub->findChild<QSpinBox*>(QStringLiteral("scPortSpin"));
        QVERIFY(host && connectBtn && wsjtxPort && scPort);
        const QString why = QStringLiteral("Connect to the Core to change these.");
        QVERIFY(!host->isEnabled());
        QCOMPARE(host->toolTip(), why);
        QVERIFY(!connectBtn->isEnabled());
        QCOMPARE(connectBtn->toolTip(), why);
        QVERIFY(wsjtxPort->isEnabled());
        QVERIFY(scPort->isEnabled());

        QAction* connect = h.menuAction(QStringLiteral("&Radio"), QStringLiteral("&Connect"));
        QVERIFY(connect && connect->isEnabled());
        connect->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(h.client()->isHandshakeComplete(), 10000);
        QTRY_VERIFY(host->isEnabled());
        QTRY_VERIFY(connectBtn->isEnabled());
        QCOMPARE(host->toolTip(), QString());
    }

    // Issue 927: "Show FreeDV Reporter spots on the panadapter" takes the
    // FreeDV Reporter spots off this window's panadapter alone and brings
    // them back; the model keeps every spot, and the choice is saved.
    void freeDvSpotsLeaveAndReturnToThePanadapter()
    {
        const QStringList both{QStringLiteral("JA1ABC"), QStringLiteral("KF7DV")};
        const QStringList clusterOnly{QStringLiteral("JA1ABC")};
        RadioDiscovery::clearHoldOffForTest();
        {
            RadioDiscovery discovery;
            discovery.holdOffScans(std::chrono::minutes{5});
        }
        const auto releaseHoldOff = qScopeGuard([] { RadioDiscovery::clearHoldOffForTest(); });
        {
            MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
            window.show();
            RadioModel* model = window.radioModel();
            addCoreSpot(*model, 1, QStringLiteral("JA1ABC"), 14.025);
            addCoreSpot(*model, 2, QStringLiteral("KF7DV"), 14.236, QStringLiteral("FreeDV"));
            QTRY_COMPARE(overlayCalls(window), both);

            QVERIFY(QMetaObject::invokeMethod(&window, "openSpotHub"));
            auto* hub = window.findChild<SpotHubDialog*>();
            QVERIFY(hub);
            auto* box = hub->findChild<QCheckBox*>(QStringLiteral("freedvSpotsOnPanadapterChk"));
            QVERIFY(box);
            QCOMPARE(box->text(), QStringLiteral("Show FreeDV Reporter spots on the panadapter"));
            QVERIFY(box->isEnabled());
            QVERIFY(box->isChecked());

            box->click();
            QCOMPARE(overlayCalls(window), clusterOnly);
            QCOMPARE(model->spotModel()->spots().size(), 2);
            // A new one does not appear; another source's does.
            addCoreSpot(*model, 3, QStringLiteral("KG7DV"), 7.177, QStringLiteral("FreeDV"));
            addCoreSpot(*model, 4, QStringLiteral("VK2XYZ"), 7.010);
            QTRY_COMPARE(overlayCalls(window),
                         (QStringList{QStringLiteral("JA1ABC"), QStringLiteral("VK2XYZ")}));
            QCOMPARE(model->spotModel()->spots().size(), 4);
            model->spotModel()->removeSpot(3);
            model->spotModel()->removeSpot(4);

            box->click();
            QTRY_COMPARE(overlayCalls(window), both);
            QCOMPARE(model->spotModel()->spots().size(), 2);
            box->click();
            QCOMPARE(overlayCalls(window), clusterOnly);
        }
        // Saved to the file, and the next window starts from it.
        AppSettings saved(AppSettings::instance().filePath());
        saved.load();
        QCOMPARE(saved.value(QStringLiteral("FreeDvSpotsOnPanadapter")).toString(),
                 QStringLiteral("False"));
        MainWindow window({}, nullptr, MainWindow::ConnectionStartup::Deferred);
        window.show();
        addCoreSpot(*window.radioModel(), 2, QStringLiteral("KF7DV"), 14.236, QStringLiteral("FreeDV"));
        addCoreSpot(*window.radioModel(), 1, QStringLiteral("JA1ABC"), 14.025);
        QTRY_COMPARE(overlayCalls(window), clusterOnly);
    }

    // The same with the spots of a Core, in a real remote window; the Core
    // keeps its spots and is not asked.
    void freeDvSpotsOfACoreLeaveAndReturnToThePanadapter()
    {
        const QStringList both{QStringLiteral("JA1ABC"), QStringLiteral("KF7DV")};
        RemoteWindowHarness h;
        QVERIFY(h.start());
        QAction* spotHub = h.menuAction(QStringLiteral("&Tools"), QStringLiteral("Spot &Hub..."));
        QVERIFY(spotHub);
        spotHub->trigger();
        auto* hub = h.window()->findChild<SpotHubDialog*>();
        QVERIFY(hub);
        auto* box = hub->findChild<QCheckBox*>(QStringLiteral("freedvSpotsOnPanadapterChk"));
        QVERIFY(box);
        // This window's own choice: it never waits for the Core.
        QVERIFY(box->isEnabled());
        QVERIFY(box->isChecked());

        addCoreSpot(h.station(), 1, QStringLiteral("JA1ABC"), 14.025);
        addCoreSpot(h.station(), 2, QStringLiteral("KF7DV"), 14.236, QStringLiteral("FreeDV"));
        QAction* connect = h.menuAction(QStringLiteral("&Radio"), QStringLiteral("&Connect"));
        QVERIFY(connect && connect->isEnabled());
        connect->trigger();
        QTRY_VERIFY_WITH_TIMEOUT(h.client()->isHandshakeComplete(), 10000);
        QTRY_COMPARE(overlayCalls(*h.window()), both);

        box->click();
        QCOMPARE(overlayCalls(*h.window()), QStringList{QStringLiteral("JA1ABC")});
        QCOMPARE(h.remoteModel()->spotModel()->spots().size(), 2);
        QCOMPARE(h.remoteModel()->spotTableModel()->rowCount(), 2);
        QCOMPARE(h.station().spotModel()->spots().size(), 2);
        box->click();
        QTRY_COMPARE(overlayCalls(*h.window()), both);
    }

private:
    QTemporaryDir m_securityDir;
};

QTEST_MAIN(TstRemoteSpots)
#include "tst_remote_spots.moc"
