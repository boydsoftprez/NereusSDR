// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contest logging.
#include "Contests.h"

#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookSchema.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimeZone>

#include <algorithm>

// The sections are compiled into NereusCore. Q_INIT_RESOURCE must sit outside
// any namespace; registering it again does nothing.
static void initContestResource()
{
    Q_INIT_RESOURCE(contest);
}

namespace NereusSDR {
namespace {

constexpr int kZones = 40;
constexpr int kMostBonus = 100000;
constexpr qint64 kClockSlackSeconds = 60;

QString textOf(const QDateTime& at) { return at.isValid() ? at.toUTC().toString(Qt::ISODate) : QString(); }

// "3A CT", "3a,ct" and "3act".
QRegularExpressionMatch classAndSection(const QString& typed)
{
    static const QRegularExpression form(QStringLiteral("^([1-9][0-9]?[A-F])[ ,/]*([A-Z]{2,3})$"));
    return form.match(typed.simplified().toUpper());
}

QJsonObject refused(const QString& reason) { return {{"ok", false}, {"reason", reason}}; }

} // namespace

QJsonObject ContestSession::toJson() const
{
    return {{"id", id}, {"rev", rev}, {"contest", contest}, {"started", textOf(started)}, {"ended", textOf(ended)},
            {"call", call}, {"sent", sent}, {"power", power}, {"bonus", bonus}};
}

ContestSession ContestSession::fromJson(const QJsonObject& json)
{
    ContestSession out;
    out.contest = json.value("contest").toString();
    out.started = QDateTime::fromString(json.value("started").toString(), Qt::ISODate);
    if (!Contests::isKnown(out.contest) || !out.started.isValid()) { return {}; }
    out.id = json.value("id").toString();
    out.rev = json.value("rev").toInteger();
    out.ended = QDateTime::fromString(json.value("ended").toString(), Qt::ISODate);
    out.call = json.value("call").toString();
    out.sent = json.value("sent").toString();
    out.power = json.value("power").toInt(1);
    out.bonus = json.value("bonus").toInt();
    return out;
}

namespace Contests {

bool isKnown(const QString& contest) { return !nameOf(contest).isEmpty(); }

QString nameOf(const QString& contest)
{
    if (contest == QLatin1StringView(kCqWwSsb)) { return QStringLiteral("CQ World Wide SSB"); }
    if (contest == QLatin1StringView(kCqWwCw)) { return QStringLiteral("CQ World Wide CW"); }
    if (isFieldDay(contest)) { return QStringLiteral("ARRL Field Day"); }
    return {};
}

QStringList bands(const QString& contest)
{
    // CQ World Wide, rule II: six bands only.
    static const QStringList kSix{"160m", "80m", "40m", "20m", "15m", "10m"};
    if (!isKnown(contest)) { return {}; }
    if (!isFieldDay(contest)) { return kSix; }
    // Field Day, rule 2: the same six, and all bands 50 MHz and above.
    static const QStringList kFieldDayBands = [] {
        const QStringList all = ContactFields::bandNames();
        return kSix + all.mid(all.indexOf(QStringLiteral("6m")));
    }();
    return kFieldDayBands;
}

bool counts(const QString& contest, const QString& band, const QString& modeGroup)
{
    if (!bands(contest).contains(band)) { return false; }
    if (contest == QLatin1StringView(kCqWwSsb)) { return modeGroup == u"PHONE"; }
    if (contest == QLatin1StringView(kCqWwCw)) { return modeGroup == u"CW"; }
    return !modeGroup.isEmpty();
}

const QMap<QString, QString>& sections()
{
    static const QMap<QString, QString> all = [] {
        initContestResource();
        QMap<QString, QString> out;
        QFile file(QStringLiteral(":/contest/sections.json"));
        if (file.open(QIODevice::ReadOnly)) {
            for (const QJsonValue& row : QJsonDocument::fromJson(file.readAll()).object().value("sections").toArray()) {
                out.insert(row.toObject().value("id").toString(), row.toObject().value("name").toString());
            }
        }
        return out;
    }();
    return all;
}

QString exchange(const QString& contest, const QString& typed)
{
    if (!exchangeProblem(contest, typed).isEmpty()) { return {}; }
    if (!isFieldDay(contest)) { return QStringLiteral("%1").arg(typed.trimmed().toInt(), 2, 10, QLatin1Char('0')); }
    const QRegularExpressionMatch parts = classAndSection(typed);
    return parts.captured(1) + u' ' + parts.captured(2);
}

QString exchangeProblem(const QString& contest, const QString& typed)
{
    const QString text = typed.trimmed();
    if (!isFieldDay(contest)) {
        static const QRegularExpression digits(QStringLiteral("^[0-9]{1,2}$"));
        if (text.isEmpty()) { return QStringLiteral("Enter the zone."); }
        const int zone = text.toInt();
        return digits.match(text).hasMatch() && zone >= 1 && zone <= kZones
            ? QString() : QStringLiteral("A CQ zone is a number from 1 to 40.");
    }
    if (text.isEmpty()) { return QStringLiteral("Enter the class and section, like 3A CT."); }
    const QRegularExpressionMatch parts = classAndSection(text);
    if (!parts.hasMatch()) { return QStringLiteral("A class and section look like 3A CT."); }
    const QString section = parts.captured(2);
    return section == u"DX" || sections().contains(section)
        ? QString() : QStringLiteral("%1 is not an ARRL or RAC section. Outside the US and Canada it is DX.").arg(section);
}

QString problem(const ContestSession& session)
{
    if (!isKnown(session.contest)) { return QStringLiteral("This contest is not known here."); }
    LogEntry own;
    own.call = session.call;
    own.band = QStringLiteral("20m");
    own.timeOn = QDateTime::fromSecsSinceEpoch(0, QTimeZone::utc());
    if (session.call.trimmed().isEmpty()) { return QStringLiteral("Enter the callsign you use in the contest."); }
    if (const QStringList wrong = ContactFields::problems(own); !wrong.isEmpty()) { return wrong.first(); }
    if (!isFieldDay(session.contest) && !ContactFields::contestPlaceOf(session.call)) {
        return QStringLiteral("The country of %1 is not known, so no points could be counted.").arg(session.call);
    }
    if (const QString wrong = exchangeProblem(session.contest, session.sent); !wrong.isEmpty()) { return wrong; }
    if (session.power != 1 && session.power != 2 && session.power != 5) {
        return QStringLiteral("The power multiplier is 1, 2 or 5.");
    }
    if (session.bonus < 0 || session.bonus > kMostBonus) { return QStringLiteral("Enter the bonus points as a number."); }
    return {};
}

ContestScore score(LogbookStore& store, const QString& contestId)
{
    const std::optional<ContestSession> session = ContestBook::latest(store, contestId.trimmed().toUpper());
    if (!session) {
        ContestScore none;
        none.problem = store.error().isEmpty() ? QStringLiteral("This contest has not been started.") : store.error();
        return none;
    }
    return score(store, *session, QDateTime::currentDateTimeUtc());
}

ContestScore score(LogbookStore& store, const ContestSession& session, const QDateTime& now)
{
    return ContestBook::score(store, session, now);
}

} // namespace Contests

ContestScore ContestBook::score(LogbookStore& store, const ContestSession& session, const QDateTime& now)
{
    ContestScore out;
    store.m_error.clear();
    if (!store.hasHistory() || !session.isKnown()) {
        out.problem = QStringLiteral("A contest can be scored once this logbook is upgraded.");
        return out;
    }
    const bool fieldDay = Contests::isFieldDay(session.contest);
    const qint64 from = session.started.toSecsSinceEpoch();
    const auto failed = [&] {
        ContestScore none;
        none.problem = store.error();
        return none;
    };

    // The log's column has DXCC entities. CQ World Wide also counts the places
    // that are apart for Worked All Europe, which are inside a few of them.
    QJsonObject apart;
    if (!fieldDay) {
        QSqlQuery query(store.m_db);
        if (!store.ask(query, "SELECT DISTINCT callsign,entity_prefix FROM contacts WHERE contest_id=? AND deleted_at IS NULL "
                              "AND utc>=? AND entity_prefix IS NOT NULL", {session.contest, from})) {
            return failed();
        }
        while (query.next()) {
            const auto place = ContactFields::contestPlaceOf(query.value(0).toString());
            if (place && place->prefix != place->dxcc && place->dxcc == query.value(1).toString()) {
                apart.insert(query.value(0).toString(), place->prefix);
            }
        }
    }

    QVariantList values{QString::fromUtf8(QJsonDocument(apart).toJson(QJsonDocument::Compact))};
    QString fits = QStringLiteral("band IN (?");
    const QStringList bands = Contests::bands(session.contest);
    fits += QStringLiteral(",?").repeated(bands.size() - 1) + QStringLiteral(")");
    for (const QString& band : bands) { values << band; }
    fits += fieldDay ? QStringLiteral(" AND mode_group IS NOT NULL")
        : session.contest == QLatin1StringView(Contests::kCqWwCw) ? QStringLiteral(" AND mode_group='CW'")
                                                                  : QStringLiteral(" AND mode_group='PHONE'");
    values << session.contest << from;
    // CQ World Wide, rule IV.B: 3 points between continents, 1 between countries
    // of a continent but 2 in North America, and 0 in the own country, which
    // still counts as a zone and a country. Rule IV.C: a station at sea counts
    // for its zone only. Field Day, rule 7.1: phone 1, CW and digital 2.
    QString points = QStringLiteral("CASE mode_group WHEN 'PHONE' THEN 1 ELSE 2 END");
    if (!fieldDay) {
        const auto own = ContactFields::contestPlaceOf(session.call);
        points = QStringLiteral("CASE WHEN country IS NULL OR continent IS NULL OR country=? THEN 0 WHEN continent<>? THEN 3 "
                                "WHEN continent='NA' THEN 2 ELSE 1 END");
        values << (own ? own->prefix : QString()) << (own ? own->continent : QString());
    }
    // At sea the log has no zone, but the one that was received counts here.
    const QString zone = "coalesce(nullif(cq_zone,0),(SELECT z FROM (SELECT CAST(" + LogbookSchema::recordField("CQZ")
        + " AS INTEGER) AS z) WHERE z BETWEEN 1 AND 40))";
    const qint64 at = now.toSecsSinceEpoch();
    values << at - 10 * 60 << at - 60 * 60;
    const QString sql =
        "WITH entries AS (SELECT c.id AS id,callsign,coalesce(band,'') AS band,mode_group,utc," + zone + " AS zone,"
        "continent,coalesce(w.value,entity_prefix) AS country,instr(upper(CAST(adif AS TEXT)),'<STX:')>0 AS numbered,"
        "coalesce(" + fits + ",0) AS fits FROM contacts c LEFT JOIN json_each(?) w ON w.key=c.callsign "
        "WHERE contest_id=? AND deleted_at IS NULL AND utc>=?),"
        "turns AS (SELECT *,row_number() OVER (PARTITION BY fits,callsign,band" + QString(fieldDay ? ",mode_group" : "")
        + " ORDER BY utc,id) AS turn FROM entries),"
        "valued AS (SELECT *,fits AND turn=1 AS counts," + points + " AS points FROM turns) "
        "SELECT band,sum(counts),sum(CASE WHEN counts THEN points ELSE 0 END),"
        "count(DISTINCT CASE WHEN counts THEN zone END),count(DISTINCT CASE WHEN counts THEN country END),"
        "sum(fits AND turn>1),sum(NOT fits),sum(counts AND utc>?),sum(counts AND utc>?),"
        "sum(counts AND country IS NULL),sum(NOT numbered) FROM valued GROUP BY band";
    // The words in the statement come before the list that is joined to it.
    values.move(0, bands.size());
    QSqlQuery query(store.m_db);
    if (!store.ask(query, sql, values)) { return failed(); }
    QMap<QString, ContestScore::Band> rows;
    while (query.next()) {
        const auto number = [&query](int column) { return query.value(column).toInt(); };
        ContestScore::Band row{query.value(0).toString(), number(1), number(2), fieldDay ? 0 : number(3) + number(4)};
        out.contacts += row.contacts;
        out.points += row.points;
        out.multipliers += row.multipliers;
        out.dupes += number(5);
        out.outside += number(6);
        out.perHour10 += number(7) * 6;
        out.perHour60 += number(8);
        out.unplaced += fieldDay ? 0 : number(9);
        out.unnumbered += number(10);
        if (row.contacts > 0) { rows.insert(row.band, row); }
    }
    if (query.lastError().isValid()) {
        store.failDatabase(query.lastError(), false);
        return failed();
    }
    for (const QString& band : bands) {
        if (rows.contains(band)) { out.bands.append(rows.value(band)); }
    }
    if (fieldDay) { out.multipliers = session.power; }
    out.bonus = fieldDay ? session.bonus : 0;
    out.total = qint64(out.points) * out.multipliers + out.bonus;
    return out;
}

std::optional<ContestSession> ContestBook::latest(LogbookStore& store, const QString& contest)
{
    std::optional<ContestSession> out;
    for (const QJsonObject& row : store.readRows(QStringLiteral("contest_sessions"))) {
        const ContestSession session = ContestSession::fromJson(row);
        if (!session.isKnown() || (!contest.isEmpty() && session.contest != contest)) { continue; }
        if (!out || session.started >= out->started) { out = session; }
    }
    return out;
}

bool ContestBook::nextNumber(LogbookStore& store, const QString& id, int& number)
{
    if (!store.beginRows()) { return false; }
    QSqlQuery query(store.m_db);
    bool ok = store.ask(query, "SELECT body FROM contest_sessions WHERE id=?", {id});
    if (ok && !query.next()) { ok = store.fail("This contest is not in the logbook."); }
    if (ok) {
        QJsonObject body = QJsonDocument::fromJson(query.value(0).toByteArray()).object();
        query.finish();
        number = body.value("number").toInt() + 1;
        body.insert("number", number);
        ok = store.ask(query, "UPDATE contest_sessions SET body=? WHERE id=?",
                       {QString::fromUtf8(QJsonDocument(body).toJson(QJsonDocument::Compact)), id});
    }
    query.finish();
    if (!ok) {
        store.m_db.rollback();
        return false;
    }
    return store.commit(false);
}

QJsonObject ContestBook::answer(LogbookStore& store, const QJsonObject& request, const QDateTime& now)
{
    const QString what = request.value("do").toString();
    const std::optional<ContestSession> before = latest(store);
    if (!store.error().isEmpty()) { return refused(store.error()); }
    const auto reply = [&store](const QString& reason, QJsonObject out = {}) {
        out.insert("ok", reason.isEmpty());
        if (!reason.isEmpty()) { out.insert("reason", reason); }
        if (const std::optional<ContestSession> newest = latest(store)) { out.insert("contest", newest->toJson()); }
        return out;
    };
    // What the log keeps of it that is not in a session stays: the last number.
    const auto save = [&](const ContestSession& session) {
        QJsonObject row = session.toJson();
        for (const QJsonObject& old : store.readRows(QStringLiteral("contest_sessions"))) {
            if (old.value("id").toString() == session.id) { row.insert("number", old.value("number")); }
        }
        return reply(store.saveRow(QStringLiteral("contest_sessions"), row) ? QString() : store.error());
    };

    if (what == u"state") { return reply({}); }
    if (what == u"start" || what == u"change") {
        const QJsonObject json = request.value("contest").toObject();
        const bool start = what == u"start";
        const QString id = json.value("id").toString();
        if (start && before && before->id == id) { return reply({}); } // Asked again.
        if (start && before && before->isRunning()) {
            return reply(QStringLiteral("%1 is running already. End it first.").arg(Contests::nameOf(before->contest)));
        }
        if (!start && (!before || before->id != id)) { return reply(QStringLiteral("Another contest has been started since.")); }
        if (start && QUuid(id).isNull()) { return reply(QStringLiteral("The Core could not read this contest.")); }
        ContestSession session = start ? ContestSession() : *before;
        if (start) {
            session.id = id;
            session.contest = json.value("contest").toString();
            // A little early: another computer's clock may be behind this one.
            // Never so early that it has contacts of the running before it.
            qint64 from = now.toSecsSinceEpoch() - kClockSlackSeconds;
            if (before) { from = std::max(from, before->ended.toSecsSinceEpoch() + 1); }
            session.started = QDateTime::fromSecsSinceEpoch(from, QTimeZone::utc());
        }
        session.call = json.value("call").toString().trimmed().toUpper();
        session.sent = json.value("sent").toString();
        session.power = json.value("power").toInt(1);
        session.bonus = json.value("bonus").toInt();
        if (const QString wrong = Contests::problem(session); !wrong.isEmpty()) { return reply(wrong); }
        session.sent = Contests::exchange(session.contest, session.sent);
        return save(session);
    }
    if (what != u"end" && what != u"resume" && what != u"number") {
        return reply(QStringLiteral("The Core could not read this contest request."));
    }
    if (!before || before->id != request.value("id").toString()) {
        return reply(QStringLiteral("Another contest has been started since."));
    }
    if (what == u"number") {
        if (!before->isRunning()) { return reply(QStringLiteral("This contest has ended.")); }
        int number = 0;
        if (!nextNumber(store, before->id, number)) { return reply(store.error()); }
        return reply({}, {{"number", number}});
    }
    ContestSession session = *before;
    if (session.isRunning() == (what == u"resume")) { return reply({}); }
    session.ended = what == u"end" ? QDateTime::fromSecsSinceEpoch(now.toSecsSinceEpoch(), QTimeZone::utc()) : QDateTime();
    return save(session);
}

void ContestBook::remember(LogbookStore& store, const ContestSession& session)
{
    if (!store.m_replica || !session.isKnown()) { return; }
    if (std::optional<ContestSession> held = latest(store)) {
        held->rev = session.rev; // The copy counts its own.
        if (*held == session) { return; }
    }
    store.saveRow(QStringLiteral("contest_sessions"), session.toJson());
}

} // namespace NereusSDR
