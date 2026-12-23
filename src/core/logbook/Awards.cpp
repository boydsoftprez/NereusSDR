// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original award counts of the station log.
#include "Awards.h"

#include "ContactFields.h"
#include "LogbookSchema.h"
#include "core/LogbookStore.h"

#include <QCoreApplication>
#include <QHash>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <iterator>

namespace NereusSDR {
namespace {

struct Known {
    Award award;
    const char* id;
    const char* title;
    int goal;
};
constexpr Known kKnown[] = {
    {Award::Dxcc, "dxcc", QT_TRANSLATE_NOOP("Awards", "Countries (DXCC)"), 100},
    {Award::States, "states", QT_TRANSLATE_NOOP("Awards", "Worked All States"), 50},
    {Award::CqZones, "cqZones", QT_TRANSLATE_NOOP("Awards", "CQ zones"), 40},
    {Award::Continents, "continents", QT_TRANSLATE_NOOP("Awards", "Continents"), 6},
    {Award::Grids, "grids", QT_TRANSLATE_NOOP("Awards", "Grid squares"), 0},
    {Award::Wpx, "wpx", QT_TRANSLATE_NOOP("Awards", "Prefixes (WPX)"), 400},
    {Award::Iota, "iota", QT_TRANSLATE_NOOP("Awards", "Islands (IOTA)"), 100},
    {Award::Counties, "counties", QT_TRANSLATE_NOOP("Awards", "US counties"), 500},
    {Award::Parks, "parks", QT_TRANSLATE_NOOP("Awards", "Parks hunted"), 0},
    {Award::Summits, "summits", QT_TRANSLATE_NOOP("Awards", "Summits worked"), 0},
};
const Known& known(Award award)
{
    return *std::find_if(std::begin(kKnown), std::end(kKnown), [award](const Known& one) { return one.award == award; });
}

QStringList stateCodes()
{
    QStringList codes = ContactFields::usStates().keys();
    codes.sort();
    return codes;
}

// A list for IN (). The values are this program's own.
QString inQuotes(const QStringList& values) { return "'" + values.join(QStringLiteral("','")) + "'"; }

constexpr auto kInTheStates = "entity_prefix IN ('K','KL','KH6')";
constexpr auto k60m = "60m";

// Only for contacts on a band that counts.
QString onItsBands(const QString& entry)
{
    return QStringLiteral("CASE WHEN ifnull(band,'')<>'%1' THEN %2 END").arg(QLatin1StringView(k60m), entry);
}

// "A,B" as a JSON list. Nothing where it has characters that no reference has.
QString asList(const QString& text)
{
    return QStringLiteral("CASE WHEN %1 NOT GLOB '*[^A-Z0-9,@ -]*' THEN '\"'||replace(replace(%1,' ',''),',','\",\"')||'\"' "
                          "ELSE '\"\"' END").arg(text);
}

// Everything up to the end of the first number, with a zero after the second
// letter where there is no number.
QString firstPart(const QString& part)
{
    static const QRegularExpression numbered(QStringLiteral("^[0-9]?[A-Z]+[0-9]+"));
    const auto match = numbered.match(part);
    if (match.hasMatch()) { return match.captured(); }
    QString out;
    int letters = 0;
    for (const QChar one : part) {
        out += one;
        letters += one.isLetter() ? 1 : 0;
        if (letters == 2) { break; }
    }
    return letters > 0 ? out + u'0' : QString();
}

} // namespace

QString awardId(Award award) { return QString::fromLatin1(known(award).id); }

std::optional<Award> awardWithId(const QString& id)
{
    for (const Known& one : kKnown) {
        if (id == QLatin1StringView(one.id)) { return one.award; }
    }
    return std::nullopt;
}

QString awardTitle(Award award) { return QCoreApplication::translate("Awards", known(award).title); }

bool isConfirmedByCardsOnly(Award award)
{
    return award == Award::Dxcc || award == Award::States || award == Award::CqZones;
}

bool isConfirmedByQrz(Award award) { return !isConfirmedByCardsOnly(award) && award != Award::Continents; }

bool countsOnBand(Award award, const QString& band)
{
    return band != QLatin1StringView(k60m) || (award != Award::Dxcc && award != Award::States);
}

int awardGoal(Award award) { return known(award).goal; }

const QVector<AwardEntry>& awardEntries(Award award)
{
    static const QVector<AwardEntry> countries = [] {
        QVector<AwardEntry> out;
        for (const ContactFields::Country& country : ContactFields::countryList()) {
            out.append({country.prefix, country.name, country.continent});
        }
        std::sort(out.begin(), out.end(), [](const AwardEntry& a, const AwardEntry& b) { return a.key < b.key; });
        return out;
    }();
    static const QVector<AwardEntry> states = [] {
        QVector<AwardEntry> out;
        for (const QString& code : stateCodes()) { out.append({code, ContactFields::usStates().value(code), {}}); }
        std::sort(out.begin(), out.end(), [](const AwardEntry& a, const AwardEntry& b) { return a.name < b.name; });
        return out;
    }();
    static const QVector<AwardEntry> zones = [] {
        QVector<AwardEntry> out;
        for (int zone = 1; zone <= 40; ++zone) {
            out.append({QString::number(zone), QCoreApplication::translate("Awards", "Zone %1").arg(zone), {}});
        }
        return out;
    }();
    static const QVector<AwardEntry> continents{
        {QStringLiteral("NA"), QCoreApplication::translate("Awards", "North America"), {}},
        {QStringLiteral("SA"), QCoreApplication::translate("Awards", "South America"), {}},
        {QStringLiteral("EU"), QCoreApplication::translate("Awards", "Europe"), {}},
        {QStringLiteral("AF"), QCoreApplication::translate("Awards", "Africa"), {}},
        {QStringLiteral("AS"), QCoreApplication::translate("Awards", "Asia"), {}},
        {QStringLiteral("OC"), QCoreApplication::translate("Awards", "Oceania"), {}}};
    static const QVector<AwardEntry> none;
    switch (award) {
    case Award::Dxcc: return countries;
    case Award::States: return states;
    case Award::CqZones: return zones;
    case Award::Continents: return continents;
    default: return none;
    }
}

QString awardEntryName(Award award, const QString& key)
{
    for (const AwardEntry& entry : awardEntries(award)) {
        if (entry.key == key) { return entry.name; }
    }
    const qsizetype comma = award == Award::Counties ? key.indexOf(u',') : -1;
    return comma > 0 ? key.mid(comma + 1) + QStringLiteral(", ") + key.left(comma) : key;
}

namespace AwardSql {

QString state()
{
    return QStringLiteral("CASE WHEN %1 THEN CASE WHEN state='DC' THEN 'MD' WHEN state IN (%2) THEN state END END")
        .arg(QLatin1StringView(kInTheStates), inQuotes(stateCodes()));
}

Source source(Award award)
{
    const QString states = inQuotes(stateCodes());
    switch (award) {
    case Award::Dxcc:
        return {onItsBands(QStringLiteral("entity_prefix")), {}};
    case Award::States:
        return {onItsBands(state()), {}};
    case Award::CqZones:
        return {QStringLiteral("CAST(cq_zone AS TEXT)"), {}};
    case Award::Continents:
        return {QStringLiteral("CASE WHEN continent IN ('NA','SA','EU','AF','AS','OC') THEN continent END"), {}};
    case Award::Grids:
        // A contact on a line or a corner counts for each square it touches.
        return {QStringLiteral("CASE WHEN value GLOB '[A-R][A-R][0-9][0-9]*' THEN substr(value,1,4) END"),
                QStringLiteral("'[\"'||CASE WHEN grid GLOB '[A-R][A-R][0-9][0-9]*' THEN substr(grid,1,4) ELSE '' END||'\",'||")
                    + "coalesce((SELECT " + asList(QStringLiteral("v")) + " FROM (SELECT upper("
                    + LogbookSchema::recordField("VUCC_GRIDS") + ") AS v) WHERE v IS NOT NULL),'\"\"')||']'",
                LogbookSchema::hasRecordField("VUCC_GRIDS"),
                QStringLiteral("CASE WHEN grid GLOB '[A-R][A-R][0-9][0-9]*' THEN substr(grid,1,4) END")};
    case Award::Wpx:
        return {QStringLiteral("callsign"), {}};
    case Award::Iota:
        return {"(SELECT v FROM (SELECT upper(trim(" + LogbookSchema::recordField("IOTA")
                    + ")) AS v) WHERE v GLOB '[A-Z][A-Z]-[0-9][0-9][0-9]')", {}};
    case Award::Counties:
        return {QStringLiteral("CASE WHEN %1 THEN (SELECT v FROM (SELECT replace(upper(trim(%2)),', ',',') AS v) "
                               "WHERE substr(v,3,1)=',' AND length(v)>3 AND substr(v,1,2) IN (%3)) END")
                    .arg(QLatin1StringView(kInTheStates), LogbookSchema::recordField("CNTY"), states), {}};
    case Award::Parks:
        // "US-0001@US-WY" says in which state a park that lies in several was.
        return {QStringLiteral("(SELECT v FROM (SELECT substr(value,1,instr(value||'@','@')-1) AS v) WHERE v GLOB '?*-[0-9]*')"),
                "'['||coalesce(" + asList(QStringLiteral("park")) + ",'')||']'"};
    case Award::Summits:
        return {QStringLiteral("CASE WHEN summit GLOB '?*/?*' THEN summit END"), {}};
    }
    return {};
}

QString confirmed(Award award)
{
    if (isConfirmedByCardsOnly(award)) { return QStringLiteral("confirmed"); }
    return QStringLiteral("(confirmed=1 OR coalesce(eqsl_rcvd,'') IN ('Y','V')")
        + (isConfirmedByQrz(award) ? QStringLiteral(" OR coalesce(qrz_rcvd,'')='Y')") : QStringLiteral(")"));
}

} // namespace AwardSql

AwardResult awards(LogbookStore& store, Award award, const AwardFilter& filter, const LogFilter& among)
{
    AwardResult out;
    out.award = award;
    out.bandCounts = countsOnBand(award, filter.band);
    struct Row {
        AwardRow row;
        bool counts{false};
    };
    QMap<QString, Row> rows;
    QHash<QString, QString> prefixes;
    for (const LogbookStore::AwardGroup& group : store.awardGroups(award, among)) {
        QString key = group.entry;
        if (award == Award::Wpx) {
            const auto known = prefixes.constFind(key);
            key = known == prefixes.cend() ? *prefixes.insert(key, wpxPrefix(key)) : *known;
            if (key.isEmpty()) { continue; }
        }
        Row& row = rows[key];
        const auto add = [&group](AwardCount& to) {
            to.worked += group.contacts;
            to.confirmed += group.confirmed;
        };
        const bool onBand = filter.band.isEmpty() || group.band == filter.band;
        const bool inMode = filter.modeGroup.isEmpty() || group.modeGroup == filter.modeGroup;
        if (inMode && !group.band.isEmpty()) { add(row.row.byBand[group.band]); }
        if (onBand && !group.modeGroup.isEmpty()) { add(row.row.byModeGroup[group.modeGroup]); }
        if (onBand && inMode) {
            row.row.worked += group.contacts;
            row.row.confirmed += group.confirmed;
        }
    }
    out.problem = store.error();
    if (!out.problem.isEmpty()) { return out; }
    const auto count = [](const QMap<QString, AwardCount>& contacts, QMap<QString, AwardCount>& into) {
        for (auto it = contacts.cbegin(); it != contacts.cend(); ++it) {
            AwardCount& total = into[it.key()];
            ++total.worked;
            total.confirmed += it->confirmed > 0 ? 1 : 0;
        }
    };
    for (auto it = rows.begin(); it != rows.end(); ++it) {
        count(it->row.byBand, out.byBand);
        count(it->row.byModeGroup, out.byModeGroup);
        if (it->row.worked == 0) { continue; }
        it->row.key = it.key();
        it->row.name = awardEntryName(award, it.key());
        out.confirmed += it->row.confirmed > 0 ? 1 : 0;
        out.rows.append(it->row);
    }
    out.worked = static_cast<int>(out.rows.size());
    if (award == Award::CqZones) {
        std::sort(out.rows.begin(), out.rows.end(), [](const AwardRow& a, const AwardRow& b) { return a.key.toInt() < b.key.toInt(); });
    }
    return out;
}

QStringList needed(const AwardResult& result)
{
    QStringList out;
    if (!result.problem.isEmpty() || !result.bandCounts) { return out; }
    QSet<QString> confirmed;
    for (const AwardRow& row : result.rows) {
        if (row.confirmed > 0) { confirmed.insert(row.key); }
    }
    const QVector<AwardEntry>& all = awardEntries(result.award);
    for (const AwardEntry& entry : all) {
        if (!confirmed.contains(entry.key)) { out << entry.key; }
    }
    if (!all.isEmpty()) { return out; }
    for (const AwardRow& row : result.rows) {
        if (row.confirmed == 0) { out << row.key; }
    }
    return out;
}

QStringList needed(LogbookStore& store, Award award, const AwardFilter& filter) { return needed(awards(store, award, filter)); }

QString wpxPrefix(const QString& call)
{
    QStringList parts = call.trimmed().toUpper().split(u'/', Qt::SkipEmptyParts);
    if (parts.isEmpty() || (parts.size() == 1 && parts.first().size() < 3)) { return {}; }
    // Kinds of operation and license classes. A single letter is one too,
    // except the few that are a country.
    static const QSet<QString> notPrefixes{
        QStringLiteral("MM"), QStringLiteral("AM"), QStringLiteral("PM"), QStringLiteral("LH"), QStringLiteral("LGT"),
        QStringLiteral("QRP"), QStringLiteral("QRPP"), QStringLiteral("AG"), QStringLiteral("AE"), QStringLiteral("KT")};
    static const QString countryLetters = QStringLiteral("FGIKNW");
    QChar area;
    for (qsizetype i = parts.size() - 1; i > 0; --i) {
        const QString part = parts.at(i);
        const bool single = part.size() == 1;
        if (single && part.at(0).isDigit()) { area = part.at(0); }
        if ((single && !countryLetters.contains(part)) || notPrefixes.contains(part)) { parts.removeAt(i); }
    }
    if (parts.size() == 1) {
        QString out = firstPart(parts.first());
        if (area.isNull() || out.isEmpty()) { return out; }
        while (out.back().isDigit()) { out.chop(1); }
        return out + area;
    }
    // The portable prefix is the part that is no callsign by itself. Where both
    // could be one, as VP2M could, it is the shorter.
    static const QRegularExpression whole(QStringLiteral("^[0-9]?[A-Z]+[0-9]+[A-Z]+$"));
    const auto isWhole = [](const QString& part) { return whole.match(part).hasMatch(); };
    const QString& portable = *std::min_element(parts.cbegin(), parts.cend(), [&](const QString& a, const QString& b) {
        return isWhole(a) != isWhole(b) ? !isWhole(a) : a.size() < b.size();
    });
    return firstPart(portable);
}

} // namespace NereusSDR
