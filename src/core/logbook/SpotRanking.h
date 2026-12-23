// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original ranking of spots by what the log lacks.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QStringList>
#include <QVector>

#include <optional>

namespace NereusSDR {

class LogbookStore;
struct SpotData;

// What working a station would add to the log, the best first.
enum class SpotNeed { NewCountry, NewOnBand, NewForMode, NotConfirmed, Worked };

// One station on one band in one mode group, however many spots it has.
struct NEREUS_CORE_EXPORT RankedSpot {
    int index{-1}; // Of its newest spot, in the SpotModel.
    QString call, country, band; // The country is empty when the callsign does not tell.
    QString mode;      // As the spot says it, or worked out from the frequency.
    QString modeGroup; // As ContactFields::modeGroup names it.
    qint64 hz{0};
    QDateTime at;
    SpotNeed need{SpotNeed::Worked};
    QString park, summit; // As in SpotData.
    bool operator==(const RankedSpot&) const = default;
};

namespace SpotRanking {

NEREUS_CORE_EXPORT SpotNeed rank(const WorkedStatus& status);

struct Ranking {
    QVector<RankedSpot> spots; // The best first, and then the newest.
    // The same for every spot by itself, by keyOf().
    QHash<QString, SpotNeed> needs;
};
// Reads the log, so only for its worker. Ask for all the spots at once: what is
// the same for several of them is read once.
NEREUS_CORE_EXPORT Ranking rank(LogbookStore& store, const QVector<SpotData>& spots);

// The mode group of a spot. Where the spot has no mode, the band plan tells.
NEREUS_CORE_EXPORT QString modeGroupOf(const QString& mode, double mhz);
// Names a callsign on a band in a mode group. Empty outside the bands.
NEREUS_CORE_EXPORT QString keyOf(const QString& call, double mhz, const QString& mode);

// "New country", "New for CW on 20m" and so on, for the operator.
NEREUS_CORE_EXPORT QString words(const RankedSpot& spot);

} // namespace SpotRanking

// What the operator wants to hear about. An empty list does not matter, values
// in one list are alternatives, and everything else has to hold as well. Saved
// in the log's `alerts`.
struct NEREUS_CORE_EXPORT AlertRule {
    QString id, name;
    QStringList calls;     // Callsigns, or how they begin.
    QStringList countries; // As the log names them.
    QStringList bands;
    QStringList modes; // Mode groups, or modes such as FT8.
    QVector<SpotNeed> needs;
    bool sound{false};
    bool on{true};
    bool operator==(const AlertRule&) const = default;

    bool matches(const RankedSpot& spot) const; // Also when it is off.
    // {"id","name","calls","countries","bands","modes","needs","sound","on"}
    QJsonObject toJson() const;
    // Nothing for a rule that this version cannot follow in full.
    static std::optional<AlertRule> fromJson(const QJsonObject& json);
};

} // namespace NereusSDR
