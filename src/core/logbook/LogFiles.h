// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original files of the station log.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QByteArray>
#include <QDateTime>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVector>

class QIODevice;

namespace NereusSDR {

class LogbookStore;

// What a file would add to the log. Nothing is added by making one.
struct ImportPlan {
    enum class Kind { Fresh, Duplicate, Similar, Unreadable };
    // One that is not simply new, to show.
    struct Item {
        Kind kind{Kind::Duplicate};
        QString call, band, mode;
        QDateTime utc;
    };
    static constexpr int kMostItems = 200; // Of each kind. The counts have all.

    int fresh{0};
    int duplicate{0};  // In the log, in Deleted or earlier in the file already.
    int similar{0};    // The same station, band and mode within two minutes.
    int unreadable{0}; // No callsign, no valid date and time, or too large.
    QVector<ContactChange> toAdd;      // The new ones, in the file's order.
    QVector<ContactChange> toAddToo;   // The similar ones, if they are wanted.
    QVector<Item> items;
    QString problem; // Why there is no plan, for the operator.
};

namespace LogFiles {

// Contacts for ADIF: each record as the log holds it, so that fields NereusSDR
// does not know go along. False when the device takes no more.
NEREUS_CORE_EXPORT QByteArray adifHeader();
NEREUS_CORE_EXPORT QByteArray adifRecord(const LogContact& contact);
NEREUS_CORE_EXPORT bool writeAdif(QIODevice& device, const QVector<LogContact>& contacts);

// The columns of the log as a table: utc, call, freq, band, mode, sent, rcvd,
// name, qth, country, state, grid, miles, confirmed, comment, watts, myGrid,
// park, summit and contest.
struct Column {
    QString id, title;
};
NEREUS_CORE_EXPORT const QVector<Column>& columns();
NEREUS_CORE_EXPORT QString titleOf(const QString& column);
NEREUS_CORE_EXPORT QString cell(const LogContact& contact, const QString& column);
// By LoTW or a paper card, which is what "confirmed" means where a number of
// contacts is said and in the log's filter. The confirmed column names each one
// that has confirmed the contact, eQSL and QRZ too.
NEREUS_CORE_EXPORT bool isConfirmed(const LogContact& contact);

// A table for a spreadsheet: UTF-8, with a line of titles. What a spreadsheet
// would run as a formula has an apostrophe in front.
NEREUS_CORE_EXPORT QByteArray csvHeader(const QStringList& columns);
NEREUS_CORE_EXPORT QByteArray csvRow(const LogContact& contact, const QStringList& columns);
NEREUS_CORE_EXPORT bool writeCsv(QIODevice& device, const QVector<LogContact>& contacts, const QStringList& columns);

// Compares a file with the log, up to LogbookStore::kBatch contacts at a time.
// On the log's thread.
class NEREUS_CORE_EXPORT Planner {
public:
    explicit Planner(const QByteArray& adif);
    bool next(LogbookStore& store); // False when it is done.
    const ImportPlan& plan() const { return m_plan; }

private:
    void take(LogbookStore& store, const QByteArray& record);
    void show(ImportPlan::Kind kind, const LogEntry& entry);
    const QByteArray m_adif;
    qsizetype m_at{0};
    QSet<QUuid> m_seen;
    ImportPlan m_plan;
};
NEREUS_CORE_EXPORT ImportPlan plan(LogbookStore& store, const QByteArray& adif);

} // namespace LogFiles
} // namespace NereusSDR
