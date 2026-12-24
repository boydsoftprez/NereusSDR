// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook database layout.
#include "LogbookSchema.h"
#include "ContactFields.h"
#include "LogFiles.h"
#include "core/AdifLog.h"
#include "core/LogCategories.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLoggingCategory>
#include <QRegularExpression>
#include <QSqlQuery>
#include <QStorageInfo>
#include <QThread>
#include <QTimeZone>

namespace NereusSDR::LogbookSchema {
namespace {

constexpr QUuid kIdentityNamespace(0x7a0c3a0e, 0x6f0b, 0x5d1c, 0x9b, 0x1e, 0x4e, 0x65, 0x72, 0x65, 0x75, 0x73);
constexpr qint64 kSpareBytes = 50LL * 1024 * 1024;
constexpr int kBatch = 64;
constexpr int kUpgradeBusyMs = 10000;
constexpr qint64 kDeviceNumbers = qint64(1) << 40; // A device numbers its own changes from here.
constexpr auto kNewerVersion = "This logbook was made by a newer version.";
constexpr auto kBusyReason = "The logbook is busy. Try again in a moment.";
constexpr auto kUnreadableReason = "The logbook could not be read.";
constexpr auto kNotOpenedReason = "The logbook file could not be opened.";
constexpr auto kFileReason = "The logbook file could not be used. Try again in a moment.";
constexpr int kCannotOpen = 14; // SQLite's own number.
constexpr auto kFailed = "The logbook could not be upgraded. Your log is unchanged.";
constexpr auto kDamaged = "The logbook file is damaged, so nothing can be saved to it. "
                          "Contacts that can still be read can be exported.";

// SQLite's own numbers: 5 busy, 6 locked, 11 corrupt, 26 not a database.
bool isBusy(const QSqlError& error)
{
    const int code = error.nativeErrorCode().toInt() & 0xff;
    return code == 5 || code == 6;
}
bool isDamage(const QSqlError& error)
{
    const int code = error.nativeErrorCode().toInt() & 0xff;
    return code == 11 || code == 26;
}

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
QVariant one(QSqlDatabase& db, const QString& sql, QSqlError* error = nullptr)
{
    QSqlQuery query(db);
    if (!query.exec(sql)) {
        if (error) { *error = query.lastError(); }
        qCWarning(lcLogbook) << "logbook database:" << query.lastError().text();
        return {};
    }
    return query.next() ? query.value(0) : QVariant();
}

bool hasTable(QSqlDatabase& db, const QString& name)
{
    return one(db, "SELECT count(*) FROM sqlite_master WHERE type='table' AND name='" + name + "'").toInt() == 1;
}

// Is every contact of `from` in `to`, under the same row number, with the same
// bytes?
Answer holdsAll(QSqlDatabase& db, const QString& from, const QString& to)
{
    QSqlError error;
    const QVariant missing = one(db, "SELECT count(*) FROM " + from + " a LEFT JOIN " + to
                                         + " b ON b.id=a.id AND b.adif=a.adif WHERE b.id IS NULL", &error);
    if (missing.isValid()) { return missing.toLongLong() == 0 ? Answer::Yes : Answer::No; }
    return isDamage(error) ? Answer::No : Answer::Unknown;
}

bool sameContacts(QSqlDatabase& db, const QString& from, const QString& to)
{
    const QVariant before = one(db, "SELECT count(*) FROM " + from);
    return before.isValid() && before == one(db, "SELECT count(*) FROM " + to)
        && holdsAll(db, from, to) == Answer::Yes;
}

// A second connection, closed and forgotten when it goes out of scope.
class Connection {
public:
    explicit Connection(const QString& path, bool readOnly = false) : m_name(QUuid::createUuid().toString())
    {
        db = QSqlDatabase::addDatabase("QSQLITE", m_name);
        db.setDatabaseName(path);
        db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=%1").arg(kUpgradeBusyMs)
                             + (readOnly ? ";QSQLITE_OPEN_READONLY" : ""));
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

QString partialName(const QString& path)
{
    return path + "." + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".partial";
}

// Removes copies a crash left unfinished. Only an upgrade of this same log
// makes a file with such a name, and only while it holds the write lock. The
// caller holds that lock, so none of these is in use.
void removePartials(const QString& path)
{
    const QFileInfo info(path);
    const QRegularExpression ours("^" + QRegularExpression::escape(info.fileName())
        + "\\.[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}\\.partial(-journal)?$");
    QDir dir = info.absoluteDir();
    for (const QString& name : dir.entryList(QDir::Files | QDir::Hidden | QDir::NoSymLinks)) {
        if (ours.match(name).hasMatch() && !dir.remove(name)) {
            qCWarning(lcLogbook) << "an unfinished copy could not be removed:" << name;
        }
    }
}

// The caller holds the write lock, so the file cannot change between this
// copy and the upgrade. SQLite writes the copy itself; the file is never
// opened any other way here, because closing it would drop SQLite's locks.
bool writeCopy(const QString& path, const QString& copyPath)
{
    {
        Connection original(path);
        if (!run(original.db, "VACUUM INTO ?", {copyPath})) { return false; }
    }
    // As private as the log itself.
    return QFile::setPermissions(copyPath, QFileInfo(path).permissions());
}

bool checkCopy(const QString& path, const QString& copyPath)
{
    Connection copy(copyPath);
    if (!run(copy.db, "ATTACH DATABASE ? AS old", {path})) { return false; }
    const bool same = sameContacts(copy.db, "old.contacts", "main.contacts") && version(copy.db) == 1;
    // VACUUM INTO does not wait for the disk. Writing the version number again
    // at full safety makes SQLite flush the whole file.
    return run(copy.db, "DETACH DATABASE old") && same && isSound(copy.db) == Answer::Yes
        && run(copy.db, "PRAGMA fullfsync=ON") && run(copy.db, "PRAGMA synchronous=FULL")
        && run(copy.db, "PRAGMA user_version=1");
}

// Is the old log all there after a failed upgrade? Another program may already
// have added to it, so more contacts than before is no fault.
Answer isWhole(QSqlDatabase& db, const QString& path, const QString& copyPath, const QVariant& before)
{
    const int now = version(db);
    if (now == kBusy) { return Answer::Unknown; }
    if (now != 1) { return Answer::No; }
    const Answer sound = isSound(db);
    if (sound != Answer::Yes) { return sound; }
    if (!copyPath.isEmpty()) {
        Connection copy(copyPath);
        if (!run(copy.db, "ATTACH DATABASE ? AS old", {path})) { return Answer::Unknown; }
        return holdsAll(copy.db, "main.contacts", "old.contacts");
    }
    const QVariant count = one(db, "SELECT count(*) FROM contacts");
    if (!count.isValid() || !before.isValid()) { return Answer::Unknown; }
    return count.toLongLong() >= before.toLongLong() ? Answer::Yes : Answer::No;
}

UpgradeResult refuse(const QString& reason)
{
    qCWarning(lcLogbook) << reason;
    return {false, true, reason, {}, false};
}

// The log cannot be used at all just now.
UpgradeResult unusable(const QString& reason)
{
    qCWarning(lcLogbook) << reason;
    return {false, false, reason, {}, false};
}

UpgradeResult damaged(const QString& reason, const QString& copyPath = {})
{
    qCWarning(lcLogbook) << reason;
    return {false, false, reason, copyPath, true};
}

// After the transaction is gone: what state is the old log in?
UpgradeResult afterFailure(QSqlDatabase& db, const QString& path, const QString& copyPath, const QVariant& before,
                           const QString& reason = QString::fromLatin1(kFailed))
{
    const int now = version(db);
    if (now >= kVersion) {
        // Another program upgraded it meanwhile, and made its own copy first.
        if (!copyPath.isEmpty()) { QFile::remove(copyPath); }
        return now == kVersion ? UpgradeResult{true, false, {}, {}, false} : unusable(versionProblem(now));
    }
    const Answer whole = isWhole(db, path, copyPath, before);
    if (whole == Answer::Yes) {
        // The copy made by this try goes, so repeated tries cannot fill the disk.
        UpgradeResult result = refuse(reason);
        if (!copyPath.isEmpty() && !QFile::remove(copyPath)) { result.copyPath = copyPath; }
        return result;
    }
    if (!copyPath.isEmpty()) {
        qCWarning(lcLogbook) << "the logbook as it was before the upgrade is kept in the same folder:"
                             << QFileInfo(copyPath).fileName(); // The folder can have the operator's name.
    }
    if (whole == Answer::Unknown) {
        UpgradeResult result = unusable(QString::fromLatin1(kBusyReason));
        result.copyPath = copyPath;
        return result;
    }
    if (copyPath.isEmpty()) { return damaged(QString::fromLatin1(kDamaged)); }
    return damaged(QStringLiteral("The logbook may be damaged, so nothing can be saved to it. "
                                  "A copy made just before is in the same folder: %1.")
                       .arg(QFileInfo(copyPath).fileName()), copyPath);
}

QString contactsOf(int version)
{
    return version >= kVersion ? QStringLiteral("contacts WHERE deleted_at IS NULL") : QStringLiteral("contacts");
}

// A copy made before an earlier upgrade that holds more contacts than the log
// does now. The log has lost some since.
QString fullerCopy(const QString& path, qint64 contacts)
{
    const QFileInfo info(path);
    const QDir dir = info.absoluteDir();
    for (const QString& name : dir.entryList({info.completeBaseName() + "-before-upgrade-*.sqlite"},
                                             QDir::Files | QDir::NoSymLinks, QDir::Name | QDir::Reversed)) {
        Connection copy(dir.filePath(name), true);
        if (version(copy.db) != 1) { continue; }
        const QVariant held = one(copy.db, "SELECT count(*) FROM contacts");
        if (held.isValid() && held.toLongLong() > contacts) { return dir.filePath(name); }
    }
    return {};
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
        "contest_id TEXT, qsl_rcvd TEXT, lotw_rcvd TEXT, eqsl_rcvd TEXT, qrz_rcvd TEXT,"
        "confirmed INTEGER NOT NULL DEFAULT 0, search_text TEXT, adif BLOB NOT NULL)";
}

bool createOtherTables(QSqlDatabase& db)
{
    static const char* const kTables[] = {
        // `fields` is JSON: each changed ADIF field with its value before and after.
        "CREATE TABLE changes (seq INTEGER PRIMARY KEY, uid TEXT NOT NULL, rev INTEGER NOT NULL, kind TEXT NOT NULL,"
        "fields TEXT NOT NULL, at INTEGER NOT NULL, device TEXT, source TEXT NOT NULL, group_id TEXT, op_id TEXT,"
        "undoes TEXT, title TEXT, device_id TEXT, made_at INTEGER, offline INTEGER NOT NULL DEFAULT 0)",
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
        // What was sent and may have arrived, while no answer to it is known.
        "tried TEXT,"
        "UNIQUE(service,destination,uid))",
        "CREATE INDEX service_queue_uid ON service_queue(uid)",
        "CREATE TABLE wavelog_links (destination TEXT NOT NULL, contact_number INTEGER NOT NULL, uid TEXT NOT NULL,"
        "reported TEXT NOT NULL,"
        // What `reported` was before the number was of no more use.
        "was TEXT,"
        "PRIMARY KEY(destination,contact_number), UNIQUE(destination,uid))",
        "CREATE INDEX wavelog_links_uid ON wavelog_links(uid)",
        "CREATE TABLE questions (id TEXT PRIMARY KEY, kind TEXT NOT NULL, contacts TEXT NOT NULL,"
        "details TEXT NOT NULL, asked_at INTEGER NOT NULL, answer TEXT, answered_at INTEGER, answer_group TEXT, undone_answer TEXT)",
        // What the operator called right in Check log. It counts while the
        // contact has that revision, and stays with this copy of the log.
        "CREATE TABLE checks_fine (uid TEXT NOT NULL, rule TEXT NOT NULL, rev INTEGER NOT NULL, PRIMARY KEY(uid,rule))",
        // A service's own name for a station location, which contacts name in
        // plain text. An empty place is a contact that names none.
        "CREATE TABLE service_places (service TEXT NOT NULL, place TEXT NOT NULL, name TEXT NOT NULL,"
        "PRIMARY KEY(service,place))",
        // The contacts that a service took, or had already, with the revision
        // that was sent and the service's own number where they are known.
        "CREATE TABLE service_sent (service TEXT NOT NULL, uid TEXT NOT NULL, at INTEGER NOT NULL, rev INTEGER, number TEXT,"
        "PRIMARY KEY(service,uid))",
        // Contacts lent to a computer that sends them to a service, all of them
        // with one of the service's own names, and until when. One that is lent
        // again belongs to the newer lease.
        "CREATE TABLE service_leases (id TEXT PRIMARY KEY, service TEXT NOT NULL, name TEXT NOT NULL, until INTEGER NOT NULL,"
        "contacts INTEGER NOT NULL, settled INTEGER NOT NULL DEFAULT 0)",
        "CREATE TABLE service_lent (service TEXT NOT NULL, uid TEXT NOT NULL, lease TEXT NOT NULL, rev INTEGER NOT NULL,"
        "PRIMARY KEY(service,uid))",
        "CREATE INDEX service_lent_lease ON service_lent(lease)",
        // Confirmations that fit no contact, or `several`. `key` is what the
        // service says of the contact, so none is listed twice. `seq` is the
        // newest change of the log that it was compared with.
        "CREATE TABLE unmatched_confirmations (id INTEGER PRIMARY KEY, service TEXT NOT NULL, key TEXT NOT NULL,"
        "callsign TEXT NOT NULL, utc INTEGER, several INTEGER NOT NULL, hidden INTEGER NOT NULL DEFAULT 0, adif BLOB NOT NULL,"
        "seq INTEGER NOT NULL DEFAULT 0, UNIQUE(service,key))",
        // There can be thousands of these, each about one contact.
        "CREATE INDEX questions_contact ON questions(contacts) WHERE kind='both-changed'",
        "CREATE TABLE views (id TEXT PRIMARY KEY, rev INTEGER NOT NULL DEFAULT 1, body TEXT NOT NULL)",
        "CREATE TABLE alerts (id TEXT PRIMARY KEY, rev INTEGER NOT NULL DEFAULT 1, body TEXT NOT NULL)",
        "CREATE TABLE activations (id TEXT PRIMARY KEY, rev INTEGER NOT NULL DEFAULT 1, body TEXT NOT NULL)",
        "CREATE TABLE contest_sessions (id TEXT PRIMARY KEY, rev INTEGER NOT NULL DEFAULT 1, body TEXT NOT NULL)",
        // What a device has still to send to the Core, one change set a row, as
        // logbook.exchange.v2 spells it. `confirmed` has been answered and stays
        // until its effect has come back.
        "CREATE TABLE outbox (id INTEGER PRIMARY KEY, op_id TEXT NOT NULL UNIQUE, group_id TEXT NOT NULL,"
        "change_set TEXT NOT NULL, queued_at INTEGER NOT NULL, offline INTEGER NOT NULL DEFAULT 0,"
        "confirmed INTEGER NOT NULL DEFAULT 0)",
        // The contacts each of them changes. A new one has its record as it was
        // logged, for a Core that only takes new contacts.
        "CREATE TABLE outbox_contacts (id INTEGER PRIMARY KEY, outbox_id INTEGER NOT NULL, uid TEXT NOT NULL,"
        "live INTEGER NOT NULL, adif BLOB, UNIQUE(outbox_id,uid))",
        "CREATE INDEX outbox_contacts_uid ON outbox_contacts(uid)",
        // Those contacts as the Core has them. No `adif` means that it does not.
        "CREATE TABLE outbox_base (uid TEXT PRIMARY KEY, rev INTEGER NOT NULL, deleted_at INTEGER, adif BLOB)",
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
        || !run(db, "CREATE INDEX contacts_adif ON contacts(adif)")
        || !run(db, "CREATE INDEX contacts_deleted_at ON contacts(deleted_at,utc)")
        // What a station would be, asked at every key press and for every spot.
        || !run(db, "CREATE INDEX contacts_worked ON contacts(country,band,mode_group,confirmed) "
                    "WHERE deleted_at IS NULL")) {
        return false;
    }
    // Every filter also says whether it wants deleted contacts, so a filtered
    // page and its count need no other rows.
    for (const char* column : {"band", "mode_group", "country", "continent", "state", "cq_zone",
                               "itu_zone", "grid", "location_id", "my_park", "park", "my_summit", "summit",
                               "contest_id", "qsl_rcvd", "lotw_rcvd", "eqsl_rcvd", "qrz_rcvd",
                               "confirmed"}) {
        if (!run(db, QStringLiteral("CREATE INDEX contacts_%1 ON contacts(%1,deleted_at,utc)")
                         .arg(QLatin1StringView(column)))) {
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

// What a device's copy has and a Core's log has not. See LogbookStore for what
// each of these is there.
bool dropDeviceParts(QSqlDatabase& db)
{
    return run(db, "CREATE TEMP TABLE numbered(seq INTEGER PRIMARY KEY, n INTEGER NOT NULL)")
        && run(db, "INSERT INTO numbered SELECT seq,row_number() OVER (ORDER BY seq) FROM changes")
        // Through numbers that are not in use.
        && run(db, "UPDATE changes SET seq=-(SELECT n FROM numbered WHERE numbered.seq=changes.seq)")
        && run(db, "UPDATE changes SET seq=-seq") && run(db, "DROP TABLE numbered")
        && run(db, "UPDATE meta SET value=(SELECT CAST(coalesce(max(seq),0) AS TEXT) FROM changes) WHERE key='head_seq'")
        // A device that sends one of these again gets the answer that it is done.
        && run(db, "INSERT OR IGNORE INTO applied_ops(op_id,seq) SELECT op_id,0 FROM outbox")
        && run(db, "INSERT OR IGNORE INTO applied_ops(op_id,seq) SELECT DISTINCT op_id,0 FROM changes WHERE op_id IS NOT NULL")
        && run(db, "UPDATE applied_ops SET seq=coalesce((SELECT max(c.seq) FROM changes c WHERE c.op_id=applied_ops.op_id),"
                   "(SELECT CAST(value AS INTEGER) FROM meta WHERE key='head_seq'))")
        && run(db, "DELETE FROM outbox_contacts") && run(db, "DELETE FROM outbox") && run(db, "DELETE FROM outbox_base")
        // The others are about what this Core still has to hear from Wavelog.
        && run(db, "DELETE FROM questions WHERE kind<>'same-contact'")
        && run(db, "DROP TABLE IF EXISTS only_here") && run(db, "DELETE FROM meta WHERE key='core_seq'");
}

} // namespace

bool makeCoresOwn(QSqlDatabase& db)
{
    const int found = version(db);
    if (found == 1) {
        // The upgrade makes an identity where it finds none.
        return run(db, "DROP TABLE IF EXISTS pending_core") && run(db, "DROP TABLE IF EXISTS core_cursor")
            && run(db, "DROP TABLE IF EXISTS book_identity");
    }
    if (found != kVersion) { return false; }
    const QVariant device = one(db, "SELECT EXISTS(SELECT 1 FROM meta WHERE key='core_seq') OR EXISTS(SELECT 1 FROM meta "
                                    "WHERE key='head_seq' AND CAST(value AS INTEGER)>=" + QString::number(kDeviceNumbers) + ")");
    if (!device.isValid() || (device.toBool() && !dropDeviceParts(db))) { return false; }
    const QString book = newBook(db);
    return !book.isEmpty() && run(db, "DROP TABLE IF EXISTS pending_core") && run(db, "DROP TABLE IF EXISTS core_cursor")
        && run(db, "INSERT OR REPLACE INTO meta(key,value) VALUES('book',?)", {book});
}

bool makeCoresOwn(const QString& path)
{
    Connection file(path);
    // At full safety the last write waits until the disk has all of the file.
    if (!run(file.db, "PRAGMA fullfsync=ON") || !run(file.db, "PRAGMA synchronous=FULL") || !file.db.transaction()) { return false; }
    if (makeCoresOwn(file.db) && file.db.commit()) { return true; }
    file.db.rollback();
    return false;
}

bool standsInFor(const QString& copyPath, const QString& olderPath, int mostGone)
{
    if (!QFileInfo::exists(copyPath) || !QFileInfo::exists(olderPath)) { return false; }
    Connection copy(copyPath, true);
    if (!run(copy.db, "ATTACH DATABASE ? AS old", {olderPath})) { return false; }
    const QVariant all = one(copy.db, QStringLiteral(
        "SELECT NOT EXISTS(SELECT 1 FROM old.contacts WHERE uid NOT IN (SELECT uid FROM main.contacts)) "
        "AND (SELECT count(*) FROM old.contacts WHERE deleted_at IS NULL)-(SELECT count(*) FROM main.contacts WHERE deleted_at IS NULL)<%1")
                                          .arg(mostGone));
    return all.toBool();
}

Answer isSound(QSqlDatabase& db)
{
    QSqlError error;
    const QVariant found = one(db, "PRAGMA integrity_check(1)", &error);
    if (found.isValid()) { return found.toString() == "ok" ? Answer::Yes : Answer::No; }
    return isDamage(error) ? Answer::No : Answer::Unknown;
}

QString damagedReason() { return QString::fromLatin1(kDamaged); }

std::optional<qint64> makeCopy(const QString& path, const QString& copyPath)
{
    if (!writeCopy(path, copyPath)) { return std::nullopt; }
    Connection copy(copyPath);
    const int found = version(copy.db);
    // As in checkCopy, writing the version number again flushes the whole file.
    if (found < 1 || isSound(copy.db) != Answer::Yes || !run(copy.db, "PRAGMA fullfsync=ON")
        || !run(copy.db, "PRAGMA synchronous=FULL") || !run(copy.db, QStringLiteral("PRAGMA user_version=%1").arg(found))) {
        return std::nullopt;
    }
    const QVariant contacts = one(copy.db, "SELECT count(*) FROM " + contactsOf(found));
    return contacts.isValid() ? std::optional(contacts.toLongLong()) : std::nullopt;
}

std::optional<qint64> soundCopy(const QString& copyPath)
{
    if (!QFileInfo::exists(copyPath)) { return std::nullopt; }
    Connection copy(copyPath, true);
    const int found = version(copy.db);
    if (found < 1 || !versionProblem(found).isEmpty() || isSound(copy.db) != Answer::Yes) { return std::nullopt; }
    const QVariant contacts = one(copy.db, "SELECT count(*) FROM " + contactsOf(found));
    return contacts.isValid() ? std::optional(contacts.toLongLong()) : std::nullopt;
}

bool readCopy(const QString& copyPath, const std::function<bool(const QUuid& uid, const QByteArray& adif)>& contact,
              QString* reason)
{
    const auto refuse = [reason](const QString& why) {
        if (reason) { *reason = why; }
        return false;
    };
    const QString damagedCopy = QStringLiteral("This backup is damaged, so it cannot be restored.");
    if (!QFileInfo::exists(copyPath)) { return refuse(QStringLiteral("This backup is no longer there.")); }
    Connection copy(copyPath, true);
    const int found = version(copy.db);
    if (found > kVersion) { return refuse(QStringLiteral("This backup was made by a newer version.")); }
    if (found < 1 || isSound(copy.db) != Answer::Yes) { return refuse(damagedCopy); }
    QSqlQuery query(copy.db);
    query.setForwardOnly(true);
    // Schema 1 does not hold identities, but each can be worked out.
    if (!query.exec(QStringLiteral("SELECT adif,%1 FROM ").arg(QLatin1StringView(found >= kVersion ? "uid" : "NULL"))
                    + contactsOf(found) + " ORDER BY id")) {
        qCWarning(lcLogbook) << "logbook backup:" << query.lastError().text();
        return refuse(damagedCopy);
    }
    int done = 0;
    while (query.next()) {
        const QByteArray adif = query.value(0).toByteArray();
        const QUuid uid = query.value(1).isNull() ? identityFor(adif) : QUuid(query.value(1).toString());
        if (!contact(uid, adif)) { return false; }
        if (++done % kBatch == 0) { QThread::yieldCurrentThread(); }
    }
    return !query.lastError().isValid() || refuse(damagedCopy);
}

std::optional<QVector<std::pair<qint64, QByteArray>>> partOfCopy(const QString& copyPath, qint64 after, int most,
                                                                 QString* reason)
{
    const auto refuse = [reason](const QString& why) {
        if (reason) { *reason = why; }
        return std::nullopt;
    };
    const QString damagedCopy = QStringLiteral("This backup is damaged, so its contacts cannot be read.");
    if (!QFileInfo::exists(copyPath)) { return refuse(QStringLiteral("This backup is no longer there.")); }
    Connection copy(copyPath, true);
    const int found = version(copy.db);
    if (found > kVersion) { return refuse(QStringLiteral("This backup was made by a newer version.")); }
    if (found < 1 || (after <= 0 && isSound(copy.db) != Answer::Yes)) { return refuse(damagedCopy); }
    QSqlQuery query(copy.db);
    query.setForwardOnly(true);
    query.prepare("SELECT id,adif FROM (SELECT id,adif FROM " + contactsOf(found) + ") WHERE id>? ORDER BY id LIMIT ?");
    query.addBindValue(after);
    query.addBindValue(most);
    QVector<std::pair<qint64, QByteArray>> out;
    if (query.exec()) {
        while (query.next()) { out.append({query.value(0).toLongLong(), query.value(1).toByteArray()}); }
    }
    if (query.lastError().isValid()) {
        qCWarning(lcLogbook) << "logbook backup:" << query.lastError().text();
        return refuse(damagedCopy);
    }
    return out;
}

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
    QSqlError error;
    const QVariant value = one(db, "PRAGMA user_version", &error);
    if (value.isValid()) { return value.toInt(); }
    return isBusy(error) ? kBusy : kUnreadable;
}

QString versionProblem(int version)
{
    if (version == kBusy) { return QString::fromLatin1(kBusyReason); }
    if (version < 0) { return QString::fromLatin1(kUnreadableReason); }
    return version > kVersion ? QString::fromLatin1(kNewerVersion) : QString();
}

QString plainReason(const QSqlError& error)
{
    if (isBusy(error)) { return QString::fromLatin1(kBusyReason); }
    const int code = error.nativeErrorCode().toInt() & 0xff;
    return QString::fromLatin1(code == kCannotOpen ? kNotOpenedReason : kFileReason);
}

QString searchable(const QString& text)
{
    return text.normalized(QString::NormalizationForm_KC).toCaseFolded();
}

QString recordField(const QByteArray& name)
{
    const QByteArray tag = "<" + name + ":";
    return QStringLiteral("(SELECT CAST(substr(r,instr(r,x'3E')+1,CAST(r AS INTEGER)) AS TEXT) FROM "
                          "(SELECT substr(adif,instr(adif,x'%1')+%2) AS r WHERE instr(adif,x'%1')>0))")
        .arg(QString::fromLatin1(tag.toHex().toUpper()), QString::number(tag.size()));
}

QString hasRecordField(const QByteArray& name)
{
    return QStringLiteral("(ifnull(instr(adif,x'%1'),0)>0)").arg(QString::fromLatin1(("<" + name + ":").toHex().toUpper()));
}

QVector<QPair<QString, QVariant>> searchColumns(const LogEntry& entry)
{
    const ContactFields::Derived derived = ContactFields::derive(entry);
    const LogContact contact{0, {}, 0, {}, entry, {}};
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
    // No word holds a line break, so none is found across two details.
    const QString searchText = searchable(QStringList{entry.call, entry.name, entry.qth, derived.country, entry.country,
                                                      derived.grid, entry.comment}.join(u'\n'));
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
        {"location_id", text(contact.field(QString::fromLatin1(ContactFields::kLocation)).trimmed())},
        {"my_park", text(myPark)},
        {"park", text(park)},
        {"my_summit", text(coded("MY_SOTA_REF"))},
        {"summit", text(coded("SOTA_REF"))},
        {"contest_id", text(coded("CONTEST_ID"))},
        {"qsl_rcvd", text(coded("QSL_RCVD"))},
        {"lotw_rcvd", text(coded("LOTW_QSL_RCVD"))},
        {"eqsl_rcvd", text(coded("EQSL_QSL_RCVD"))},
        {"qrz_rcvd", qrz ? QVariant("Y") : QVariant()},
        // For awards, which QRZ and eQSL do not count toward.
        {"confirmed", LogFiles::isConfirmed(contact) ? 1 : 0},
        {"search_text", searchText},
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
    const int found = version(db);
    if (found == kVersion) { return {true, false, {}, {}, false}; }
    if (found != 1) {
        return unusable(found == 0 ? QString::fromLatin1(kUnreadableReason) : versionProblem(found));
    }

    // Another window may be upgrading the same file, which is worth waiting for.
    run(db, QStringLiteral("PRAGMA busy_timeout=%1").arg(kUpgradeBusyMs));
    run(db, "PRAGMA foreign_keys=OFF"); // Replacing a table others refer to.
    const auto restoreTimeout = qScopeGuard([&db] {
        run(db, QStringLiteral("PRAGMA busy_timeout=%1").arg(kBusyWaitMs));
    });
    {
        QSqlQuery query(db);
        if (!query.exec("BEGIN IMMEDIATE")) {
            const QSqlError error = query.lastError();
            qCWarning(lcLogbook) << "logbook upgrade:" << error.text();
            if (isBusy(error)) {
                // Its state is not known, so nothing may be added to it yet.
                return version(db) == kVersion ? UpgradeResult{true, false, {}, {}, false}
                                               : unusable(QString::fromLatin1(kBusyReason));
            }
            return afterFailure(db, path, {}, 0);
        }
    }
    const int now = version(db);
    if (now != 1) {
        db.rollback();
        if (now == kVersion) { return {true, false, {}, {}, false}; }
        return unusable(now == 0 ? QString::fromLatin1(kUnreadableReason) : versionProblem(now));
    }
    const Answer sound = isSound(db);
    if (sound != Answer::Yes) {
        db.rollback();
        return sound == Answer::No ? damaged(QString::fromLatin1(kDamaged)) : unusable(QString::fromLatin1(kBusyReason));
    }

    const QVariant before = one(db, "SELECT count(*) FROM contacts");
    const QString fuller = before.isValid() ? fullerCopy(path, before.toLongLong()) : QString();
    if (!fuller.isEmpty()) {
        db.rollback();
        return damaged(QStringLiteral("This logbook has lost contacts, so nothing can be saved to it. "
                                      "A copy that still has them is in the same folder: %1.")
                           .arg(QFileInfo(fuller).fileName()), fuller);
    }
    removePartials(path);
    // Negative when the system cannot say. The copy then finds out.
    const qint64 freeBytes = QStorageInfo(QFileInfo(path).absolutePath()).bytesAvailable();
    if (freeBytes >= 0 && !hasRoom(QFileInfo(path).size(), freeBytes)) {
        db.rollback();
        return afterFailure(db, path, {}, before,
                            QStringLiteral("The logbook could not be upgraded because there is not enough free space. "
                                           "Your log is unchanged."));
    }

    // The copy has a name of its own until it is whole and checked.
    const QString partial = partialName(path);
    QString copyPath;
    if (!faulted(SpaceChecked) && writeCopy(path, partial) && !faulted(CopyMade) && checkCopy(path, partial)) {
        copyPath = nameCopy(partial, path);
    }
    if (copyPath.isEmpty()) { QFile::remove(partial); }
    const bool ok = !copyPath.isEmpty()
        && run(db, contactsTable("contacts_new")) && createOtherTables(db) && !faulted(TablesCreated)
        && copyContacts(db) && !faulted(ContactsCopied)
        && sameContacts(db, "contacts", "contacts_new") && !faulted(CountsChecked)
        && replaceContacts(db) && !faulted(BeforeCommit);
    if (ok && db.commit()) {
        qCInfo(lcLogbook) << "logbook upgraded," << before.toLongLong() << "contacts";
        return {true, false, {}, copyPath, false};
    }
    if (ok) { qCWarning(lcLogbook) << "logbook upgrade:" << db.lastError().text(); }
    db.rollback();
    return afterFailure(db, path, copyPath, before);
}

} // namespace NereusSDR::LogbookSchema
