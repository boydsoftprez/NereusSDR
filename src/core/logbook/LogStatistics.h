// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original statistics of the station logbook.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QPair>
#include <QVector>

#include <optional>

namespace NereusSDR {

class LogbookStore;

// One figure. `filter` finds exactly the contacts it counts.
struct StatisticsEntry {
    // Which one, in the log's own spelling: the hour from "0" to "23", "20m",
    // "2026-01-31", "2026", "PHONE", "Japan". Empty for the contacts that do
    // not have this detail or have one the log does not know.
    QString name;
    qint64 contacts{0};
    // Of them, by LoTW or a card. With an award in the filter, as that counts it.
    qint64 confirmed{0};
    LogFilter filter;
};

struct StatisticsYear : StatisticsEntry {
    QVector<QPair<QString, qint64>> bands; // Contacts, the longest wave first.
};

struct StatisticsBandHours {
    QString band; // As StatisticsEntry::name.
    QVector<StatisticsEntry> hours; // All 24.
};

struct StatisticsDistance : StatisticsEntry {
    LogDistance range;
};

struct FarthestContact {
    QUuid uid;
    QString callsign, country, band;
    QDateTime at;
    double distance{0};
    LogFilter filter; // That one contact.
};

// Where distances are measured from, and in what.
struct StatisticsHome {
    // For the contacts that do not say from which square they were made.
    QString grid;
    bool miles{true};
};

// The contacts of each list add up to `all`. Every contact in the log has a time.
struct StatisticsResult {
    QString problem; // Why there are none, for the operator.
    StatisticsHome home;
    StatisticsEntry all, confirmed;
    qint64 stations{0};    // Different callsigns.
    int countriesWorked{0}, gridSquares{0};
    QVector<StatisticsEntry> hours; // UTC. All 24.
    QVector<StatisticsBandHours> bandHours;
    QVector<StatisticsEntry> bands; // The longest wave first.
    QVector<StatisticsEntry> days;  // UTC, only those with contacts. Oldest first.
    QVector<StatisticsYear> years;
    QVector<StatisticsEntry> modes, countries; // The most contacts first.
    // Every group, the nearest first, and then the contacts whose distance is not known.
    QVector<StatisticsDistance> distances;
    std::optional<FarthestContact> farthest;
    QVector<FarthestContact> farthestOnBand;
    // The day with the most contacts, the earliest of several. Null for none.
    const StatisticsEntry* bestDay() const;
};

// Counts the contacts that `filter` finds. The log adds them up; they are not
// loaded.
NEREUS_CORE_EXPORT StatisticsResult statistics(LogbookStore& store, const LogFilter& filter, const StatisticsHome& home = {});
// The same in parts, from part 0 up, so that other work can be done in between.
// False after the last one, or with a problem.
NEREUS_CORE_EXPORT bool statisticsPart(LogbookStore& store, const LogFilter& filter, const StatisticsHome& home, int part,
                                       StatisticsResult& out);

} // namespace NereusSDR
