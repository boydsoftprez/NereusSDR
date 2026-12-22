// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook database layout.
#include "LogbookSchema.h"
#include "ContactFields.h"
#include "core/AdifLog.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QSqlError>
#include <QSqlQuery>
#include <QStorageInfo>
#include <QThread>
#include <QTimeZone>

namespace NereusSDR::LogbookSchema {
namespace {

Q_LOGGING_CATEGORY(lcLogbook, "nereus.logbook")

constexpr QUuid kIdentityNamespace(0x7a0c3a0e, 0x6f0b, 0x5d1c, 0x9b, 0x1e, 0x4e, 0x65, 0x72, 0x65, 0x75, 0x73);
constexpr qint64 kSpareBytes = 50LL * 1024 * 1024;
constexpr int kBatch = 64;
constexpr int kBusyMs = 250;
constexpr int kUpgradeBusyMs = 10000;
constexpr auto kNewerVersion = "This logbook was made by a newer version.";
constexpr auto kFailed = "The logbook could not be upgraded. Your log is unchanged.";

bool run(QSqlDatabase& db, const QString& sql, const QVariantList& values = {})
{
    QSqlQuery query(db);
    bool ok = query.prepare(sql);
    for (const QVariant& value : values) { query.addBindValue(value); }
    ok = ok && query.exec();
    if (!ok) { qCWarning(lcLogbook) << "logbook database:" << query.lastError().text(); }
    return ok;
}

// The first value of the first row. Invalid when there is none.
QVariant one(QSqlDatabase& db, const QString& sql)
{
    QSqlQuery query(db);
    if (!query.exec(sql)) {
        qCWarning(lcLogbook) << "logbook database:" << query.lastError().text();
        return {};
    }
    return query.next() ? query.value(0) : QVariant();
}

bool hasTable(QSqlDatabase& db, const QString& name)
{
    return one(db, "SELECT count(*) FROM sqlite_master WHERE type='table' AND name='" + name + "'").toInt() == 1;
}

bool isSound(QSqlDatabase& db)
{
    return one(db, "PRAGMA integrity_check(1)").toString() == "ok";
}

// Same number of contacts, and every one of `from` in `to` under the same row
// number with the same bytes.
bool sameContacts(QSqlDatabase& db, const QString& from, const QString& to)
{
    const QVariant before = one(db, "SELECT count(*) FROM " + from);
    const QVariant after = one(db, "SELECT count(*) FROM " + to);
    const QVariant missing = one(db, "SELECT count(*) FROM " + from + " a LEFT JOIN " + to
                                         + " b ON b.id=a.id AND b.adif=a.adif WHERE b.id IS NULL");
    return before.isValid() && before == after && missing.isValid() && missing.toLongLong() == 0;
}

// A second connection, closed and forgotten when it goes out of scope.
class Connection {
public:
    explicit Connection(const QString& path) : m_name(QUuid::createUuid().toString())
    {
        db = QSqlDatabase::addDatabase("QSQLITE", m_name);
        db.setDatabaseName(path);
        db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=%1").arg(kUpgradeBusyMs));
        if (!db.open()) { qCWarning(lcLogbook) << "logbook database:" << db.lastError().text(); }
    }
    ~Connection()
    {
        db = {};
        QSqlDatabase::removeDatabase(m_name);
    }
    Q_DISABLE_COPY_MOVE(Connection)
    QSqlDatabase db;

private:
    QString m_name;
};

// Gives a finished copy its dated name. QFile::rename refuses a name in use,
// so no earlier copy can be replaced.
QString nameCopy(const QString& partial, const QString& path)
{
    const QFileInfo info(path);
    const QString stem = info.absoluteDir().filePath(
        info.completeBaseName() + "-before-upgrade-"
        + QDateTime::currentDateTimeUtc().toString(QStringLiteral("yyyyMMdd-HHmmss")));
    for (int i = 1; i < 1000; ++i) {
        const QString name = stem + (i == 1 ? QString() : QStringLiteral("-%1").arg(i)) + ".sqlite";
        if (!QFileInfo::exists(name) && QFile::rename(partial, name)) { return name; }
        if (!QFileInfo::exists(name)) { break; }
    }
    qCWarning(lcLogbook) << "the copy of the logbook could not be named";
    return {};
}

// The caller holds the write lock, so the file cannot change between this
// copy and the upgrade. SQLite writes the copy itself; the file is never
// opened any other way here, because closing it would drop SQLite's locks.
bool makeCopy(const QString& path, const QString& copyPath)
{
    {
        Connection original(path);
        if (!run(original.db, "VACUUM INTO ?", {copyPath})) { return false; }
    }
    // As private as the log itself.
    if (!QFile::setPermissions(copyPath, QFileInfo(path).permissions())) { return false; }
    Connection copy(copyPath);
    if (!run(copy.db, "ATTACH DATABASE ? AS old", {path})) { return false; }
    const bool same = sameContacts(copy.db, "old.contacts", "main.contacts") && version(copy.db) == 1;
    // VACUUM INTO does not wait for the disk. Writing the version number again
    // at full safety makes SQLite flush the whole file.
    return run(copy.db, "DETACH DATABASE old") && same && isSound(copy.db)
        && run(copy.db, "PRAGMA fullfsync=ON") && run(copy.db, "PRAGMA synchronous=FULL")
        && run(copy.db, "PRAGMA user_version=1");
}

QString contactsTable(const QString& name)
{
    // `id` is the row number version 1 messages and waiting uploads refer to,
    // so the upgrade keeps it. Times are UTC seconds. A coded value that is
    // not known is NULL.
    return "CREATE TABLE " + name + " (id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, rev INTEGER NOT NULL,"
        "deleted_at INTEGER, callsign TEXT NOT NULL, utc INTEGER NOT NULL, band TEXT, freq_hz INTEGER, mode TEXT,"
        "mode_group TEXT, country TEXT, entity_prefix TEXT, continent TEXT, state TEXT, cq_zone INTEGER,"
        "itu_zone INTEGER, grid TEXT, location_id TEXT, my_park TEXT, park TEXT, my_summit TEXT, summit TEXT,"
        "contest_id TEXT, qsl_rcvd TEXT, lotw_rcvd TEXT, eqsl_rcvd TEXT, qrz_rcvd TEXT, adif BLOB NOT NULL)";
}

bool createOtherTables(QSqlDatabase& db)
{
    static const char* const kTables[] = {
        // `fields` is JSON: each changed ADIF field with its value before and after.
        "CREATE TABLE changes (seq INTEGER PRIMARY KEY, uid TEXT NOT NULL, rev INTEGER NOT NULL, kind TEXT NOT NULL,"
        "fields TEXT NOT NULL, at INTEGER NOT NULL, device TEXT, source TEXT NOT NULL, group_id TEXT, op_id TEXT,"
        "undoes TEXT, title TEXT)",
        "CREATE INDEX changes_uid ON changes(uid,seq)",
        "CREATE INDEX changes_group ON changes(group_id,seq)",
        "CREATE INDEX changes_op ON changes(op_id)",
        "CREATE INDEX changes_undoes ON changes(undoes)",
        "CREATE TABLE applied_ops (op_id TEXT PRIMARY KEY, seq INTEGER NOT NULL)",
        "CREATE TABLE meta (key TEXT PRIMARY KEY, value TEXT NOT NULL)",
        "CREATE TABLE locations (id TEXT PRIMARY KEY, rev INTEGER NOT NULL DEFAULT 1, name TEXT NOT NULL,"
        "callsign TEXT, grid TEXT, watts REAL, antenna TEXT, park TEXT, summit TEXT)",
        "CREATE TABLE service_state (service TEXT NOT NULL, destination TEXT NOT NULL, last_success INTEGER,"
        "next_attempt INTEGER, attempts INTEGER NOT NULL DEFAULT 0, last_problem TEXT, resume TEXT,"
        "PRIMARY KEY(service,destination))",
        "CREATE TABLE service_queue (id INTEGER PRIMARY KEY, service TEXT NOT NULL, destination TEXT NOT NULL,"
        "uid TEXT NOT NULL, action TEXT NOT NULL, attempts INTEGER NOT NULL DEFAULT 0, last_refusal TEXT,"
        "UNIQUE(service,destination,uid))",
        "CREATE TABLE wavelog_links (destination TEXT NOT NULL, contact_number INTEGER NOT NULL, uid TEXT NOT NULL,"
        "reported TEXT NOT NULL, PRIMARY KEY(destination,contact_number), UNIQUE(destination,uid))",
        "CREATE TABLE questions (id TEXT PRIMARY KEY, kind TEXT NOT NULL, contacts TEXT NOT NULL,"
        "details TEXT NOT NULL, asked_at INTEGER NOT NULL, answer TEXT, answered_at INTEGER)",
        "CREATE TABLE views (id TEXT PRIMARY KEY, rev INTEGER NOT NULL DEFAULT 1, body TEXT NOT NULL)",
        "CREATE TABLE alerts (id TEXT PRIMARY KEY, rev INTEGER NOT NULL DEFAULT 1, body TEXT NOT NULL)",
        "CREATE TABLE activations (id TEXT PRIMARY KEY, rev INTEGER NOT NULL DEFAULT 1, body TEXT NOT NULL)",
        "CREATE TABLE contest_sessions (id TEXT PRIMARY KEY, rev INTEGER NOT NULL DEFAULT 1, body TEXT NOT NULL)",
        "CREATE TABLE outbox (id INTEGER PRIMARY KEY, op_id TEXT NOT NULL UNIQUE, change_set TEXT NOT NULL,"
        "queued_at INTEGER NOT NULL)",
    };
    for (const char* sql : kTables) {
        if (!run(db, QString::fromLatin1(sql))) { return false; }
    }
    return true;
}

bool createContactIndexes(QSqlDatabase& db)
{
    if (!run(db, "CREATE INDEX contacts_time ON contacts(utc DESC,id DESC)")
        || !run(db, "CREATE INDEX contacts_call ON contacts(callsign,utc)")
        || !run(db, "CREATE INDEX contacts_adif ON contacts(adif)")) {
        return false;
    }
    for (const char* column : {"deleted_at", "band", "mode_group", "country", "continent", "state", "cq_zone",
                               "itu_zone", "grid", "location_id", "my_park", "park", "my_summit", "summit",
                               "contest_id", "qsl_rcvd", "lotw_rcvd", "eqsl_rcvd", "qrz_rcvd"}) {
        if (!run(db, QStringLiteral("CREATE INDEX contacts_%1 ON contacts(%1,utc)").arg(QLatin1StringView(column)))) {
            return false;
        }
    }
    return true;
}

bool writeMeta(QSqlDatabase& db, const QString& book)
{
    // An empty QString would be stored as NULL.
    return run(db, "INSERT INTO meta VALUES('book',?)", {book.isEmpty() ? QStringLiteral("") : book})
        && run(db, "INSERT INTO meta VALUES('head_seq','0')");
}

QString newBook(QSqlDatabase& db)
{
    return one(db, "SELECT lower(hex(randomblob(16)))").toString();
}

bool copyContacts(QSqlDatabase& db)
{
    QSqlQuery read(db);
    read.setForwardOnly(true);
    QString names;
    QString marks;
    for (const auto& column : searchColumns({})) {
        names += "," + column.first;
        marks += ",?";
    }
    QSqlQuery write(db);
    // The record goes from table to table inside SQLite and is never respelled.
    if (!write.prepare("INSERT INTO contacts_new(id,uid,rev" + names + ",adif) SELECT id,?,1" + marks
                       + ",adif FROM contacts WHERE id=?")
        || !read.exec("SELECT id,callsign,utc,band,mode,adif FROM contacts ORDER BY id")) {
        qCWarning(lcLogbook) << "logbook upgrade:" << write.lastError().text() << read.lastError().text();
        return false;
    }
    int done = 0;
    while (read.next()) {
        const QByteArray adif = read.value(5).toByteArray();
        const auto parsed = AdifLog::parse(adif);
        LogEntry entry;
        if (parsed.size() == 1) { entry = parsed.first(); }
        // What the old columns say stands in for a record that cannot be read.
        if (!entry.isValid()) {
            entry.call = read.value(1).toString();
            entry.band = read.value(3).toString();
            entry.mode = read.value(4).toString();
        }
        if (!entry.timeOn.isValid()) {
            entry.timeOn = QDateTime::fromSecsSinceEpoch(read.value(2).toLongLong(), QTimeZone::utc());
        }
        int at = 0;
        write.bindValue(at++, identityFor(adif).toString(QUuid::WithoutBraces));
        for (const auto& column : searchColumns(entry)) { write.bindValue(at++, column.second); }
        write.bindValue(at++, read.value(0));
        if (!write.exec()) {
            qCWarning(lcLogbook) << "logbook upgrade:" << write.lastError().text();
            return false;
        }
        if (++done % kBatch == 0) { QThread::yieldCurrentThread(); }
    }
    return !read.lastError().isValid();
}

// The new table takes the old one's name. Tables that refer to `contacts`
// refer to it by name, and the row numbers are the same.
bool replaceContacts(QSqlDatabase& db)
{
    QString book;
    if (hasTable(db, "core_cursor")) {
        book = one(db, "SELECT book FROM core_cursor WHERE singleton=1").toString();
    } else {
        if (hasTable(db, "book_identity")) {
            book = one(db, "SELECT book FROM book_identity WHERE singleton=1").toString();
        }
        if (book.isEmpty()) { book = newBook(db); }
        if (book.isEmpty()) { return false; }
    }
    return run(db, "DROP TABLE contacts") && run(db, "ALTER TABLE contacts_new RENAME TO contacts")
        && createContactIndexes(db) && writeMeta(db, book) && run(db, "DROP TABLE IF EXISTS book_identity")
        && run(db, QStringLiteral("PRAGMA user_version=%1").arg(kVersion));
}

} // namespace

QUuid identityFor(const QByteArray& storedAdif)
{
    return QUuid::createUuidV5(kIdentityNamespace, storedAdif);
}

bool hasRoom(qint64 fileBytes, qint64 freeBytes)
{
    return freeBytes >= 2 * fileBytes + kSpareBytes;
}

int version(QSqlDatabase& db)
{
    const QVariant value = one(db, "PRAGMA user_version");
    return value.isValid() ? value.toInt() : -1;
}

QVector<QPair<QString, QVariant>> searchColumns(const LogEntry& entry)
{
    const ContactFields::Derived derived = ContactFields::derive(entry);
    const LogContact contact{0, {}, 0, {}, entry};
    const auto text = [](const QString& value) { return value.isEmpty() ? QVariant() : QVariant(value); };
    const auto zone = [](int value) { return value > 0 ? QVariant(value) : QVariant(); };
    const auto coded = [&](const char* name) {
        return ContactFields::normalized(QString::fromLatin1(name), contact.field(QString::fromLatin1(name))).toUpper();
    };
    QString band = ContactFields::normalized(QStringLiteral("BAND"), entry.band);
    if (band.isEmpty()) { band = ContactFields::bandOf(entry.freqMHz); }
    const QString park = entry.potaRef.trimmed().isEmpty() ? coded("POTA_REF") : entry.potaRef.trimmed().toUpper();
    const QString myPark = entry.myPotaRef.trimmed().isEmpty() ? coded("MY_POTA_REF")
                                                               : entry.myPotaRef.trimmed().toUpper();
    // QRZ's own export marks a contact both stations have logged with C.
    const bool qrz = coded("APP_QRZLOG_STATUS") == "C";
    return {
        {"callsign", entry.call.trimmed().toUpper()},
        {"utc", entry.timeOn.isValid() ? entry.timeOn.toSecsSinceEpoch() : 0},
        {"band", text(band)},
        {"freq_hz", entry.freqMHz > 0.0 ? QVariant(qRound64(entry.freqMHz * 1e6)) : QVariant()},
        {"mode", text(entry.mode.trimmed().toUpper())},
        {"mode_group", text(ContactFields::modeGroup(entry.mode, entry.submode))},
        {"country", text(derived.country)},
        {"entity_prefix", text(derived.entityPrefix)},
        {"continent", text(derived.continent)},
        {"state", text(derived.state)},
        {"cq_zone", zone(derived.cqZone)},
        {"itu_zone", zone(derived.ituZone)},
        {"grid", text(derived.grid)},
        {"my_park", text(myPark)},
        {"park", text(park)},
        {"my_summit", text(coded("MY_SOTA_REF"))},
        {"summit", text(coded("SOTA_REF"))},
        {"contest_id", text(coded("CONTEST_ID"))},
        {"qsl_rcvd", text(coded("QSL_RCVD"))},
        {"lotw_rcvd", text(coded("LOTW_QSL_RCVD"))},
        {"eqsl_rcvd", text(coded("EQSL_QSL_RCVD"))},
        {"qrz_rcvd", qrz ? QVariant("Y") : QVariant()},
    };
}

bool create(QSqlDatabase& db, bool deviceCopy, QString* reason)
{
    const QString book = deviceCopy ? QString() : newBook(db);
    const bool ok = (deviceCopy || !book.isEmpty()) && run(db, contactsTable("contacts")) && createOtherTables(db)
        && createContactIndexes(db) && writeMeta(db, book)
        && run(db, QStringLiteral("PRAGMA user_version=%1").arg(kVersion));
    if (!ok && reason) { *reason = QStringLiteral("A new logbook could not be made."); }
    return ok;
}

UpgradeResult upgrade(QSqlDatabase& db, const QString& path, const std::function<bool(int step)>& faultForTest)
{
    const auto faulted = [&](UpgradeStep step) { return faultForTest && faultForTest(step); };
    const auto refuse = [](const QString& reason) {
        qCWarning(lcLogbook) << reason;
        return UpgradeResult{false, true, reason, {}};
    };
    const int found = version(db);
    if (found == kVersion) { return {true, false, {}, {}}; }
    if (found > kVersion) { return {false, false, QString::fromLatin1(kNewerVersion), {}}; }
    if (found != 1) { return {false, false, QStringLiteral("The logbook could not be read."), {}}; }

    // Negative when the system cannot say. The copy then finds out.
    const qint64 freeBytes = QStorageInfo(QFileInfo(path).absolutePath()).bytesAvailable();
    if (freeBytes >= 0 && !hasRoom(QFileInfo(path).size(), freeBytes)) {
        return refuse(QStringLiteral("The logbook could not be upgraded because there is not enough free space. "
                                     "Your log is unchanged."));
    }
    if (faulted(SpaceChecked)) { return refuse(QString::fromLatin1(kFailed)); }

    // Another window may be upgrading the same file, which is worth waiting for.
    run(db, QStringLiteral("PRAGMA busy_timeout=%1").arg(kUpgradeBusyMs));
    run(db, "PRAGMA foreign_keys=OFF"); // Replacing a table others refer to.
    const auto restoreTimeout = qScopeGuard([&db] { run(db, QStringLiteral("PRAGMA busy_timeout=%1").arg(kBusyMs)); });
    if (!run(db, "BEGIN IMMEDIATE")) { return refuse(QString::fromLatin1(kFailed)); }
    if (version(db) != 1) {
        const int now = version(db);
        db.rollback();
        if (now == kVersion) { return {true, false, {}, {}}; }
        return {false, false, QString::fromLatin1(kNewerVersion), {}};
    }
    if (!isSound(db)) {
        db.rollback();
        return refuse(QStringLiteral("The logbook could not be upgraded because the file is damaged. "
                                     "Nothing was changed."));
    }

    const QVariant before = one(db, "SELECT count(*) FROM contacts");
    // Under a name of its own until it is whole and checked.
    const QString partial = path + "." + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".partial";
    const QString copyPath = makeCopy(path, partial) ? nameCopy(partial, path) : QString();
    if (copyPath.isEmpty()) { QFile::remove(partial); }
    const bool ok = !copyPath.isEmpty() && !faulted(CopyMade)
        && run(db, contactsTable("contacts_new")) && createOtherTables(db) && !faulted(TablesCreated)
        && copyContacts(db) && !faulted(ContactsCopied)
        && sameContacts(db, "contacts", "contacts_new") && !faulted(CountsChecked)
        && replaceContacts(db) && !faulted(BeforeCommit);
    if (ok && db.commit()) {
        qCInfo(lcLogbook) << "logbook upgraded," << before.toLongLong() << "contacts";
        return {true, false, {}, copyPath};
    }

    if (ok) { qCWarning(lcLogbook) << "logbook upgrade:" << db.lastError().text(); }
    db.rollback();
    UpgradeResult result = refuse(QString::fromLatin1(kFailed));
    if (copyPath.isEmpty()) { return result; }
    // The copy made by this try goes, so repeated tries cannot fill the disk,
    // but only once the old log is seen to be whole.
    const bool whole = version(db) == 1 && isSound(db) && before.isValid()
        && one(db, "SELECT count(*) FROM contacts") == before;
    if (!whole || !QFile::remove(copyPath)) { result.copyPath = copyPath; }
    return result;
}

} // namespace NereusSDR::LogbookSchema
