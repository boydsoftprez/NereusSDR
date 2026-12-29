// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the station logbook upgrade.
#include "core/AdifLog.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/ServiceQueue.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtEndian>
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

QByteArray bytesOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool writeBytes(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

quint32 number(const QByteArray& bytes, qsizetype at) { return qFromBigEndian<quint32>(bytes.constData() + at); }
void setNumber(QByteArray& bytes, qsizetype at, quint32 value) { qToBigEndian(value, bytes.data() + at); }

// A page of the table that holds contacts, counted from 1.
quint32 contactsPage(const QByteArray& bytes)
{
    const quint32 size = qFromBigEndian<quint16>(bytes.constData() + 16);
    for (quint32 page = 2; page <= bytes.size() / size; ++page) {
        const QByteArray data = bytes.mid((page - 1) * size, size);
        if (data.at(0) == 0x0d && data.count("<CALL:") > 3) { return page; }
    }
    return 0;
}

// The list of free pages names a page that holds contacts, so SQLite would
// write the next contacts over old ones and report success.
bool damageFreeList(const QString& path)
{
    {
        Raw raw(path);
        if (!raw.run("CREATE TABLE spare(a)") || !raw.run("DROP TABLE spare")) { return false; }
    }
    QByteArray bytes = bytesOf(path);
    const quint32 size = qFromBigEndian<quint16>(bytes.constData() + 16);
    const quint32 trunk = number(bytes, 32);
    const quint32 victim = contactsPage(bytes);
    if (trunk == 0 || victim == 0) { return false; }
    setNumber(bytes, (trunk - 1) * size + 4, 1);
    setNumber(bytes, (trunk - 1) * size + 8, victim);
    setNumber(bytes, 36, 2);
    return writeBytes(path, bytes);
}

LogEntry newContact(const QString& call)
{
    LogEntry entry;
    entry.call = call;
    entry.timeOn = QDateTime(QDate(2026, 12, 22), QTime(1, 2, 3), QTimeZone::utc());
    entry.band = "20m";
    entry.mode = "SSB";
    return entry;
}

QStringList upgradeSteps()
{
    return {"space check", "copy", "table creation", "contact copy", "count check", "before commit"};
}

} // namespace

class TestLogbookSchema : public QObject {
    Q_OBJECT
private slots:
    void cleanup()
    {
        LogbookStore::setUpgradeFaultForTest({});
        LogbookStore::setUpgradeClockForTest({});
    }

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
        // They wait in the outbox now, each once.
        QCOMPARE(Raw(device).one("SELECT count(*) FROM pending_core").toInt(), 0);
        QCOMPARE(Raw(device).column("SELECT c.id*10+o.live FROM outbox_contacts o JOIN contacts c ON c.uid=o.uid ORDER BY 1"),
                 QVariantList({1991, 2050}));
        QCOMPARE(Raw(device).column("SELECT json_extract(change_set,'$.source') FROM outbox ORDER BY id"),
                 QVariantList({"operator", "import"}));
        QCOMPARE(deviceStore.waitingForCore(), 2);
        QVERIFY(deviceStore.needsCopy());
        QVERIFY(LogbookStore().open(device));
        QCOMPARE(deviceStore.waitingForCore(), 2);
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
        QCOMPARE(Raw(core).one("SELECT count(*) FROM service_queue").toInt(), 3);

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

    // Contacts missing from a log leave nothing for an integrity check to find.
    void logWithFewerContactsThanAnEarlierCopyIsNotUpgraded()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        const QString copy = dir.filePath("station-logbook-before-upgrade-20261201-010203.sqlite");
        QVERIFY(QFile::copy(path, copy));
        QVERIFY(Raw(path).run("DELETE FROM contacts WHERE id=150"));
        const QByteArray before = bytesOf(path);
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(store.damaged());
        QVERIFY(store.upgradeNotice().contains(QFileInfo(copy).fileName()));
        QCOMPARE(store.saveContact(invented().first()), LogbookStore::SaveResult::Error);
        QCOMPARE(store.error(), store.upgradeNotice());
        QCOMPARE(bytesOf(path), before);
        QCOMPARE(copies(dir.path()).size(), 1);
    }

    // Nothing may be written to a damaged log: SQLite can report success while
    // it writes over older contacts.
    void damagedLogIsNotUpgraded()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        QVERIFY(damageFreeList(path));
        const QByteArray before = bytesOf(path);
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(store.damaged());
        QVERIFY(!store.readAndAddOnly());
        QVERIFY2(store.upgradeNotice().contains("damaged"), qPrintable(store.upgradeNotice()));

        for (int i = 0; i < 40; ++i) {
            QCOMPARE(store.saveContact(newContact(QStringLiteral("K%1QRZ").arg(i)), true, kWavelog),
                     LogbookStore::SaveResult::Error);
            QCOMPARE(store.error(), store.upgradeNotice());
        }
        LogbookStore::ImportResult imported;
        QVERIFY(!store.importContacts({newContact("K1QRZ")}, imported));
        QCOMPARE(store.error(), store.upgradeNotice());
        LogbookStore::PendingUpload pending;
        QVERIFY(!store.nextUpload(kWavelog, pending));
        QVERIFY(!ServiceQueue(store, "wavelog", kWavelog).sent({42}, QDateTime::currentDateTimeUtc()));
        QCOMPARE(store.error(), store.upgradeNotice());
        QJsonObject reply;
        QVERIFY(!store.exchange({{"book", kBook}, {"after", "0"}, {"rows", QJsonArray{}}}, reply, kWavelog));
        QCOMPARE(store.error(), store.upgradeNotice());
        QCOMPARE(bytesOf(path), before);

        QVector<LogbookStore::Contact> rows;
        int total = 0;
        QVERIFY(store.page({}, 0, -1, rows, total));
        QCOMPARE(total, 200);
        QCOMPARE(store.page({}, {}, 0, 10).total, 200);
        QCOMPARE(store.totals().contacts, 200);
        QVERIFY(!store.worked("W1QRA", "20m", "PHONE", QDateTime::currentDateTimeUtc(), {}).dupe);
        QVERIFY(store.openQuestions().isEmpty() && store.locations().isEmpty());
        QVERIFY(!store.saveQuestion({QUuid::createUuid(), QuestionKind::SameContact, {QUuid::createUuid()}, {}, {}, {}}));
        QCOMPARE(store.error(), store.upgradeNotice());
        QVERIFY(!store.saveAlert({{"id", "a"}}));
        QVERIFY(!store.removeAlert("a"));
        QCOMPARE(store.error(), store.upgradeNotice());
        QVERIFY(store.exportAdif(dir.filePath("saved.adi")));
        QCOMPARE(AdifLog::read(dir.filePath("saved.adi")).size(), 200);
        QCOMPARE(bytesOf(path), before);
        QCOMPARE(copies(dir.path()), QStringList());
    }

    void damagedDeviceCopyIsLeftAlone()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("logbook-replicas/device.sqlite");
        QVERIFY(makeVersion1(path, true));
        QVERIFY(damageFreeList(path));
        const QByteArray before = bytesOf(path);
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(store.damaged());
        QCOMPARE(store.saveContact(newContact("K1QRZ")), LogbookStore::SaveResult::Error);
        QJsonObject packet;
        QVERIFY(!store.request(packet)); // Damaged records must not reach the Core.
        int added = 0;
        const QJsonObject reply{{"book", kBook}, {"after", "150"}, {"rows", QJsonArray{}}, {"added", 0}};
        const QJsonObject sent{{"book", kBook}, {"after", "150"},
                               {"rows", QJsonArray{QJsonObject{{"id", "199"}}}}};
        QVERIFY(!store.acknowledge(sent, reply, added));
        QCOMPARE(store.error(), store.upgradeNotice());
        QCOMPARE(bytesOf(path), before);
    }

    // One page of contacts is gone. The rest are still shown and exported.
    void damagedLogIsReadAsFarAsItGoes()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        QByteArray bytes = bytesOf(path);
        const quint32 size = qFromBigEndian<quint16>(bytes.constData() + 16);
        const quint32 page = contactsPage(bytes);
        QVERIFY(page > 0);
        const int lost = bytes.mid((page - 1) * size, size).count("<CALL:");
        bytes.replace((page - 1) * size, size, QByteArray(size, '\0'));
        QVERIFY(writeBytes(path, bytes));
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(store.damaged());
        QVector<LogbookStore::Contact> rows;
        int total = 0;
        QVERIFY(store.page({}, 0, 50, rows, total));
        QVERIFY(lost > 0 && lost < 50);
        QCOMPARE(total, 200 - lost);
        QCOMPARE(rows.size(), 50);
        QVERIFY(rows.first().entry.timeOn > rows.last().entry.timeOn);
        QVERIFY(store.page("IT9", 0, 50, rows, total));
        QVERIFY(total > 0 && total == rows.size());
        LogFilter text;
        text.text = "it9";
        QCOMPARE(store.page(text, {}, 0, -1).total, total);
        QVector<LogbookStore::HistoryRow> history;
        QVERIFY(store.historySince(0, history));
        QCOMPARE(history.size(), 200 - lost);
        QVERIFY(store.exportAdif(dir.filePath("saved.adi")));
        QCOMPARE(AdifLog::read(dir.filePath("saved.adi")).size(), 200 - lost);
        QCOMPARE(bytesOf(path), bytes);
    }

    // The comparison of the new table, and of the copy, with the old log.
    void changedContactStopsTheUpgrade_data()
    {
        QTest::addColumn<int>("step");
        QTest::addColumn<QString>("change");
        const QString byte = "SET adif=CAST(substr(adif,1,9)||'Z'||substr(adif,11) AS BLOB) WHERE id=100";
        QTest::newRow("new table, one missing") << int(LogbookSchema::ContactsCopied)
                                                << "DELETE FROM contacts_new WHERE id=100";
        QTest::newRow("new table, one byte") << int(LogbookSchema::ContactsCopied) << "UPDATE contacts_new " + byte;
        QTest::newRow("new table, one extra") << int(LogbookSchema::ContactsCopied)
            << "INSERT INTO contacts_new(id,uid,rev,callsign,utc,adif) VALUES(900,'x',1,'K1QRZ',1,x'00')";
        QTest::newRow("copy, one missing") << int(LogbookSchema::CopyMade) << "DELETE FROM contacts WHERE id=100";
        QTest::newRow("copy, one byte") << int(LogbookSchema::CopyMade) << "UPDATE contacts " + byte;
    }

    void changedContactStopsTheUpgrade()
    {
        QFETCH(int, step);
        QFETCH(QString, change);
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        const QByteArray before = bytesOf(path);
        bool changed = false;
        {
            Raw raw(path);
            const auto result = LogbookSchema::upgrade(raw.db, path, [&](int at) {
                if (at == step) {
                    if (step == LogbookSchema::CopyMade) {
                        Raw copy(dir.filePath(copies(dir.path()).value(0)));
                        changed = copy.run(change);
                    } else {
                        changed = raw.run(change);
                    }
                }
                return false;
            });
            QVERIFY(changed);
            QVERIFY(!result.ok);
            QVERIFY(result.readOnly);
            QVERIFY(!result.damaged);
        }
        QCOMPARE(bytesOf(path), before);
        QCOMPARE(copies(dir.path()), QStringList());
    }

    void oldLogNotWholeKeepsTheCopy_data()
    {
        QTest::addColumn<QString>("change");
        QTest::newRow("one missing") << "DELETE FROM contacts WHERE id=100";
        QTest::newRow("one byte") << "UPDATE contacts SET adif=CAST(substr(adif,1,9)||'Z'||substr(adif,11) AS BLOB) "
                                     "WHERE id=100";
    }

    void oldLogNotWholeKeepsTheCopy()
    {
        QFETCH(QString, change);
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        const auto before = records(path);
        {
            Raw raw(path);
            const auto result = LogbookSchema::upgrade(raw.db, path, [&](int at) {
                return at == LogbookSchema::BeforeCommit && raw.db.rollback() && raw.run(change);
            });
            QVERIFY(!result.ok);
            QVERIFY(!result.readOnly);
            QVERIFY(result.damaged);
            QVERIFY(QFile::exists(result.copyPath));
            QCOMPARE(records(result.copyPath), before);
            QVERIFY2(result.reason.contains("may be damaged"), qPrintable(result.reason));
            QVERIFY(result.reason.contains(QFileInfo(result.copyPath).fileName()));
            QVERIFY(!result.reason.contains("unchanged"));
        }

        // The same through the store: nothing is saved, now or later.
        QVERIFY(QFile::remove(path));
        QVERIFY(makeVersion1(path));
        qint64 now = 0;
        LogbookStore::setUpgradeClockForTest([&] { return now; });
        LogbookStore::setUpgradeFaultForTest([&](int at) {
            if (at != LogbookSchema::BeforeCommit) { return false; }
            // Ends the upgrade's transaction from outside, as a failing disk would.
            for (const QString& name : QSqlDatabase::connectionNames()) {
                QSqlDatabase db = QSqlDatabase::database(name, false);
                if (db.databaseName() == path) { db.rollback(); }
            }
            return Raw(path).run(change);
        });
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(store.damaged());
        QCOMPARE(store.saveContact(newContact("K1QRZ")), LogbookStore::SaveResult::Error);
        QVERIFY2(store.error().contains("before-upgrade"), qPrintable(store.error()));
        now += 24LL * 3600 * 1000;
        LogbookStore later;
        QVERIFY(later.open(path));
        QVERIFY(later.damaged());
    }

    void upgradedByAnotherProcessMeanwhileIsSuccess()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        const auto before = records(path);
        Raw raw(path);
        const auto result = LogbookSchema::upgrade(raw.db, path, [&](int at) {
            if (at != LogbookSchema::BeforeCommit) { return false; }
            raw.db.rollback();
            Raw other(path);
            LogbookSchema::upgrade(other.db, path);
            return true;
        });
        QVERIFY2(result.ok, qPrintable(result.reason));
        QCOMPARE(raw.one("PRAGMA user_version").toInt(), 2);
        QCOMPARE(records(path), before);
        QCOMPARE(copies(dir.path()).size(), 1);
    }

    void deviceCopyKeepsWhatIsWaitingAfterAFailure()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("logbook-replicas/device.sqlite");
        QVERIFY(makeVersion1(path, true));
        LogbookStore::setUpgradeFaultForTest([](int at) { return at == LogbookSchema::BeforeCommit; });
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(store.readAndAddOnly());
        QCOMPARE(Raw(path).column("SELECT contact_id*10+live FROM pending_core ORDER BY 1"),
                 QVariantList({1991, 2050}));
        QCOMPARE(store.saveContact(newContact("K1QRZ")), LogbookStore::SaveResult::Saved);
        QCOMPARE(Raw(path).one("SELECT count(*) FROM pending_core").toInt(), 3);
        QCOMPARE(Raw(path).one("SELECT book||seq FROM core_cursor").toString(), kBook + "150");
    }

    void failedUpgradeIsTriedAgainAfterTenMinutes()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        qint64 now = 5000;
        int tries = 0;
        LogbookStore::setUpgradeClockForTest([&] { return now; });
        LogbookStore::setUpgradeFaultForTest([&](int at) {
            tries += at == LogbookSchema::SpaceChecked;
            return tries == 1;
        });
        LogbookStore first;
        QVERIFY(first.open(path));
        QVERIFY(first.readAndAddOnly());
        now += 10 * 60 * 1000 - 1;
        {
            LogbookStore early;
            QVERIFY(early.open(path));
            QVERIFY(early.readAndAddOnly());
            QCOMPARE(tries, 1);
        }
        now += 1;
        LogbookStore due;
        QVERIFY(due.open(path));
        QCOMPARE(tries, 2);
        QVERIFY(!due.readAndAddOnly());
        // The one left open stops saying so once it writes to the new layout.
        QCOMPARE(first.saveContact(newContact("K1QRZ")), LogbookStore::SaveResult::Saved);
        QVERIFY(!first.readAndAddOnly());
        QCOMPARE(first.upgradeNotice(), QString());
    }

    void busyLogSaysSo()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        Raw raw(path);
        QVERIFY(raw.run("BEGIN EXCLUSIVE"));
        {
            LogbookStore store;
            QVERIFY(!store.open(path));
            QCOMPARE(store.error(), "The logbook is busy. Try again in a moment.");
        }
        QVERIFY(raw.db.rollback());
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(!store.readAndAddOnly());
    }

    void unfinishedCopyFromACrashIsRemoved()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("station-logbook.sqlite");
        QVERIFY(makeVersion1(path));
        const QString id = ".0b0a6c1e-52a3-4a4e-9d0b-6a1f6d8f2c11.partial";
        const QStringList ours{"station-logbook.sqlite" + id, "station-logbook.sqlite" + id + "-journal"};
        const QStringList others{"other.sqlite" + id, "station-logbook.sqlite.mine.partial",
                                 "station-logbook.sqlite.partial"};
        for (const QString& name : ours + others) { QVERIFY(writeBytes(dir.filePath(name), "x")); }
        LogbookStore store;
        QVERIFY(store.open(path));
        QVERIFY(!store.readAndAddOnly());
        for (const QString& name : ours) { QVERIFY2(!QFile::exists(dir.filePath(name)), qPrintable(name)); }
        for (const QString& name : others) { QVERIFY2(QFile::exists(dir.filePath(name)), qPrintable(name)); }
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
        // Every table with its columns, and every index.
        QStringList tables;
        for (const auto& line : Raw(path).column("SELECT m.name||': '||(SELECT group_concat(name,' ') FROM pragma_table_info(m.name)) "
                                                 "FROM sqlite_master m WHERE type='table' ORDER BY m.name")) { tables << line.toString(); }
        QCOMPARE(tables, (QStringList{
            "activations: id rev body",
            "alerts: id rev body",
            "applied_ops: op_id seq",
            "changes: seq uid rev kind fields at device source group_id op_id undoes title device_id made_at offline",
            "checks_fine: uid rule rev",
            "contacts: id uid rev deleted_at callsign utc band freq_hz mode mode_group country entity_prefix continent state cq_zone "
                "itu_zone grid location_id my_park park my_summit summit contest_id qsl_rcvd lotw_rcvd eqsl_rcvd qrz_rcvd confirmed "
                "search_text adif",
            "contest_sessions: id rev body",
            "locations: id rev name callsign grid watts antenna park summit",
            "meta: key value",
            "outbox: id op_id group_id change_set queued_at offline confirmed",
            "outbox_base: uid rev deleted_at adif",
            "outbox_contacts: id outbox_id uid live adif",
            "questions: id kind contacts details asked_at answer answered_at answer_group undone_answer",
            "service_leases: id service name until contacts settled",
            "service_lent: service uid lease rev",
            "service_places: service place name",
            "service_queue: id service destination uid action attempts last_refusal tried",
            "service_sent: service uid at rev number",
            "service_state: service destination last_success next_attempt attempts last_problem resume",
            "unmatched_confirmations: id service key callsign utc several hidden adif seq",
            "views: id rev body",
            "wavelog_links: destination contact_number uid reported was"}));
        QStringList indexes;
        for (const auto& line : Raw(path).column("SELECT name FROM sqlite_master WHERE type='index' AND sql IS NOT NULL ORDER BY name")) {
            indexes << line.toString();
        }
        QCOMPARE(indexes, (QStringList{
            "changes_group", "changes_op", "changes_uid", "changes_undoes", "contacts_adif", "contacts_band", "contacts_call",
            "contacts_confirmed", "contacts_contest_id", "contacts_continent", "contacts_country", "contacts_cq_zone",
            "contacts_deleted_at", "contacts_eqsl_rcvd", "contacts_grid", "contacts_itu_zone", "contacts_location_id",
            "contacts_lotw_rcvd", "contacts_mode_group", "contacts_my_park", "contacts_my_summit", "contacts_park",
            "contacts_qrz_rcvd", "contacts_qsl_rcvd", "contacts_state", "contacts_summit", "contacts_time", "contacts_worked",
            "outbox_contacts_uid", "questions_contact", "service_lent_lease", "service_queue_uid", "wavelog_links_uid"}));
        QCOMPARE(Raw(path).one("PRAGMA user_version").toInt(), 2);
        QCOMPARE(Raw(path).one("SELECT length(value) FROM meta WHERE key='book'").toInt(), 32);
        QCOMPARE(copies(dir.path()), QStringList());
    }
};

QTEST_GUILESS_MAIN(TestLogbookSchema)
#include "tst_logbook_schema.moc"
