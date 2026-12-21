// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook loopback tests.
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/LogbookSync.h"
#include "core/security/ClientDeviceIdentity.h"
#include "core/security/DeviceStore.h"
#include "core/security/StationIdentity.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "models/RadioModel.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"

#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using NereusSDR::Test::LoopbackTransport;

class TestLogbookSync : public QObject {
    Q_OBJECT
private slots:
    void pairedDesktop()
    {
        QVERIFY(QStandardPaths::isTestModeEnabled());
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        AppSettings settings(dir.filePath("station.settings"));
        RadioModel host;
        const auto security = Test::seedCoreIdentity(dir.filePath("security"));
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
        LogbookSync sync(&client, identity, nullptr);
        QTRY_VERIFY_WITH_TIMEOUT(sync.status().contains("Synced"), 10000);
        QVector<LogbookStore::Contact> rows;
        int count = 0;
        QVERIFY(master.page({}, 0, 10, rows, count));
        QCOMPARE(count, 2);
        QVERIFY(replica.page({}, 0, 10, rows, count));
        QCOMPARE(count, 2);
        LogbookSync mismatch(&client, QByteArray(32, 'x'), nullptr);
        QTRY_VERIFY(mismatch.status().contains("Pair"));
        client.disconnectFromStation("done");
    }
};

QTEST_MAIN(TestLogbookSync)
#include "tst_logbook_sync.moc"
