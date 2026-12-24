// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original figures about the station log for a support bundle.
#include "LogbookCounts.h"
#include "ServiceQueue.h"
#include "core/LogbookStore.h"

#include <QDateTime>
#include <QMap>
#include <QSqlQuery>
#include <QTimeZone>

namespace NereusSDR {

QJsonObject LogbookCounts::in(LogbookStore& store)
{
    QJsonObject out{{"open", store.m_db.isOpen()}, {"schema", store.m_schema}, {"damaged", store.damaged()},
                    {"readAndAddOnly", store.readAndAddOnly()}};
    if (!store.m_db.isOpen()) { return out; }
    QSqlQuery query(store.m_db);
    const auto count = [&](const char* name, const char* sql) {
        if (store.ask(query, QString::fromLatin1(sql)) && query.next()) { out.insert(QLatin1StringView(name), query.value(0).toLongLong()); }
    };
    if (store.m_schema < 2) {
        count("contacts", "SELECT count(*) FROM contacts");
        return out;
    }
    count("contacts", "SELECT count(*) FROM contacts WHERE deleted_at IS NULL");
    count("deleted", "SELECT count(*) FROM contacts WHERE deleted_at IS NOT NULL");
    count("changes", "SELECT count(*) FROM changes");
    count("locations", "SELECT count(*) FROM locations");
    count("views", "SELECT count(*) FROM views");
    count("alerts", "SELECT count(*) FROM alerts");
    count("activations", "SELECT count(*) FROM activations");
    count("contests", "SELECT count(*) FROM contest_sessions");

    if (store.ask(query, "SELECT kind,count(*) FROM questions WHERE answered_at IS NULL GROUP BY kind")) {
        QJsonObject questions;
        while (query.next()) {
            const std::optional<QuestionKind> kind = LogbookStore::questionNamed(query.value(0).toString());
            questions.insert(kind ? LogbookStore::nameOf(*kind) : QStringLiteral("other"), query.value(1).toLongLong());
        }
        out.insert("openQuestions", questions);
    }

    // By service, and never by destination, which can be an address or an account.
    QMap<QString, QJsonObject> services;
    const auto of = [&services](const QVariant& id) -> QJsonObject& {
        const QString name = id.toString();
        return services[serviceName(name).isEmpty() ? QStringLiteral("other") : name];
    };
    if (store.ask(query, "SELECT q.service,count(*),sum(q.last_refusal IS NOT NULL),max(q.attempts) FROM service_queue q "
                         "GROUP BY q.service")) {
        while (query.next()) {
            QJsonObject& service = of(query.value(0));
            service.insert("queued", query.value(1).toLongLong());
            service.insert("refusedContacts", query.value(2).toLongLong());
            service.insert("mostAttempts", query.value(3).toInt());
        }
    }
    if (store.ask(query, "SELECT service,last_problem,attempts,last_success FROM service_state")) {
        while (query.next()) {
            QJsonObject& service = of(query.value(0));
            QJsonObject problems = service.value("problems").toObject();
            if (const QString kind = ServiceQueue::kindOf(query.value(1).toString()); !kind.isEmpty()) {
                problems.insert(kind, problems.value(kind).toInt() + 1);
            }
            service.insert("problems", problems);
            service.insert("failuresInARow", qMax(service.value("failuresInARow").toInt(), query.value(2).toInt()));
            const QString last = query.value(3).isNull() ? QString()
                : QDateTime::fromSecsSinceEpoch(query.value(3).toLongLong(), QTimeZone::utc()).toString(Qt::ISODate);
            if (last > service.value("lastSuccess").toString()) { service.insert("lastSuccess", last); }
        }
    }
    // Without what an account from before had (ServiceLog::useAccount).
    if (store.ask(query, "SELECT service,count(*) FROM service_sent WHERE instr(service,'#')=0 GROUP BY service")) {
        while (query.next()) { of(query.value(0)).insert("sent", query.value(1).toLongLong()); }
    }
    if (store.ask(query, "SELECT service,count(*) FROM unmatched_confirmations GROUP BY service")) {
        while (query.next()) { of(query.value(0)).insert("confirmationsWithoutContact", query.value(1).toLongLong()); }
    }
    QJsonObject byService;
    for (auto it = services.cbegin(); it != services.cend(); ++it) { byService.insert(it.key(), it.value()); }
    out.insert("services", byService);
    return out;
}

} // namespace NereusSDR
