// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original facts worked out from a logged contact.
#include "ContactFields.h"
#include "core/CtyDatParser.h"
#include "core/logbook/MapGeometry.h"

#include <QCoreApplication>
#include <QRegularExpression>
#include <QSet>

#include <cmath>

// cty.dat is compiled into NereusCore. Q_INIT_RESOURCE must sit outside any
// namespace; registering it again does nothing.
static void initLogbookCtyResource()
{
    Q_INIT_RESOURCE(cty);
}

namespace NereusSDR {

QString LogContact::field(const QString& adifName) const
{
    const QString name = adifName.toUpper();
    const QDateTime utc = entry.timeOn.toUTC();
    if (name == u"CALL") { return entry.call; }
    if (name == u"QSO_DATE") { return utc.isValid() ? utc.toString(QStringLiteral("yyyyMMdd")) : QString(); }
    if (name == u"TIME_ON") { return utc.isValid() ? utc.toString(QStringLiteral("hhmmss")) : QString(); }
    if (name == u"FREQ") { return entry.freqMHz > 0.0 ? QString::number(entry.freqMHz, 'f', 6) : QString(); }
    if (name == u"BAND") { return entry.band; }
    if (name == u"MODE") { return entry.mode; }
    if (name == u"SUBMODE") { return entry.submode; }
    if (name == u"RST_SENT") { return entry.rstSent; }
    if (name == u"RST_RCVD") { return entry.rstRcvd; }
    if (name == u"GRIDSQUARE") { return entry.gridSquare; }
    if (name == u"MY_GRIDSQUARE") { return entry.myGridSquare; }
    if (name == u"MY_SOTA_REF") { return entry.mySotaRef; }
    if (name == u"SOTA_REF") { return entry.sotaRef; }
    if (name == u"NAME") { return entry.name; }
    if (name == u"QTH") { return entry.qth; }
    if (name == u"COUNTRY") { return entry.country; }
    if (name == u"COMMENT") { return entry.comment; }
    if (name == u"TX_PWR") { return entry.txPowerW > 0.0 ? QString::number(entry.txPowerW, 'g', 15) : QString(); }
    if (name == u"APP_LONGPATH_QRZUP" || name == u"APP_NEREUS_QRZUP") {
        return entry.uploadedToQrz ? QStringLiteral("Y") : QString();
    }
    // Parks are held apart from every other special activity (LogEntry.h).
    if (!entry.myPotaRef.trimmed().isEmpty()) {
        if (name == u"MY_SIG") { return QStringLiteral("POTA"); }
        if (name == u"MY_SIG_INFO") { return entry.myPotaRef; }
    }
    if (!entry.potaRef.trimmed().isEmpty()) {
        if (name == u"SIG") { return QStringLiteral("POTA"); }
        if (name == u"SIG_INFO") { return entry.potaRef; }
    }
    for (const auto& extra : entry.extras) {
        if (extra.first == name) { return extra.second; }
    }
    return {};
}

namespace ContactFields {
namespace {

struct BandEdges {
    const char* name;
    double low;
    double high;
};
// The ADIF 3.1.4 Band enumeration, in MHz.
constexpr BandEdges kBands[] = {
    {"2190m", 0.1357, 0.1378}, {"630m", 0.472, 0.479}, {"560m", 0.501, 0.504}, {"160m", 1.8, 2.0},
    {"80m", 3.5, 4.0}, {"60m", 5.06, 5.45}, {"40m", 7.0, 7.3}, {"30m", 10.1, 10.15},
    {"20m", 14.0, 14.35}, {"17m", 18.068, 18.168}, {"15m", 21.0, 21.45}, {"12m", 24.890, 24.99},
    {"10m", 28.0, 29.7}, {"8m", 40.0, 45.0}, {"6m", 50.0, 54.0}, {"5m", 54.000001, 69.9},
    {"4m", 70.0, 71.0}, {"2m", 144.0, 148.0}, {"1.25m", 222.0, 225.0}, {"70cm", 420.0, 450.0},
    {"33cm", 902.0, 928.0}, {"23cm", 1240.0, 1300.0}, {"13cm", 2300.0, 2450.0}, {"9cm", 3300.0, 3500.0},
    {"6cm", 5650.0, 5925.0}, {"3cm", 10000.0, 10500.0}, {"1.25cm", 24000.0, 24250.0},
    {"6mm", 47000.0, 47200.0}, {"4mm", 75500.0, 81000.0}, {"2.5mm", 119980.0, 123000.0},
    {"2mm", 134000.0, 149000.0}, {"1mm", 241000.0, 250000.0}, {"submm", 300000.0, 7500000.0},
};

const CtyDatParser& countries() { return countryTable(); }

} // namespace

const CtyDatParser& countryTable()
{
    static const CtyDatParser table = [] {
        initLogbookCtyResource();
        CtyDatParser parser;
        parser.loadFromResource(QStringLiteral(":/cty.dat"));
        return parser;
    }();
    return table;
}

namespace {

// cty.dat lists six places that count for the Worked All Europe award and not
// for DXCC, marked with a "*". It does not name their DXCC entity.
QString dxccPrefix(const QString& primaryPrefix)
{
    static const QHash<QString, QString> kParents{
        {QStringLiteral("*4U1V"), QStringLiteral("OE")}, // Vienna International Centre
        {QStringLiteral("*GM/S"), QStringLiteral("GM")}, // Shetland Islands
        {QStringLiteral("*IG9"), QStringLiteral("I")},   // African Italy
        {QStringLiteral("*IT9"), QStringLiteral("I")},   // Sicily
        {QStringLiteral("*JW/B"), QStringLiteral("JW")}, // Bear Island
        {QStringLiteral("*TA1"), QStringLiteral("TA")},  // European Turkey
    };
    return kParents.value(primaryPrefix, primaryPrefix);
}

bool looksLikeWholeCall(const QString& part)
{
    static const QRegularExpression whole(QStringLiteral("^([A-Z]{1,2}|[A-Z][0-9]|[0-9][A-Z]{1,2})[0-9]+[A-Z]+$"));
    return whole.match(part).hasMatch();
}

// The part of a callsign with a "/" that says where the station is.
QString placePart(QStringList parts)
{
    static const QSet<QString> kCountryLetters{
        QStringLiteral("F"), QStringLiteral("G"), QStringLiteral("I"),
        QStringLiteral("K"), QStringLiteral("N"), QStringLiteral("W")};
    static const QRegularExpression argentine(QStringLiteral("^(L[O-W]|L[2-9]|A[YZ])"));
    const bool provinces = argentine.match(parts.first()).hasMatch();
    QChar area;
    for (qsizetype i = parts.size() - 1; i > 0; --i) {
        const QString part = parts.at(i);
        const bool digit = part.size() == 1 && part.at(0).isDigit();
        if (digit) { area = part.at(0); }
        // A single letter is a kind of operation (/P, /M, /A), except the few
        // that are a country. After an Argentine call it is a province.
        const bool letter = part.size() == 1 && (provinces || !kCountryLetters.contains(part));
        if (digit || letter || part.startsWith(u"QRP") || part == u"LH" || part == u"LGT") {
            parts.removeAt(i);
        }
    }
    if (parts.size() == 1) {
        QString base = parts.first();
        if (area.isNull()) { return base; }
        // "/4" is another call area, which can be another country (EA1xx/8 is
        // in the Canary Islands). For United States calls it is the mainland.
        static const QRegularExpression american(QStringLiteral("^(A[A-L]|[KNW][A-Z]?)[0-9]"));
        if (american.match(base).hasMatch()) { return QStringLiteral("W") + area; }
        static const QRegularExpression areaDigit(QStringLiteral("^([A-Z][0-9]|.[A-Z]?)[0-9]"));
        const auto match = areaDigit.match(base);
        if (match.hasMatch()) { base[match.capturedEnd() - 1] = area; }
        return base;
    }
    const QString& a = parts.at(0);
    const QString& b = parts.at(1);
    if (looksLikeWholeCall(a) != looksLikeWholeCall(b)) { return looksLikeWholeCall(a) ? b : a; }
    if (countries().isAlias(a) != countries().isAlias(b)) { return countries().isAlias(a) ? a : b; }
    return b.size() < a.size() ? b : a;
}

std::optional<DxccEntity> place(const QString& call)
{
    const CtyDatParser& cty = countries();
    if (const auto exact = cty.entityForExactCallsign(call)) { return exact; }
    const QStringList parts = call.split(u'/', Qt::SkipEmptyParts);
    if (parts.isEmpty()) { return std::nullopt; }
    const QString part = placePart(parts);
    if (const auto exact = cty.entityForExactCallsign(part)) { return exact; }
    // KG4 and two letters is Guantanamo Bay. Any other KG4 call is an ordinary
    // United States one, which cty.dat cannot express as a prefix.
    static const QRegularExpression guantanamo(QStringLiteral("^KG4([A-Z]{2})?$"));
    if (part.startsWith(u"KG4") && !guantanamo.match(part).hasMatch()) {
        return cty.entityForPrefix(QStringLiteral("K"));
    }
    return cty.entityForPrefix(part);
}

QString extra(const LogEntry& entry, QStringView name)
{
    for (const auto& field : entry.extras) {
        if (field.first == name) { return field.second.trimmed(); }
    }
    return {};
}

int zone(const LogEntry& entry, QStringView name, int highest, int fallback)
{
    const int value = extra(entry, name).toInt();
    return value >= 1 && value <= highest ? value : fallback;
}

bool isGrid(const QString& value)
{
    static const QRegularExpression grid(
        QStringLiteral("^[A-R]{2}([0-9]{2}([A-X]{2}([0-9]{2}([A-X]{2})?)?)?)?$"),
        QRegularExpression::CaseInsensitiveOption);
    return grid.match(value).hasMatch();
}

bool isCoded(const QString& name)
{
    static const QSet<QString> kCoded{
        QStringLiteral("CALL"), QStringLiteral("STATION_CALLSIGN"), QStringLiteral("OPERATOR"),
        QStringLiteral("OWNER_CALLSIGN"), QStringLiteral("CONTACTED_OP"), QStringLiteral("EQ_CALL"),
        QStringLiteral("MODE"), QStringLiteral("SUBMODE"), QStringLiteral("COUNTRY"), QStringLiteral("MY_COUNTRY"),
        QStringLiteral("STATE"), QStringLiteral("MY_STATE"), QStringLiteral("CNTY"), QStringLiteral("MY_CNTY"),
        QStringLiteral("CONT"), QStringLiteral("PFX"), QStringLiteral("IOTA"), QStringLiteral("MY_IOTA"),
        QStringLiteral("SOTA_REF"), QStringLiteral("MY_SOTA_REF"), QStringLiteral("POTA_REF"),
        QStringLiteral("MY_POTA_REF"), QStringLiteral("WWFF_REF"), QStringLiteral("MY_WWFF_REF"),
        QStringLiteral("SIG"), QStringLiteral("SIG_INFO"), QStringLiteral("MY_SIG"), QStringLiteral("MY_SIG_INFO"),
        QStringLiteral("CONTEST_ID"), QStringLiteral("ARRL_SECT"), QStringLiteral("MY_ARRL_SECT"),
        QStringLiteral("PROP_MODE"), QStringLiteral("SAT_NAME"), QStringLiteral("SAT_MODE"),
        QStringLiteral("VUCC_GRIDS"), QStringLiteral("MY_VUCC_GRIDS"),
        QStringLiteral("QSL_SENT"), QStringLiteral("QSL_RCVD"), QStringLiteral("QSL_SENT_VIA"),
        QStringLiteral("QSL_RCVD_VIA"), QStringLiteral("LOTW_QSL_SENT"), QStringLiteral("LOTW_QSL_RCVD"),
        QStringLiteral("EQSL_QSL_SENT"), QStringLiteral("EQSL_QSL_RCVD")};
    return kCoded.contains(name);
}

} // namespace

QStringList modeGroups() { return {QStringLiteral("CW"), QStringLiteral("PHONE"), QStringLiteral("DATA")}; }

QString modeGroup(const QString& mode, const QString& submode)
{
    QString name = mode.trimmed().toUpper();
    if (name.isEmpty()) { name = submode.trimmed().toUpper(); }
    if (name.isEmpty()) { return {}; }
    if (name == u"CW" || name == u"CWL" || name == u"CWU" || name == u"CWR" || name == u"PCW") {
        return QStringLiteral("CW");
    }
    static const QSet<QString> kPhone{
        QStringLiteral("SSB"), QStringLiteral("USB"), QStringLiteral("LSB"), QStringLiteral("DSB"),
        QStringLiteral("AM"), QStringLiteral("SAM"), QStringLiteral("FM"), QStringLiteral("NFM"),
        QStringLiteral("WFM"), QStringLiteral("PHONE"), QStringLiteral("DIGITALVOICE"), QStringLiteral("DV"),
        QStringLiteral("FREEDV"), QStringLiteral("RADE"), QStringLiteral("C4FM"), QStringLiteral("DMR"),
        QStringLiteral("DSTAR"), QStringLiteral("D-STAR"), QStringLiteral("FUSION"), QStringLiteral("M17")};
    return kPhone.contains(name) ? QStringLiteral("PHONE") : QStringLiteral("DATA");
}

bool isAtSeaOrInTheAir(const QString& call)
{
    const QStringList parts = call.trimmed().toUpper().split(u'/', Qt::SkipEmptyParts);
    // In front, MM is a Scottish prefix.
    return parts.indexOf(QStringLiteral("MM"), 1) > 0 || parts.indexOf(QStringLiteral("AM"), 1) > 0;
}

std::optional<GeoPosition> countryPosition(const QString& entityPrefix)
{
    const DxccEntity* const entity = countries().entityByPrefix(entityPrefix);
    return entity ? std::optional(GeoPosition{entity->latitude, entity->longitude}) : std::nullopt;
}

std::optional<Place> placeOf(const LogEntry& entry)
{
    const Derived derived = derive(entry);
    if (const auto square = MapGeometry::gridSquare(derived.grid.left(6))) { return Place{square->middle(), true}; }
    const std::optional<GeoPosition> country = countryPosition(derived.entityPrefix);
    return country ? std::optional(Place{*country, false}) : std::nullopt;
}

QString bandOf(double freqMHz)
{
    for (const BandEdges& band : kBands) {
        if (freqMHz >= band.low && freqMHz <= band.high) { return QString::fromLatin1(band.name); }
    }
    return {};
}

QString countryNamed(const QString& name)
{
    const DxccEntity* const entity = name.trimmed().isEmpty() ? nullptr : countries().entityByName(name);
    const DxccEntity* const dxcc = entity ? countries().entityByPrefix(dxccPrefix(entity->primaryPrefix)) : nullptr;
    return dxcc ? dxcc->name : QString();
}

std::optional<GeoPosition> positionOf(const QString& call)
{
    return isAtSeaOrInTheAir(call) ? std::nullopt : countries().positionForCallsign(call.trimmed().toUpper());
}

std::optional<ContestPlace> contestPlaceOf(const QString& call)
{
    const QString station = call.trimmed().toUpper();
    if (isAtSeaOrInTheAir(station)) { return std::nullopt; }
    const std::optional<DxccEntity> at = place(station);
    if (!at) { return std::nullopt; }
    return ContestPlace{at->primaryPrefix, dxccPrefix(at->primaryPrefix), at->continent};
}

Derived derive(const LogEntry& entry)
{
    Derived out;
    out.grid = normalized(QStringLiteral("GRIDSQUARE"), entry.gridSquare);

    const QString call = entry.call.trimmed().toUpper();
    const QString recorded = entry.country.trimmed();
    const bool corrected = !recorded.isEmpty()
        && extra(entry, QString::fromLatin1(kCountryCorrected)).compare(u"Y", Qt::CaseInsensitive) == 0;
    const auto named = [&recorded]() -> std::optional<DxccEntity> {
        const DxccEntity* entity = countries().entityByName(recorded);
        return entity ? std::optional<DxccEntity>(*entity) : std::nullopt;
    };

    if (!corrected && isAtSeaOrInTheAir(call)) { return out; }
    out.state = normalized(QStringLiteral("STATE"), extra(entry, u"STATE"));

    std::optional<DxccEntity> where;
    if (corrected) {
        where = named();
        if (!where) { out.country = recorded; }
    } else {
        where = place(call);
        if (!where && !recorded.isEmpty()) {
            where = named();
            if (!where) { out.country = recorded; }
        }
    }
    if (where) {
        out.entityPrefix = dxccPrefix(where->primaryPrefix);
        const DxccEntity* dxcc = countries().entityByPrefix(out.entityPrefix);
        out.country = dxcc ? dxcc->name : where->name;
        // The place's own, not its parent's: African Italy is in Africa, zone 33.
        out.continent = where->continent;
    }
    // Zones cross borders inside large countries, so the record is believed first.
    out.cqZone = zone(entry, u"CQZ", 40, where ? where->cqZone : 0);
    out.ituZone = zone(entry, u"ITUZ", 90, where ? where->ituZone : 0);
    return out;
}

QString normalized(const QString& adifName, const QString& value)
{
    const QString name = adifName.toUpper();
    const QString text = value.trimmed();
    if (text.isEmpty()) { return {}; }
    if (name == u"FREQ" || name == u"FREQ_RX") {
        bool ok = false;
        const double mhz = text.toDouble(&ok);
        return ok && std::isfinite(mhz) && std::abs(mhz) < 1e9 ? QString::number(std::llround(mhz * 1e6)) : text;
    }
    if (name == u"TX_PWR" || name == u"RX_PWR") {
        bool ok = false;
        const double watts = text.toDouble(&ok);
        return ok ? QString::number(watts, 'g', 15) : text;
    }
    if (name == u"BAND" || name == u"BAND_RX") { return text.toLower(); }
    if (name == u"GRIDSQUARE" || name == u"MY_GRIDSQUARE") {
        QString grid = text.toUpper();
        if (isGrid(grid) && grid.size() >= 6) { grid.replace(4, 2, grid.mid(4, 2).toLower()); }
        if (isGrid(grid) && grid.size() >= 10) { grid.replace(8, 2, grid.mid(8, 2).toLower()); }
        return grid;
    }
    return isCoded(name) ? text.toUpper() : text;
}

bool sameValue(const QString& adifName, const QString& a, const QString& b)
{
    const QString left = normalized(adifName, a);
    const QString right = normalized(adifName, b);
    const QString name = adifName.toUpper();
    if ((name == u"TIME_ON" || name == u"TIME_OFF") && (left.size() == 4 || right.size() == 4)) {
        return left.left(4) == right.left(4);
    }
    return left == right;
}

QString modeName(const QString& mode, const QString& submode)
{
    return (submode.trimmed().isEmpty() ? mode : submode).trimmed().toUpper();
}

QPair<QString, QString> modeNamed(const QString& name)
{
    // The ADIF 3.1.4 Submode enumeration, for the modes an operator names by
    // their submode.
    static const QHash<QString, QString> kModeOf{
        {QStringLiteral("USB"), QStringLiteral("SSB")}, {QStringLiteral("LSB"), QStringLiteral("SSB")},
        {QStringLiteral("FT4"), QStringLiteral("MFSK")}, {QStringLiteral("FST4"), QStringLiteral("MFSK")},
        {QStringLiteral("JS8"), QStringLiteral("MFSK")}, {QStringLiteral("Q65"), QStringLiteral("MFSK")},
        {QStringLiteral("PSK31"), QStringLiteral("PSK")}, {QStringLiteral("PSK63"), QStringLiteral("PSK")},
        {QStringLiteral("PSK125"), QStringLiteral("PSK")}, {QStringLiteral("VARA HF"), QStringLiteral("DYNAMIC")},
        {QStringLiteral("FREEDV"), QStringLiteral("DIGITALVOICE")}, {QStringLiteral("DMR"), QStringLiteral("DIGITALVOICE")},
        {QStringLiteral("C4FM"), QStringLiteral("DIGITALVOICE")}, {QStringLiteral("DSTAR"), QStringLiteral("DIGITALVOICE")}};
    const QString wanted = name.trimmed().toUpper();
    const auto mode = kModeOf.constFind(wanted);
    return mode == kModeOf.cend() ? QPair<QString, QString>{wanted, {}} : QPair<QString, QString>{*mode, wanted};
}

QString modeWords(const QString& mode, const QString& submode)
{
    const QString name = modeName(mode, submode);
    if (name == u"FREEDV") { return QCoreApplication::translate("Logbook", "Digital voice (FreeDV)"); }
    return name == u"DIGITALVOICE" ? QCoreApplication::translate("Logbook", "Digital voice") : name;
}

QStringList bandNames()
{
    QStringList out;
    for (const BandEdges& band : kBands) { out << QString::fromLatin1(band.name); }
    return out;
}

QVector<Country> countryList()
{
    QVector<Country> out;
    for (const QString& name : countryNames()) {
        if (const DxccEntity* const entity = countries().entityByName(name)) {
            out.append({entity->primaryPrefix, entity->name, entity->continent});
        }
    }
    return out;
}

QStringList countryNames()
{
    static const QStringList names = countries().dxccNames();
    return names;
}

const QHash<QString, QString>& usStates()
{
    static const QHash<QString, QString> all{
        {"AL", "Alabama"}, {"AK", "Alaska"}, {"AZ", "Arizona"}, {"AR", "Arkansas"}, {"CA", "California"},
        {"CO", "Colorado"}, {"CT", "Connecticut"}, {"DE", "Delaware"}, {"FL", "Florida"}, {"GA", "Georgia"},
        {"HI", "Hawaii"}, {"ID", "Idaho"}, {"IL", "Illinois"}, {"IN", "Indiana"}, {"IA", "Iowa"},
        {"KS", "Kansas"}, {"KY", "Kentucky"}, {"LA", "Louisiana"}, {"ME", "Maine"}, {"MD", "Maryland"},
        {"MA", "Massachusetts"}, {"MI", "Michigan"}, {"MN", "Minnesota"}, {"MS", "Mississippi"},
        {"MO", "Missouri"}, {"MT", "Montana"}, {"NE", "Nebraska"}, {"NV", "Nevada"}, {"NH", "New Hampshire"},
        {"NJ", "New Jersey"}, {"NM", "New Mexico"}, {"NY", "New York"}, {"NC", "North Carolina"},
        {"ND", "North Dakota"}, {"OH", "Ohio"}, {"OK", "Oklahoma"}, {"OR", "Oregon"}, {"PA", "Pennsylvania"},
        {"RI", "Rhode Island"}, {"SC", "South Carolina"}, {"SD", "South Dakota"}, {"TN", "Tennessee"},
        {"TX", "Texas"}, {"UT", "Utah"}, {"VT", "Vermont"}, {"VA", "Virginia"}, {"WA", "Washington"},
        {"WV", "West Virginia"}, {"WI", "Wisconsin"}, {"WY", "Wyoming"}};
    return all;
}

QVector<Problem> findProblems(const LogEntry& entry, const QDateTime& now)
{
    QVector<Problem> out;
    const auto wrong = [&out](const char* field, const QString& words) { out.append({QString::fromLatin1(field), words}); };
    const QString call = entry.call.trimmed().toUpper();
    static const QRegularExpression letters(QStringLiteral("^[A-Z0-9]+(/[A-Z0-9]+)*$"));
    if (call.isEmpty()) {
        wrong("CALL", QStringLiteral("Enter a callsign."));
    } else if (call.size() < 3 || !letters.match(call).hasMatch()
               || !call.contains(QRegularExpression(QStringLiteral("[A-Z]")))
               || !call.contains(QRegularExpression(QStringLiteral("[0-9]")))) {
        wrong("CALL", QStringLiteral("%1 is not a callsign.").arg(call));
    }
    constexpr int kClocksDiffer = 5 * 60;
    if (!entry.timeOn.isValid()) {
        wrong("TIME_ON", QStringLiteral("Enter the date and time."));
    } else if (now.isValid() && entry.timeOn > now.addSecs(kClocksDiffer)) {
        wrong("TIME_ON", QStringLiteral("This time is still to come."));
    }

    const QString band = normalized(QStringLiteral("BAND"), entry.band);
    bool bandKnown = false;
    for (const BandEdges& edges : kBands) { bandKnown = bandKnown || band == QLatin1StringView(edges.name); }
    if (!band.isEmpty() && !bandKnown) { wrong("BAND", QStringLiteral("%1 is not an amateur band.").arg(entry.band.trimmed())); }
    if (entry.freqMHz > 0.0) {
        const QString megahertz = QString::number(entry.freqMHz, 'g', 12);
        const QString actual = bandOf(entry.freqMHz);
        if (actual.isEmpty()) {
            wrong("FREQ", QStringLiteral("%1 MHz is not in an amateur band.").arg(megahertz));
        } else if (bandKnown && actual != band) {
            wrong("FREQ", QStringLiteral("%1 MHz is in the %2 band, not %3.").arg(megahertz, actual, band));
        }
    } else if (band.isEmpty()) {
        wrong("BAND", QStringLiteral("Enter a band or a frequency."));
    }

    const QString grid = entry.gridSquare.trimmed();
    if (!grid.isEmpty() && !isGrid(grid)) { wrong("GRIDSQUARE", QStringLiteral("%1 is not a grid square.").arg(grid)); }
    return out;
}

std::optional<Problem> findLocationProblem(const QJsonObject& location)
{
    const auto text = [&location](const char* name) { return location.value(QLatin1StringView(name)).toString().trimmed(); };
    if (text("name").isEmpty()) { return Problem{QStringLiteral("name"), QStringLiteral("Give it a name.")}; }
    LogEntry entry;
    entry.call = text("callsign");
    const QVector<Problem> found = findProblems(entry);
    if (!found.isEmpty() && found.first().field == u"CALL") {
        return Problem{QStringLiteral("callsign"), entry.call.isEmpty() ? QStringLiteral("Enter your callsign.") : found.first().words};
    }
    if (!isGrid(text("grid"))) { return Problem{QStringLiteral("grid"), QStringLiteral("Enter a grid like EM85 or EM85RV.")}; }
    return std::nullopt;
}

QStringList problems(const LogEntry& entry)
{
    QStringList out;
    for (const Problem& problem : findProblems(entry)) { out << problem.words; }
    return out;
}

} // namespace ContactFields
} // namespace NereusSDR
