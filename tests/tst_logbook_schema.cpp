// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the station logbook upgrade.
#include "core/AdifLog.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogbookSchema.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include <atomic>
#include <thread>

using namespace NereusSDR;

namespace {

const QString kWavelog = "https://log.example/api/qso#4";
const QString kBook = "0123456789abcdef0123456789abcdef";

// A connection of the test's own, so nothing here depends on LogbookStore.
class Raw {
public:
    explicit Raw(const QString& path) : m_name(QUuid::createUuid().toString())
    {
        db = QSqlDatabase::addDatabase("QSQLITE", m_name);
        db.setDatabaseName(path);
        db.open();
    }
    ~Raw()
    {
        db = {};
        QSqlDatabase::removeDatabase(m_name);
    }
    Q_DISABLE_COPY_MOVE(Raw)
    bool run(const QString& sql, const QVariantList& values = {})
    {
        QSqlQuery query(db);
        query.prepare(sql);
        for (const auto& value : values) { query.addBindValue(value); }
        const bool ok = query.exec();
        if (!ok) { qWarning() << sql << query.lastError(); }
        return ok;
    }
    QVariantList column(const QString& sql)
    {
        QSqlQuery query(db);
        QVariantList out;
        if (!query.exec(sql)) { qWarning() << sql << query.lastError(); }
        while (query.next()) { out << query.value(0); }
        return out;
    }
    QVariant one(const QString& sql) { return column(sql).value(0); }
    QSqlDatabase db;

private:
    QString m_name;
};

QVector<LogEntry> invented()
{
    return AdifLog::read(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/invented.adi"));
}

// Schema 1 exactly as the first version of the logbook wrote it. Never change
// this to match newer code.
bool makeVersion1(const QString& path, bool deviceCopy = false)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    Raw raw(path);
    bool ok = raw.run("CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                      "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)")
        && raw.run("CREATE INDEX contacts_time ON contacts(utc DESC,id DESC)")
        && raw.run("CREATE INDEX contacts_call ON contacts(callsign,utc)")
        && raw.run("PRAGMA user_version=1") && raw.db.transaction();
    for (const auto& e : invented()) {
        ok = ok && raw.run("INSERT INTO contacts(callsign,utc,band,mode,adif) VALUES(?,?,?,?,?)",
                           {e.call, e.timeOn.toSecsSinceEpoch(), e.band, e.mode, e.toAdifRecord().toUtf8()});
    }
    // A gap in the numbers, as a real file can have, with the same total.
    ok = ok && raw.run("UPDATE contacts SET id=205 WHERE id=200");
    if (deviceCopy) {
        ok = ok && raw.run("CREATE TABLE pending_core("
                           "contact_id INTEGER PRIMARY KEY REFERENCES contacts(id),live INTEGER NOT NULL)")
            && raw.run("CREATE TABLE core_cursor("
                       "singleton INTEGER PRIMARY KEY CHECK(singleton=1),book TEXT NOT NULL,seq INTEGER NOT NULL)")
            && raw.run("INSERT INTO core_cursor VALUES(1,?,150)", {kBook})
            && raw.run("INSERT INTO pending_core VALUES(199,1),(205,0)");
    } else {
        ok = ok && raw.run("CREATE TABLE wavelog_pending ("
                           "destination TEXT NOT NULL, contact_id INTEGER NOT NULL REFERENCES contacts(id),"
                           "PRIMARY KEY(destination,contact_id))")
            && raw.run("INSERT INTO wavelog_pending VALUES(?,7),(?,42),(?,205)", {kWavelog, kWavelog, kWavelog})
            && raw.run("CREATE TABLE book_identity (singleton INTEGER PRIMARY KEY,book TEXT)")
            && raw.run("INSERT INTO book_identity VALUES(1,?)", {kBook});
    }
    return raw.db.commit() && ok;
}

// Every contact, by row number, as stored.
QVariantList numbers(const QString& path) { return Raw(path).column("SELECT id FROM contacts ORDER BY id"); }
QVariantList records(const QString& path) { return Raw(path).column("SELECT adif FROM contacts ORDER BY id"); }
QStringList copies(const QString& dir) { return QDir(dir).entryList({"*before-upgrade*", "*partial*"}, QDir::Files); }

QStringList upgradeSteps()
{
    return {"space check", "copy", "table creation", "contact copy", "count check", "before commit"};
}

} // namespace

class TestLogbookSchema : public QObject {
    Q_OBJECT
private slots:
    void cleanup() { LogbookStore::setUpgradeFaultForTest({}); }

    void failureKeepsTheOldLog_data()
    {
        QTest::addColumn<int>("step");
        for (int i = 0; i < upgradeSteps().size(); ++i) { QTest::newRow(qPrintable(upgradeSteps().at(i))) << i + 1; }
    }

    void failureKeepsTheOldLog()
    {
        QFETCH(int, step);
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        const auto before = records(path);
        const auto ids = numbers(path);
        const auto layout = Raw(path).column("SELECT sql FROM sqlite_master ORDER BY name");
        int reached = 0;
        LogbookStore::setUpgradeFaultForTest([&](int at) { reached = at; return at == step; });
        {
            LogbookStore store;
            QVERIFY2(store.open(path), qPrintable(store.error()));
            QCOMPARE(reached, step);
            QVERIFY(store.readAndAddOnly());
            QCOMPARE(store.upgradeNotice(), "The logbook could not be upgraded. Your log is unchanged.");
            QVector<LogbookStore::Contact> rows;
            int total = 0;
            QVERIFY(store.page({}, 0, -1, rows, total));
            QCOMPARE(total, 200);
            QCOMPARE(rows.size(), 200);
        }
        QCOMPARE(records(path), before);
        QCOMPARE(numbers(path), ids);
        QCOMPARE(Raw(path).one("PRAGMA user_version").toInt(), 1);
        QCOMPARE(Raw(path).column("SELECT sql FROM sqlite_master ORDER BY name"), layout);
        QCOMPARE(Raw(path).one("SELECT count(*) FROM wavelog_pending").toInt(), 3);
        QCOMPARE(Raw(path).one("PRAGMA integrity_check").toString(), "ok");
        // A failed try leaves no copy behind, so tries cannot fill the disk.
        QCOMPARE(copies(dir.path()), QStringList());
    }

    // Contacts logged after a failed upgrade go into the old log, wait for
    // Wavelog there, and are carried over by the upgrade that succeeds.
    void contactsAddedAfterAFailureAreKept()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        int tries = 0;
        LogbookStore::setUpgradeFaultForTest([&](int at) {
            tries += at == LogbookSchema::SpaceChecked;
            return at == LogbookSchema::BeforeCommit;
        });
        LogEntry entry;
        entry.call = "K1QRZ";
        entry.timeOn = QDateTime(QDate(2026, 12, 22), QTime(1, 2, 3), QTimeZone::utc());
        entry.band = "20m";
        entry.mode = "SSB";
        LogbookStore open;
        QVERIFY(open.open(path));
        QCOMPARE(open.saveContact(entry, false, kWavelog), LogbookStore::SaveResult::Saved);
        {
            LogbookStore again; // Opening again soon does not try again.
            QVERIFY(again.open(path));
            QVERIFY(again.readAndAddOnly());
            QCOMPARE(tries, 1);
        }
        LogbookStore::setUpgradeFaultForTest({});
        LogbookStore later;
        QVERIFY2(later.open(path), qPrintable(later.error()));
        QVERIFY(!later.readAndAddOnly());
        // The window that was open all along keeps working on the new layout.
        entry.call = "K2QRZ";
        QCOMPARE(open.saveContact(entry, false, kWavelog), LogbookStore::SaveResult::Saved);
        QVector<LogbookStore::Contact> rows;
        int total = 0;
        QVERIFY(later.page({}, 0, 5, rows, total));
        QCOMPARE(total, 202);
        LogbookStore::PendingUpload pending;
        QVERIFY(later.nextUpload(kWavelog, pending, 205));
        QCOMPARE(pending.count, 5);
        QVERIFY(pending.adif.contains("K1QRZ"));
        Raw raw(path);
        QCOMPARE(raw.one("SELECT uid FROM contacts WHERE callsign='K1QRZ'").toString(),
                 LogbookSchema::identityFor(pending.adif.toUtf8()).toString(QUuid::WithoutBraces));
        QCOMPARE(raw.one("SELECT count(*) FROM contacts WHERE uid IS NULL OR mode_group IS NULL").toInt(), 0);
    }

    void upgradeKeepsEverything()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        const auto before = records(path);
        const auto ids = numbers(path);
        QCOMPARE(before.size(), 200);
        Raw raw(path);
        const auto result = LogbookSchema::upgrade(raw.db, path);
        QVERIFY2(result.ok, qPrintable(result.reason));
        QVERIFY(!result.readOnly);
        QCOMPARE(raw.one("PRAGMA user_version").toInt(), 2);
        QCOMPARE(records(path), before);
        QCOMPARE(numbers(path), ids);
        QCOMPARE(raw.one("PRAGMA integrity_check").toString(), "ok");
        QCOMPARE(raw.column("SELECT contact_id FROM wavelog_pending ORDER BY contact_id"), QVariantList({7, 42, 205}));
        QVERIFY(raw.one("SELECT sql FROM sqlite_master WHERE name='wavelog_pending'").toString()
                    .contains("REFERENCES contacts(id)"));
        QCOMPARE(raw.one("SELECT count(*) FROM service_queue").toInt(), 0);
        QCOMPARE(raw.one("SELECT value FROM meta WHERE key='book'").toString(), kBook);
        QCOMPARE(raw.one("SELECT value FROM meta WHERE key='head_seq'").toString(), "0");
        QCOMPARE(raw.one("SELECT count(*) FROM contacts WHERE deleted_at IS NOT NULL OR rev<>1").toInt(), 0);
        QCOMPARE(raw.one("SELECT country FROM contacts WHERE callsign LIKE 'IT9%' LIMIT 1").toString(), "Italy");
        QCOMPARE(raw.one("SELECT count(*) FROM contacts WHERE lotw_rcvd='Y'").toInt(), 35);

        // The dated copy is the old log, whole.
        QCOMPARE(copies(dir.path()).size(), 1);
        QCOMPARE(QFileInfo(result.copyPath).fileName(), copies(dir.path()).first());
        QVERIFY(QRegularExpression("^station-logbook-before-upgrade-\\d{8}-\\d{6}\\.sqlite$")
                    .match(copies(dir.path()).first()).hasMatch());
        QCOMPARE(records(result.copyPath), before);
        QCOMPARE(numbers(result.copyPath), ids);
        QCOMPARE(Raw(result.copyPath).one("PRAGMA user_version").toInt(), 1);
        QCOMPARE(Raw(result.copyPath).one("SELECT count(*) FROM wavelog_pending").toInt(), 3);

        // Upgrading again does nothing.
        QVERIFY(LogbookSchema::upgrade(raw.db, path).ok);
        QCOMPARE(copies(dir.path()).size(), 1);
    }

    // The stored text is never respelled, even where this version would write
    // it differently, and an unreadable record is carried over as it is.
    void unusualRecordsKeepTheirBytes()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        const QByteArray odd("<call:5>K9QRZ<qso_date:8>20240229<time_on:4>2359<name:3>J\xfcr<eor>");
        const QByteArray unreadable("nothing here is ADIF\0\xff", 22);
        Raw raw(path);
        QVERIFY(raw.run("INSERT INTO contacts(callsign,utc,band,mode,adif) VALUES('K9QRZ',1,'20m','CW',?)", {odd}));
        QVERIFY(raw.run("INSERT INTO contacts(callsign,utc,band,mode,adif) VALUES('K8QRZ',2,'40m','CW',?)", {unreadable}));
        const auto result = LogbookSchema::upgrade(raw.db, path);
        QVERIFY2(result.ok, qPrintable(result.reason));
        QCOMPARE(raw.one("SELECT adif FROM contacts WHERE callsign='K9QRZ'").toByteArray(), odd);
        QCOMPARE(raw.one("SELECT adif FROM contacts WHERE callsign='K8QRZ'").toByteArray(), unreadable);
        QCOMPARE(raw.one("SELECT band||mode_group||utc FROM contacts WHERE callsign='K8QRZ'").toString(), "40mCW2");
        QCOMPARE(raw.one("SELECT count(*) FROM contacts").toInt(), 202);
    }

    void deviceCopyKeepsWhatIsWaitingAndAgreesWithTheCore()
    {
        QTemporaryDir dir;
        const QString core = dir.filePath("station-logbook.sqlite");
        const QString device = dir.filePath("logbook-replicas/device.sqlite");
        QVERIFY(makeVersion1(core));
        QVERIFY(makeVersion1(device, true));
        LogbookStore coreStore, deviceStore;
        QVERIFY(coreStore.open(core));
        QVERIFY(deviceStore.open(device));
        QCOMPARE(copies(dir.filePath("logbook-replicas")).size(), 1);
        const QString identities = "SELECT hex(adif)||uid FROM contacts ORDER BY adif";
        const auto onCore = Raw(core).column(identities);
        QCOMPARE(onCore.size(), 200);
        QCOMPARE(Raw(device).column(identities), onCore);
        QCOMPARE(Raw(core).one("SELECT count(DISTINCT uid) FROM contacts").toInt(), 200);
        QCOMPARE(Raw(device).one("SELECT value FROM meta WHERE key='book'").toString(), kBook);
        QCOMPARE(Raw(device).column("SELECT contact_id*10+live FROM pending_core ORDER BY 1"),
                 QVariantList({1991, 2050}));
        QJsonObject packet, reply;
        int added = 0;
        QVERIFY(deviceStore.request(packet));
        QCOMPARE(packet.value("book").toString(), kBook);
        QCOMPARE(packet.value("after").toString(), "150");
        QCOMPARE(packet.value("rows").toArray().size(), 2);
        QVERIFY2(coreStore.exchange(packet, reply, kWavelog), qPrintable(coreStore.error()));
        QCOMPARE(reply.value("added").toInt(), 0);
        QVERIFY2(deviceStore.acknowledge(packet, reply, added), qPrintable(deviceStore.error()));
        QCOMPARE(added, 0);
        QCOMPARE(Raw(core).one("SELECT count(*) FROM wavelog_pending").toInt(), 3);

        // A contact logged on the device has the same identity on the Core.
        LogEntry entry;
        entry.call = "K3QRZ";
        entry.timeOn = QDateTime(QDate(2026, 12, 22), QTime(4, 5, 6), QTimeZone::utc());
        QCOMPARE(deviceStore.saveContact(entry), LogbookStore::SaveResult::Saved);
        QVERIFY(deviceStore.request(packet));
        QVERIFY(coreStore.exchange(packet, reply, kWavelog));
        const QString uid = "SELECT uid FROM contacts WHERE callsign='K3QRZ'";
        QVERIFY(!Raw(core).one(uid).toString().isEmpty());
        QCOMPARE(Raw(core).one(uid), Raw(device).one(uid));
    }

    void identities()
    {
        QFile file(QStringLiteral(NEREUS_TEST_DATA_DIR "/logbook/identity-cases.json"));
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto cases = QJsonDocument::fromJson(file.readAll()).object().value("cases").toArray();
        QCOMPARE(cases.size(), 10);
        for (const auto& item : cases) {
            const auto row = item.toObject();
            QCOMPARE(LogbookSchema::identityFor(row.value("adif").toString().toUtf8()).toString(QUuid::WithoutBraces),
                     row.value("uid").toString());
        }
    }

    void copyNeverReplacesAnother()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        // Take every name the next minute could want.
        const QDateTime now = QDateTime::currentDateTimeUtc();
        for (int i = -1; i < 60; ++i) {
            QFile taken(dir.filePath("station-logbook-before-upgrade-"
                                     + now.addSecs(i).toString("yyyyMMdd-hhmmss") + ".sqlite"));
            QVERIFY(taken.open(QIODevice::WriteOnly));
            taken.write("earlier copy");
        }
        Raw raw(path);
        const auto result = LogbookSchema::upgrade(raw.db, path);
        QVERIFY2(result.ok, qPrintable(result.reason));
        QVERIFY(result.copyPath.endsWith("-2.sqlite"));
        QCOMPARE(records(result.copyPath).size(), 200);
        for (const QString& name : copies(dir.path())) {
            if (dir.filePath(name) == result.copyPath) { continue; }
            QFile earlier(dir.filePath(name));
            QVERIFY(earlier.open(QIODevice::ReadOnly));
            QCOMPARE(earlier.readAll(), "earlier copy");
        }
    }

    void room()
    {
        constexpr qint64 kFifty = 50LL * 1024 * 1024;
        QVERIFY(LogbookSchema::hasRoom(1000, 2000 + kFifty));
        QVERIFY(!LogbookSchema::hasRoom(1000, 1999 + kFifty));
    }

    void damagedLogIsNotUpgraded()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        {
            // One callsign spelled differently in the table and its index.
            QFile file(path);
            QVERIFY(file.open(QIODevice::ReadWrite));
            const qsizetype at = file.readAll().lastIndexOf("K4QSH");
            QVERIFY(at > 0);
            QVERIFY(file.seek(at));
            QCOMPARE(file.write("K4QSZ"), 5);
        }
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(store.readAndAddOnly());
        QVERIFY2(store.upgradeNotice().contains("damaged"), qPrintable(store.upgradeNotice()));
        QCOMPARE(Raw(path).one("PRAGMA user_version").toInt(), 1);
        QCOMPARE(records(path).size(), 200);
        QCOMPARE(copies(dir.path()), QStringList());
    }

    void newerLogIsRefused()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        QVERIFY(Raw(path).run("PRAGMA user_version=3"));
        LogbookStore store;
        QVERIFY(!store.open(path));
        QCOMPARE(store.error(), "This logbook was made by a newer version.");
        Raw raw(path);
        const auto result = LogbookSchema::upgrade(raw.db, path);
        QVERIFY(!result.ok);
        QVERIFY(!result.readOnly);
        QCOMPARE(result.reason, "This logbook was made by a newer version.");
        QCOMPARE(copies(dir.path()), QStringList());
        QCOMPARE(records(path).size(), 200);
    }

    // The window, the panel and the sync each open the log as the program starts.
    void openedByTwoAtOnceUpgradesOnce()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        std::atomic<int> good{0};
        const auto openIt = [&] {
            LogbookStore store;
            good += store.open(path) && !store.readAndAddOnly();
        };
        std::thread first(openIt);
        std::thread second(openIt);
        first.join();
        second.join();
        QCOMPARE(good.load(), 2);
        QCOMPARE(copies(dir.path()).size(), 1);
        QCOMPARE(records(path).size(), 200);
    }

    void newLogHasEveryTable()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        const QString upgraded = dir.filePath("old/station-logbook.sqlite");
        QVERIFY(makeVersion1(upgraded));
        LogbookStore fresh, old;
        QVERIFY2(fresh.open(path), qPrintable(fresh.error()));
        QVERIFY(old.open(upgraded));
        const QString layout = "SELECT name||coalesce(sql,'') FROM sqlite_master WHERE name NOT IN "
                               "('wavelog_pending','sqlite_autoindex_wavelog_pending_1') ORDER BY name";
        // Renaming a table puts quotes round its name.
        const auto plain = [&](const QString& file) {
            QStringList out;
            for (const auto& line : Raw(file).column(layout)) { out << line.toString().remove('"'); }
            return out;
        };
        QCOMPARE(plain(upgraded), plain(path));
        const auto tables = Raw(path).column("SELECT name FROM sqlite_master WHERE type='table'");
        for (const char* name : {"contacts", "changes", "locations", "service_state", "service_queue", "wavelog_links",
                                 "questions", "views", "alerts", "activations", "contest_sessions", "outbox",
                                 "applied_ops", "meta"}) {
            QVERIFY2(tables.contains(QString(name)), name);
        }
        QCOMPARE(Raw(path).one("SELECT length(value) FROM meta WHERE key='book'").toInt(), 32);
        QCOMPARE(copies(dir.path()), QStringList());
    }
};

QTEST_GUILESS_MAIN(TestLogbookSchema)
#include "tst_logbook_schema.moc"
