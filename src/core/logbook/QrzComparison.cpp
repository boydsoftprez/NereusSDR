// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original comparison of the log with a QRZ logbook.
#include "QrzComparison.h"
#include "ContactFields.h"
#include "core/AdifLog.h"
#include "core/LogbookStore.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QTimeZone>

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <optional>

namespace NereusSDR {
namespace {

// Entered by one operator and looked up by the other, so these differ. What
// follows from the callsign, as the country, is worked out here.
constexpr const char* kCompared[] = {"NAME", "RST_SENT", "RST_RCVD", "QTH", "STATE", "GRIDSQUARE"};

bool isSame(const QString& name, const QString& here, const QString& there)
{
    if (here.compare(there, Qt::CaseInsensitive) == 0) { return true; }
    // One of them only says it less exactly.
    return name == u"GRIDSQUARE" && (here.startsWith(there, Qt::CaseInsensitive) || there.startsWith(here, Qt::CaseInsensitive));
}

} // namespace

bool QrzComparison::take(LogbookStore& store, const LogEntry& record)
{
    const QString call = record.call.trimmed().toUpper();
    if (call.isEmpty() || !record.timeOn.isValid()) {
        ++unreadable;
        return true;
    }
    QString band = ContactFields::normalized(QStringLiteral("BAND"), record.band);
    if (band.isEmpty()) { band = ContactFields::bandOf(record.freqMHz); }
    const QString group = ContactFields::modeGroup(record.mode, record.submode);
    const qint64 utc = record.timeOn.toSecsSinceEpoch();
    constexpr qint64 kApart = AdifLog::kDuplicateToleranceMinutes * 60;
    QSqlQuery query(store.m_db);
    if (!store.ask(query, "SELECT uid,coalesce(band,''),coalesce(mode_group,''),utc,deleted_at IS NOT NULL,coalesce(qrz_rcvd,''),adif "
                          "FROM contacts WHERE callsign=? AND utc BETWEEN ? AND ?", {call, utc - kApart, utc + kApart})) { return false; }
    struct Found {
        QUuid uid;
        int rank{0}; // A contact in the log that no other entry fits comes first.
        qint64 apart{0};
        bool confirmed{false};
        QByteArray adif;
    };
    std::optional<Found> best;
    while (query.next()) {
        const QString hereBand = query.value(1).toString();
        const QString hereGroup = query.value(2).toString();
        if ((!band.isEmpty() && !hereBand.isEmpty() && band != hereBand)
            || (!group.isEmpty() && !hereGroup.isEmpty() && group != hereGroup)) { continue; }
        const QUuid uid(query.value(0).toString());
        const QString rcvd = query.value(5).toString();
        Found found{uid, query.value(4).toBool() ? 2 : m_matched.contains(uid) ? 1 : 0, std::llabs(query.value(3).toLongLong() - utc),
                    rcvd == u"Y" || rcvd == u"V", query.value(6).toByteArray()};
        if (!best || found.rank < best->rank || (found.rank == best->rank && found.apart < best->apart)) { best = found; }
    }
    if (query.lastError().isValid()) { return store.failDatabase(query.lastError(), false); }
    if (!best) {
        onlyThere.append(record);
        return true;
    }
    if (best->rank == 2) {
        ++deletedHere;
        return true;
    }
    if (best->rank == 1) { return true; } // QRZ has it twice.
    ++same;
    m_matched.insert(best->uid);
    const LogContact there{0, {}, 0, {}, record, {}};
    if (!best->confirmed && there.field(QStringLiteral("APP_QRZLOG_STATUS")).trimmed().compare(u"C", Qt::CaseInsensitive) == 0) {
        const QString date = there.field(QStringLiteral("APP_QRZLOG_QSLDATE")).trimmed().remove(u'-');
        confirmed.append({best->uid, call, QDate::fromString(date, QStringLiteral("yyyyMMdd")).isValid() ? date : QString()});
    }
    Difference difference{best->uid, call, record.timeOn, {}};
    const QMap<QString, QString> fields = LogbookStore::fieldsIn(best->adif);
    for (const char* name : kCompared) {
        const QString field = QString::fromLatin1(name);
        const QString mine = fields.value(field).simplified();
        const QString theirs = there.field(field).simplified();
        if (!mine.isEmpty() && !theirs.isEmpty() && !isSame(field, mine, theirs)) { difference.fields.append({field, mine, theirs}); }
    }
    if (!difference.fields.isEmpty()) { different.append(difference); }
    return true;
}

bool QrzComparison::next(LogbookStore& store)
{
    store.m_error.clear();
    if (!store.hasHistory()) { return store.fail(QStringLiteral("The logs cannot be compared until the logbook is upgraded.")); }
    if (m_next < m_records.size()) {
        const qsizetype to = std::min<qsizetype>(m_records.size(), m_next + LogbookStore::kBatch);
        for (; m_next < to; ++m_next) {
            if (!take(store, m_records.at(m_next))) { return false; }
        }
        return true;
    }
    m_records.clear();
    QSqlQuery query(store.m_db);
    if (!store.ask(query, "SELECT id,uid,callsign,utc,coalesce(band,''),coalesce(mode,'') FROM contacts "
                          "WHERE deleted_at IS NULL AND id<? ORDER BY id DESC LIMIT ?",
                   {m_before < 0 ? std::numeric_limits<qint64>::max() : m_before, LogbookStore::kBatch})) { return false; }
    int read = 0;
    while (query.next()) {
        ++read;
        m_before = query.value(0).toLongLong();
        const QUuid uid(query.value(1).toString());
        if (m_matched.contains(uid)) { continue; }
        onlyHere.append({uid, query.value(2).toString(), query.value(4).toString(), query.value(5).toString(),
                         QDateTime::fromSecsSinceEpoch(query.value(3).toLongLong(), QTimeZone::utc())});
    }
    if (query.lastError().isValid()) { return store.failDatabase(query.lastError(), false); }
    if (read == LogbookStore::kBatch) { return true; }
    std::stable_sort(onlyHere.begin(), onlyHere.end(), [](const Here& a, const Here& b) { return a.at > b.at; });
    std::stable_sort(onlyThere.begin(), onlyThere.end(), [](const LogEntry& a, const LogEntry& b) { return a.timeOn > b.timeOn; });
    std::stable_sort(different.begin(), different.end(), [](const Difference& a, const Difference& b) { return a.at > b.at; });
    return false;
}

} // namespace NereusSDR
