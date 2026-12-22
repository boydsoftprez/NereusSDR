// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original SQLite storage for desktop contacts.
#include "LogbookStore.h"
#include "AdifLog.h"
#include "AppSettings.h"
#include "logbook/LogbookSchema.h"
#include <QJsonArray>
#include <QJsonDocument>

#include <QDir>
#include <QFileInfo>
#include <QHash>
#include <QMutex>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QSet>
#include <QUuid>

#include <algorithm>
#include <chrono>
#include <limits>

namespace NereusSDR {
namespace {
// The log is opened every few seconds while a device is in step. A failed
// upgrade copies and checks the whole file, so it is not tried on every open.
constexpr qint64 kUpgradeRetryMs = 10 * 60 * 1000;
constexpr qint64 kNever = std::numeric_limits<qint64>::max();
struct UpgradeFailures {
    struct Failure {
        qint64 retryAt = 0;
        QString reason;
        bool damaged = false;
    };
    QMutex mutex;
    QHash<QString, Failure> byPath;
    std::function<bool(int)> faultForTest;
    std::function<qint64()> clockForTest;
    qint64 now() const
    {
        using namespace std::chrono;
        return clockForTest ? clockForTest()
                            : duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
    }
};
UpgradeFailures& upgradeFailures()
{
    static UpgradeFailures failures;
    return failures;
}
} // namespace

void LogbookStore::setUpgradeFaultForTest(std::function<bool(int step)> fault)
{
    UpgradeFailures& failures = upgradeFailures();
    const QMutexLocker lock(&failures.mutex);
    failures.byPath.clear();
    failures.faultForTest = std::move(fault);
}

void LogbookStore::setUpgradeClockForTest(std::function<qint64()> now)
{
    UpgradeFailures& failures = upgradeFailures();
    const QMutexLocker lock(&failures.mutex);
    failures.clockForTest = std::move(now);
}

QString LogbookStore::defaultPath()
{
    return corePath(AppSettings::instance().filePath());
}

QString LogbookStore::corePath(const QString& settingsPath)
{
    if (settingsPath.isEmpty()) { return {}; }
    return QFileInfo(settingsPath).absoluteDir().filePath("station-logbook.sqlite");
}

QString LogbookStore::replicaPath(const QByteArray& identity)
{
    const QString root = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    if (identity.size() != 32 || root.isEmpty()) { return {}; }
    return QDir(root).filePath("logbook-replicas/" + QString::fromLatin1(identity.toHex()) + ".sqlite");
}

bool LogbookStore::isReplica(const QString& path)
{
    return QFileInfo(path).fileName() != "station-logbook.sqlite"
        && QFileInfo(path).dir().dirName() == "logbook-replicas";
}

LogbookStore::~LogbookStore()
{
    const QString name = m_db.connectionName();
    m_db = {};
    if (!name.isEmpty()) { QSqlDatabase::removeDatabase(name); }
}

bool LogbookStore::fail(const QString& reason)
{
    m_error = reason;
    return false;
}

bool LogbookStore::open(const QString& path)
{
    if (path.isEmpty() || m_db.isValid()) { return fail("Invalid logbook path or already open."); }
    if (!QDir().mkpath(QFileInfo(path).absolutePath())) { return fail("Cannot create logbook directory."); }
    m_db = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
    m_replica = isReplica(path);
    m_db.setDatabaseName(path);
    m_db.setConnectOptions(QStringLiteral("QSQLITE_BUSY_TIMEOUT=%1").arg(LogbookSchema::kBusyWaitMs));
    if (!m_db.open()) { return fail(m_db.lastError().text()); }
    m_schema = LogbookSchema::version(m_db);
    if (m_schema == 0) {
        // Another window may be making the same new log, so look again inside.
        if (!begin()) { return false; }
        if (m_schema == 0) {
            QString reason;
            if (!LogbookSchema::create(m_db, m_replica, &reason)) {
                m_db.rollback();
                return fail(reason);
            }
            m_schema = LogbookSchema::kVersion;
        }
        if (!m_db.commit()) {
            const QString reason = m_db.lastError().text();
            m_db.rollback();
            return fail(reason);
        }
    }
    const QString problem = LogbookSchema::versionProblem(m_schema);
    if (!problem.isEmpty()) { return fail(problem); }
    if (m_schema < LogbookSchema::kVersion && !upgradeIfDue(path)) { return false; }
    return !m_replica || m_damaged || configureReplica();
}

bool LogbookStore::upgradeIfDue(const QString& path)
{
    UpgradeFailures& failures = upgradeFailures();
    m_key = QFileInfo(path).canonicalFilePath();
    std::function<bool(int)> fault;
    {
        const QMutexLocker lock(&failures.mutex);
        const auto failed = failures.byPath.constFind(m_key);
        if (failed != failures.byPath.constEnd() && failures.now() < failed->retryAt) {
            m_notice = failed->reason;
            m_damaged = failed->damaged;
            return true;
        }
        fault = failures.faultForTest;
    }
    const LogbookSchema::UpgradeResult result = LogbookSchema::upgrade(m_db, path, fault);
    const QMutexLocker lock(&failures.mutex);
    if (result.ok) {
        failures.byPath.remove(m_key);
        m_schema = LogbookSchema::kVersion;
        return true;
    }
    if (!result.readOnly && !result.damaged) { return fail(result.reason); }
    // Contacts missing from a log leave nothing for a later check to find, so
    // one that lost some to a failed upgrade is not tried again.
    const bool lost = result.damaged && !result.copyPath.isEmpty();
    failures.byPath.insert(m_key, {lost ? kNever : failures.now() + kUpgradeRetryMs, result.reason, result.damaged});
    m_notice = result.reason;
    m_damaged = result.damaged;
    return true;
}

bool LogbookStore::refusedAsDamaged()
{
    if (m_schema >= LogbookSchema::kVersion) { return false; }
    {
        // Another window may have found the damage since this one opened.
        UpgradeFailures& failures = upgradeFailures();
        const QMutexLocker lock(&failures.mutex);
        const auto failed = failures.byPath.constFind(m_key);
        if (failed == failures.byPath.constEnd() || !failed->damaged) { return false; }
        m_notice = failed->reason;
    }
    // Another program may have put it right.
    if (LogbookSchema::version(m_db) == LogbookSchema::kVersion) { return false; }
    m_damaged = true;
    fail(m_notice);
    return true;
}

bool LogbookStore::begin()
{
    if (refusedAsDamaged()) { return false; }
    QSqlQuery query(m_db);
    if (!query.exec("BEGIN IMMEDIATE")) { return fail(LogbookSchema::plainReason(query.lastError())); }
    m_schema = LogbookSchema::version(m_db);
    const QString problem = LogbookSchema::versionProblem(m_schema);
    if (!problem.isEmpty()) {
        m_db.rollback();
        return fail(problem);
    }
    if (m_schema == LogbookSchema::kVersion) {
        m_notice.clear();
        m_damaged = false;
    } else if (refusedAsDamaged()) {
        m_db.rollback();
        return false;
    }
    return true;
}

QVector<LogbookStore::ReadableContact> LogbookStore::readableContacts()
{
    // The table and its index each know the row numbers. Where one is broken
    // the other may not be.
    QSet<qint64> ids;
    for (const char* sql : {"SELECT id FROM contacts NOT INDEXED", "SELECT id FROM contacts INDEXED BY contacts_time"}) {
        QSqlQuery query(m_db);
        query.setForwardOnly(true);
        if (!query.exec(QString::fromLatin1(sql))) { continue; }
        while (query.next()) { ids.insert(query.value(0).toLongLong()); }
    }
    QVector<ReadableContact> out;
    for (const qint64 id : std::as_const(ids)) {
        QSqlQuery query(m_db);
        query.prepare("SELECT adif FROM contacts NOT INDEXED WHERE id=?");
        query.addBindValue(id);
        if (!query.exec() || !query.next()) { continue; }
        const QByteArray adif = query.value(0).toByteArray();
        const auto parsed = AdifLog::parse(adif);
        if (parsed.size() == 1) { out.append({{id, parsed.first()}, adif}); }
    }
    std::sort(out.begin(), out.end(), [](const ReadableContact& a, const ReadableContact& b) {
        const QDateTime left = a.contact.entry.timeOn;
        const QDateTime right = b.contact.entry.timeOn;
        return left == right ? a.contact.id > b.contact.id : left > right;
    });
    return out;
}

// Until every writer sends identities, a contact saved here is known to the
// other side only by its ADIF text. Its identity comes from that text, so a
// device and the Core still agree.
bool LogbookStore::prepareInsert(QSqlQuery& insert)
{
    if (m_schema == 1) {
        return insert.prepare("INSERT INTO contacts(callsign,utc,band,mode,adif) "
                              "VALUES(?,?,?,?,?) ON CONFLICT(adif) DO NOTHING");
    }
    QString names = "uid,rev,adif";
    QString marks = "?,1,?";
    for (const auto& column : LogbookSchema::searchColumns({})) {
        names += "," + column.first;
        marks += ",?";
    }
    return insert.prepare("INSERT INTO contacts(" + names + ") SELECT " + marks
                          + " WHERE NOT EXISTS(SELECT 1 FROM contacts WHERE adif=?) ON CONFLICT(uid) DO NOTHING");
}

bool LogbookStore::insertContact(QSqlQuery& insert, const LogEntry& entry, const QByteArray& record)
{
    int at = 0;
    if (m_schema == 1) {
        insert.bindValue(at++, entry.call.trimmed().toUpper());
        insert.bindValue(at++, entry.timeOn.toSecsSinceEpoch());
        insert.bindValue(at++, entry.band);
        insert.bindValue(at++, entry.mode);
        insert.bindValue(at++, record);
    } else {
        insert.bindValue(at++, LogbookSchema::identityFor(record).toString(QUuid::WithoutBraces));
        insert.bindValue(at++, record);
        for (const auto& column : LogbookSchema::searchColumns(entry)) { insert.bindValue(at++, column.second); }
        insert.bindValue(at++, record);
    }
    return insert.exec();
}

bool LogbookStore::importAdif(const QString& path, ImportResult& result)
{
    result = {};
    QString reason;
    const auto contacts = AdifLog::read(path, &reason);
    if (!reason.isEmpty()) { return fail(reason); }
    return importContacts(contacts, result);
}

// Additive table so earlier desktop builds can still open the same logbook.
// The destination contains only the API endpoint and station ID.
bool LogbookStore::ensureQueue()
{
    QSqlQuery query(m_db);
    if (!query.exec("CREATE TABLE IF NOT EXISTS wavelog_pending ("
                    "destination TEXT NOT NULL, contact_id INTEGER NOT NULL REFERENCES contacts(id),"
                    "PRIMARY KEY(destination,contact_id))")) {
        return fail(query.lastError().text());
    }
    return true;
}

bool LogbookStore::nextUpload(const QString& destination, PendingUpload& pending, qint64 afterId)
{
    pending = {};
    if (refusedAsDamaged() || !ensureQueue()) { return false; }
    QSqlQuery query(m_db);
    query.prepare("SELECT c.id,c.adif,(SELECT count(*) FROM wavelog_pending WHERE destination=?) "
                  "FROM wavelog_pending p JOIN contacts c ON c.id=p.contact_id "
                  "WHERE p.destination=? AND p.contact_id>? ORDER BY p.contact_id LIMIT 1");
    query.addBindValue(destination);
    query.addBindValue(destination);
    query.addBindValue(afterId);
    if (!query.exec()) { return fail(query.lastError().text()); }
    if (query.next()) {
        pending.id = query.value(0).toLongLong();
        pending.adif = QString::fromUtf8(query.value(1).toByteArray());
        pending.count = query.value(2).toInt();
    }
    if (query.lastError().isValid()) { return fail(query.lastError().text()); }
    return true;
}

bool LogbookStore::completeUpload(const QString& destination, qint64 id)
{
    if (refusedAsDamaged()) { return false; }
    QSqlQuery query(m_db);
    query.prepare("DELETE FROM wavelog_pending WHERE destination=? AND contact_id=?");
    query.addBindValue(destination);
    query.addBindValue(id);
    if (!query.exec()) { return fail(query.lastError().text()); }
    return true;
}

LogbookStore::SaveResult LogbookStore::saveContact(const LogEntry& entry, bool allowSimilar,
                                                  const QString& destination, qint64* savedId)
{
    ImportResult result;
    qint64 internalId = 0;
    if (!savedId) { savedId = &internalId; }
    *savedId = 0;
    if (!insertContacts({entry}, result, allowSimilar, destination, savedId)) {
        return SaveResult::Error;
    }
    if (result.duplicates) { return SaveResult::Identical; }
    return result.inserted ? SaveResult::Saved : SaveResult::Similar;
}

bool LogbookStore::importContacts(const QVector<LogEntry>& contacts, ImportResult& result)
{
    return insertContacts(contacts, result, true);
}

bool LogbookStore::insertContacts(const QVector<LogEntry>& contacts, ImportResult& result,
                                  bool allowSimilar, const QString& destination, qint64* savedId)
{
    result = {};
    m_error.clear();
    if (contacts.isEmpty()) { return fail("No contacts found in the ADIF file."); }
    if (!begin()) { return false; }
    const auto rollback = [this](const QString& reason) {
        m_db.rollback();
        return fail(reason);
    };
    ImportResult pending;
    QSqlQuery insert(m_db);
    QSqlQuery nearTime(m_db);
    QSqlQuery outbox(m_db);
    if (m_replica && !outbox.prepare("INSERT INTO pending_core(contact_id,live) VALUES(?,?)")) {
        return rollback(outbox.lastError().text());
    }
    if (!prepareInsert(insert)) { return rollback(insert.lastError().text()); }
    if (!nearTime.prepare("SELECT adif FROM contacts WHERE callsign=? AND utc BETWEEN ? AND ? AND id<>?")) {
        return rollback(nearTime.lastError().text());
    }
    constexpr int kWindowSeconds = AdifLog::kDuplicateToleranceMinutes * 60;
    for (const LogEntry& entry : contacts) {
        if (!entry.isValid() || !entry.timeOn.isValid()) {
            return rollback("A contact is missing its callsign or a valid date. Nothing was imported.");
        }
        const QString call = entry.call.trimmed().toUpper();
        const qint64 utc = entry.timeOn.toSecsSinceEpoch();
        const QByteArray record = entry.toAdifRecord().toUtf8();
        if (record.size() > 144 * 1024) {
            return rollback("A contact exceeds the 144 KiB sync limit. Nothing was saved.");
        }
        if (!insertContact(insert, entry, record)) { return rollback(insert.lastError().text()); }
        if (insert.numRowsAffected() == 0) {
            ++pending.duplicates;
            continue;
        }
        ++pending.inserted;
        if (m_replica) {
            outbox.bindValue(0, insert.lastInsertId());
            outbox.bindValue(1, savedId != nullptr);
            if (!outbox.exec()) { return rollback(outbox.lastError().text()); }
        }
        // A time match can be a second contact or an updated confirmation.
        // Report these to the operator and retain both records.
        nearTime.bindValue(0, call);
        nearTime.bindValue(1, utc - kWindowSeconds);
        nearTime.bindValue(2, utc + kWindowSeconds);
        nearTime.bindValue(3, insert.lastInsertId());
        if (!nearTime.exec()) { return rollback(nearTime.lastError().text()); }
        while (nearTime.next()) {
            const auto candidates = AdifLog::parse(nearTime.value(0).toByteArray());
            if (candidates.size() == 1 && AdifLog::isSameQso(entry, candidates.first())) {
                ++pending.similar;
                break;
            }
        }
        if (nearTime.lastError().isValid()) { return rollback(nearTime.lastError().text()); }
        nearTime.finish();
        // Release the write lock before asking about a single live contact.
        if (!allowSimilar && pending.similar) {
            if (!m_db.rollback()) { return fail(m_db.lastError().text()); }
            result.similar = 1;
            return true;
        }
    }
    const qint64 id = insert.lastInsertId().toLongLong();
    if (!m_replica && !destination.isEmpty() && pending.inserted) {
        if (!ensureQueue()) { return rollback(m_error); }
        QSqlQuery queue(m_db);
        queue.prepare("INSERT INTO wavelog_pending(destination,contact_id) VALUES(?,?)");
        queue.addBindValue(destination);
        queue.addBindValue(id);
        if (!queue.exec()) { return rollback(queue.lastError().text()); }
    }
    if (!m_db.commit()) { return rollback(m_db.lastError().text()); }
    if (savedId && pending.inserted) { *savedId = id; }
    result = pending;
    return true;
}

// The master sequence is the immutable contacts.id. The current logbook
// supports appends and imports only. Neither endpoint copies SQLite files.
bool LogbookStore::configureReplica()
{
    QSqlQuery query(m_db);
    if (query.exec("SELECT 1 FROM core_cursor WHERE singleton=1") && query.next()) { return true; }
    if (!query.exec("CREATE TABLE IF NOT EXISTS pending_core("
                    "contact_id INTEGER PRIMARY KEY REFERENCES contacts(id),live INTEGER NOT NULL)")
        || !query.exec("CREATE TABLE IF NOT EXISTS core_cursor("
                       "singleton INTEGER PRIMARY KEY CHECK(singleton=1),book TEXT NOT NULL,seq INTEGER NOT NULL)")
        || !query.exec("INSERT OR IGNORE INTO core_cursor VALUES(1,'',0)")) {
        return fail(query.lastError().text());
    }
    return true;
}

bool LogbookStore::readBatch(bool outbox, qint64 after, QJsonArray& rows)
{
    QSqlQuery query(m_db);
    const QString sql = outbox
        ? "SELECT c.id,c.adif,p.live FROM pending_core p JOIN contacts c ON c.id=p.contact_id "
          "WHERE p.contact_id>? ORDER BY p.contact_id LIMIT ?"
        : "SELECT id,adif,0 FROM contacts WHERE id>? ORDER BY id LIMIT ?";
    if (!query.prepare(sql)) { return fail(query.lastError().text()); }
    query.addBindValue(after);
    query.addBindValue(kBatch);
    if (!query.exec()) { return fail(query.lastError().text()); }
    int bytes = 0;
    while (query.next()) {
        const QByteArray adif = query.value(1).toByteArray();
        const QString data = QString::fromLatin1(adif.toBase64());
        if (data.size() > 192 * 1024) { return fail("Contact too large for Core sync."); }
        bytes += data.size();
        if (bytes > 192 * 1024) { break; }
        rows.append(QJsonObject{{"id", query.value(0).toString()}, {"adif", data},
                                {"live", query.value(2).toBool()}});
    }
    if (query.lastError().isValid()) { return fail(query.lastError().text()); }
    return true;
}

bool LogbookStore::request(QJsonObject& packet)
{
    if (!m_replica) { return fail("A Core logbook cannot be used as a client copy."); }
    if (refusedAsDamaged()) { return false; } // What it holds may not be what was logged.
    QSqlQuery query(m_db);
    if (!query.exec("SELECT book,seq FROM core_cursor WHERE singleton=1") || !query.next()) {
        return fail(query.lastError().text());
    }
    QJsonArray rows;
    if (!readBatch(true, 0, rows)) { return false; }
    packet = {{"book", query.value(0).toString()}, {"after", query.value(1).toString()}, {"rows", rows}};
    return true;
}

bool LogbookStore::writeBatch(const QJsonArray& rows, const QString& destination, int& added)
{
    if (rows.size() > kBatch) { return fail("Invalid logbook batch."); }
    QSqlQuery insert(m_db);
    if (!prepareInsert(insert)) { return fail(insert.lastError().text()); }
    qint64 previous = 0;
    for (const auto& item : rows) {
        const QJsonObject row = item.toObject();
        const qint64 id = row.value("id").toString().toLongLong();
        const QByteArray data = QByteArray::fromBase64(row.value("adif").toString().toLatin1(),
                                                       QByteArray::AbortOnBase64DecodingErrors);
        if (id <= previous || data.isEmpty() || data.size() > 144 * 1024 || !row.value("live").isBool()) {
            return fail("Invalid logbook record.");
        }
        previous = id;
        const auto parsed = AdifLog::parse(data);
        if (parsed.size() != 1 || !parsed.first().isValid() || !parsed.first().timeOn.isValid()) {
            return fail("Invalid ADIF in shared logbook.");
        }
        const auto& e = parsed.first();
        if (!insertContact(insert, e, e.toAdifRecord().toUtf8())) { return fail(insert.lastError().text()); }
        if (!insert.numRowsAffected()) { continue; }
        ++added;
        if (!m_replica && !destination.isEmpty() && row.value("live").toBool()) {
            if (!ensureQueue()) { return false; }
            QSqlQuery queue(m_db);
            queue.prepare("INSERT INTO wavelog_pending(destination,contact_id) VALUES(?,?)");
            queue.addBindValue(destination);
            queue.addBindValue(insert.lastInsertId());
            if (!queue.exec()) { return fail(queue.lastError().text()); }
        }
    }
    return true;
}

bool LogbookStore::bookAndLastId(QString& book, qint64& lastId)
{
    QSqlQuery query(m_db);
    if (m_schema == 1
        && (!query.exec("CREATE TABLE IF NOT EXISTS book_identity (singleton INTEGER PRIMARY KEY,book TEXT)")
            || !query.exec("INSERT OR IGNORE INTO book_identity VALUES(1,lower(hex(randomblob(16))))"))) {
        return fail(query.lastError().text());
    }
    const QString source = m_schema == 1 ? "(SELECT book FROM book_identity WHERE singleton=1)"
                                         : "(SELECT value FROM meta WHERE key='book')";
    if (!query.exec("SELECT " + source + ",coalesce((SELECT max(id) FROM contacts),0)") || !query.next()) {
        return fail(query.lastError().text());
    }
    book = query.value(0).toString();
    lastId = query.value(1).toLongLong();
    return !book.isEmpty() || fail("The logbook has no identity.");
}

bool LogbookStore::exchange(const QJsonObject& packet, QJsonObject& reply, const QString& destination)
{
    bool ok = false;
    const qint64 after = packet.value("after").toString().toLongLong(&ok);
    if (m_replica || !ok || after < 0 || !packet.value("rows").isArray()
        || !packet.value("book").isString()) { return fail("Invalid logbook request."); }
    if (!begin()) { return false; }
    const auto rollback = [this](const QString& reason) {
        m_db.rollback();
        return fail(reason);
    };
    QString book;
    qint64 lastId = 0;
    if (!bookAndLastId(book, lastId)) { return rollback(m_error); }
    const QString requested = packet.value("book").toString();
    if ((!requested.isEmpty() && requested != book) || after > lastId) {
        return rollback("The Core logbook changed. Existing copy preserved.");
    }
    int added = 0;
    QJsonArray rows;
    if (!writeBatch(packet.value("rows").toArray(), destination, added) || !readBatch(false, after, rows)) {
        m_db.rollback();
        return false;
    }
    if (!m_db.commit()) { m_db.rollback(); return fail("Cannot commit shared contacts."); }
    reply = {{"book", book}, {"after", QString::number(after)}, {"rows", rows}, {"added", added}};
    return true;
}

bool LogbookStore::acknowledge(const QJsonObject& packet, const QJsonObject& reply, int& added)
{
    added = 0;
    const QString book = reply.value("book").toString();
    const QString old = packet.value("book").toString();
    const QString after = packet.value("after").toString();
    const auto rows = reply.value("rows").toArray();
    if (!m_replica || book.isEmpty() || (!old.isEmpty() && book != old)
        || !reply.value("rows").isArray() || reply.value("after").toString() != after
        || (!rows.isEmpty() && rows.first().toObject().value("id").toString().toLongLong() <= after.toLongLong())) {
        return fail("Unexpected Core logbook response.");
    }
    if (rows.isEmpty() && packet.value("rows").toArray().isEmpty() && old == book) { return true; }
    if (!begin()) { return false; }
    const auto rollback = [this](QString reason) { m_db.rollback(); return fail(reason); };
    QSqlQuery query(m_db);
    query.prepare("UPDATE core_cursor SET book=?,seq=? WHERE singleton=1 AND book=? AND seq=?");
    query.addBindValue(book);
    query.addBindValue(rows.isEmpty() ? after : rows.last().toObject().value("id").toString());
    query.addBindValue(old);
    query.addBindValue(after);
    if (!query.exec() || query.numRowsAffected() != 1) { return rollback("Stale Core reply."); }
    if (m_schema >= 2) {
        query.prepare("UPDATE meta SET value=? WHERE key='book'");
        query.addBindValue(book);
        if (!query.exec()) { return rollback(query.lastError().text()); }
    }
    int inserted = 0;
    if (!writeBatch(rows, {}, inserted)) { return rollback(m_error); }
    query.prepare("DELETE FROM pending_core WHERE contact_id=?");
    for (const auto& item : packet.value("rows").toArray()) {
        query.bindValue(0, item.toObject().value("id").toString());
        if (!query.exec()) { return rollback(query.lastError().text()); }
    }
    if (!m_db.commit()) { return rollback("Cannot save local copy."); }
    added = inserted;
    return true;
}

bool LogbookStore::historySince(qint64 id, QVector<HistoryRow>& rows)
{
    rows.clear();
    if (m_damaged) {
        for (const ReadableContact& row : readableContacts()) {
            const LogEntry& e = row.contact.entry;
            if (row.contact.id <= id) { continue; }
            rows.append(HistoryRow{row.contact.id, e.call.trimmed().toUpper(), e.timeOn.toSecsSinceEpoch(),
                                  e.band.trimmed().toLower(), e.mode.trimmed().toUpper(), row.adif});
        }
        std::sort(rows.begin(), rows.end(), [](const HistoryRow& a, const HistoryRow& b) { return a.id < b.id; });
        return true;
    }
    QSqlQuery query(m_db);
    query.setForwardOnly(true);
    // Only fetch the full record if the band needs inferring or normalization.
    if (!query.prepare("SELECT id,callsign,utc,band,mode,"
                       "CASE WHEN lower(band) NOT LIKE '%m' OR band IS NULL THEN adif END "
                       "FROM contacts WHERE id>? ORDER BY id")) {
        return fail(query.lastError().text());
    }
    query.addBindValue(id);
    if (!query.exec()) { return fail(query.lastError().text()); }
    while (query.next()) {
        rows.append(HistoryRow{query.value(0).toLongLong(), query.value(1).toString(),
                              query.value(2).toLongLong(), query.value(3).toString().trimmed().toLower(),
                              query.value(4).toString().trimmed().toUpper(), query.value(5).toByteArray()});
    }
    if (query.lastError().isValid()) { return fail(query.lastError().text()); }
    return true;
}

bool LogbookStore::page(const QString& call, int offset, int limit, QVector<Contact>& rows, int& total)
{
    rows.clear();
    total = 0;
    m_error.clear();
    const QString needle = call.trimmed().toUpper();
    if (m_damaged) {
        for (const ReadableContact& row : readableContacts()) {
            if (!row.contact.entry.call.trimmed().toUpper().contains(needle)) { continue; }
            if (total++ >= offset && (limit < 0 || rows.size() < limit)) { rows.append(row.contact); }
        }
        return true;
    }
    const QString filter = needle.isEmpty() ? QString() : QStringLiteral(" WHERE instr(callsign, ?) > 0");
    QSqlQuery query(m_db);
    if (!query.prepare("SELECT count(*) FROM contacts" + filter)) { return fail(query.lastError().text()); }
    if (!needle.isEmpty()) { query.addBindValue(needle); }
    if (!query.exec() || !query.next()) { return fail(query.lastError().text()); }
    total = query.value(0).toInt();
    query.finish();
    if (!query.prepare("SELECT id,adif FROM contacts" + filter + " ORDER BY utc DESC,id DESC LIMIT ? OFFSET ?")) {
        return fail(query.lastError().text());
    }
    if (!needle.isEmpty()) { query.addBindValue(needle); }
    query.addBindValue(limit);
    query.addBindValue(offset);
    if (!query.exec()) { return fail(query.lastError().text()); }
    while (query.next()) {
        const auto parsed = AdifLog::parse(query.value(1).toByteArray());
        if (parsed.size() != 1) { return fail("Unreadable contact in logbook."); }
        rows.append(Contact{query.value(0).toLongLong(), parsed.first()});
    }
    if (query.lastError().isValid()) { return fail(query.lastError().text()); }
    return true;
}

bool LogbookStore::exportAdif(const QString& path)
{
    if (QFileInfo(path) == QFileInfo(m_db.databaseName())) {
        return fail("Choose an ADIF file outside the logbook database.");
    }
    QVector<Contact> rows;
    int total = 0;
    if (!page({}, 0, -1, rows, total)) { return false; }
    QVector<LogEntry> entries;
    entries.reserve(rows.size());
    for (auto it = rows.crbegin(); it != rows.crend(); ++it) { entries.append(it->entry); }
    return AdifLog::write(path, entries, &m_error);
}

} // namespace NereusSDR
