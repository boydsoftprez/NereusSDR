// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original statistics of the station logbook.
#include "LogStatistics.h"

#include "ContactFields.h"
#include "core/GreatCircle.h"
#include "core/LogbookStore.h"

#include <QHash>
#include <QSet>
#include <QTimeZone>

#include <algorithm>

namespace NereusSDR {

namespace {

using CountBy = LogbookStore::CountBy;
using Counted = LogbookStore::Counted;

constexpr double kKmPerMile = 1.609344;
constexpr int kMileEdges[] = {0, 500, 1000, 2500, 5000, 7500, 10000};
constexpr int kKmEdges[] = {0, 500, 1000, 2500, 5000, 10000, 15000};

LogFilter without(LogFilter filter, const char* detail)
{
    const QString name = QString::fromLatin1(detail);
    if (!filter.missing.contains(name)) { filter.missing.append(name); }
    return filter;
}

LogFilter between(LogFilter filter, const QDate& first, const QDate& last)
{
    const QDateTime from(first, QTime(0, 0), QTimeZone::utc());
    const QDateTime to(last, QTime(23, 59, 59), QTimeZone::utc());
    if (!filter.from.isValid() || filter.from < from) { filter.from = from; }
    if (!filter.to.isValid() || filter.to > to) { filter.to = to; }
    return filter;
}

LogFilter onBand(LogFilter filter, const QString& band)
{
    if (band.isEmpty()) { return without(filter, "band"); }
    filter.bands = {band};
    return filter;
}

LogFilter oneContact(LogFilter filter, const QUuid& uid)
{
    filter.contacts = {uid};
    return filter;
}

// A band the log has no name for is not known.
int bandRank(const QString& band)
{
    static const QStringList names = ContactFields::bandNames();
    const qsizetype at = names.indexOf(band);
    return static_cast<int>(at < 0 ? names.size() : at);
}
QString knownBand(const QString& band)
{
    static const QStringList names = ContactFields::bandNames();
    return names.contains(band) ? band : QString();
}

void add(StatisticsEntry& entry, const Counted& row)
{
    entry.contacts += row.contacts;
    entry.confirmed += row.confirmed;
}

// The most contacts first, and what is not known last.
void sortByContacts(QVector<StatisticsEntry>& entries)
{
    std::sort(entries.begin(), entries.end(), [](const StatisticsEntry& a, const StatisticsEntry& b) {
        if (a.name.isEmpty() != b.name.isEmpty()) { return b.name.isEmpty(); }
        return a.contacts != b.contacts ? a.contacts > b.contacts : a.name < b.name;
    });
}

bool daysAndBands(LogbookStore& store, const LogFilter& filter, StatisticsResult& out)
{
    QVector<Counted> rows; // In the order of their days.
    if (!store.countBy(filter, {CountBy::Day, CountBy::Band}, rows)) { return false; }
    out.all.filter = filter;
    QMap<int, StatisticsEntry> bands;
    QMap<int, QMap<int, QPair<QString, qint64>>> yearBands;
    QMap<int, StatisticsYear> years;
    for (const Counted& row : rows) {
        add(out.all, row);
        const QString band = knownBand(row.values.at(1));
        const int rank = bandRank(band);
        StatisticsEntry& ofBand = bands[rank];
        ofBand.name = band;
        add(ofBand, row);

        const QString day = row.values.at(0);
        if (out.days.isEmpty() || out.days.last().name != day) {
            const QDate date = QDate::fromString(day, Qt::ISODate);
            out.days.append({day, 0, 0, between(filter, date, date)});
        }
        add(out.days.last(), row);
        const int number = day.left(4).toInt();
        StatisticsYear& year = years[number];
        year.name = day.left(4);
        add(year, row);
        QPair<QString, qint64>& part = yearBands[number][rank];
        part.first = band;
        part.second += row.contacts;
    }
    for (StatisticsEntry& entry : bands) {
        entry.filter = onBand(filter, entry.name);
        out.bands.append(entry);
    }
    for (auto it = years.begin(); it != years.end(); ++it) {
        it->filter = between(filter, QDate(it.key(), 1, 1), QDate(it.key(), 12, 31));
        it->bands = yearBands.value(it.key()).values();
        out.years.append(*it);
    }
    return true;
}

bool hours(LogbookStore& store, const LogFilter& filter, StatisticsResult& out)
{
    QVector<Counted> rows;
    if (!store.countBy(filter, {CountBy::Hour, CountBy::Band}, rows)) { return false; }
    const auto allHours = [](const LogFilter& of) {
        QVector<StatisticsEntry> entries;
        for (int hour = 0; hour < 24; ++hour) {
            LogFilter one = of;
            if (of.hour >= 0 && of.hour != hour) {
                one = oneContact(of, QUuid()); // The filter leaves out this hour.
            } else {
                one.hour = hour;
            }
            entries.append({QString::number(hour), 0, 0, one});
        }
        return entries;
    };
    out.hours = allHours(filter);
    QMap<int, StatisticsBandHours> bands;
    for (const Counted& row : rows) {
        const int hour = row.values.at(0).toInt();
        const QString band = knownBand(row.values.at(1));
        StatisticsBandHours& ofBand = bands[bandRank(band)];
        if (ofBand.hours.isEmpty()) { ofBand = {band, allHours(onBand(filter, band))}; }
        add(out.hours[hour], row);
        add(ofBand.hours[hour], row);
    }
    out.bandHours = bands.values();
    return true;
}

bool modesAndCountries(LogbookStore& store, const LogFilter& filter, StatisticsResult& out)
{
    QVector<Counted> rows;
    if (!store.countBy(filter, {CountBy::ModeGroup}, rows)) { return false; }
    QMap<QString, StatisticsEntry> modes;
    for (const Counted& row : rows) {
        const QString group = row.values.at(0);
        const QString name = ContactFields::modeGroups().contains(group) ? group : QString();
        StatisticsEntry& entry = modes[name];
        entry.name = name;
        entry.filter = filter;
        if (name.isEmpty()) {
            entry.filter = without(filter, "modeGroup");
        } else {
            entry.filter.modeGroups = {name};
        }
        add(entry, row);
    }
    out.modes = modes.values();
    sortByContacts(out.modes);

    if (!store.countBy(filter, {CountBy::Country}, rows)) { return false; }
    for (const Counted& row : rows) {
        const QString name = row.values.at(0);
        LogFilter of = name.isEmpty() ? without(filter, "country") : filter;
        if (!name.isEmpty()) { of.countries = {name}; }
        out.countries.append({name, row.contacts, row.confirmed, of});
        out.countriesWorked += name.isEmpty() ? 0 : 1;
    }
    sortByContacts(out.countries);
    return true;
}

bool distances(LogbookStore& store, const LogFilter& filter, StatisticsResult& out)
{
    QVector<Counted> rows;
    if (!store.countBy(filter, {CountBy::Grid, CountBy::Band, CountBy::MyGrid}, rows)) { return false; }
    const bool miles = out.home.miles;
    const auto& edges = miles ? kMileEdges : kKmEdges;
    const auto addGroup = [&](const LogDistance& range) {
        StatisticsDistance group;
        group.range = range;
        group.filter = filter;
        if (!group.filter.distances.contains(range)) { group.filter.distances.append(range); }
        out.distances.append(group);
    };
    const qsizetype groups = std::size(edges);
    for (qsizetype i = 0; i < groups; ++i) {
        addGroup({out.home.grid, miles, edges[i], i + 1 < groups ? edges[i + 1] : 0, false});
    }
    addGroup({out.home.grid, miles, 0, 0, true});

    // The newest of the contacts that are as far.
    struct Far {
        QString band;
        double distance{-1};
        QUuid uid;
        qint64 at{0};
        void take(const Counted& row, const QString& on, double far)
        {
            if (far > distance || (far == distance && row.latestAt > at)) { *this = {on, far, row.latest, row.latestAt}; }
        }
    };
    QMap<int, Far> onBands;
    Far farthest;
    QSet<QString> squares;
    QString lastGrid, lastMine;
    std::optional<double> distance = out.distances.first().range.to({}, {});
    for (const Counted& row : rows) {
        const QString grid = row.values.at(0);
        const QString mine = row.values.at(2);
        if (grid != lastGrid || mine != lastMine) { // They come in the order of their squares.
            lastGrid = grid;
            lastMine = mine;
            distance = out.distances.first().range.to(grid, mine); // Every group measures alike.
            if (GreatCircle::fromMaidenhead(grid)) { squares.insert(grid.left(4)); }
        }
        const auto group = std::find_if(out.distances.begin(), out.distances.end(),
                                        [&](const StatisticsDistance& one) { return one.range.holds(distance); });
        add(group == out.distances.end() ? out.distances.last() : *group, row);
        if (!distance) { continue; }
        const QString band = knownBand(row.values.at(1));
        farthest.take(row, row.values.at(1), *distance);
        if (!band.isEmpty()) { onBands[bandRank(band)].take(row, band, *distance); }
    }
    out.gridSquares = static_cast<int>(squares.size());

    const auto find = [&](const Far& of) -> std::optional<FarthestContact> {
        const std::optional<LogContact> contact = store.contact(of.uid);
        if (!contact) { return std::nullopt; }
        return FarthestContact{contact->uid, contact->entry.call.trimmed().toUpper(), ContactFields::derive(contact->entry).country,
                               of.band, contact->entry.timeOn, of.distance, oneContact(filter, contact->uid)};
    };
    if (farthest.distance >= 0) { out.farthest = find(farthest); }
    for (const Far& one : std::as_const(onBands)) {
        if (const std::optional<FarthestContact> contact = find(one)) { out.farthestOnBand.append(*contact); }
    }
    return store.error().isEmpty();
}

bool figures(LogbookStore& store, const LogFilter& filter, StatisticsResult& out)
{
    out.stations = store.stations(filter);
    if (!store.error().isEmpty()) { return false; }
    out.confirmed.filter = filter;
    out.confirmed.filter.confirmed = 1;
    if (filter.confirmed == 0) {
        out.confirmed.filter = oneContact(filter, QUuid()); // There is none.
        return true;
    }
    out.confirmed.contacts = store.page(out.confirmed.filter, {}, 0, 0).total;
    out.confirmed.confirmed = out.confirmed.contacts;
    return store.error().isEmpty();
}

} // namespace

// ---- a range of distances in a filter --------------------------------------

std::optional<double> LogDistance::to(const QString& grid, const QString& mine) const
{
    std::optional<GeoPosition> home = GreatCircle::fromMaidenhead(mine);
    if (!home) { home = GreatCircle::fromMaidenhead(from); }
    const std::optional<GeoPosition> there = GreatCircle::fromMaidenhead(grid);
    if (!home || !there) { return std::nullopt; }
    return GreatCircle::distanceKm(*home, *there) / (miles ? kKmPerMile : 1.0);
}

bool LogDistance::holds(const std::optional<double>& distance) const
{
    if (unknown) { return !distance; }
    return distance && *distance >= atLeast && (below <= 0 || *distance < below);
}

QJsonObject LogDistance::toJson() const
{
    QJsonObject json{{"from", from}, {"units", miles ? "mi" : "km"}};
    if (unknown) { json.insert("unknown", true); }
    if (atLeast > 0) { json.insert("atLeast", atLeast); }
    if (below > 0) { json.insert("below", below); }
    return json;
}

LogDistance LogDistance::fromJson(const QJsonObject& json)
{
    return {json.value("from").toString(), json.value("units").toString() != u"km", json.value("atLeast").toInt(),
            json.value("below").toInt(), json.value("unknown").toBool()};
}

// ---- statistics ------------------------------------------------------------

const StatisticsEntry* StatisticsResult::bestDay() const
{
    const StatisticsEntry* best = nullptr;
    for (const StatisticsEntry& day : days) {
        if (!best || day.contacts > best->contacts) { best = &day; }
    }
    return best;
}

bool statisticsPart(LogbookStore& store, const LogFilter& filter, const StatisticsHome& home, int part, StatisticsResult& out)
{
    constexpr bool (*kParts[])(LogbookStore&, const LogFilter&, StatisticsResult&) = {daysAndBands, hours, modesAndCountries,
                                                                                      distances, figures};
    constexpr int kCount = static_cast<int>(std::size(kParts));
    if (part < 0 || part >= kCount) { return false; }
    if (part == 0) {
        out = {};
        out.home = home;
    }
    if (!kParts[part](store, filter, out)) {
        const QString why = store.error();
        out = {};
        out.home = home;
        out.problem = why.isEmpty() ? QStringLiteral("The logbook could not be read.") : why;
        return false;
    }
    // An empty list needs no more.
    return part + 1 < kCount && out.all.contacts > 0;
}

StatisticsResult statistics(LogbookStore& store, const LogFilter& filter, const StatisticsHome& home)
{
    StatisticsResult out;
    for (int part = 0; statisticsPart(store, filter, home, part, out); ++part) { }
    return out;
}

} // namespace NereusSDR
