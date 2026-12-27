// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook loopback tests.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/LogbookSync.h"
#include "core/logbook/LogbookService.h"
#include "core/session/LogbookFacade.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogCredentials.h"
#include "core/wavelog/WavelogUploads.h"
#include <QJsonDocument>
#include <QJsonObject>
#include "core/security/ClientDeviceIdentity.h"
#include "core/security/DeviceStore.h"
#include "core/security/StationIdentity.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "models/RadioModel.h"
#include "models/logbook/RemoteLogbookAccess.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::LoopbackTransport;

class TestLogbookSync : public QObject {
    Q_OBJECT
private slots:
    void uploadStatusAndImportPolicy()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("station-logbook.sqlite");
        LogbookStore replica;
        QVERIFY(replica.open(dir.filePath("logbook-replicas/a.sqlite")));
        WavelogSync sync([] { return std::optional<WavelogRadio>(); });
        sync.configure("https://log.example", "Desktop", "never-send-this", false);
        WavelogUploads uploader(&sync, path);
        uploader.enableServiceStation(7);
        QJsonObject request;
        QVERIFY(replica.request(request));
        LogbookService logbook({path, dir.filePath("backups"), dir.path()}, [] { return QDateTime::currentDateTime(); });
        QString reply;
        const auto serve = [&] {
            std::optional<LogbookSync::Served> served;
            LogbookSync::serve(logbook, QJsonDocument(request).toJson(), &uploader, QUuid::createUuid(), {}, this,
                               [&](const LogbookSync::Served& answer) { served = answer; });
            if (!QTest::qWaitFor([&] { return served.has_value(); }, 30000)) { return false; }
            reply = served->reply;
            return served->accepted;
        };
        QVERIFY(serve());
        QVERIFY(!reply.contains("never-send-this"));
        QVERIFY(!reply.contains("log.example"));
        const QJsonObject first = QJsonDocument::fromJson(reply.toUtf8()).object();
        QCOMPARE(first.value("uploadStation").toInt(-1), 7);
        int added = 0;
        QVERIFY(replica.acknowledge(request, first, added));
        LogEntry entry;
        entry.call = "K1ABC";
        entry.band = "20m";
        entry.mode = "SSB";
        entry.timeOn = QDateTime::currentDateTimeUtc();
        LogbookStore::ImportResult imported;
        QVERIFY(replica.importContacts({entry}, imported));
        entry.call = "W1AW";
        QCOMPARE(replica.saveContact(entry), LogbookStore::SaveResult::Saved);
        QVERIFY(replica.request(request));
        QVERIFY(serve());
        LogbookStore master;
        QVERIFY(master.open(path));
        LogbookStore::PendingUpload pending;
        QVERIFY(master.nextUpload(uploader.destination(), pending));
        QCOMPARE(pending.count, 1);
        QVERIFY(pending.adif.contains("W1AW"));
        QVERIFY(!pending.adif.contains("K1ABC"));
        uploader.reset(); // Inspect the queue synchronously, without making a request.
    }

    // A window started with a profile keeps its copy of the Core's log there.
    void theCopyIsInTheWindowsProfile()
    {
        const auto restore = qScopeGuard([] { AppSettings::setProfileOverride({}); });
        const QByteArray identity(32, 'a');
        AppSettings::setProfileOverride({});
        const QString general = LogbookStore::replicaPath(identity);
        QCOMPARE(general, QDir(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
                              .filePath("logbook-replicas/" + identity.toHex() + ".sqlite"));
        AppSettings::setProfileOverride("hf");
        const QString own = LogbookStore::replicaPath(identity);
        QCOMPARE(own, QDir(AppSettings::resolveConfigDir("hf"))
                          .filePath("logbook-replicas/" + identity.toHex() + ".sqlite"));
        QVERIFY(LogbookStore::isReplica(own));
        // Not a name a profile can have: the general one, as for the settings.
        AppSettings::setProfileOverride("../x");
        QCOMPARE(LogbookStore::replicaPath(identity), general);
    }

    void pairedDesktop()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AppSettings settings(dir.filePath("station.settings"));
        LogbookService logbook(LogbookPlaces::beside(settings.filePath()), [] { return QDateTime::currentDateTime(); });
        RadioModel host;
        host.setLogbookService(&logbook);
        const auto security = Test::seedCoreIdentity(dir.filePath("security"));
        QFile store(dir.filePath("nereusd.wavelog-store"));
        QVERIFY(store.open(QIODevice::WriteOnly));
        QCOMPARE(store.write(QByteArray(32, 'k')), 32);
        store.close();
        const auto reader = [] { return std::optional<WavelogRadio>(); };
        WavelogSync service(reader, &host);
        QVERIFY(WavelogCredentials::restoreService(service, dir.path(), dir.path()));
        StationServer server(&host, settings, Test::withSharedTlsIdentity(security));
        const auto identity = server.stationIdentity().fingerprint();
        QCOMPARE(identity.size(), 32);
        auto device = std::make_shared<const ClientDeviceIdentity>(
            ClientDeviceIdentity::loadOrCreate(dir.filePath("desktop")));
        QVERIFY(device->isValid());
        PairedDevice record;
        record.id = device->fingerprint();
        record.publicKeySpki = device->publicKeySpki();
        record.name = "Logbook desktop";
        record.kind = "computer";
        QVERIFY(server.deviceStore()->add(record));

        RadioModel remote(RadioModel::Role::Remote);
        SettingsProxy proxy;
        StationClient client(&remote, &proxy);
        client.setDeviceIdentity(device, record.name);
        auto* desktop = new LoopbackTransport("desktop");
        auto* station = new LoopbackTransport("station");
        desktop->setPeerCertificateSha256(QByteArray::fromHex(
            server.certificateFingerprint().remove(':').toLatin1()));
        station->linkTo(desktop);
        client.startSession(desktop, {}, {}, identity);
        server.acceptTransport(station);
        QTRY_VERIFY_WITH_TIMEOUT(client.stationLinkReady(), 15000);

        LogbookStore master, replica;
        QVERIFY(master.open(LogbookStore::corePath(settings.filePath())));
        QVERIFY(replica.open(LogbookStore::replicaPath(identity)));
        LogEntry entry;
        entry.call = "K1ABC";
        entry.band = "20m";
        entry.mode = "SSB";
        entry.timeOn = QDateTime::currentDateTimeUtc();
        QCOMPARE(master.saveContact(entry), LogbookStore::SaveResult::Saved);
        entry.call = "JA1ABC";
        QCOMPARE(replica.saveContact(entry), LogbookStore::SaveResult::Saved);
        RemoteLogbookAccess copy(LogbookStore::replicaPath(identity), identity);
        copy.setClient(&client);
        copy.wake();
        QTRY_VERIFY_WITH_TIMEOUT(copy.status().contains("Synced") && copy.waiting() == 0, 10000);
        QVector<LogbookStore::Contact> rows;
        int count = 0;
        QTRY_VERIFY_WITH_TIMEOUT(master.page({}, 0, 10, rows, count) && count == 2, 10000);
        QVERIFY(replica.page({}, 0, 10, rows, count));
        QCOMPARE(count, 2);
        RemoteLogbookAccess other(dir.filePath("logbook-replicas/other.sqlite"), QByteArray(32, 'x'));
        other.setClient(&client);
        QTRY_VERIFY(other.status().contains("Pair"));
        // As an app of version 1 sets the uploads up.
        const auto configure = [&client](const QJsonObject& request) {
            QSignalSpy answers(&client, &StationClient::commandResponse);
            const quint32 id = client.invokeCommand("wavelog.configure.v1", {{0, "batch", MirrorWireKind::Utf8,
                QString::fromUtf8(QJsonDocument(request).toJson(QJsonDocument::Compact))}});
            std::optional<bool> accepted;
            const bool answered = QTest::qWaitFor([&] {
                for (const auto& answer : answers) {
                    const auto message = answer.first().value<SessionMessage>();
                    if (message.commandId == id) { accepted = message.accepted; }
                }
                return accepted.has_value();
            }, 10000);
            return answered && *accepted;
        };
        const QJsonObject config{{"action", "set"}, {"server", "https://log.example"},
                                 {"key", "fixture-secret"}, {"station", 9}};
        QVERIFY(configure(config));
        QCOMPARE(service.uploads()->station(), 9);
        QVERIFY(service.uploads()->enabled());
        QVERIFY(configure({{"action", "enabled"}, {"enabled", false}}));
        QVERIFY(!service.uploads()->enabled());
        QVERIFY(!configure({{"action", "set"}, {"server", "https://other.example"}, {"station", 1}}));
        WavelogSync restored(reader);
        QVERIFY(WavelogCredentials::restoreService(restored, dir.path(), dir.path()));
        QCOMPARE(restored.uploads()->station(), 9);
        QVERIFY(!restored.uploads()->enabled());
        QCOMPARE(restored.server(), QString("https://log.example"));
        QCOMPARE(restored.key(), QString("fixture-secret"));
        QFile state(dir.filePath("wavelog.bin"));
        QVERIFY(state.open(QIODevice::ReadWrite));
        QByteArray data = state.readAll();
        QVERIFY(!data.contains("fixture-secret"));
        QVERIFY(state.resize(data.size() - 1));
        state.close();
        QVERIFY(WavelogCredentials::restoreService(restored, dir.path(), dir.path()));
        QVERIFY(restored.key().isEmpty());

        // The window knows the state of the Core's log, and can ask for more.
        QCOMPARE(client.logbookVersion(), 2);
        const auto logState = [&client] {
            return QJsonDocument::fromJson(client.stationLogbook()->json().toUtf8()).object();
        };
        QTRY_COMPARE(logState().value("contacts").toInt(), 2);
        QVERIFY(client.stationLogbook()->revision() > 0);
        QSignalSpy answers(&client, &StationClient::commandResponse);
        const quint32 id = client.requestLogbook(R"({"v":2,"type":"snapshot","after":0})");
        QVERIFY(id != 0);
        QString copied;
        QVERIFY(QTest::qWaitFor([&] {
            for (const auto& answer : answers) {
                const auto message = answer.first().value<SessionMessage>();
                if (message.commandId == id) { copied = message.updates.value(0).value.toString(); }
            }
            return !copied.isEmpty();
        }, 10000));
        QCOMPARE(QJsonDocument::fromJson(copied.toUtf8()).object().value("rows").toArray().size(), 2);
        client.disconnectFromStation("done");
        QVERIFY(client.stationLogbook()->json().isEmpty());
        QCOMPARE(client.requestLogbook("{}"), 0u);
    }
};

QTEST_MAIN(TestLogbookSync)
#include "tst_logbook_sync.moc"
