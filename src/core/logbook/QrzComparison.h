// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original comparison of the log with a QRZ logbook.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QSet>
#include <QString>
#include <QUuid>
#include <QVector>

namespace NereusSDR {

class LogbookStore;

// What one log has and the other has not, and where they differ. Two entries
// are the same contact with the same callsign, band and mode group within two
// minutes. It changes nothing.
class NEREUS_CORE_EXPORT QrzComparison {
public:
    struct Here {
        QUuid uid;
        QString call, band, mode;
        QDateTime at;
    };
    struct Difference {
        QUuid uid;
        QString call;
        QDateTime at;
        struct Field {
            QString name, here, there; // By ADIF name.
        };
        QVector<Field> fields;
    };
    struct Confirmed {
        QUuid uid;
        QString call, date; // The date as ADIF has it, or empty.
    };

    explicit QrzComparison(const QVector<LogEntry>& records) : m_records(records) {}
    // Up to LogbookStore::kBatch contacts, on the log's thread. False when it is
    // done, or when store.error() says why it cannot be.
    bool next(LogbookStore& store);

    QVector<LogEntry> onlyThere;
    QVector<Here> onlyHere;        // The latest first.
    QVector<Difference> different; // Only where both say something.
    QVector<Confirmed> confirmed;  // By QRZ, and not marked here yet.
    int same{0};                   // In both, whether or not they differ.
    int deletedHere{0};            // At QRZ and in Deleted here.
    int unreadable{0};             // At QRZ, without a callsign or a time.

private:
    bool take(LogbookStore& store, const LogEntry& record);
    QVector<LogEntry> m_records;
    qsizetype m_next{0};
    qint64 m_before{-1}; // The contact that was looked at last.
    QSet<QUuid> m_matched;
};

} // namespace NereusSDR
