// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original loopback tests for the Wavelog radio API.
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"
#include "core/wavelog/WavelogCredentials.h"
#include "core/TxSliceArbiter.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include <QTemporaryDir>

#include <QJsonDocument>
#include <QJsonObject>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

using namespace NereusSDR;

class TestWavelogSync : public QObject {
    Q_OBJECT
    QTcpServer server;
    QList<QJsonObject> posts;
    QList<QByteArray> responses;
    QString base;
    QByteArray expectedPath;
    std::optional<WavelogRadio> radio;

private slots:
    void initTestCase()
    {
        QVERIFY(server.listen(QHostAddress::LocalHost));
        base = QStringLiteral("http://127.0.0.1:%1/log/").arg(server.serverPort());
        connect(&server, &QTcpServer::newConnection, this, [this] {
            QTcpSocket* socket = server.nextPendingConnection();
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
            connect(socket, &QTcpSocket::readyRead, socket, [this, socket, bytes = QByteArray()]() mutable {
                bytes += socket->readAll();
                const auto split = bytes.indexOf("\r\n\r\n");
                if (split < 0) { return; }
                if (bytes.startsWith("GET ")) {
                    QVERIFY(bytes.startsWith("GET /log/index.php/api/station_info/test-key HTTP/"));
                    socket->write("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n"
                        R"([{"station_id":"3","station_callsign":"K1ABC","station_profile_name":"Home"},{"station_id":7,"station_profile_name":"Portable"}])");
                    socket->disconnectFromHost();
                    return;
                }
                QVERIFY(bytes.startsWith("POST /log/index.php/api/" + expectedPath + " HTTP/"));
                const auto header = bytes.left(split).toLower();
                const auto pos = header.indexOf("content-length: ");
                QVERIFY(pos >= 0);
                const int length = header.mid(pos + 16).split('\r').first().toInt();
                const auto body = bytes.mid(split + 4);
                if (body.size() < length) { return; }
                posts.append(QJsonDocument::fromJson(body).object());
                socket->write(responses.isEmpty()
                    ? QByteArray("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n{\"status\":\"success\"}")
                    : responses.takeFirst());
                socket->disconnectFromHost();
            });
        });
    }

    void init()
    {
        expectedPath = "radio";
        posts.clear();
        responses.clear();
        radio = WavelogRadio{{14205000, "USB", 'A'}, WavelogSlice{7025000, "CWL", 'B'}};
    }

    void localLogUsesTheArbitersBinding()
    {
        // The paired desktop's rule needs a Core link:
        // tst_remote_window_harness qsoLogShowsTheIdleTransmitSlice.
        RadioModel local;
        const int first = local.addSlice();
        const int second = local.addSlice();
        QCOMPARE(WavelogSync::logTxSlice(local, nullptr), local.sliceById(first));
        QVERIFY(local.txSliceArbiter()->requestHandoff(second));
        QCOMPARE(WavelogSync::logTxSlice(local, nullptr), local.sliceById(second));
        RadioModel remote(RadioModel::Role::Remote);
        QCOMPARE(remote.addSliceWithStationId(0), 0);
        QVERIFY(!WavelogSync::logTxSlice(remote, nullptr));
    }

    void serviceCredentialEnablesOnlyUploads()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        WavelogSync sync([] { return std::optional<WavelogRadio>(); });
        QVERIFY(!WavelogCredentials::restoreService(sync, dir.path()));
        QFile credential(dir.filePath("nereusd.wavelog"));
        QVERIFY(credential.open(QIODevice::WriteOnly));
        credential.write(QJsonDocument(QJsonObject{{"server", "https://log.example"},
                                                   {"key", "fixture"}, {"station", 7}}).toJson());
        credential.close();
        QVERIFY(WavelogCredentials::restoreService(sync, dir.path()));
        QVERIFY(!sync.enabled());
        QVERIFY(sync.uploads()->enabled());
        QCOMPARE(sync.uploads()->destination(), QString("https://log.example/index.php/api/qso#7"));
        QVERIFY(credential.open(QIODevice::WriteOnly | QIODevice::Truncate));
        credential.write(QJsonDocument(QJsonObject{{"server", "http://log.example"},
                                                   {"key", "fixture"}, {"station", 7}}).toJson());
        credential.close();
        QVERIFY(WavelogCredentials::restoreService(sync, dir.path()));
        QVERIFY(!sync.uploads()->enabled());
        QVERIFY(sync.key().isEmpty());
    }

    void tracksBothSlicesAndCoalesces()
    {
        WavelogSync sync([this] { return radio; });
        sync.configure(base, "Desk", "test-key", true);
        QTRY_VERIFY(!sync.lastUpdate().isEmpty());
        QCOMPARE(posts.size(), 1);
        const QJsonObject expected{{"key", "test-key"}, {"radio", "Desk"}, {"frequency", 14205000},
                                   {"mode", "USB"}, {"frequency_rx", 7025000}, {"mode_rx", "CWL"}};
        QCOMPARE(posts.first(), expected);
        QTest::qWait(650);
        QCOMPARE(posts.size(), 1);
        radio->rx->hz = 7025100;
        radio->rx->hz = 7025200;
        QTRY_COMPARE(posts.size(), 2);
        QCOMPARE(posts.last()["frequency_rx"].toInt(), 7025200);
        QCOMPARE(posts.last()["frequency"].toInt(), 14205000);
        radio->tx = *radio->rx;
        radio->rx.reset();
        QTRY_COMPARE(posts.size(), 3);
        QCOMPARE(posts.last()["mode"].toString(), "CWL");
        QVERIFY(!posts.last().contains("frequency_rx"));
        QVERIFY(!posts.last().contains("mode_rx"));
        const auto previous = radio;
        radio.reset();
        QTRY_VERIFY(sync.status().contains("Waiting"));
        radio = previous;
        QTRY_COMPARE(posts.size(), 4);
        sync.configure(base, "Desk", "test-key", false);
        radio->tx.hz++;
        QTest::qWait(650);
        QCOMPARE(posts.size(), 4);
    }

    void testOnceAndRefuseRedirect()
    {
        WavelogSync sync([this] { return radio; });
        sync.configure(base + "index.php/", "Desk", "test-key", false);
        sync.sendTest();
        QTRY_VERIFY(!sync.lastUpdate().isEmpty());
        QVERIFY(!sync.enabled());
        responses.append("HTTP/1.1 307 Temporary Redirect\r\nLocation: /elsewhere\r\nConnection: close\r\n\r\n");
        sync.configure(base, "Desk", "test-key", true);
        QTRY_VERIFY(!sync.enabled());
        QCOMPARE(posts.size(), 2);
        QVERIFY(sync.lastUpdate().isEmpty());
    }

    void rejectsNonApiAndBadKey()
    {
        // A key of its own: the log remembers that it was refused.
        WavelogSync sync([this] { return radio; });
        responses.append("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n<html>Login</html>");
        responses.append("HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n"
                         R"({"status":"failed","reason":"API key does not have write permissions"})");
        sync.configure(base, "Desk", "refused-key", true);
        QTRY_VERIFY(!sync.enabled());
        QVERIFY(sync.lastUpdate().isEmpty());
        sync.configure(base, "Desk", "refused-key", true);
        QTRY_VERIFY(!sync.enabled());
        QVERIFY(sync.status().contains("permission"));
        QCOMPARE(posts.size(), 2);
    }

    void refusesUnsafeOrIncompleteConfiguration()
    {
        int reads = 0;
        WavelogSync sync([&] {
            ++reads;
            return radio;
        });
        for (const auto& url : {"http://example.org", "https://user@example.org",
                                "https://example.org/?key=secret", "file:///tmp/log"}) {
            sync.configure(url, "Desk", "test-key", true);
            QVERIFY(!sync.enabled());
            QVERIFY(!sync.validServer());
        }
        sync.configure(base, "Desk", "", true);
        QVERIFY(!sync.enabled());
        QCOMPARE(reads, 0);
        QCOMPARE(posts.size(), 0);
    }

    void waitsForTxAndDoesNotSubstituteRx()
    {
        WavelogSync sync([this] { return radio; });
        radio->tx.hz = 0;
        sync.configure(base + "index.php/api/radio", "Desk", "test-key", true);
        QVERIFY(sync.enabled());
        QTest::qWait(650);
        QCOMPARE(posts.size(), 0);
        radio->tx.hz = 14205000;
        QTRY_COMPARE(posts.size(), 1);
        QCOMPARE(posts.first()["frequency"].toInt(), 14205000);
    }

    void uploadQueue()
    {
        expectedPath = "qso";
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("contacts.sqlite");
        LogbookStore store;
        QVERIFY(store.open(path));
        LogEntry entry;
        entry.call = "W1AW";
        entry.timeOn = QDateTime::currentDateTimeUtc();
        entry.freqMHz = 14.205;
        entry.band = "20m";
        entry.mode = "SSB";
        LogbookStore::ImportResult imported;
        QVERIFY(store.importContacts({entry}, imported));
        entry.call = "K1ABC";
        QString destination;
        LogbookStore::PendingUpload pending;
        {
            WavelogSync sync([this] { return radio; });
            WavelogUploads queue(&sync, path);
            sync.configure(base, "Desk", "test-key", false);
            QVERIFY(queue.destination().isEmpty());
            queue.loadStations();
            QTRY_COMPARE(queue.stations().size(), 2);
            QCOMPARE(queue.station(), 0);
            queue.select(3, true);
            destination = queue.destination();
            QTRY_VERIFY(!queue.busy() && queue.status().contains("Up to date")); // The log is open.
            QVERIFY(!destination.contains("test-key"));
            QVERIFY(!destination.isEmpty());
            qint64 id = 0;
            QCOMPARE(store.saveContact(entry, false, destination, &id), LogbookStore::SaveResult::Saved);
            QVERIFY(id > 0);
            responses.append("HTTP/1.1 503 Offline\r\nConnection: close\r\n\r\n");
            queue.wake();
            QTRY_VERIFY(queue.status().contains("keeps trying"));
            QCOMPARE(posts.size(), 1);
            QCOMPARE(posts.first()["key"].toString(), "test-key");
            QCOMPARE(posts.first()["station_profile_id"].toString(), "3");
            QCOMPARE(posts.first()["type"].toString(), "adif");
            QCOMPARE(posts.first()["string"].toString(), entry.toAdifRecord());
            QVERIFY(store.nextUpload(destination, pending));
            QCOMPARE(pending.id, id);
            queue.select(7, true);
            QTRY_VERIFY(queue.status().contains("Up to date"));
            QCOMPARE(posts.size(), 1);
        }
        WavelogSync sync([this] { return radio; });
        sync.configure(base, "Desk", "test-key", false);
        WavelogUploads queue(&sync, path);
        queue.loadStations();
        QTRY_COMPARE(queue.stations().size(), 2);
        responses.append("HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n{\"status\":\"failed\"}");
        queue.select(3, true);
        // It still waits after the failure before the restart.
        QTRY_VERIFY(queue.status().contains("keeps trying"));
        QCOMPARE(posts.size(), 1);
        QTRY_VERIFY(!queue.busy());
        queue.retry();
        QTRY_VERIFY(queue.status().contains("cannot use"));
        QVERIFY(store.nextUpload(destination, pending));
        QCOMPARE(pending.count, 1);
        entry.call = "W2ABC";
        QCOMPARE(store.saveContact(entry, false, destination), LogbookStore::SaveResult::Saved);
        responses.append("HTTP/1.1 400 Rejected\r\nConnection: close\r\n\r\n"
                         R"({"status":"abort","messages":["","Duplicate for W1AW<br>"]})");
        responses.append("HTTP/1.1 201 Created\r\nConnection: close\r\n\r\n"
                         R"({"status":"created","adif_count":1,"adif_errors":0})");
        queue.retry();
        QTRY_VERIFY(queue.status().contains("Up to date"));
        QCOMPARE(posts.size(), 4);
        QVERIFY(store.nextUpload(destination, pending));
        QCOMPARE(pending.count, 0);
        entry.call = "W3ABC";
        QCOMPARE(store.saveContact(entry, false, destination), LogbookStore::SaveResult::Saved);
        entry.call = "W4ABC";
        QCOMPARE(store.saveContact(entry, false, destination), LogbookStore::SaveResult::Saved);
        responses.append("HTTP/1.1 400 Rejected\r\nConnection: close\r\n\r\n"
                         R"({"status":"abort","messages":["Invalid contact"]})");
        responses.append("HTTP/1.1 201 Created\r\nConnection: close\r\n\r\n"
                         R"({"status":"created","adif_count":1,"adif_errors":0})");
        queue.wake();
        QTRY_VERIFY(queue.status().contains("1 rejected"));
        QVERIFY(store.nextUpload(destination, pending));
        QCOMPARE(pending.count, 1);
        QVERIFY(pending.adif.contains("W3ABC"));
        QVERIFY(!sync.enabled());
    }

    void retryLatest()
    {
        WavelogSync sync([this] { return radio; });
        responses.append("HTTP/1.1 429 Too Many Requests\r\nRetry-After: 1\r\nConnection: close\r\n\r\n");
        sync.configure(base, "Desk", "test-key", true);
        QTRY_VERIFY(sync.status().contains("Retrying"));
        radio->tx.hz = 14206000;
        QTRY_VERIFY(!sync.lastUpdate().isEmpty());
        QCOMPARE(posts.size(), 2);
        QCOMPARE(posts.last()["frequency"].toInt(), 14206000);
    }
};

QTEST_GUILESS_MAIN(TestWavelogSync)
#include "tst_wavelog_sync.moc"
