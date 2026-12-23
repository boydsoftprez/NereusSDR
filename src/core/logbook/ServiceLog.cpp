// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of what a logging service has and is to get.
#include "ServiceLog.h"
#include "core/LogbookStore.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>

namespace NereusSDR {
namespace {

// SQL would take a null string for NULL.
QString text(const QString& value) { return value.isNull() ? QStringLiteral("") : value; }

// What a service is told of a contact. Cards and confirmations are not.
bool isTold(const QString& field) { return !field.startsWith(u"APP_") && !field.contains(u"QSL"); }

} // namespace

ServiceLog::ServiceLog(LogbookStore& store, const QString& service, const QString& destination, const QStringList& marks,
                       const QString& lacks)
    : m_store(store), m_service(service), m_destination(destination), m_notSent(QStringLiteral("c.deleted_at IS NULL"))
{
    for (const QString& mark : marks) { m_notSent += " AND CAST(c.adif AS TEXT) NOT LIKE '%" + mark + "%'"; }
    if (!lacks.isEmpty()) { m_notSent += " AND " + lacks; }
    m_notSent += " AND NOT EXISTS(SELECT 1 FROM service_sent s WHERE s.service='" + service + "' AND s.uid=c.uid)";
}

std::optional<QString> ServiceLog::resume(const QString& where)
{
    m_store.m_error.clear();
    if (!m_store.hasHistory()) {
        m_store.fail(QStringLiteral("This cannot be used until the logbook is upgraded."));
        return std::nullopt;
    }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT coalesce(resume,'') FROM service_state WHERE service=? AND destination=?",
                     {m_service, where})) { return std::nullopt; }
    return query.next() ? query.value(0).toString() : QString();
}

bool ServiceLog::setResume(const QString& where, const QString& resume)
{
    if (!m_store.beginRows()) { return false; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "INSERT INTO service_state(service,destination,resume) VALUES(?,?,?) "
                            "ON CONFLICT(service,destination) DO UPDATE SET resume=excluded.resume",
                     {m_service, where, text(resume)})) {
        m_store.m_db.rollback();
        return false;
    }
    query.finish();
    return m_store.commit(false);
}

std::optional<ServiceLog::Sending> ServiceLog::sending()
{
    const std::optional<QString> stored = resume(m_destination);
    if (!stored) { return std::nullopt; }
    const QJsonObject json = QJsonDocument::fromJson(stored->toUtf8()).object();
    return Sending{json.value("on").toBool(), json.value("from").toInteger(), json.value("after").toInteger(),
                   json.value("olderTo").toInteger()};
}

bool ServiceLog::save(const Sending& sending)
{
    const QJsonObject json{{"on", sending.on}, {"from", sending.from}, {"after", sending.after}, {"olderTo", sending.olderTo}};
    return setResume(m_destination, QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)));
}

std::optional<bool> ServiceLog::isOn()
{
    const std::optional<Sending> now = sending();
    return now ? std::optional(now->on) : std::nullopt;
}

std::optional<int> ServiceLog::older(const QDateTime& today)
{
    if (!sending()) { return std::nullopt; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT count(*) FROM contacts c WHERE c.utc<? AND " + m_notSent,
                     {today.toSecsSinceEpoch()}) || !query.next()) { return std::nullopt; }
    return query.value(0).toInt();
}

bool ServiceLog::turnOn(const QDateTime& today, bool older)
{
    if (!sending()) { return false; }
    Sending next{true, older ? 0 : today.toSecsSinceEpoch(), 0, 0};
    if (older) {
        QSqlQuery query(m_store.m_db);
        if (!m_store.ask(query, "SELECT coalesce(max(id),0) FROM contacts") || !query.next()) { return false; }
        next.olderTo = query.value(0).toLongLong();
    }
    return clearQueue() && save(next);
}

bool ServiceLog::turnOff() { return save({}) && clearQueue(); }

// The log is gone through from the start when it is turned on.
bool ServiceLog::clearQueue()
{
    if (!m_store.beginRows()) { return false; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "DELETE FROM service_queue WHERE service=? AND destination=?", {m_service, m_destination})) {
        m_store.m_db.rollback();
        return false;
    }
    query.finish();
    return m_store.commit(false);
}

std::optional<bool> ServiceLog::takeNew()
{
    std::optional<Sending> now = sending();
    if (!now) { return std::nullopt; }
    if (!now->on) { return false; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT coalesce(max(id),0) FROM contacts") || !query.next()) { return std::nullopt; }
    const qint64 last = query.value(0).toLongLong();
    query.finish();
    if (last <= now->after) { return false; }
    // A contact that is older than the history has no entry there.
    if (!m_store.ask(query, "SELECT c.id,c.uid FROM contacts c WHERE c.id>? AND c.id<=? AND (?=0 OR c.utc>=?) AND "
                                + m_notSent
                                + " AND (c.id<=? OR coalesce((SELECT source FROM changes h WHERE h.uid=c.uid AND h.kind='add' "
                                  "ORDER BY h.seq LIMIT 1),'operator') IN ('operator','old-device','wsjtx')) "
                                  "ORDER BY c.id LIMIT ?",
                     {now->after, last, now->from, now->from, now->olderTo,
                      LogbookStore::kBatch})) { return std::nullopt; }
    QVector<QUuid> found;
    qint64 reached = last;
    while (query.next()) {
        found.append(QUuid(query.value(1).toString()));
        if (found.size() == LogbookStore::kBatch) { reached = query.value(0).toLongLong(); }
    }
    if (query.lastError().isValid()) {
        m_store.failDatabase(query.lastError(), false);
        return std::nullopt;
    }
    query.finish();
    // In this order nothing is missed when it ends in between, and one that is
    // in the queue is not put there twice.
    if (!found.isEmpty() && !ServiceQueue(m_store, m_service, m_destination).add(found)) { return std::nullopt; }
    now->after = reached;
    if (!save(*now)) { return std::nullopt; }
    return reached < last;
}

bool ServiceLog::sent(const QVector<Sent>& contacts, const QDateTime& now)
{
    if (!m_store.beginRows()) { return false; }
    for (const Sent& contact : contacts) {
        QSqlQuery query(m_store.m_db);
        if (!m_store.ask(query, "INSERT OR IGNORE INTO service_sent(service,uid,at,rev,number) VALUES(?,?,?,?,?)",
                         {m_service, contact.uid.toString(QUuid::WithoutBraces), now.toSecsSinceEpoch(),
                          contact.rev > 0 ? QVariant(contact.rev) : QVariant(), text(contact.number)})) {
            m_store.m_db.rollback();
            return false;
        }
    }
    return m_store.commit(false);
}

std::optional<QString> ServiceLog::numberOf(const QUuid& uid)
{
    m_store.m_error.clear();
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT coalesce(number,'') FROM service_sent WHERE service=? AND uid=?",
                     {m_service, uid.toString(QUuid::WithoutBraces)})) { return std::nullopt; }
    return query.next() ? query.value(0).toString() : QString();
}

std::optional<QVector<ServiceLog::Changed>> ServiceLog::changedSince()
{
    m_store.m_error.clear();
    if (!m_store.hasHistory()) { return QVector<Changed>(); }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT s.uid,c.deleted_at IS NOT NULL,h.fields FROM service_sent s JOIN contacts c ON c.uid=s.uid "
                            "LEFT JOIN changes h ON h.uid=s.uid AND h.rev>s.rev AND h.kind='edit' "
                            "AND h.source NOT IN ('lotw','eqsl','qrz') "
                            "WHERE s.service=? AND c.rev>s.rev ORDER BY c.utc DESC,c.id DESC,h.seq", {m_service})) {
        return std::nullopt;
    }
    QVector<Changed> out;
    // One that was corrected and put back is as it was sent.
    QString uid;
    bool deleted = false;
    QHash<QString, QPair<QString, QString>> fields;
    const auto finish = [&] {
        bool changed = deleted;
        for (auto it = fields.cbegin(); it != fields.cend(); ++it) { changed = changed || it->first != it->second; }
        if (changed) { out.append({QUuid(uid), deleted}); }
        fields.clear();
    };
    while (query.next()) {
        if (const QString next = query.value(0).toString(); next != uid) {
            if (!uid.isEmpty()) { finish(); }
            uid = next;
            deleted = query.value(1).toBool();
        }
        const QJsonObject json = QJsonDocument::fromJson(query.value(2).toString().toUtf8()).object();
        for (auto it = json.constBegin(); it != json.constEnd(); ++it) {
            if (!isTold(it.key())) { continue; }
            const QJsonArray values = it.value().toArray();
            if (!fields.contains(it.key())) { fields[it.key()].first = values.at(0).toString(); }
            fields[it.key()].second = values.at(1).toString();
        }
    }
    if (query.lastError().isValid()) {
        m_store.failDatabase(query.lastError(), false);
        return std::nullopt;
    }
    if (!uid.isEmpty()) { finish(); }
    return out;
}

} // namespace NereusSDR
