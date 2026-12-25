// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original SQLite integration tests.
#include "core/AdifLog.h"
#include "core/LogbookStore.h"

#include <QTemporaryDir>
#include <QJsonArray>
#include <QtTest>

using namespace NereusSDR;

class TestLogbookStore : public QObject {
    Q_OBJECT
private slots:
    void stationAndTwoReplicas()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        LogbookStore master;
        QVERIFY(master.open(dir.filePath("master.sqlite")));
        const auto path = dir.filePath("logbook-replicas/first.sqlite");
        LogEntry qso;
        qso.call = "W1ABC";
        qso.timeOn = QDateTime::fromString("2026-12-21T19:00:00Z", Qt::ISODate);
        qso.band = "20m";
        qso.mode = "SSB";
        qso.name = QStringLiteral("Jürgen");
        const QString dest = "https://log.example/api/qso#4";
        {
            LogbookStore offline;
            QVERIFY(offline.open(path));
            QCOMPARE(offline.saveContact(qso, false, dest), LogbookStore::SaveResult::Saved);
            LogbookStore::PendingUpload pending;
            QVERIFY(offline.nextUpload(dest, pending));
            QCOMPARE(pending.count, 0);
            QVector<LogEntry> contacts;
            for (int i = 0; i < 110; ++i) {
                qso.call = "W" + QString::number(i) + "XYZ";
                contacts.append(qso);
            }
            LogbookStore::ImportResult result;
            QVERIFY(offline.importContacts(contacts, result));
        }
        LogbookStore a, b;
        QVERIFY(a.open(path));
        QVERIFY(b.open(dir.filePath("logbook-replicas/second.sqlite")));
        QJsonObject packet, response;
        QVERIFY(a.request(packet));
        QCOMPARE(packet["rows"].toArray().size(), int(LogbookStore::kBatch));
        QVERIFY(master.exchange(packet, response, dest));
        QCOMPARE(response["added"].toInt(), int(LogbookStore::kBatch));
        // Drop the first acknowledgement and resend.
        QVERIFY(master.exchange(packet, response, dest));
        QCOMPARE(response["added"].toInt(), 0);
        int added = 0;
        QVERIFY2(a.acknowledge(packet, response, added), qPrintable(a.error()));
        QCOMPARE(added, 0);
        QVERIFY(!a.acknowledge(packet, response, added));
        QVERIFY(a.request(packet));
        QCOMPARE(packet["rows"].toArray().size(), 111 - LogbookStore::kBatch);
        QVERIFY(master.exchange(packet, response, dest));
        QVERIFY(a.acknowledge(packet, response, added));
        LogbookStore::PendingUpload pending;
        QVERIFY(master.nextUpload(dest, pending));
        QCOMPARE(pending.count, 1);
        QVERIFY(pending.adif.contains("W1ABC"));
        for (int i = 0; i < 2; ++i) {
            QVERIFY(b.request(packet));
            QVERIFY(packet["rows"].toArray().isEmpty());
            QVERIFY(master.exchange(packet, response, dest));
            QVERIFY2(b.acknowledge(packet, response, added), qPrintable(b.error()));
        }
        QVector<LogbookStore::Contact> rows;
        int total = 0;
        QVERIFY(b.page("W1ABC", 0, 5, rows, total));
        QCOMPARE(total, 1);
        QCOMPARE(rows.first().entry.name, QStringLiteral("Jürgen"));
        QVERIFY(b.page({}, 0, 5, rows, total));
        QCOMPARE(total, 111);
        qso.call = "G3ABC";
        QCOMPARE(b.saveContact(qso), LogbookStore::SaveResult::Saved);
        QVERIFY(b.request(packet));
        LogbookStore other;
        QVERIFY(other.open(dir.filePath("unrelated.sqlite")));
        QVERIFY(!other.exchange(packet, response, dest));
        QVERIFY(master.exchange(packet, response, dest));
        QVERIFY(b.acknowledge(packet, response, added));
        QVERIFY(a.request(packet));
        QVERIFY(master.exchange(packet, response, dest));
        QVERIFY(a.acknowledge(packet, response, added));
        QCOMPARE(added, 1);
        QVERIFY(a.page("G3ABC", 0, 5, rows, total));
        QCOMPARE(total, 1);
        QVERIFY(master.nextUpload(dest, pending));
        QCOMPARE(pending.count, 2);
    }

    void badBatchRollsBack()
    {
        QTemporaryDir dir;
        LogbookStore master, client;
        QVERIFY(master.open(dir.filePath("master.sqlite")));
        QVERIFY(client.open(dir.filePath("logbook-replicas/test.sqlite")));
        LogEntry qso;
        qso.call = "K3ABC";
        qso.timeOn = QDateTime::currentDateTimeUtc();
        QCOMPARE(client.saveContact(qso), LogbookStore::SaveResult::Saved);
        QJsonObject request, response;
        QVERIFY(client.request(request));
        QJsonArray rows = request["rows"].toArray();
        rows.append(QJsonObject{{"id", "2"}, {"live", true}, {"adif", "broken"}});
        request["rows"] = rows;
        QVERIFY(!master.exchange(request, response, "wavelog"));
        QVector<LogbookStore::Contact> contacts;
        int total = 0;
        QVERIFY(master.page({}, 0, 5, contacts, total));
        QCOMPARE(total, 0);
        QVERIFY(client.request(request));
        QCOMPARE(request["rows"].toArray().size(), 1);
    }

    // As programs in many countries write it.
    void readsADecimalComma()
    {
        const auto entries = AdifLog::parse(QByteArray("<EOH><CALL:5>W1ABC<QSO_DATE:8>20261201<TIME_ON:4>1301<FREQ:6>14,250<TX_PWR:3>2,5<EOR>"));
        QCOMPARE(entries.size(), 1);
        QCOMPARE(entries.first().freqMHz, 14.25);
        QCOMPARE(entries.first().txPowerW, 2.5);
    }

    void persistentRoundTrip()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath("log.sqlite");
        const QString exported = dir.filePath("log.adi");
        const QByteArray data = QStringLiteral("Test <EOH><CALL:5:S>W1ABC<QSO_DATE:8>20261201<TIME_ON:4>1301"
            "<NAME:7>Jürgen<COMMENT:5>A < B<TX_PWR:3>2.5<LOTW_QSL_RCVD:1>Y"
            "<SIG:4>POTA<SIG_INFO:7>US-1234<APP_X:3>xyz<EOR>").toUtf8();
        const auto entries = AdifLog::parse(data);
        QCOMPARE(entries.size(), 1);
        qint64 id = 0;
        {
            LogbookStore store;
            QVERIFY2(store.open(path), qPrintable(store.error()));
            LogbookStore::ImportResult result;
            QVERIFY2(store.importContacts(entries, result), qPrintable(store.error()));
            QCOMPARE(result.inserted, 1);
            QVERIFY(store.importContacts(entries, result));
            QCOMPARE(result.duplicates, 1);
            QCOMPARE(result.inserted, 0);
            QVector<LogbookStore::Contact> rows;
            int total = 0;
            QVERIFY(store.page("1ab", 0, 1, rows, total));
            QCOMPARE(total, 1);
            QCOMPARE(rows.size(), 1);
            id = rows.first().id;
            QVERIFY(id > 0);
            QVERIFY(!store.exportAdif(path));
        }
        LogbookStore reopened;
        QVERIFY2(reopened.open(path), qPrintable(reopened.error()));
        QVector<LogbookStore::Contact> rows;
        int total = 0;
        QVERIFY(reopened.page({}, 0, 10, rows, total));
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows.first().id, id);
        QVERIFY2(reopened.exportAdif(exported), qPrintable(reopened.error()));
        const auto contacts = AdifLog::read(exported);
        QCOMPARE(contacts.size(), 1);
        QCOMPARE(contacts.first().name, QStringLiteral("Jürgen"));
        QCOMPARE(contacts.first().comment, "A < B");
        QCOMPARE(contacts.first().txPowerW, 2.5);
        QCOMPARE(contacts.first().potaRef, "US-1234");
        QCOMPARE(contacts.first().extras, entries.first().extras);
        QCOMPARE(contacts.first().timeOn.offsetFromUtc(), 0);
        QCOMPARE(contacts.first().timeOn.toUTC().toString(Qt::ISODate), "2026-12-01T13:01:00Z");
    }

    void rollbackAndPaging()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("contacts.sqlite")));
        LogEntry a;
        a.call = "DL1ABC";
        a.timeOn = QDateTime::fromSecsSinceEpoch(1700000000, QTimeZone::utc());
        a.band = "40m";
        a.mode = "CW";
        LogbookStore::ImportResult result;
        QVERIFY(!store.importContacts({a, LogEntry{}}, result));
        QCOMPARE(result.inserted, 0);
        QVector<LogbookStore::Contact> rows;
        int total = -1;
        QVERIFY(store.page({}, 0, 10, rows, total));
        QCOMPARE(total, 0);
        LogEntry b = a;
        b.timeOn = a.timeOn.addSecs(120);
        LogEntry c = b;
        c.mode = "SSB";
        QVERIFY2(store.importContacts({a, b, c, a}, result), qPrintable(store.error()));
        QCOMPARE(result.inserted, 3);
        QCOMPARE(result.duplicates, 1);
        QCOMPARE(result.similar, 1);
        QVERIFY(store.page("dl1", 0, 1, rows, total));
        QCOMPARE(total, 3);
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows.first().entry.mode, "SSB");
        QVERIFY(store.page({}, 1, 1, rows, total));
        QCOMPARE(rows.first().entry.timeOn, b.timeOn);
        QVERIFY(store.page("%", 0, 10, rows, total));
        QCOMPARE(total, 0);
    }

    void importFileAndKeepConfirmations()
    {
        QTemporaryDir dir;
        LogbookStore store;
        QVERIFY(store.open(dir.filePath("local.sqlite")));
        const QString input = dir.filePath("incoming.adi");
        QFile file(input);
        QVERIFY(file.open(QIODevice::WriteOnly));
        const QByteArray qso("<CALL:4>W1AW<QSO_DATE:8>20261203<TIME_ON:6>152000<MODE:3>SSB");
        const QByteArray records = qso + "<EOR>\n" + qso + "<QSL_RCVD:1>Y";
        QCOMPARE(file.write(records), records.size());
        file.close();
        LogbookStore::ImportResult result;
        QVERIFY2(store.importAdif(input, result), qPrintable(store.error()));
        QCOMPARE(result.inserted, 2);
        QCOMPARE(result.similar, 1);
        QVERIFY(store.importAdif(input, result));
        QCOMPARE(result.duplicates, 2);
        QVERIFY(!store.importAdif(dir.filePath("absent.adi"), result));
        const QString output = dir.filePath("saved.adi");
        QVERIFY(store.exportAdif(output));
        const auto entries = AdifLog::read(output);
        QCOMPARE(entries.size(), 2);
        QVERIFY(entries.last().toAdifRecord().contains("<QSL_RCVD:1>Y"));
    }
};

QTEST_GUILESS_MAIN(TestLogbookStore)
#include "tst_logbook_store.moc"
