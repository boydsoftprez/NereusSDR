// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of what eQSL has and is to get.
#include "EqslLog.h"
#include "core/LogbookStore.h"

#include <QSqlError>
#include <QSqlQuery>

namespace NereusSDR {
namespace {

// SQL would take a null string for NULL.
QString text(const QString& value) { return value.isNull() ? QStringLiteral("") : value; }

constexpr auto kWaiting = "FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                          "JOIN service_places p ON p.service=q.service AND p.place=coalesce(c.location_id,'') "
                          "WHERE q.service=? AND q.destination=? AND c.deleted_at IS NULL AND q.last_refusal IS NULL "
                          "AND p.name<>''";

} // namespace

EqslLog::EqslLog(LogbookStore& store)
    : ServiceLog(store, QString::fromLatin1(kService), QString::fromLatin1(kDestination), {QStringLiteral("<EQSL_QSL_SENT:1>Y")})
{
}

std::optional<QVector<EqslLog::Place>> EqslLog::places()
{
    if (!isOn()) { return std::nullopt; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT n.place,coalesce(p.name,''),(SELECT count(*) FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                            "WHERE q.service=? AND q.destination=? AND c.deleted_at IS NULL AND coalesce(c.location_id,'')=n.place) "
                            "FROM (SELECT DISTINCT coalesce(location_id,'') AS place FROM contacts WHERE deleted_at IS NULL "
                            "UNION SELECT place FROM service_places WHERE service=?) n "
                            "LEFT JOIN service_places p ON p.service=? AND p.place=n.place ORDER BY n.place COLLATE NOCASE",
                     {m_service, m_destination, m_service, m_service})) { return std::nullopt; }
    QVector<Place> out;
    while (query.next()) { out.append({query.value(0).toString(), query.value(1).toString(), query.value(2).toInt()}); }
    return out;
}

bool EqslLog::setNickname(const QString& place, const QString& nickname)
{
    if (!m_store.beginRows()) { return false; }
    QSqlQuery query(m_store.m_db);
    const bool ok = nickname.isEmpty()
        ? m_store.ask(query, "DELETE FROM service_places WHERE service=? AND place=?", {m_service, text(place)})
        : m_store.ask(query, "INSERT OR REPLACE INTO service_places(service,place,name) VALUES(?,?,?)",
                      {m_service, text(place), nickname});
    if (!ok) {
        m_store.m_db.rollback();
        return false;
    }
    query.finish();
    return m_store.commit(false);
}

std::optional<EqslLog::Batch> EqslLog::nextBatch(const QSet<QString>& notThese, int most)
{
    if (!isOn()) { return std::nullopt; }
    Batch out;
    QVariantList mine{m_service, m_destination};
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
                     {m_service, m_destination, out.nickname, most})) { return std::nullopt; }
    while (query.next()) {
        out.contacts.append({query.value(0).toLongLong(), query.value(1).toLongLong(), QUuid(query.value(2).toString()),
                             query.value(3).toString(), query.value(4).toInt(), query.value(5).toByteArray(), 0, false, {}});
    }
    if (query.lastError().isValid()) {
        m_store.failDatabase(query.lastError(), false);
        return std::nullopt;
    }
    return out;
}

bool EqslLog::sent(const QVector<ServiceQueue::Contact>& contacts, const QDateTime& now)
{
    QVector<Sent> out;
    for (const ServiceQueue::Contact& contact : contacts) { out.append({contact.uid, 0, {}}); }
    return ServiceLog::sent(out, now);
}

std::optional<QString> EqslLog::since(const QString& nickname) { return resume(inbox(nickname)); }

bool EqslLog::setSince(const QString& nickname, const QString& since) { return setResume(inbox(nickname), since); }

} // namespace NereusSDR
