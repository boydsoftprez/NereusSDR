// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original queue of contacts for the logging services.
#include "ServiceQueue.h"
#include "core/LogbookStore.h"

#include <QLocale>
#include <QSqlError>
#include <QSqlQuery>
#include <QSqlRecord>
#include <QTimeZone>

#include <sodium.h>

#include <algorithm>
#include <iterator>

namespace NereusSDR {
namespace {

constexpr int kWaitsSec[] = {30, 60, 120, 300, 900, 3600};
// No service may ask for more, so a later time means that the clock was wrong.
constexpr qint64 kLongestWaitSec = 24 * 60 * 60;
// A contact deleted before it was sent waits, in case it is restored. It is
// not counted, unless it has to be deleted at the service too.
constexpr auto kWaits = "(c.deleted_at IS NULL OR q.action='remove')";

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
    {ServiceProblem::StorageFull, "storage-full"}, {ServiceProblem::StationRefused, "station-refused"},
    {ServiceProblem::AnswerTooLarge, "answer-too-large"}};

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

bool isAboutKey(ServiceProblem problem) { return isSignInRefused(problem) || problem == ServiceProblem::StationRefused; }

// Slow on purpose, so that trying many secrets takes long, and cut so short
// that many secrets have the same one.
constexpr int kFingerprintBytes = 4;
QByteArray fingerprint(const QString& secret, const QByteArray& salt)
{
    const QByteArray text = secret.toUtf8();
    unsigned char whole[crypto_pwhash_BYTES_MIN];
    if (salt.size() != crypto_pwhash_SALTBYTES || sodium_init() < 0
        || crypto_pwhash(whole, sizeof whole, text.constData(), text.size(),
                         reinterpret_cast<const unsigned char*>(salt.constData()), crypto_pwhash_OPSLIMIT_INTERACTIVE,
                         crypto_pwhash_MEMLIMIT_INTERACTIVE, crypto_pwhash_ALG_ARGON2ID13) != 0) {
        return {};
    }
    return QByteArray(reinterpret_cast<const char*>(whole), kFingerprintBytes);
}

// "key-refused:<salt>:<fingerprint>"
QString nameWithKey(ServiceProblem problem, const QString& secret)
{
    QByteArray salt(crypto_pwhash_SALTBYTES, 0);
    if (sodium_init() < 0) { return nameOf(problem).toString(); }
    randombytes_buf(salt.data(), size_t(salt.size()));
    return nameOf(problem).toString() + u':' + QString::fromLatin1(salt.toHex()) + u':'
        + QString::fromLatin1(fingerprint(secret, salt).toHex());
}

bool isAbout(const QString& stored, const QString& secret)
{
    const QStringList parts = stored.split(u':');
    if (parts.size() != 3 || parts.at(2).size() != 2 * kFingerprintBytes) { return false; }
    return fingerprint(secret, QByteArray::fromHex(parts.at(1).toLatin1())).toHex() == parts.at(2).toLatin1();
}

QDateTime timeOf(const QVariant& value)
{
    return value.isNull() ? QDateTime() : QDateTime::fromSecsSinceEpoch(value.toLongLong(), QTimeZone::utc());
}

bool givesConfirmations(const QString& service) { return service == u"qrzLogbook" || service == u"eqsl" || service == u"lotw"; }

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
                              "delete contacts, read your station locations, and create and update radios. "
                              "New contacts still go if the key allows it.").arg(name);
    case ServiceProblem::TooOld:
        if (wavelog && !missing.isEmpty()) {
            return QStringLiteral("This Wavelog is older than 3.1.0 and cannot use this kind of key. Update it, or enter "
                                  "the older kind of key, which can add contacts.");
        }
        if (wavelog) {
            return QStringLiteral("This Wavelog is older than 3.1.0. Update it to send corrections and deletions. "
                                  "New contacts still go.");
        }
        return QStringLiteral("This version of %1 is too old. Update it.").arg(name);
    case ServiceProblem::PasswordRefused:
        if (service == u"qrz") {
            return QStringLiteral("QRZ refused the password. Sign in again. Logging continues, and callsigns you have "
                                  "worked before are still filled in.");
        }
        return QStringLiteral("%1 refused the password. Enter it again.").arg(name);
    case ServiceProblem::SubscriptionEnded:
        if (service == u"qrzLogbook") {
            return QStringLiteral("Your QRZ subscription has ended, and the QRZ logbook needs one. Renew it on QRZ.com, "
                                  "then try again. Logging continues.");
        }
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
    case ServiceProblem::AnswerTooLarge:
        return QStringLiteral("The answer from %1 is too large for NereusSDR to read. Nothing of it was used. "
                              "NereusSDR asks again tomorrow.").arg(name);
    case ServiceProblem::StorageFull:
        if (givesConfirmations(service)) {
            return QStringLiteral("The disk of the Core is nearly full, so the confirmations from %1 were not read. "
                                  "Make room on it. NereusSDR keeps trying.").arg(name);
        }
        return QStringLiteral("There is no room to save. The contact is not logged.");
    case ServiceProblem::StationRefused:
        return QStringLiteral("The %1 key may not use this location. Choose another Wavelog location in Setup, "
                              "or enter a key of the account that owns it.").arg(name);
    case ServiceProblem::LogsNotCompared:
        if (!missing.isEmpty()) { // Begins as a missing permission does, which it is.
            return QStringLiteral("The %1 key lacks a permission: %2. Nothing is sent until both logs have been compared, "
                                  "and that needs it. Enter a key that has it in Setup.").arg(name, missing);
        }
        return QStringLiteral("Look at both logs first. Until then nothing is sent to %1 and nothing is changed "
                              "there or here.").arg(name);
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
    if (waiting < 0) {
        return wordsFor(service, problem, missing)
            + QStringLiteral(" The logbook cannot say how many contacts are waiting.");
    }
    const QString place = service == u"core" ? QStringLiteral(" on this device") : QString();
    const QString count = waiting <= 0 ? QStringLiteral("No contacts are waiting%1.").arg(place)
        : waiting == 1                 ? QStringLiteral("1 contact is waiting%1.").arg(place)
                       : QStringLiteral("%1 contacts are waiting%2.")
                             .arg(QLocale(QLocale::English, QLocale::UnitedStates).toString(waiting), place);
    // WSJT-X holds its own contacts, and one that was not saved is not held.
    const bool held = waiting > 0 && service != u"wsjtx" && (problem != ServiceProblem::StorageFull || givesConfirmations(service));
    return wordsFor(service, problem, missing) + u' ' + count + (held ? QStringLiteral(" Nothing is lost.") : QString());
}

ServiceProblem problemIn(const QString& service, const QString& text)
{
    // Up to where a permission, or what an old version cannot do, is named.
    const auto start = [&service](ServiceProblem problem) {
        const QString words = wordsFor(service, problem, {}).section(QStringLiteral(". "), 0, 0);
        return words.endsWith(u'.') ? words.chopped(1) : words;
    };
    for (const ProblemName& known : kProblems) {
        if (text.startsWith(start(known.problem))) { return known.problem; }
    }
    return text.startsWith(start(ServiceProblem::LogsNotCompared)) ? ServiceProblem::LogsNotCompared : ServiceProblem::None;
}

ServiceQueue::ServiceQueue(LogbookStore& store, const QString& service, const QString& destination, const Key& key)
    : m_store(store), m_service(service),
      m_destination(destination.isNull() ? QStringLiteral("") : destination), // SQL compares nothing with NULL.
      m_key{key.account.isEmpty() ? destination : key.account, key.secret, key.refused}
{
}

ServiceQueue::ServiceQueue(LogbookStore& store, const QString& service, const QString& destination)
    : ServiceQueue(store, service, destination, Key())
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

std::optional<QVector<QVariantList>> ServiceQueue::rows(const QString& sql, const QVariantList& values)
{
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, sql, values)) { return std::nullopt; }
    QVector<QVariantList> out;
    const int columns = query.record().count();
    while (query.next()) {
        QVariantList row;
        for (int i = 0; i < columns; ++i) { row.append(query.value(i)); }
        out.append(row);
    }
    if (query.lastError().isValid()) { return std::nullopt; }
    return out;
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

std::optional<ServiceProblem> ServiceQueue::stoppedAt(const QString& place)
{
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT last_problem FROM service_state WHERE service=? AND destination=?",
                     {m_service, place})) {
        return std::nullopt;
    }
    const QString stored = query.next() ? query.value(0).toString() : QString();
    query.finish();
    const ServiceProblem problem = problemNamed(stored.section(u':', 0, 0));
    if (!isAboutKey(problem)) { return ServiceProblem::None; }
    if (m_key.refused || isAbout(stored, m_key.secret)) { return problem; }
    // It was about another key, so it is over. When this cannot be written, it
    // is only compared again the next time.
    write([&] {
        return run("UPDATE service_state SET next_attempt=NULL,attempts=0,last_problem=NULL "
                   "WHERE service=? AND destination=? AND last_problem=?", {m_service, place, stored});
    });
    m_store.m_error.clear();
    return ServiceProblem::None;
}

std::optional<bool> ServiceQueue::isKeyRefused()
{
    m_store.m_error.clear();
    if (!m_store.takeOlderQueue()) { return std::nullopt; }
    const std::optional<ServiceProblem> problem = stoppedAt(m_key.account);
    if (!problem) { return std::nullopt; }
    return isSignInRefused(*problem);
}

std::optional<int> ServiceQueue::waitingElsewhere()
{
    m_store.m_error.clear();
    if (!m_store.takeOlderQueue()) { return std::nullopt; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT count(*) FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                            "WHERE q.service=? AND q.destination<>? AND " + QString::fromLatin1(kWaits),
                     {m_service, m_destination}) || !query.next()) {
        return std::nullopt;
    }
    return query.value(0).toInt();
}

std::optional<ServiceQueue::Look> ServiceQueue::look(const QDateTime& now, const Takes& takes)
{
    m_store.m_error.clear();
    if (!m_store.takeOlderQueue()) { return std::nullopt; }
    const std::optional<ServiceProblem> key = stoppedAt(m_key.account);
    const std::optional<ServiceProblem> here = key && !isAboutKey(*key) ? stoppedAt(m_destination) : key;
    if (!here) { return std::nullopt; }
    Look out;
    QSqlQuery query(m_store.m_db);
    const QString mine = QStringLiteral("FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                                        "WHERE q.service=? AND q.destination=? AND ") + QString::fromLatin1(kWaits);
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
        out.status.problem = problemNamed(query.value(3).toString().section(u':', 0, 0));
    }
    if (isAboutKey(*here)) {
        out.status.problem = *here;
        out.status.nextAttempt = {};
        return out;
    }
    if (const QDateTime at = out.status.nextAttempt; at.isValid() && at > now && now.secsTo(at) <= kLongestWaitSec) {
        return out;
    }
    // The one tried least goes first, so one that the service fails on every
    // time does not hold up the rest.
    QVariantList values{m_service, m_destination};
    QStringList marks;
    for (const QString& action : takes.actions) {
        values.append(action);
        marks.append(QStringLiteral("?"));
    }
    if (!m_store.ask(query, "SELECT q.id,c.id,q.uid,q.action,q.attempts,c.adif,c.rev,c.deleted_at IS NOT NULL,q.tried " + mine
                                + " AND q.last_refusal IS NULL AND q.action IN (" + marks.join(u',') + ")"
                                + (takes.tried ? "" : " AND q.tried IS NULL") + " ORDER BY q.attempts,q.id LIMIT 1", values)) {
        return std::nullopt;
    }
    if (query.next()) {
        out.next = Contact{query.value(0).toLongLong(), query.value(1).toLongLong(), QUuid(query.value(2).toString()),
                           query.value(3).toString(), query.value(4).toInt(), query.value(5).toByteArray(),
                           query.value(6).toLongLong(), query.value(7).toBool(), query.value(8).toString().toUtf8()};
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
                            "AND q.last_refusal IS NOT NULL AND " + QString::fromLatin1(kWaits) + " ORDER BY q.id",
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

std::optional<ServiceQueue::Added> ServiceQueue::add(const QVector<QUuid>& contacts)
{
    Added out;
    const bool ok = write([&] {
        for (const QUuid& contact : contacts) {
            const QString uid = contact.toString(QUuid::WithoutBraces);
            QSqlQuery query(m_store.m_db);
            if (!m_store.ask(query, "SELECT c.deleted_at IS NOT NULL,l.uid IS NOT NULL FROM contacts c LEFT JOIN wavelog_links l "
                                    "ON l.uid=c.uid AND l.destination=? AND ?='wavelog' WHERE c.uid=?",
                             {m_destination, m_service, uid})) {
                return false;
            }
            if (!query.next()) {
                ++out.missing;
                continue;
            }
            const bool deleted = query.value(0).toBool();
            const bool there = query.value(1).toBool();
            query.finish();
            if (deleted) { continue; }
            if (there) {
                ++out.there;
                continue;
            }
            if (!run("INSERT INTO service_queue(service,destination,uid,action) VALUES(?,?,?,'add') "
                     "ON CONFLICT(service,destination,uid) DO UPDATE SET last_refusal=NULL",
                     {m_service, m_destination, uid})) {
                return false;
            }
            ++out.waiting;
        }
        return true;
    });
    return ok ? std::optional(out) : std::nullopt;
}

bool ServiceQueue::sent(const Contact& contact, const QDateTime& now)
{
    return write([&] {
        return run("DELETE FROM service_queue WHERE id=? AND service=? AND destination=?",
                   {contact.row, m_service, m_destination})
            && noteSuccess(now);
    });
}

bool ServiceQueue::noteSuccess(const QDateTime& now)
{
    return run("INSERT INTO service_state(service,destination,last_success) VALUES(?,?,?) "
               "ON CONFLICT(service,destination) DO UPDATE SET last_success=excluded.last_success,"
               "next_attempt=NULL,attempts=0,last_problem=NULL",
               {m_service, m_destination, now.toSecsSinceEpoch()});
}

bool ServiceQueue::refused(const Contact& contact, const QString& reason, bool notThere)
{
    // An empty reason would read as none.
    const QString words = reason.trimmed().isEmpty() ? QStringLiteral("No reason was given.") : reason.trimmed();
    return write([&] {
        return run("UPDATE service_queue SET attempts=attempts+1,last_refusal=?,tried=CASE WHEN ? THEN NULL ELSE tried END "
                   "WHERE id=? AND service=? AND destination=?", {words, notThere, contact.row, m_service, m_destination})
            && run("UPDATE service_state SET next_attempt=NULL,attempts=0,last_problem=NULL WHERE service=? AND destination=?",
                   {m_service, m_destination});
    });
}

bool ServiceQueue::failed(const Contact& contact, ServiceProblem problem, const QDateTime& now, int retryAfterSec)
{
    const bool stops = isAboutKey(problem);
    // Before the log is held, because it takes a while.
    const QVariant name = stops ? QVariant(nameWithKey(problem, m_key.secret)) : nameOf(problem);
    const QString place = isSignInRefused(problem) ? m_key.account : m_destination;
    return write([&] {
        QSqlQuery query(m_store.m_db);
        if (!m_store.ask(query, "SELECT attempts FROM service_state WHERE service=? AND destination=?",
                         {m_service, place})) {
            return false;
        }
        const int attempts = 1 + (query.next() ? query.value(0).toInt() : 0);
        query.finish();
        const qint64 wait = retryAfterSec > 0 ? std::min<qint64>(retryAfterSec, kLongestWaitSec) : waitSec(attempts);
        const QVariant next = stops ? QVariant() : QVariant(now.toSecsSinceEpoch() + wait);
        return run("UPDATE service_queue SET attempts=attempts+1 WHERE id=? AND service=? AND destination=?",
                   {contact.row, m_service, m_destination})
            && run("INSERT INTO service_state(service,destination,next_attempt,attempts,last_problem) VALUES(?,?,?,?,?) "
                   "ON CONFLICT(service,destination) DO UPDATE SET next_attempt=excluded.next_attempt,"
                   "attempts=excluded.attempts,last_problem=excluded.last_problem",
                   {m_service, place, next, attempts, name});
    });
}

bool ServiceQueue::retry()
{
    return write([&] {
        const QVariantList mine{m_service, m_destination};
        return run("UPDATE service_queue SET last_refusal=NULL WHERE service=? AND destination=?", mine)
            && run("UPDATE service_state SET next_attempt=NULL,attempts=0,last_problem=NULL WHERE service=? AND destination=? "
                   "AND coalesce(last_problem,'') NOT LIKE 'key-refused%' "
                   "AND coalesce(last_problem,'') NOT LIKE 'password-refused%'", mine);
    });
}

QString ServiceQueue::kindOf(const QString& stored)
{
    if (stored.isEmpty()) { return {}; }
    const QString kind = nameOf(problemNamed(stored.section(u':', 0, 0))).toString();
    return kind.isEmpty() ? QStringLiteral("other") : kind;
}

bool ServiceQueue::signInReplaced()
{
    return write([&] {
        return run("UPDATE service_state SET next_attempt=NULL,attempts=0,last_problem=NULL "
                   "WHERE service=? AND destination IN(?,?) AND (last_problem LIKE 'key-refused%' "
                   "OR last_problem LIKE 'password-refused%' OR last_problem LIKE ? "
                   "OR last_problem='too-old')", // Too old for the key from before.
                   {m_service, m_key.account, m_destination, nameOf(ServiceProblem::StationRefused).toString() + u'%'});
    });
}

} // namespace NereusSDR
