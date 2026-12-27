// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of what LoTW has and is to get.
#include "LotwLog.h"
#include "ServiceQueue.h"
#include "core/LogbookStore.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimeZone>

#include <algorithm>
#include <limits>

namespace NereusSDR {
namespace {

const QString& service()
{
    static const QString name = QString::fromLatin1(LotwLog::kService);
    return name;
}
const QString& destination()
{
    static const QString name = QString::fromLatin1(LotwLog::kDestination);
    return name;
}
// Where ServiceQueue keeps how sending with one TQSL station location goes.
QString courseOf(const QString& tqsl) { return QStringLiteral("tqsl#") + tqsl; }

QString stationOfPlace(const QString& place) { return QStringLiteral("station#") + place; }

// In place of a number, which LoTW gives to no contact.
const QString kAllLeftOut = QStringLiteral("left-out");
const QString kSomeLeftOut = QStringLiteral("left-out-some");
// LoTW has said that it has the others.
const QString kLeftOut = QStringLiteral("FROM service_sent s JOIN contacts c ON c.uid=s.uid WHERE s.service=? AND s.number IN(?,?) "
                                        "AND c.deleted_at IS NULL AND coalesce(c.lotw_rcvd,'') NOT IN('Y','V')");

// Where the day is kept whose contacts may go.
const QString kDay = QStringLiteral("day");

// SQL would take a null string for NULL.
QString text(const QString& value) { return value.isNull() ? QStringLiteral("") : value; }
QString textOf(const QUuid& id) { return id.toString(QUuid::WithoutBraces); }

// Leaves room for the rest of an answer to a device (LogbookWire).
constexpr qsizetype kMostBytes = 180 * 1024;
constexpr qsizetype kLongestField = 100;
constexpr qint64 kKeepLeasesSec = 30LL * 24 * 60 * 60;

// A lease from far ahead means that the clock was wrong.
constexpr auto kWaiting = "FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                          "JOIN service_places p ON p.service=q.service AND p.place=coalesce(c.location_id,'') "
                          "LEFT JOIN service_lent l ON l.service=q.service AND l.uid=q.uid "
                          "LEFT JOIN service_leases e ON e.id=l.lease "
                          "WHERE q.service=? AND q.destination=? AND c.deleted_at IS NULL AND q.last_refusal IS NULL "
                          "AND p.name<>'' AND c.id<=? ";
constexpr auto kFree = "(e.id IS NULL OR e.settled<>0 OR e.until<=? OR e.until>?)";

// What TQSL needs of a contact. A comment is the operator's own, and where the
// station is comes from the location in TQSL.
constexpr const char* kFields[] = {"CALL", "QSO_DATE", "TIME_ON", "BAND", "BAND_RX", "FREQ", "FREQ_RX", "MODE", "SUBMODE",
                                   "PROP_MODE", "SAT_NAME", "STATION_CALLSIGN"};

struct Record {
    QByteArray adif;
    QString problem; // Why it cannot go.
};
Record recordOf(const QByteArray& contact)
{
    const QMap<QString, QString> fields = LogbookStore::fieldsIn(contact);
    const auto value = [&fields](const char* name) { return fields.value(QString::fromLatin1(name)).simplified(); };
    const auto digits = [](const QString& time) {
        return std::all_of(time.cbegin(), time.cend(), [](QChar c) { return c >= u'0' && c <= u'9'; });
    };
    const QString time = value("TIME_ON");
    if (value("CALL").isEmpty()) { return {{}, QStringLiteral("LoTW needs a callsign.")}; }
    if (!QDate::fromString(value("QSO_DATE"), QStringLiteral("yyyyMMdd")).isValid() || (time.size() != 4 && time.size() != 6)
        || !digits(time)) { return {{}, QStringLiteral("LoTW needs the date and the time.")}; }
    if (value("BAND").isEmpty() && value("FREQ").isEmpty()) { return {{}, QStringLiteral("LoTW needs the band.")}; }
    if (value("MODE").isEmpty()) { return {{}, QStringLiteral("LoTW needs the mode.")}; }
    // CQRLOG leaves these out too: src/fLoTWExport.pas.
    if (value("PROP_MODE").compare(u"RPT", Qt::CaseInsensitive) == 0) {
        return {{}, QStringLiteral("LoTW does not take contacts through a repeater.")};
    }
    Record out;
    for (const char* name : kFields) {
        const QByteArray bytes = value(name).toUtf8();
        if (bytes.isEmpty()) { continue; }
        if (bytes.size() > kLongestField) { return {{}, QStringLiteral("A detail of this contact is too long for LoTW.")}; }
        out.adif += '<' + QByteArray(name) + ':' + QByteArray::number(bytes.size()) + '>' + bytes + ' ';
    }
    out.adif += "<EOR>\r\n";
    return out;
}

// What is worth another try soon, without the operator.
bool isPassing(TqslOutcome::Kind kind)
{
    using Kind = TqslOutcome::Kind;
    return kind == Kind::NoConnection || kind == Kind::UnexpectedAnswer || kind == Kind::TooLong;
}

ServiceProblem problemOf(TqslOutcome::Kind kind)
{
    using Kind = TqslOutcome::Kind;
    return kind == Kind::CertificateExpired ? ServiceProblem::CertificateExpired
        : kind == Kind::ProgramMissing      ? ServiceProblem::ProgramMissing
        : isPassing(kind)                   ? ServiceProblem::NoAnswer
                                            : ServiceProblem::BadAnswer;
}

} // namespace

// One that LoTW has confirmed is there too.
LotwLog::LotwLog(LogbookStore& store)
    : ServiceLog(store, service(), destination(), {QStringLiteral("<LOTW_QSL_SENT:1>Y")},
                 QStringLiteral("coalesce(c.lotw_rcvd,'') NOT IN ('Y','V')"))
{
}

bool LotwLog::run(const QString& sql, const QVariantList& values)
{
    QSqlQuery query(m_store.m_db);
    return m_store.ask(query, sql, values);
}

template <class F> bool LotwLog::write(F changes)
{
    if (!m_store.beginRows()) { return false; }
    if (!changes()) {
        m_store.m_db.rollback();
        return false;
    }
    return m_store.commit(false);
}

// Inside a write.
bool LotwLog::storeResume(const QString& where, const QString& resume)
{
    return run("INSERT INTO service_state(service,destination,resume) VALUES(?,?,?) "
               "ON CONFLICT(service,destination) DO UPDATE SET resume=excluded.resume",
               {service(), where, text(resume)});
}

std::optional<LotwLog::Day> LotwLog::day()
{
    const std::optional<QString> stored = resume(kDay);
    if (!stored) { return std::nullopt; }
    const QJsonObject json = QJsonDocument::fromJson(stored->toUtf8()).object();
    return Day{json.value("began").toInteger(), json.value("upTo").toInteger()};
}

bool LotwLog::saveDay(const Day& day)
{
    const QJsonObject json{{"began", day.began}, {"upTo", day.upTo}};
    return storeResume(kDay, QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)));
}

bool LotwLog::turnOn(const QDateTime& today, bool older)
{
    return write([&] { return saveDay({}); }) && ServiceLog::turnOn(today, older);
}

bool LotwLog::turnOff()
{
    return ServiceLog::turnOff() && write([&] { return saveDay({}); });
}

std::optional<QVector<LotwLog::Place>> LotwLog::places()
{
    if (!isOn()) { return std::nullopt; }
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT n.place,p.name,(SELECT count(*) FROM service_queue q JOIN contacts c ON c.uid=q.uid "
                            "WHERE q.service=? AND q.destination=? AND c.deleted_at IS NULL AND q.last_refusal IS NULL "
                            "AND coalesce(c.location_id,'')=n.place) "
                            "FROM (SELECT DISTINCT coalesce(location_id,'') AS place FROM contacts WHERE deleted_at IS NULL "
                            "UNION SELECT place FROM service_places WHERE service=?) n "
                            "LEFT JOIN service_places p ON p.service=? AND p.place=n.place ORDER BY n.place COLLATE NOCASE",
                     {service(), destination(), service(), service()})) { return std::nullopt; }
    QVector<Place> out;
    while (query.next()) {
        const QVariant name = query.value(1);
        out.append({query.value(0).toString(), name.isNull() ? std::nullopt : std::optional(name.toString()),
                    query.value(2).toInt()});
    }
    return out;
}

bool LotwLog::setPlace(const QString& place, const std::optional<QString>& tqsl)
{
    return write([&] {
        return tqsl ? run("INSERT OR REPLACE INTO service_places(service,place,name) VALUES(?,?,?)",
                          {service(), text(place), text(*tqsl)})
                    : run("DELETE FROM service_places WHERE service=? AND place=?", {service(), text(place)});
    });
}

std::optional<QVector<LotwLog::Course>> LotwLog::courses(const QDateTime& now, const QDateTime& night)
{
    const std::optional<bool> on = isOn();
    const std::optional<Day> today = day();
    if (!on || !today) { return std::nullopt; }
    QVector<Course> out;
    if (!*on) { return out; }
    // Once the next day has begun, everything that is there by then may go.
    const qint64 upTo = today->began < night.toSecsSinceEpoch() ? std::numeric_limits<qint64>::max() : today->upTo;
    const qint64 at = now.toSecsSinceEpoch();
    QSqlQuery query(m_store.m_db);
    if (!m_store.ask(query, "SELECT p.name,sum(CASE WHEN " + QString::fromLatin1(kFree) + " THEN 1 ELSE 0 END),"
                            "min(CASE WHEN " + QString::fromLatin1(kFree) + " THEN NULL ELSE e.until END) "
                                + QString::fromLatin1(kWaiting) + " GROUP BY p.name ORDER BY min(q.id)",
                     {at, at + 2 * kLeaseSec, at, at + 2 * kLeaseSec, service(), destination(), upTo})) { return std::nullopt; }
    while (query.next()) {
        Course one;
        one.tqsl = query.value(0).toString();
        one.ready = query.value(1).toInt();
        if (!query.value(2).isNull()) {
            one.lentUntil = QDateTime::fromSecsSinceEpoch(query.value(2).toLongLong(), QTimeZone::utc());
        }
        out.append(one);
    }
    query.finish();
    // Those with nothing to send now can have had trouble too, or success.
    if (!m_store.ask(query, "SELECT DISTINCT name FROM service_places WHERE service=? AND name<>'' ORDER BY name", {service()})) {
        return std::nullopt;
    }
    while (query.next()) {
        const QString name = query.value(0).toString();
        if (std::none_of(out.cbegin(), out.cend(), [&name](const Course& one) { return one.tqsl == name; })) {
            Course one;
            one.tqsl = name;
            out.append(one);
        }
    }
    query.finish();
    for (Course& one : out) {
        const QString where = courseOf(one.tqsl);
        const auto look = ServiceQueue(m_store, service(), where).look(now);
        const auto last = resume(where);
        if (!look || !last) { return std::nullopt; }
        one.last = TqslOutcome::named(*last);
        one.lastSuccess = look->status.lastSuccess;
        if (const QDateTime next = look->status.nextAttempt; next.isValid() && next > now && now.secsTo(next) <= 24 * 60 * 60) {
            one.nextTry = next;
            one.ready = 0;
        }
    }
    return out;
}

std::optional<LotwLog::Lot> LotwLog::lend(const QDateTime& now, const QDateTime& night, const std::optional<QStringList>& tqsl)
{
    const std::optional<bool> on = isOn();
    std::optional<Day> today = day();
    if (!on || !*on || !today) { return std::nullopt; }
    const std::optional<QVector<Course>> all = courses(now, night);
    if (!all) { return std::nullopt; }
    const auto course = std::find_if(all->cbegin(), all->cend(), [&tqsl](const Course& one) {
        return one.ready > 0 && (!tqsl || tqsl->contains(one.tqsl));
    });
    if (course == all->cend()) { return std::nullopt; }
    const qint64 at = now.toSecsSinceEpoch();
    Lot out;
    out.lease = QUuid::createUuid();
    out.tqsl = course->tqsl;
    out.until = QDateTime::fromSecsSinceEpoch(at + kLeaseSec, QTimeZone::utc());
    const bool ok = write([&] {
        // Leases from long ago, that nobody reports any more.
        const qint64 old = at - kKeepLeasesSec;
        if (!run("DELETE FROM service_lent WHERE lease IN (SELECT id FROM service_leases WHERE until<?)", {old})
            || !run("DELETE FROM service_leases WHERE until<?", {old})) { return false; }
        if (today->began < night.toSecsSinceEpoch()) {
            QSqlQuery query(m_store.m_db);
            if (!m_store.ask(query, "SELECT coalesce(max(id),0) FROM contacts") || !query.next()) { return false; }
            today->began = night.toSecsSinceEpoch();
            today->upTo = query.value(0).toLongLong();
            query.finish();
            if (!saveDay(*today)) { return false; }
        }
        struct Row {
            qint64 id{0};
            QString uid;
            qint64 rev{0};
            QByteArray adif;
        };
        // Again when none of the first ones can go.
        while (out.contacts == 0) {
            QVector<Row> rows;
            QSqlQuery query(m_store.m_db);
            if (!m_store.ask(query, "SELECT q.id,q.uid,c.rev,c.adif " + QString::fromLatin1(kWaiting) + " AND p.name=? AND "
                                        + QString::fromLatin1(kFree) + " ORDER BY q.id LIMIT ?",
                             {service(), destination(), today->upTo, out.tqsl, at, at + 2 * kLeaseSec, kMostLent})) { return false; }
            while (query.next()) {
                rows.append({query.value(0).toLongLong(), query.value(1).toString(), query.value(2).toLongLong(),
                             query.value(3).toByteArray()});
            }
            if (query.lastError().isValid()) { return m_store.failDatabase(query.lastError(), false); }
            query.finish();
            if (rows.isEmpty()) { return true; }
            for (const Row& row : std::as_const(rows)) {
                const Record record = recordOf(row.adif);
                if (!record.problem.isEmpty()) {
                    if (!run("UPDATE service_queue SET attempts=attempts+1,last_refusal=? WHERE id=?",
                             {record.problem, row.id})) { return false; }
                    continue;
                }
                if (out.adif.size() + record.adif.size() > kMostBytes) { break; }
                if (!run("INSERT OR REPLACE INTO service_lent(service,uid,lease,rev) VALUES(?,?,?,?)",
                         {service(), row.uid, textOf(out.lease), row.rev})) { return false; }
                out.adif += record.adif;
                ++out.contacts;
            }
        }
        return run("INSERT INTO service_leases(id,service,name,until,contacts) VALUES(?,?,?,?,?)",
                   {textOf(out.lease), service(), out.tqsl, out.until.toSecsSinceEpoch(), out.contacts});
    });
    if (!ok || out.contacts == 0) { return std::nullopt; }
    out.adif.prepend("NereusSDR <PROGRAMID:9>NereusSDR <EOH>\r\n");
    return out;
}

std::optional<LotwLog::Settled> LotwLog::settle(const QUuid& lease, TqslOutcome::Kind kind, const QDateTime& now,
                                                const QDateTime& night)
{
    if (!isOn()) { return std::nullopt; }
    const QString id = textOf(lease);
    QString tqsl;
    bool whole = false;
    {
        QSqlQuery query(m_store.m_db);
        if (!m_store.ask(query, "SELECT name,settled,contacts=(SELECT count(*) FROM service_lent l WHERE l.lease=e.id) "
                                "FROM service_leases e WHERE id=? AND service=?", {id, service()})) { return std::nullopt; }
        if (!query.next()) { return Settled::Unknown; }
        if (query.value(1).toBool()) { return Settled::Before; }
        tqsl = query.value(0).toString();
        whole = query.value(2).toBool();
    }
    const bool sent = TqslOutcome::isSent(kind);
    const bool ok = write([&] {
        if (whole && sent) {
            // As it was signed: the same record, with the same TQSL location.
            const QString mark = kind == TqslOutcome::Kind::AllDuplicates ? kAllLeftOut
                : kind == TqslOutcome::Kind::SomeDuplicates               ? kSomeLeftOut : QStringLiteral("");
            if (!run("INSERT OR IGNORE INTO service_sent(service,uid,at,rev,number) SELECT l.service,l.uid,?,l.rev,? FROM service_lent l "
                     "JOIN contacts c ON c.uid=l.uid AND c.rev=l.rev "
                     "JOIN service_places p ON p.service=l.service AND p.place=coalesce(c.location_id,'') AND p.name=? "
                     "WHERE l.lease=?", {now.toSecsSinceEpoch(), mark, tqsl, id})
                || !run("DELETE FROM service_queue WHERE service=? AND destination=? AND uid IN "
                        "(SELECT l.uid FROM service_lent l JOIN service_sent s ON s.service=l.service AND s.uid=l.uid "
                        "WHERE l.lease=?)", {service(), destination(), id})) { return false; }
        }
        return run("DELETE FROM service_lent WHERE lease=?", {id})
            && run("UPDATE service_leases SET settled=1 WHERE id=?", {id})
            && (!whole || storeResume(courseOf(tqsl), TqslOutcome::nameOf(kind)));
    });
    if (!ok) { return std::nullopt; }
    if (!whole) { return Settled::LentAgain; }
    // Only for how it is told and when it is tried again, so what is counted
    // above stays when this fails.
    ServiceQueue course(m_store, service(), courseOf(tqsl));
    if (sent) {
        course.sent({}, now);
    } else {
        course.failed({}, problemOf(kind), now, isPassing(kind) ? 0 : int(std::max<qint64>(60, now.secsTo(night.addDays(1)))));
    }
    m_store.m_error.clear();
    return Settled::Done;
}

bool LotwLog::sendNow()
{
    std::optional<Day> today = day();
    if (!today) { return false; }
    today->began = 0;
    return write([&] {
        return saveDay(*today)
            && run("UPDATE service_queue SET last_refusal=NULL WHERE service=? AND destination=?", {service(), destination()})
            && run("UPDATE service_state SET next_attempt=NULL,attempts=0,last_problem=NULL WHERE service=? "
                   "AND destination LIKE 'tqsl#%'", {service()});
    });
}

std::optional<LotwLog::LeftOut> LotwLog::leftOut(int most)
{
    if (!isOn()) { return std::nullopt; }
    LeftOut out;
    QSqlQuery query(m_store.m_db);
    const QVariantList which{service(), kAllLeftOut, kSomeLeftOut};
    if (!m_store.ask(query, "SELECT s.number,count(*) " + kLeftOut + " GROUP BY s.number", which)) { return std::nullopt; }
    while (query.next()) { (query.value(0).toString() == kAllLeftOut ? out.all : out.some) = query.value(1).toInt(); }
    query.finish();
    if (!m_store.ask(query, "SELECT c.uid,c.callsign,c.utc " + kLeftOut + " ORDER BY c.utc DESC,c.id DESC LIMIT ?",
                     which + QVariantList{most})) { return std::nullopt; }
    while (query.next()) {
        out.contacts.append({QUuid(query.value(0).toString()), query.value(1).toString(),
                             QDateTime::fromSecsSinceEpoch(query.value(2).toLongLong(), QTimeZone::utc())});
    }
    return out;
}

bool LotwLog::sendLeftOut()
{
    if (!isOn()) { return false; }
    const QVariantList which{service(), kAllLeftOut, kSomeLeftOut};
    return write([&] {
        return run("INSERT INTO service_queue(service,destination,uid,action) SELECT ?,?,c.uid,'add' " + kLeftOut
                       + " ORDER BY c.id ON CONFLICT(service,destination,uid) DO UPDATE SET last_refusal=NULL",
                   QVariantList{service(), destination()} + which)
            && run("DELETE FROM service_sent WHERE service=? AND uid IN(SELECT c.uid " + kLeftOut + ")",
                   QVariantList{service()} + which);
    }) && sendNow();
}

std::optional<LotwLog::Station> LotwLog::stationOf(const QString& place)
{
    const std::optional<QString> stored = resume(stationOfPlace(place));
    if (!stored) { return std::nullopt; }
    const QJsonObject json = QJsonDocument::fromJson(stored->toUtf8()).object();
    return Station{json.value("callsign").toString(), json.value("grid").toString()};
}

bool LotwLog::setStation(const QString& place, const Station& station)
{
    const QJsonObject json{{"callsign", station.callsign}, {"grid", station.grid}};
    return setResume(stationOfPlace(place), QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)));
}

std::optional<QString> LotwLog::since() { return resume(QString::fromLatin1(kConfirmations)); }

bool LotwLog::setSince(const QString& since) { return setResume(QString::fromLatin1(kConfirmations), since); }

} // namespace NereusSDR
