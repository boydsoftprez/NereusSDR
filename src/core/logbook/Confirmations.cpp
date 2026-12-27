// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original confirmations of logged contacts.
#include "Confirmations.h"
#include "AnswerFile.h"
#include "Awards.h"
#include "ContactFields.h"
#include "LogbookService.h"
#include "LogbookWorker.h"
#include "ServiceQueue.h"
#include "core/AdifLog.h"
#include "core/LogbookStore.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimer>

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

namespace NereusSDR {
namespace {

// What a service's records say, and where that goes in a contact.
struct Service {
    LogSource source;
    const char* name;          // serviceName() takes it.
    const char* column;        // In `contacts`.
    const char* received;      // Set to `yes`.
    const char* yes;
    const char* receivedDate;
    const char* recordSays[2]; // One of these. A record with neither is a confirmation.
    const char* recordDate[2]; // The first that is there.
};
constexpr Service kServices[] = {
    {LogSource::Lotw, "lotw", "lotw_rcvd", "LOTW_QSL_RCVD", "Y", "LOTW_QSLRDATE",
     {"QSL_RCVD", "LOTW_QSL_RCVD"}, {"QSLRDATE", "LOTW_QSLRDATE"}},
    {LogSource::Eqsl, "eqsl", "eqsl_rcvd", "EQSL_QSL_RCVD", "Y", "EQSL_QSLRDATE",
     {"EQSL_QSL_RCVD", "EQSL_QSL_RCVD"}, {"EQSL_QSLRDATE", "QSLRDATE"}},
    // QRZ marks a contact that both stations have logged with C.
    {LogSource::QrzLogbook, "qrzLogbook", "qrz_rcvd", "APP_QRZLOG_STATUS", "C", "APP_QRZLOG_QSLDATE",
     {"APP_QRZLOG_STATUS", "APP_QRZLOG_STATUS"}, {"APP_QRZLOG_QSLDATE", "APP_QRZLOG_QSLDATE"}},
};

const Service* serviceOf(LogSource source)
{
    for (const Service& service : kServices) {
        if (service.source == source) { return &service; }
    }
    return nullptr;
}

QString valueIn(const LogContact& record, const char* const (&names)[2])
{
    for (const char* name : names) {
        const QString value = record.field(QString::fromLatin1(name)).trimmed();
        if (!value.isEmpty()) { return value; }
    }
    return {};
}

// What the service says of the contact itself, in one spelling.
QString keyOf(const LogEntry& record)
{
    const LogContact fields{0, {}, 0, {}, record, {}};
    return QStringList{record.call.trimmed().toUpper(), record.timeOn.toUTC().toString(QStringLiteral("yyyyMMddHHmmss")),
                       ContactFields::normalized(QStringLiteral("BAND"), record.band), record.mode.trimmed().toUpper(),
                       record.submode.trimmed().toUpper(), fields.field(QStringLiteral("STATION_CALLSIGN")).trimmed().toUpper()}
        .join(u'|');
}

bool isDate(const QString& value) { return QDate::fromString(value, QStringLiteral("yyyyMMdd")).isValid(); }

// Runs until the last set is in or one is not taken, and then forgets itself.
struct Run {
    ApplyChanges apply;
    QPointer<QObject> context;
    std::function<void(ConfirmationReport)> done;
    std::shared_ptr<Confirmations::Matching> matching;
    QUuid group{QUuid::createUuid()};
    QString title;
    qsizetype next{0};
};

void finish(Run& run, const QString& problem)
{
    ConfirmationReport& report = run.matching->report;
    report.problem = problem;
    report.unmatched = int(report.noMatch.size() + report.twoMatches.size());
    if (report.confirmed > 0) { report.group = run.group; }
    if (run.context && run.done) { run.done(report); }
}

void saveNext(const std::shared_ptr<Run>& run)
{
    if (!run->context) { return; }
    const QVector<ContactChange>& changes = run->matching->changes;
    if (run->next >= changes.size()) {
        finish(*run, {});
        return;
    }
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = run->group;
    set.source = run->matching->source;
    set.title = run->title;
    set.changes = changes.mid(run->next, LogbookStore::kBatch);
    run->next += set.changes.size();
    run->apply(set, [run, count = int(set.changes.size())](const ApplyResult& result) {
        if (result.status != ApplyResult::Status::Applied) {
            finish(*run, result.reason.isEmpty() ? QStringLiteral("The logbook did not take these confirmations.") : result.reason);
            return;
        }
        run->matching->report.confirmed += count;
        saveNext(run);
    });
}

void applyAs(const QUuid& group, LogbookWorker* log, const ApplyChanges& apply, LogSource source, const QVector<LogEntry>& records,
             QObject* context, std::function<void(ConfirmationReport)> done)
{
    const auto run = std::make_shared<Run>();
    run->group = group;
    run->apply = apply;
    run->context = context;
    run->done = std::move(done);
    run->matching = std::make_shared<Confirmations::Matching>();
    run->matching->source = source;
    run->matching->records = records;
    const Service* const service = serviceOf(source);
    if (service) { run->title = QStringLiteral("Confirmed by %1").arg(serviceName(QString::fromLatin1(service->name))); }
    if (!log) {
        QTimer::singleShot(0, context, [run] { finish(*run, QStringLiteral("There is no logbook here.")); });
        return;
    }
    const auto problem = std::make_shared<QString>();
    log->inBatches(context, [matching = run->matching, problem](LogbookStore& store) {
        const bool more = Confirmations::match(store, *matching);
        if (!store.error().isEmpty()) { *problem = store.error(); }
        return more && problem->isEmpty();
    }, [run, problem] {
        if (!problem->isEmpty()) {
            finish(*run, *problem);
        } else {
            saveNext(run);
        }
    });
}

void applyAndKeep(const QUuid& group, LogbookService* service, LogSource source, const QVector<LogEntry>& records, QObject* context,
                  std::function<void(ConfirmationReport)> done)
{
    const ApplyChanges apply = [service = QPointer<LogbookService>(service), context = QPointer<QObject>(context)]
        (const ChangeSet& set, std::function<void(ApplyResult)> answer) {
        // An empty destination: these are no new contacts.
        if (service && context) { service->apply(set, {}, context, std::move(answer)); }
    };
    const auto keep = [service = QPointer<LogbookService>(service), source, records, context, done = std::move(done)]
        (const ConfirmationReport& report) {
        if (!service || !report.problem.isEmpty()) {
            if (done) { done(report); }
            return;
        }
        struct Keeping {
            ConfirmationReport report;
            qsizetype next{0};
        };
        const auto keeping = std::make_shared<Keeping>(Keeping{report, 0});
        service->worker()->inBatches(context, [keeping, source, records](LogbookStore& store) {
            const bool more = Confirmations::keepUnmatched(store, source, records, keeping->report, keeping->next);
            keeping->report.problem = store.error();
            return more;
        }, [keeping, done] {
            if (done) { done(keeping->report); }
        });
    };
    applyAs(group, service ? service->worker() : nullptr, apply, source, records, context, keep);
}

// Confirmations that come in parts.
struct Parts {
    QPointer<LogbookService> service;
    LogSource source;
    NextConfirmations next;
    QPointer<QObject> context;
    std::function<void(ConfirmationReport)> done;
    QUuid group{QUuid::createUuid()};
    ConfirmationReport all;
};
constexpr int kInPart = 2000;

void nextPart(const std::shared_ptr<Parts>& parts)
{
    struct Part {
        QVector<LogEntry> records;
        QString problem;
        bool more{false};
    };
    if (!parts->service || !parts->context) { return; }
    parts->service->worker()->ask<std::shared_ptr<Part>>(parts->context, [next = parts->next](LogbookStore&) {
        auto part = std::make_shared<Part>();
        part->more = next(part->records, kInPart, part->problem);
        return part;
    }, [parts](const std::shared_ptr<Part>& part) {
        const auto finish = [parts](const QString& problem) {
            parts->all.problem = problem;
            if (parts->all.confirmed > 0) { parts->all.group = parts->group; }
            if (parts->done) { parts->done(parts->all); }
        };
        if (!part->problem.isEmpty() || part->records.isEmpty()) {
            if (part->problem.isEmpty() && part->more) {
                nextPart(parts);
            } else {
                finish(part->problem);
            }
            return;
        }
        applyAndKeep(parts->group, parts->service, parts->source, part->records, parts->context,
                     [parts, finish, more = part->more](const ConfirmationReport& report) {
            parts->all.confirmed += report.confirmed;
            parts->all.already += report.already;
            parts->all.others += report.others;
            parts->all.unmatched += report.unmatched;
            parts->all.seq = report.seq;
            if (more && report.problem.isEmpty()) {
                nextPart(parts);
            } else {
                finish(report.problem);
            }
        });
    });
}

} // namespace

bool Confirmations::match(LogbookStore& store, Matching& matching)
{
    store.m_error.clear();
    const Service* const service = serviceOf(matching.source);
    if (!service) { return store.fail(QStringLiteral("Confirmations do not come from there.")); }
    if (!store.hasHistory()) { return store.fail(QStringLiteral("This cannot be saved until the logbook is upgraded.")); }
    if (matching.next == 0) { matching.report.seq = store.headSeq(); }
    const qsizetype to = std::min<qsizetype>(matching.records.size(), matching.next + LogbookStore::kBatch);
    for (; matching.next < to; ++matching.next) {
        const LogEntry& record = matching.records.at(matching.next);
        const LogContact fields{0, {}, 0, {}, record, {}};
        const QString says = valueIn(fields, service->recordSays).toUpper();
        if (!says.isEmpty() && says != QLatin1StringView(service->yes) && says != u"V") {
            ++matching.report.others;
            continue;
        }
        QString band = ContactFields::normalized(QStringLiteral("BAND"), record.band);
        if (band.isEmpty()) { band = ContactFields::bandOf(record.freqMHz); }
        const QString group = ContactFields::modeGroup(record.mode, record.submode);
        const QString call = record.call.trimmed().toUpper();
        if (call.isEmpty() || !record.timeOn.isValid() || band.isEmpty() || group.isEmpty()) {
            matching.report.noMatch.append(record);
            continue;
        }
        const qint64 utc = record.timeOn.toSecsSinceEpoch();
        QSqlQuery query(store.m_db);
        if (!store.ask(query, "SELECT uid,rev," + QString::fromLatin1(service->column) + ",abs(utc-?) AS apart FROM contacts "
                              "WHERE callsign=? AND utc BETWEEN ? AND ? AND deleted_at IS NULL AND band=? AND mode_group=? "
                              "ORDER BY apart",
                       {utc, call, utc - kMinutesApart * 60, utc + kMinutesApart * 60, band, group})) { return false; }
        struct Candidate {
            QUuid uid;
            qint64 rev;
            QString had;
            qint64 apart;
        };
        QVector<Candidate> near;
        while (query.next()) {
            near.append({QUuid(query.value(0).toString()), query.value(1).toLongLong(), query.value(2).toString(),
                         query.value(3).toLongLong()});
        }
        if (query.lastError().isValid()) { return store.failDatabase(query.lastError(), false); }
        if (near.isEmpty()) {
            matching.report.noMatch.append(record);
            continue;
        }
        if (near.size() > 1) {
            // Those in the very mode that was confirmed, when there are any. Of
            // what is left the nearest in time is meant.
            const QString mode = ContactFields::modeName(record.mode, record.submode);
            QVector<Candidate> same;
            for (const Candidate& one : std::as_const(near)) {
                const std::optional<LogContact> contact = store.contact(one.uid);
                if (!store.error().isEmpty()) { return false; }
                if (contact && ContactFields::modeName(contact->entry.mode, contact->entry.submode) == mode) { same.append(one); }
            }
            if (!same.isEmpty()) { near = same; }
        }
        if (near.size() > 1 && near.at(0).apart == near.at(1).apart) {
            matching.report.twoMatches.append(record);
            continue;
        }
        const auto& [uid, rev, had, apart] = near.first();
        if (had == u"Y" || had == u"V" || matching.matched.contains(uid)) {
            ++matching.report.already;
            continue;
        }
        matching.matched.insert(uid);
        ContactChange change{uid, LogAction::Edit, rev, {{QString::fromLatin1(service->received), QString::fromLatin1(service->yes)}}};
        if (const QString date = valueIn(fields, service->recordDate).remove(u'-'); isDate(date)) {
            change.fields.insert(QString::fromLatin1(service->receivedDate), date);
        }
        matching.changes.append(change);
    }
    return matching.next < matching.records.size();
}

void applyConfirmations(LogbookWorker* log, const ApplyChanges& apply, LogSource source, const QVector<LogEntry>& records,
                        QObject* context, std::function<void(ConfirmationReport)> done)
{
    applyAs(QUuid::createUuid(), log, apply, source, records, context, std::move(done));
}

void applyConfirmations(LogbookService* service, LogSource source, const QVector<LogEntry>& records, QObject* context,
                        std::function<void(ConfirmationReport)> done)
{
    applyAndKeep(QUuid::createUuid(), service, source, records, context, std::move(done));
}

void applyConfirmations(LogbookService* service, LogSource source, const NextConfirmations& next, QObject* context,
                        std::function<void(ConfirmationReport)> done)
{
    const auto parts = std::make_shared<Parts>();
    parts->service = service;
    parts->source = source;
    parts->next = next;
    parts->context = context;
    parts->done = std::move(done);
    nextPart(parts);
}

NextConfirmations recordsIn(AnswerFile file)
{
    return [records = std::make_shared<AnswerRecords>(std::move(file))](QVector<LogEntry>& out, int most, QString& problem) {
        const bool more = records->next(out, most);
        if (records->failed()) { problem = QStringLiteral("The answer could not be read from the disk."); }
        return more;
    };
}

bool Confirmations::keepUnmatched(LogbookStore& store, LogSource source, const QVector<LogEntry>& records,
                                  const ConfirmationReport& report, qsizetype& next)
{
    const Service* const service = serviceOf(source);
    if (!service) { return store.fail(QStringLiteral("Confirmations do not come from there.")); }
    QSet<QString> none, several;
    for (const LogEntry& record : report.noMatch) { none.insert(keyOf(record)); }
    for (const LogEntry& record : report.twoMatches) { several.insert(keyOf(record)); }
    const QString name = QString::fromLatin1(service->name);
    if (!store.beginRows()) { return false; }
    const qsizetype to = std::min<qsizetype>(records.size(), next + LogbookStore::kBatch);
    for (qsizetype at = next; at < to; ++at) {
        const LogEntry& record = records.at(at);
        const QString key = keyOf(record);
        const QString adif = record.toAdifRecord();
        // Named as it is kept, so that it has the same name when it is read
        // from there and compared again.
        const QString kept = keyOf(AdifLog::parse(adif).value(0, record));
        const QString call = record.call.trimmed().toUpper();
        if (call.isEmpty()) { continue; }
        const bool fits = !none.contains(key) && !several.contains(key);
        const QVariant utc = record.timeOn.isValid() ? QVariant(record.timeOn.toSecsSinceEpoch()) : QVariant();
        QSqlQuery query(store.m_db);
        const bool ok = fits
            ? store.ask(query, "DELETE FROM unmatched_confirmations WHERE service=? AND key=?", {name, kept})
            : store.ask(query, "INSERT INTO unmatched_confirmations(service,key,callsign,utc,several,adif,seq) "
                               "VALUES(?,?,?,?,?,?,?) ON CONFLICT(service,key) DO UPDATE SET several=excluded.several,"
                               "seq=max(seq,excluded.seq)",
                        {name, kept, call, utc, several.contains(key) ? 1 : 0, adif.toUtf8(), report.seq});
        if (!ok) {
            store.m_db.rollback();
            return false;
        }
    }
    if (!store.commit(false)) { return false; }
    next = to;
    return next < records.size();
}

UnmatchedConfirmations Confirmations::unmatched(LogbookStore& store, int most)
{
    UnmatchedConfirmations out;
    store.m_error.clear();
    if (!store.hasHistory()) {
        store.fail(QStringLiteral("This logbook cannot say this until it is upgraded."));
        return out;
    }
    QSqlQuery query(store.m_db);
    if (!store.ask(query, "SELECT count(*) FROM unmatched_confirmations WHERE hidden=0") || !query.next()) { return out; }
    out.total = query.value(0).toInt();
    query.finish();
    if (!store.ask(query, "SELECT id,service,several,adif,(SELECT count(*) FROM contacts c WHERE c.callsign=u.callsign "
                          "AND c.deleted_at IS NULL) FROM unmatched_confirmations u WHERE hidden=0 "
                          "ORDER BY utc DESC,id DESC LIMIT ?", {most})) { return {}; }
    while (query.next()) {
        const QVector<LogEntry> record = AdifLog::parse(query.value(3).toByteArray());
        out.rows.append({query.value(0).toLongLong(), query.value(1).toString(), record.value(0),
                         query.value(2).toBool(), query.value(4).toInt()});
    }
    if (query.lastError().isValid()) { store.failDatabase(query.lastError(), false); }
    return out;
}

Confirmations::Again Confirmations::compareAgain(LogbookStore& store, qint64 after)
{
    Again out;
    store.m_error.clear();
    if (!store.hasHistory()) { return out; }
    const qint64 head = store.headSeq();
    QSqlQuery query(store.m_db);
    // One that fits several may fit one when another callsign was corrected.
    if (!store.ask(query, "SELECT id,service,adif,(several=1 AND seq<?) OR EXISTS(SELECT 1 FROM contacts c JOIN changes h "
                          "ON h.uid=c.uid WHERE c.callsign=u.callsign AND h.seq>u.seq) FROM unmatched_confirmations u "
                          "WHERE id>? ORDER BY id LIMIT ?", {head, after, LogbookStore::kBatch})) { return out; }
    while (query.next()) {
        if (query.value(3).toBool()) {
            const Service* service = nullptr;
            for (const Service& known : kServices) {
                if (query.value(1).toString() == QLatin1StringView(known.name)) { service = &known; }
            }
            if (service && !out.records.isEmpty() && service->source != out.source) { return out; }
            if (service) {
                out.source = service->source;
                out.records += AdifLog::parse(query.value(2).toByteArray());
            }
        }
        out.last = query.value(0).toLongLong();
    }
    if (query.lastError().isValid()) {
        store.failDatabase(query.lastError(), false);
        return {};
    }
    return out;
}

bool Confirmations::hideUnmatched(LogbookStore& store, qint64 id, bool hidden)
{
    if (!store.beginRows()) { return false; }
    QSqlQuery query(store.m_db);
    if (!store.ask(query, "UPDATE unmatched_confirmations SET hidden=? WHERE id=?", {hidden ? 1 : 0, id})) {
        store.m_db.rollback();
        return false;
    }
    query.finish();
    return store.commit(false);
}

QVector<CardToAsk> Confirmations::whoToAsk(LogbookStore& store)
{
    QVector<CardToAsk> out;
    store.m_error.clear();
    if (!store.hasHistory()) {
        store.fail(QStringLiteral("This logbook cannot say who to ask until it is upgraded."));
        return out;
    }
    struct Wanted {
        CardToAsk::For what;
        Award award;
        const char* order; // Of those with as many contacts.
    };
    constexpr Wanted all[] = {{CardToAsk::For::Country, Award::Dxcc, "country"},
                              {CardToAsk::For::State, Award::States, "entry"},
                              {CardToAsk::For::Zone, Award::CqZones, "cq_zone"}};
    QSet<QString> states;
    QSet<QString> zones;
    for (const Wanted& wanted : all) {
        struct Missing {
            QString key;
            qint64 id{0};
            int contacts{0};
        };
        QJsonArray entries;
        for (const AwardRow& row : awards(store, wanted.award).rows) {
            if (row.confirmed == 0) { entries.append(row.key); }
        }
        if (!store.m_error.isEmpty()) { return {}; }
        if (entries.isEmpty()) { continue; }
        QVector<Missing> missing;
        QSqlQuery query(store.m_db);
        // Read through once, whatever the number of countries: the contact to
        // ask of each is the one that was asked already, or the latest.
        if (!store.ask(query, "SELECT entry,id,contacts FROM (SELECT entry,id,country,cq_zone,"
                              "count(*) OVER w AS contacts,max(yes) OVER w AS confirmed,"
                              "row_number() OVER (PARTITION BY entry ORDER BY coalesce(qsl_rcvd,'')='R' DESC,utc DESC,id DESC) AS place "
                              "FROM (SELECT id,country,cq_zone,qsl_rcvd,utc,(" + AwardSql::source(wanted.award).entry + ") AS entry,"
                              + AwardSql::confirmed(wanted.award) + " AS yes FROM contacts WHERE deleted_at IS NULL) "
                              "WHERE entry IN (SELECT value FROM json_each(?)) WINDOW w AS (PARTITION BY entry)) "
                              "WHERE place=1 AND confirmed=0 ORDER BY contacts DESC," + QString::fromLatin1(wanted.order),
                       {QString::fromUtf8(QJsonDocument(entries).toJson(QJsonDocument::Compact))})) { return {}; }
        while (query.next()) {
            missing.append({query.value(0).toString(), query.value(1).toLongLong(), query.value(2).toInt()});
        }
        query.finish();
        for (const Missing& one : std::as_const(missing)) {
            if ((wanted.what == CardToAsk::For::State && states.contains(one.key))
                || (wanted.what == CardToAsk::For::Zone && zones.contains(one.key))) {
                continue;
            }
            const QString name = wanted.what == CardToAsk::For::Zone ? one.key : awardEntryName(wanted.award, one.key);
            const QVector<LogContact> found = store.readContacts(QStringLiteral("id=?"), {one.id});
            if (!store.m_error.isEmpty()) { return {}; }
            if (found.isEmpty()) { continue; }
            const LogContact& contact = found.first();
            const ContactFields::Derived derived = ContactFields::derive(contact.entry);
            states.insert(derived.state == u"DC" ? QStringLiteral("MD") : derived.state);
            zones.insert(QString::number(derived.cqZone));
            out.append({wanted.what, name, contact, one.contacts,
                        contact.field(QStringLiteral("QSL_RCVD")).trimmed().compare(u"R", Qt::CaseInsensitive) == 0});
        }
    }
    return out;
}

ContactChange Confirmations::asking(const LogContact& contact)
{
    // ADIF: "the logging station has requested a QSL card".
    return {contact.uid, LogAction::Edit, contact.rev, {{QStringLiteral("QSL_RCVD"), QStringLiteral("R")}}};
}

namespace {
QString postal(const LogContact& contact)
{
    const QString local = contact.field(QStringLiteral("ADDRESS_INTL")).trimmed();
    return local.isEmpty() ? contact.field(QStringLiteral("ADDRESS")).trimmed() : local;
}
} // namespace

bool Confirmations::hasAddress(const LogContact& contact) { return !postal(contact).isEmpty(); }

QString Confirmations::address(const LogContact& contact)
{
    QStringList lines;
    const auto add = [&lines](const QString& text) {
        for (const QString& line : QString(text).replace(u'\r', u'\n').split(u'\n')) {
            const QString words = line.simplified();
            if (!words.isEmpty() && !lines.contains(words, Qt::CaseInsensitive)) { lines << words; }
        }
    };
    add(contact.entry.name);
    add(contact.entry.call.trimmed().toUpper());
    if (hasAddress(contact)) {
        add(postal(contact));
    } else {
        add(contact.entry.qth);
        add(ContactFields::derive(contact.entry).country);
        lines << QStringLiteral("(No street address in the log)");
    }
    const QString via = contact.field(QStringLiteral("QSL_VIA")).simplified();
    if (!via.isEmpty()) { lines << QStringLiteral("QSL by way of %1").arg(via); }
    return lines.join(u'\n');
}

} // namespace NereusSDR
