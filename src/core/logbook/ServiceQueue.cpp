// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original queue of contacts for the logging services.
#include "ServiceQueue.h"
#include "core/LogbookStore.h"

#include <QLocale>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimeZone>

#include <algorithm>
#include <iterator>

namespace NereusSDR {
namespace {

constexpr int kWaitsSec[] = {30, 60, 120, 300, 900, 3600};
// No service may ask for more, so a later time means that the clock was wrong.
constexpr qint64 kLongestWaitSec = 24 * 60 * 60;

struct ServiceId {
    const char* id;
    const char* name;
};
constexpr ServiceId kServices[] = {
    {"wavelog", "Wavelog"}, {"qrz", "QRZ"}, {"qrzLogbook", "QRZ logbook"}, {"eqsl", "eQSL"}, {"lotw", "LoTW"},
    {"wsjtx", "WSJT-X"}, {"cluster", "DX cluster"}, {"pota", "POTA"}, {"sota", "SOTAwatch"}};

struct ProblemName {
    ServiceProblem problem;
    const char* name;
};
constexpr ProblemName kProblems[] = {
    {ServiceProblem::KeyRefused, "key-refused"}, {ServiceProblem::NoAnswer, "no-answer"},
    {ServiceProblem::KeyLacksPermission, "key-lacks-permission"}, {ServiceProblem::TooOld, "too-old"},
    {ServiceProblem::PasswordRefused, "password-refused"}, {ServiceProblem::SubscriptionEnded, "subscription-ended"},
    {ServiceProblem::CertificateExpired, "certificate-expired"}, {ServiceProblem::ProgramMissing, "program-missing"},
    {ServiceProblem::NotHeard, "not-heard"}, {ServiceProblem::BadAnswer, "bad-answer"},
    {ServiceProblem::StorageFull, "storage-full"}};

QVariant nameOf(ServiceProblem problem)
{
    for (const ProblemName& known : kProblems) {
        if (known.problem == problem) { return QString::fromLatin1(known.name); }
    }
    return {};
}

ServiceProblem problemNamed(const QString& name)
{
    for (const ProblemName& known : kProblems) {
        if (name == QLatin1StringView(known.name)) { return known.problem; }
    }
    return ServiceProblem::None;
}

QDateTime timeOf(const QVariant& value)
{
    return value.isNull() ? QDateTime() : QDateTime::fromSecsSinceEpoch(value.toLongLong(), QTimeZone::utc());
}

// Everything but the count.
QString wordsFor(const QString& service, ServiceProblem problem, const QString& missing)
{
    const bool wavelog = service == u"wavelog";
    const QString name = service == u"cluster" ? QStringLiteral("The DX cluster") : serviceName(service);
    switch (problem) {
    case ServiceProblem::None:
        return {};
    case ServiceProblem::KeyRefused:
        if (wavelog) {
            return QStringLiteral("Wavelog refused the key. In Wavelog, open your account menu, choose API Keys and make "
                                  "a new key that can read and write. Then enter it in Setup.");
        }
        return QStringLiteral("%1 refused the key. Enter a new one in Setup.").arg(name);
    case ServiceProblem::NoAnswer:
        if (service == u"core") { return QStringLiteral("Core offline."); }
        if (service == u"cluster") {
            return QStringLiteral("The DX cluster does not answer. Check the address or try another one. "
                                  "Logging is not affected.");
        }
        return QStringLiteral("%1 does not answer. NereusSDR keeps trying. Check the address and the network.").arg(name);
    case ServiceProblem::KeyLacksPermission:
        if (!missing.isEmpty()) {
            return QStringLiteral("The %1 key lacks a permission: %2. New contacts still go if the key allows it.")
                .arg(name, missing);
        }
        return QStringLiteral("The %1 key lacks a permission. It needs to read contacts, create and update contacts, "
                              "delete contacts, read station locations, and create and update radios. "
                              "New contacts still go if the key allows it.").arg(name);
    case ServiceProblem::TooOld:
        if (wavelog) {
            return QStringLiteral("This Wavelog is older than 3.1.0. Update it to send corrections and deletions. "
                                  "New contacts still go.");
        }
        return QStringLiteral("This version of %1 is too old. Update it.").arg(name);
    case ServiceProblem::PasswordRefused:
        if (service == u"qrz") {
            return QStringLiteral("QRZ refused the password. Sign in again. Logging continues, and stations you have "
                                  "worked before are still filled in.");
        }
        return QStringLiteral("%1 refused the password. Enter it again.").arg(name);
    case ServiceProblem::SubscriptionEnded:
        return QStringLiteral("The %1 subscription has ended, so the address, grid, photo and QSL details stop. "
                              "Logging continues.").arg(name);
    case ServiceProblem::CertificateExpired:
        return QStringLiteral("The %1 certificate has expired. Renew it in TQSL.").arg(name);
    case ServiceProblem::ProgramMissing:
        return QStringLiteral("TQSL was not found. Install it from the ARRL website, or choose where it is in Setup.");
    case ServiceProblem::NotHeard:
        return QStringLiteral("Nothing has been heard from %1. In its settings, under Reporting, check the UDP server "
                              "address and port, and that logged contacts are sent. %1 keeps its own log.").arg(name);
    case ServiceProblem::BadAnswer:
        return QStringLiteral("%1 sent an answer that NereusSDR cannot use. NereusSDR keeps trying. "
                              "Check the address.").arg(name);
    case ServiceProblem::StorageFull:
        return QStringLiteral("There is no room to save. The contact is not logged.");
    }
    return {};
}

} // namespace

QString serviceName(const QString& id)
{
    for (const ServiceId& known : kServices) {
        if (id == QLatin1StringView(known.id)) { return QString::fromLatin1(known.name); }
    }
    return {};
}

bool isSignInRefused(ServiceProblem problem)
{
    return problem == ServiceProblem::KeyRefused || problem == ServiceProblem::PasswordRefused;
}

QString problemText(const QString& service, ServiceProblem problem, qint64 waiting, const QString& missing)
{
    if (problem == ServiceProblem::None) { return {}; }
    const QString place = service == u"core" ? QStringLiteral(" on this device") : QString();
    const QString count = waiting <= 0 ? QStringLiteral("No contacts are waiting%1.").arg(place)
        : waiting == 1                 ? QStringLiteral("1 contact is waiting%1.").arg(place)
                       : QStringLiteral("%1 contacts are waiting%2.")
                             .arg(QLocale(QLocale::English, QLocale::UnitedStates).toString(waiting), place);
    // WSJT-X holds its own contacts, and one that was not saved is not held.
    const bool held = waiting > 0 && service != u"wsjtx" && problem != ServiceProblem::StorageFull;
    return wordsFor(service, problem, missing) + u' ' + count + (held ? QStringLiteral(" Nothing is lost.") : QString());
}

ServiceQueue::ServiceQueue(LogbookStore& store, const QString& service, const QString& destination)
    : m_store(store), m_service(service), m_destination(destination)
{
}

int ServiceQueue::waitSec(int attempts)
{
    return kWaitsSec[std::clamp(attempts, 1, int(std::size(kWaitsSec))) - 1];
}

bool ServiceQueue::run(const QString& sql, const QVariantList& values)
{
    QSqlQuery query(m_store.m_db);
    return m_store.ask(query, sql, values);
}

// All of it or nothing.
bool ServiceQueue::write(const std::function<bool()>& changes)
{
    m_store.m_error.clear();
    if (!m_store.beginRows()) { return false; }
    if (!changes()) {
        m_store.m_db.rollback();
        return false;
    }
    return m_store.commit(false);
}

std::optional<ServiceQueue::Look> ServiceQueue::look(const QDateTime& now)
{
    m_store.m_error.clear();
    if (!m_store.takeOlderQueue()) { return std::nullopt; }
    Look out;
    QSqlQuery query(m_store.m_db);
    // A contact deleted before it was sent waits, in case it is restored.
    const QString mine = QStringLiteral("FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                                        "WHERE q.service=? AND q.destination=? AND c.deleted_at IS NULL");
    if (!m_store.ask(query, "SELECT count(*),count(q.last_refusal) " + mine, {m_service, m_destination})
        || !query.next()) {
        return std::nullopt;
    }
    out.status.waiting = query.value(0).toInt();
    out.status.refused = query.value(1).toInt();
    if (!m_store.ask(query, "SELECT last_success,next_attempt,attempts,last_problem FROM service_state "
                            "WHERE service=? AND destination=?", {m_service, m_destination})) {
        return std::nullopt;
    }
    if (query.next()) {
        out.status.lastSuccess = timeOf(query.value(0));
        out.status.nextAttempt = timeOf(query.value(1));
        out.status.attempts = query.value(2).toInt();
        out.status.problem = problemNamed(query.value(3).toString());
    }
    if (isSignInRefused(out.status.problem)) { return out; }
    if (const QDateTime at = out.status.nextAttempt; at.isValid() && at > now && now.secsTo(at) <= kLongestWaitSec) {
        return out;
    }
    // The one tried least goes first, so one that the service fails on every
    // time does not hold up the rest.
    if (!m_store.ask(query, "SELECT q.id,c.id,q.uid,q.action,q.attempts,c.adif " + mine
                                + " AND q.last_refusal IS NULL ORDER BY q.attempts,q.id LIMIT 1",
                     {m_service, m_destination})) {
        return std::nullopt;
    }
    if (query.next()) {
        out.next = Contact{query.value(0).toLongLong(), query.value(1).toLongLong(), QUuid(query.value(2).toString()),
                           query.value(3).toString(), query.value(4).toInt(), query.value(5).toByteArray()};
    }
    return out;
}

std::optional<QVector<ServiceQueue::Refusal>> ServiceQueue::refusals()
{
    m_store.m_error.clear();
    if (!m_store.takeOlderQueue()) { return std::nullopt; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT q.uid,c.callsign,q.attempts,q.last_refusal FROM service_queue q "
                            "JOIN contacts c ON c.uid=q.uid WHERE q.service=? AND q.destination=? "
                            "AND c.deleted_at IS NULL AND q.last_refusal IS NOT NULL ORDER BY q.id",
                     {m_service, m_destination})) {
        return std::nullopt;
    }
    QVector<Refusal> out;
    while (query.next()) {
        out.append({QUuid(query.value(0).toString()), query.value(1).toString(), query.value(2).toInt(),
                    query.value(3).toString()});
    }
    return out;
}

bool ServiceQueue::sent(const Contact& contact, const QDateTime& now)
{
    return write([&] {
        return run("DELETE FROM service_queue WHERE id=? AND service=? AND destination=?",
                   {contact.row, m_service, m_destination})
            && run("INSERT INTO service_state(service,destination,last_success) VALUES(?,?,?) "
                   "ON CONFLICT(service,destination) DO UPDATE SET last_success=excluded.last_success,"
                   "next_attempt=NULL,attempts=0,last_problem=NULL",
                   {m_service, m_destination, now.toSecsSinceEpoch()});
    });
}

bool ServiceQueue::refused(const Contact& contact, const QString& reason)
{
    // An empty reason would read as none.
    const QString words = reason.trimmed().isEmpty() ? QStringLiteral("No reason was given.") : reason.trimmed();
    return write([&] {
        return run("UPDATE service_queue SET attempts=attempts+1,last_refusal=? WHERE id=? AND service=? AND destination=?",
                   {words, contact.row, m_service, m_destination})
            && run("UPDATE service_state SET next_attempt=NULL,attempts=0,last_problem=NULL WHERE service=? AND destination=?",
                   {m_service, m_destination});
    });
}

bool ServiceQueue::failed(const Contact& contact, ServiceProblem problem, const QDateTime& now, int retryAfterSec)
{
    return write([&] {
        QSqlQuery query(m_store.m_db);
        if (!m_store.ask(query, "SELECT attempts FROM service_state WHERE service=? AND destination=?",
                         {m_service, m_destination})) {
            return false;
        }
        const int attempts = 1 + (query.next() ? query.value(0).toInt() : 0);
        query.finish();
        const qint64 wait = retryAfterSec > 0 ? std::min<qint64>(retryAfterSec, kLongestWaitSec) : waitSec(attempts);
        const QVariant next = isSignInRefused(problem) ? QVariant() : QVariant(now.toSecsSinceEpoch() + wait);
        return run("UPDATE service_queue SET attempts=attempts+1 WHERE id=? AND service=? AND destination=?",
                   {contact.row, m_service, m_destination})
            && run("INSERT INTO service_state(service,destination,next_attempt,attempts,last_problem) VALUES(?,?,?,?,?) "
                   "ON CONFLICT(service,destination) DO UPDATE SET next_attempt=excluded.next_attempt,"
                   "attempts=excluded.attempts,last_problem=excluded.last_problem",
                   {m_service, m_destination, next, attempts, nameOf(problem)});
    });
}

bool ServiceQueue::retry()
{
    return write([&] {
        QVariantList values{m_service, m_destination};
        return run("UPDATE service_queue SET last_refusal=NULL WHERE service=? AND destination=?", values)
            && run("UPDATE service_state SET next_attempt=NULL,attempts=0,last_problem=NULL WHERE service=? AND destination=? "
                   "AND coalesce(last_problem,'') NOT IN(?,?)",
                   values << nameOf(ServiceProblem::KeyRefused) << nameOf(ServiceProblem::PasswordRefused));
    });
}

bool ServiceQueue::signInReplaced()
{
    return write([&] {
        return run("UPDATE service_state SET next_attempt=NULL,attempts=0,last_problem=NULL "
                   "WHERE service=? AND destination=? AND last_problem IN(?,?)",
                   {m_service, m_destination, nameOf(ServiceProblem::KeyRefused), nameOf(ServiceProblem::PasswordRefused)});
    });
}

} // namespace NereusSDR
