// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original award counts of the station log.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

namespace NereusSDR {

class LogbookStore;

enum class Award { Dxcc, States, CqZones, Continents, Grids, Wpx, Iota, Counties, Parks, Summits };
inline constexpr Award kAwards[] = {Award::Dxcc, Award::States, Award::CqZones, Award::Continents, Award::Grids,
                                    Award::Wpx, Award::Iota, Award::Counties, Award::Parks, Award::Summits};

// The award as a filter and tests/data/logbook/awards-expected.json name it.
NEREUS_CORE_EXPORT QString awardId(Award award);
NEREUS_CORE_EXPORT std::optional<Award> awardWithId(const QString& id);
NEREUS_CORE_EXPORT QString awardTitle(Award award);
// Only LoTW and paper cards confirm for DXCC, States and CQ zones. For Worked
// All Continents eQSL does too, but not QRZ:
// https://www.wia.org.au/members/wiadxawards/wac/. For the others both do.
NEREUS_CORE_EXPORT bool isConfirmedByCardsOnly(Award award);
NEREUS_CORE_EXPORT bool isConfirmedByQrz(Award award);
// Contacts on 60m count for neither DXCC nor Worked All States: section I, rule
// 6 of the ARRL's DXCC rules, and rules 3 and 9 of its WAS rules. In the log
// they are contacts like any other.
NEREUS_CORE_EXPORT bool countsOnBand(Award award, const QString& band);
// How many confirmed entries the basic award takes, or 0 where there is no one
// number: grid squares are counted for each band, and the park and summit
// programs do not go by confirmations.
NEREUS_CORE_EXPORT int awardGoal(Award award);

// Something an award asks for: a country, a state, a zone.
struct AwardEntry {
    QString key;       // As in AwardRow.
    QString name;      // To show.
    QString continent; // Of a country only.
};
// Everything the award asks for. Empty where that is not a short, fixed list:
// for grids, prefixes, islands, counties, parks and summits.
NEREUS_CORE_EXPORT const QVector<AwardEntry>& awardEntries(Award award);
NEREUS_CORE_EXPORT QString awardEntryName(Award award, const QString& key);

// Empty means every band, and every mode.
struct AwardFilter {
    QString band;      // As the log names it.
    QString modeGroup; // As ContactFields::modeGroup() does.
};

struct AwardCount {
    int worked{0};
    int confirmed{0};
};
struct AwardRow {
    // The entity's prefix, the state's letters, the zone's number, the
    // continent's letters, a square of 4 characters, a WPX prefix, "EU-005",
    // "MA,MIDDLESEX", or a park's or summit's reference.
    QString key, name;
    int worked{0}, confirmed{0}; // Contacts.
    // Contacts too. What the filter says about the band does not hold for
    // `byBand`, nor what it says about the mode for `byModeGroup`.
    QMap<QString, AwardCount> byBand, byModeGroup;
};
struct AwardResult {
    Award award{Award::Dxcc};
    QVector<AwardRow> rows; // Worked at least once, in the order of their keys.
    int worked{0}, confirmed{0}; // Rows.
    QMap<QString, AwardCount> byBand, byModeGroup; // Rows, as in AwardRow.
    bool bandCounts{true}; // False when the filter is for a band that the award leaves out.
    QString problem; // Why there is no answer, for the operator.
};

// Counts the contacts that `among` finds, inside the database. On the log's
// thread. LogbookStore::totals() has its countries, states and zones from here.
NEREUS_CORE_EXPORT AwardResult awards(LogbookStore& store, Award award, const AwardFilter& filter = {}, const LogFilter& among = {});
// The keys that are not confirmed: of everything the award asks for, worked or
// not, and where that is not a fixed list of what was worked. None on a band
// that the award leaves out.
NEREUS_CORE_EXPORT QStringList needed(const AwardResult& result);
NEREUS_CORE_EXPORT QStringList needed(LogbookStore& store, Award award, const AwardFilter& filter = {});

// The prefix that counts for CQ's WPX award. The rules are section V.C of
// https://cqwpx.com/rules.htm and https://cqwpx.com/rules_faq.htm, as read on
// 2026-12-22: everything up to the end of the first number, a portable prefix
// in place of the station's own, a zero where there is no number, and nothing
// for /P, /M, /MM and the like. Empty when there is none.
NEREUS_CORE_EXPORT QString wpxPrefix(const QString& call);

// How the database finds what a contact counts for. Whatever counts, filters or
// asks for confirmations goes by these, so that they always agree.
namespace AwardSql {
// Awards that can take several entries of one contact have a JSON list, and
// `entry` is then for each `value` in it. NULL where a contact does not count.
// For WPX it is the callsign, whose prefix wpxPrefix() has to find.
struct Source {
    QString entry, list;
    // Where few contacts have such a list: which do, and the entry of the others.
    QString hasList{}, single{};
};
Source source(Award award);
QString confirmed(Award award); // 1 or 0.
// The one of the 50 United States that a contact is with, or NULL, on any band.
QString state();
} // namespace AwardSql

} // namespace NereusSDR
