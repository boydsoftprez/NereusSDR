// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of what eQSL has and is to get.
#include "EqslLog.h"
#include "core/LogbookStore.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>

namespace NereusSDR {
namespace {

const QString& service()
{
    static const QString name = QString::fromLatin1(EqslLog::kService);
    return name;
}
const QString& destination()
{
    static const QString name = QString::fromLatin1(EqslLog::kDestination);
    return name;
}

// SQL would take a null string for NULL.
QString text(const QString& value) { return value.isNull() ? QStringLiteral("") : value; }

// Of `c`, a contact. Another program may have sent it, and says so in ADIF.
constexpr auto kNotSent = "c.deleted_at IS NULL AND CAST(c.adif AS TEXT) NOT LIKE '%<EQSL_QSL_SENT:1>Y%' "
                          "AND NOT EXISTS(SELECT 1 FROM service_sent s WHERE s.service='eqsl' AND s.uid=c.uid)";
constexpr auto kWaiting = "FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                          "JOIN service_places p ON p.service=q.service AND p.place=coalesce(c.location_id,'') "
                          "WHERE q.service=? AND q.destination=? AND c.deleted_at IS NULL AND q.last_refusal IS NULL "
                          "AND p.name<>''";

} // namespace

std::optional<QString> EqslLog::resume(const QString& where)
{
    m_store.m_error.clear();
    if (!m_store.hasHistory()) {
        m_store.fail(QStringLiteral("This cannot be used until the logbook is upgraded."));
        return std::nullopt;
    }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT coalesce(resume,'') FROM service_state WHERE service=? AND destination=?",
                     {service(), where})) { return std::nullopt; }
    return query.next() ? query.value(0).toString() : QString();
}

bool EqslLog::setResume(const QString& where, const QString& resume)
{
    if (!m_store.beginRows()) { return false; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "INSERT INTO service_state(service,destination,resume) VALUES(?,?,?) "
                            "ON CONFLICT(service,destination) DO UPDATE SET resume=excluded.resume",
                     {service(), where, text(resume)})) {
        m_store.m_db.rollback();
        return false;
    }
    query.finish();
    return m_store.commit(false);
}

std::optional<EqslLog::Sending> EqslLog::sending()
{
    const std::optional<QString> stored = resume(destination());
    if (!stored) { return std::nullopt; }
    const QJsonObject json = QJsonDocument::fromJson(stored->toUtf8()).object();
    return Sending{json.value("on").toBool(), json.value("from").toInteger(), json.value("after").toInteger(),
                   json.value("olderTo").toInteger()};
}

bool EqslLog::save(const Sending& sending)
{
    const QJsonObject json{{"on", sending.on}, {"from", sending.from}, {"after", sending.after}, {"olderTo", sending.olderTo}};
    return setResume(destination(), QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)));
}

std::optional<bool> EqslLog::isOn()
{
    const std::optional<Sending> now = sending();
    return now ? std::optional(now->on) : std::nullopt;
}

std::optional<int> EqslLog::older(const QDateTime& today)
{
    if (!sending()) { return std::nullopt; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT count(*) FROM contacts c WHERE c.utc<? AND " + QString::fromLatin1(kNotSent),
                     {today.toSecsSinceEpoch()}) || !query.next()) { return std::nullopt; }
    return query.value(0).toInt();
}

bool EqslLog::turnOn(const QDateTime& today, bool older)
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

bool EqslLog::turnOff() { return save({}) && clearQueue(); }

// The log is gone through from the start when it is turned on.
bool EqslLog::clearQueue()
{
    if (!m_store.beginRows()) { return false; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "DELETE FROM service_queue WHERE service=? AND destination=?", {service(), destination()})) {
        m_store.m_db.rollback();
        return false;
    }
    query.finish();
    return m_store.commit(false);
}

std::optional<bool> EqslLog::takeNew()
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
                                + QString::fromLatin1(kNotSent)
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
    if (!found.isEmpty() && !ServiceQueue(m_store, service(), destination()).add(found)) { return std::nullopt; }
    now->after = reached;
    if (!save(*now)) { return std::nullopt; }
    return reached < last;
}

std::optional<QVector<EqslLog::Place>> EqslLog::places()
{
    if (!sending()) { return std::nullopt; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT n.place,coalesce(p.name,''),(SELECT count(*) FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                            "WHERE q.service=? AND q.destination=? AND c.deleted_at IS NULL AND coalesce(c.location_id,'')=n.place) "
                            "FROM (SELECT DISTINCT coalesce(location_id,'') AS place FROM contacts WHERE deleted_at IS NULL "
                            "UNION SELECT place FROM service_places WHERE service=?) n "
                            "LEFT JOIN service_places p ON p.service=? AND p.place=n.place ORDER BY n.place COLLATE NOCASE",
                     {service(), destination(), service(), service()})) { return std::nullopt; }
    QVector<Place> out;
    while (query.next()) { out.append({query.value(0).toString(), query.value(1).toString(), query.value(2).toInt()}); }
    return out;
}

bool EqslLog::setNickname(const QString& place, const QString& nickname)
{
    if (!m_store.beginRows()) { return false; }
    QSqlQuery query(m_store.m_db);
    const bool ok = nickname.isEmpty()
        ? m_store.ask(query, "DELETE FROM service_places WHERE service=? AND place=?", {service(), text(place)})
        : m_store.ask(query, "INSERT OR REPLACE INTO service_places(service,place,name) VALUES(?,?,?)",
                      {service(), text(place), nickname});
    if (!ok) {
        m_store.m_db.rollback();
        return false;
    }
    query.finish();
    return m_store.commit(false);
}

std::optional<EqslLog::Batch> EqslLog::nextBatch(const QSet<QString>& notThese, int most)
{
    if (!sending()) { return std::nullopt; }
    Batch out;
    QVariantList mine{service(), destination()};
    for (const QString& nickname : notThese) { mine << nickname; }
    const QString others = notThese.isEmpty() ? QString()
        : " AND p.name NOT IN (?" + QStringLiteral(",?").repeated(notThese.size() - 1) + ")";
    QSqlQuery query(m_store.m_db);
    // The ones tried least go first, as in ServiceQueue::look.
    if (!m_store.ask(query, "SELECT p.name " + QString::fromLatin1(kWaiting) + others + " ORDER BY q.attempts,q.id LIMIT 1", mine)) {
        return std::nullopt;
    }
    if (!query.next()) { return out; }
    out.nickname = query.value(0).toString();
    query.finish();
    if (!m_store.ask(query, "SELECT q.id,c.id,q.uid,q.action,q.attempts,c.adif " + QString::fromLatin1(kWaiting)
                                + " AND p.name=? ORDER BY q.attempts,q.id LIMIT ?",
                     {service(), destination(), out.nickname, most})) { return std::nullopt; }
    while (query.next()) {
        out.contacts.append({query.value(0).toLongLong(), query.value(1).toLongLong(), QUuid(query.value(2).toString()),
                             query.value(3).toString(), query.value(4).toInt(), query.value(5).toByteArray()});
    }
    if (query.lastError().isValid()) {
        m_store.failDatabase(query.lastError(), false);
        return std::nullopt;
    }
    return out;
}

bool EqslLog::sent(const QVector<ServiceQueue::Contact>& contacts, const QDateTime& now)
{
    if (!m_store.beginRows()) { return false; }
    for (const ServiceQueue::Contact& contact : contacts) {
        QSqlQuery query(m_store.m_db);
        if (!m_store.ask(query, "INSERT OR IGNORE INTO service_sent(service,uid,at) VALUES(?,?,?)",
                         {service(), contact.uid.toString(QUuid::WithoutBraces), now.toSecsSinceEpoch()})) {
            m_store.m_db.rollback();
            return false;
        }
    }
    return m_store.commit(false);
}

std::optional<QString> EqslLog::since(const QString& nickname) { return resume(inbox(nickname)); }

bool EqslLog::setSince(const QString& nickname, const QString& since) { return setResume(inbox(nickname), since); }

} // namespace NereusSDR
