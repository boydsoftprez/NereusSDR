// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original ranking of spots by what the log lacks.
#include "SpotRanking.h"

#include "core/DxccColorProvider.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "models/SpotModel.h"

#include <QCoreApplication>
#include <QJsonArray>

#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

namespace NereusSDR {
namespace {

constexpr std::pair<SpotNeed, const char*> kNeeds[] = {
    {SpotNeed::NewCountry, "newCountry"}, {SpotNeed::NewOnBand, "newOnBand"}, {SpotNeed::NewForMode, "newForMode"},
    {SpotNeed::NotConfirmed, "notConfirmed"}, {SpotNeed::Worked, "worked"}};

// Two programs seldom give the same frequency to the hertz.
constexpr qint64 kSameHz = 2000;

QString tr(const char* text) { return QCoreApplication::translate("SpotRanking", text); }

double mhzOf(const SpotData& spot) { return spot.rxFreqMhz > 0.0 ? spot.rxFreqMhz : spot.txFreqMhz; }

} // namespace

namespace SpotRanking {

SpotNeed rank(const WorkedStatus& status)
{
    return status.newCountry ? SpotNeed::NewCountry
        : status.newBand     ? SpotNeed::NewOnBand
        : status.newMode     ? SpotNeed::NewForMode
        : status.needQsl     ? SpotNeed::NotConfirmed
                             : SpotNeed::Worked;
}

QString modeGroupOf(const QString& mode, double mhz)
{
    const QString name = mode.trimmed().toUpper();
    if (name.isEmpty()) { return DxccColorProvider::modeGroupAt(mhz); }
    // FreeDV's own names for its versions, and HamDV's for its modes.
    if (name.startsWith(u"RADE") || name.startsWith(u"FREEDV") || name.startsWith(u"NORA")
        || name.startsWith(u"PACE") || name.startsWith(u"MONDRIAN")) { return QStringLiteral("PHONE"); }
    return ContactFields::modeGroup(name, {});
}

QString keyOf(const QString& call, double mhz, const QString& mode)
{
    const QString band = ContactFields::bandOf(mhz);
    return band.isEmpty() ? QString() : call.trimmed().toUpper() + u'|' + band + u'|' + modeGroupOf(mode, mhz);
}

Ranking rank(LogbookStore& store, const QVector<SpotData>& spots)
{
    struct Heard {
        RankedSpot spot;
        QString key;
        bool said{false}; // The mode.
    };
    QVector<Heard> all;
    all.reserve(spots.size());
    for (const SpotData& from : spots) {
        const double mhz = mhzOf(from);
        Heard heard;
        heard.key = keyOf(from.callsign, mhz, from.mode);
        if (heard.key.isEmpty() || from.callsign.trimmed().isEmpty() || from.source == u"Memory") { continue; }
        RankedSpot& spot = heard.spot;
        spot.index = from.index;
        spot.call = from.callsign.trimmed().toUpper();
        spot.band = ContactFields::bandOf(mhz);
        spot.modeGroup = modeGroupOf(from.mode, mhz);
        spot.mode = from.mode.trimmed().toUpper();
        heard.said = !spot.mode.isEmpty();
        spot.hz = std::llround(mhz * 1.0e6);
        spot.at = from.timestamp.isValid() ? from.timestamp : QDateTime::fromMSecsSinceEpoch(from.lastSeenMs);
        spot.park = from.park;
        spot.summit = from.summit;
        all.append(heard);
    }
    std::sort(all.begin(), all.end(), [](const Heard& a, const Heard& b) {
        return a.spot.at != b.spot.at ? a.spot.at > b.spot.at : a.spot.index > b.spot.index;
    });

    // A spot without a mode is the station another one says it for, close by.
    QHash<QString, QVector<const Heard*>> saying;
    for (const Heard& heard : std::as_const(all)) {
        if (heard.said) { saying[heard.spot.call + u'|' + heard.spot.band].append(&heard); }
    }
    Ranking out;
    QHash<QString, qsizetype> rows; // By callsign, band and mode group.
    QHash<QString, qsizetype> rowOf; // By the spot's own key.
    for (const Heard& heard : std::as_const(all)) {
        RankedSpot spot = heard.spot;
        if (!heard.said) {
            for (const Heard* const other : saying.value(spot.call + u'|' + spot.band)) {
                if (std::abs(other->spot.hz - spot.hz) > kSameHz) { continue; }
                spot.mode = other->spot.mode;
                spot.modeGroup = other->spot.modeGroup;
                break;
            }
        }
        const QString station = spot.call + u'|' + spot.band + u'|' + spot.modeGroup;
        const auto known = rows.constFind(station);
        if (known == rows.cend()) {
            rows.insert(station, out.spots.size());
            rowOf.insert(heard.key, out.spots.size());
            out.spots.append(spot);
            continue;
        }
        rowOf.insert(heard.key, *known);
        RankedSpot& row = out.spots[*known];
        if (row.mode.isEmpty()) { row.mode = spot.mode; }
        // Not every spot of a station says where it is.
        if (row.park.isEmpty() && row.summit.isEmpty()) {
            row.park = spot.park;
            row.summit = spot.summit;
        }
    }

    // What is needed is the same for a whole country on a band in a mode group.
    QHash<QString, std::pair<QString, SpotNeed>> known;
    for (RankedSpot& spot : out.spots) {
        LogEntry entry;
        entry.call = spot.call;
        const QString country = ContactFields::derive(entry).country;
        const QString same = country + u'|' + spot.band + u'|' + spot.modeGroup;
        auto at = known.constFind(same);
        if (at == known.cend()) {
            const WorkedStatus status = store.worked(spot.call, spot.band, spot.modeGroup, {}, {});
            at = known.insert(same, {status.country, rank(status)});
        }
        std::tie(spot.country, spot.need) = *at;
        if (spot.mode.isEmpty()) {
            spot.mode = spot.modeGroup == u"PHONE" ? QStringLiteral("SSB") : spot.modeGroup == u"DATA" ? tr("Data") : spot.modeGroup;
        }
    }
    for (auto it = rowOf.cbegin(); it != rowOf.cend(); ++it) { out.needs.insert(it.key(), out.spots.at(it.value()).need); }
    // They are in the order of their time already.
    std::stable_sort(out.spots.begin(), out.spots.end(), [](const RankedSpot& a, const RankedSpot& b) { return a.need < b.need; });
    return out;
}

QString words(const RankedSpot& spot)
{
    if (spot.country.isEmpty()) { return tr("Country not known"); }
    switch (spot.need) {
    case SpotNeed::NewCountry: return tr("New country");
    case SpotNeed::NewOnBand: return tr("New on %1").arg(spot.band);
    case SpotNeed::NewForMode:
        return tr("New for %1 on %2").arg(spot.modeGroup == u"PHONE" ? tr("phone") : spot.modeGroup == u"DATA" ? tr("data") : spot.modeGroup,
                                          spot.band);
    case SpotNeed::NotConfirmed: return tr("Country not confirmed");
    case SpotNeed::Worked: break;
    }
    return tr("Worked before");
}

} // namespace SpotRanking

// ---- alerts ----------------------------------------------------------------

bool AlertRule::matches(const RankedSpot& spot) const
{
    const auto has = [](const QStringList& list, const QString& value) {
        return list.isEmpty() || list.contains(value, Qt::CaseInsensitive);
    };
    if (!has(countries, spot.country) || !has(bands, spot.band)) { return false; }
    if (!modes.isEmpty() && !has(modes, spot.modeGroup) && !has(modes, spot.mode)) { return false; }
    if (!needs.isEmpty() && (!needs.contains(spot.need) || spot.country.isEmpty())) { return false; }
    if (calls.isEmpty()) { return true; }
    // Any part counts, as in VP8/K1ABC.
    QStringList parts = spot.call.split(u'/', Qt::SkipEmptyParts);
    parts.prepend(spot.call);
    return std::any_of(calls.cbegin(), calls.cend(), [&parts](const QString& start) {
        return std::any_of(parts.cbegin(), parts.cend(),
                           [&start](const QString& part) { return part.startsWith(start, Qt::CaseInsensitive); });
    });
}

QJsonObject AlertRule::toJson() const
{
    QJsonArray needed;
    for (const SpotNeed need : needs) { needed.append(QString::fromLatin1(kNeeds[static_cast<int>(need)].second)); }
    return {{"id", id}, {"name", name}, {"calls", QJsonArray::fromStringList(calls)},
            {"countries", QJsonArray::fromStringList(countries)}, {"bands", QJsonArray::fromStringList(bands)},
            {"modes", QJsonArray::fromStringList(modes)}, {"needs", needed}, {"sound", sound}, {"on", on}};
}

std::optional<AlertRule> AlertRule::fromJson(const QJsonObject& json)
{
    AlertRule out;
    out.id = json.value("id").toString();
    out.name = json.value("name").toString();
    const auto list = [&json](const char* name) {
        QStringList values;
        for (const QJsonValue& value : json.value(QLatin1StringView(name)).toArray()) {
            if (!value.toString().trimmed().isEmpty()) { values << value.toString().trimmed(); }
        }
        return values;
    };
    out.calls = list("calls");
    out.countries = list("countries");
    out.bands = list("bands");
    out.modes = list("modes");
    for (const QString& name : list("needs")) {
        const auto* const need = std::find_if(std::begin(kNeeds), std::end(kNeeds),
                                              [&name](const auto& row) { return name == QLatin1StringView(row.second); });
        // Left out, it would ask for more than the operator wanted.
        if (need == std::end(kNeeds)) { return std::nullopt; }
        out.needs.append(need->first);
    }
    out.sound = json.value("sound").toBool(false);
    out.on = json.value("on").toBool(true);
    if (out.id.isEmpty()) { return std::nullopt; }
    return out;
}

} // namespace NereusSDR
