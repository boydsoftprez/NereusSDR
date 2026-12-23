// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original confirmations of logged contacts.
#include "Confirmations.h"
#include "ContactFields.h"
#include "LogbookService.h"
#include "LogbookWorker.h"
#include "ServiceQueue.h"
#include "core/LogbookStore.h"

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

} // namespace

bool Confirmations::match(LogbookStore& store, Matching& matching)
{
    store.m_error.clear();
    const Service* const service = serviceOf(matching.source);
    if (!service) { return store.fail(QStringLiteral("Confirmations do not come from there.")); }
    if (!store.hasHistory()) { return store.fail(QStringLiteral("This cannot be saved until the logbook is upgraded.")); }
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
        if (!store.ask(query, "SELECT uid,rev," + QString::fromLatin1(service->column) + " FROM contacts WHERE callsign=? "
                              "AND utc BETWEEN ? AND ? AND deleted_at IS NULL AND band=? AND mode_group=? LIMIT 2",
                       {call, utc - kMinutesApart * 60, utc + kMinutesApart * 60, band, group})) { return false; }
        if (!query.next()) {
            if (query.lastError().isValid()) { return store.failDatabase(query.lastError(), false); }
            matching.report.noMatch.append(record);
            continue;
        }
        const QUuid uid(query.value(0).toString());
        const qint64 rev = query.value(1).toLongLong();
        const QString had = query.value(2).toString();
        if (query.next()) {
            matching.report.twoMatches.append(record);
            continue;
        }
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
    const auto run = std::make_shared<Run>();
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

void applyConfirmations(LogbookService* service, LogSource source, const QVector<LogEntry>& records, QObject* context,
                        std::function<void(ConfirmationReport)> done)
{
    const ApplyChanges apply = [service = QPointer<LogbookService>(service), context = QPointer<QObject>(context)]
        (const ChangeSet& set, std::function<void(ApplyResult)> answer) {
        // An empty destination: these are no new contacts.
        if (service && context) { service->apply(set, {}, context, std::move(answer)); }
    };
    applyConfirmations(service ? service->worker() : nullptr, apply, source, records, context, std::move(done));
}

QVector<CardToAsk> Confirmations::whoToAsk(LogbookStore& store)
{
    QVector<CardToAsk> out;
    store.m_error.clear();
    if (!store.hasHistory()) {
        store.fail(QStringLiteral("This logbook cannot say who to ask until it is upgraded."));
        return out;
    }
    // As LogbookStore::totals counts them.
    const QString american = QStringLiteral("entity_prefix IN ('K','KL','KH6')");
    const QString state = QStringLiteral("CASE WHEN state='DC' THEN 'MD' ELSE state END");
    struct Award {
        CardToAsk::For what;
        QString key, which;
    };
    const Award awards[] = {{CardToAsk::For::Country, QStringLiteral("country"), QStringLiteral("entity_prefix IS NOT NULL")},
                            {CardToAsk::For::State, state, american + QStringLiteral(" AND state IS NOT NULL")},
                            {CardToAsk::For::Zone, QStringLiteral("cq_zone"), QStringLiteral("cq_zone IS NOT NULL")}};
    QSet<QString> states;
    QSet<QString> zones;
    for (const Award& award : awards) {
        struct Missing {
            QString key;
            qint64 id{0};
            int contacts{0};
        };
        QVector<Missing> missing;
        QSqlQuery query(store.m_db);
        // Read through once, whatever the number of countries: the contact to
        // ask of each is the one that was asked already, or the latest.
        if (!store.ask(query, "SELECT award,id,contacts FROM (SELECT " + award.key + " AS award,id,"
                              "count(*) OVER w AS contacts,max(confirmed) OVER w AS confirmed,"
                              "row_number() OVER (PARTITION BY " + award.key
                              + " ORDER BY coalesce(qsl_rcvd,'')='R' DESC,utc DESC,id DESC) AS place "
                              "FROM contacts WHERE deleted_at IS NULL AND " + award.which
                              + " WINDOW w AS (PARTITION BY " + award.key + ")) "
                              "WHERE place=1 AND confirmed=0 ORDER BY contacts DESC,award")) { return {}; }
        while (query.next()) {
            missing.append({query.value(0).toString(), query.value(1).toLongLong(), query.value(2).toInt()});
        }
        query.finish();
        for (const Missing& one : std::as_const(missing)) {
            QString name = one.key;
            if (award.what == CardToAsk::For::State) {
                name = ContactFields::usStates().value(one.key);
                if (name.isEmpty() || states.contains(one.key)) { continue; }
            } else if (award.what == CardToAsk::For::Zone && zones.contains(one.key)) {
                continue;
            }
            const QVector<LogContact> found = store.readContacts(QStringLiteral("id=?"), {one.id});
            if (!store.m_error.isEmpty()) { return {}; }
            if (found.isEmpty()) { continue; }
            const LogContact& contact = found.first();
            const ContactFields::Derived derived = ContactFields::derive(contact.entry);
            states.insert(derived.state == u"DC" ? QStringLiteral("MD") : derived.state);
            zones.insert(QString::number(derived.cqZone));
            out.append({award.what, name, contact, one.contacts,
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
