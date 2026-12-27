// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original checks of the station log.
#include "LogChecks.h"
#include "ContactFields.h"
#include "MapGeometry.h"
#include "core/GreatCircle.h"
#include "core/LogbookStore.h"

#include <QHash>
#include <QLocale>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QThread>

#include <algorithm>
#include <utility>

namespace NereusSDR {
namespace {

constexpr auto kBand = "band-and-frequency";
constexpr auto kOwnCall = "own-callsign";
constexpr auto kCountry = "wrong-country";
constexpr auto kFarGrid = "far-grid";
constexpr auto kState = "state";
constexpr auto kMode = "mode";
constexpr auto kDuplicate = "duplicate";
constexpr auto kNoFrequency = "no-frequency";
constexpr auto kNoGrid = "no-grid";

constexpr int kDuplicateSec = 10 * 60;
constexpr double kKmPerMile = 1.609344;

// How far from the point cty.dat gives a country a station in it can be. Most
// countries are much smaller. These are not, or their point is at one end.
double reachKm(const QString& entityPrefix)
{
    static const QHash<QString, double> kLarge{
        {QStringLiteral("VE"), 5500}, {QStringLiteral("UA9"), 7000}, {QStringLiteral("YB"), 4500}};
    return kLarge.value(entityPrefix, 3500);
}

// Names that other programs and the ADIF list give to countries that cty.dat
// spells in another way. One that is not known is never called wrong.
QString countryAsListed(const QString& name)
{
    static const QHash<QString, QString> kNames{
        {QStringLiteral("UNITED STATES OF AMERICA"), QStringLiteral("United States")},
        {QStringLiteral("USA"), QStringLiteral("United States")},
        {QStringLiteral("GERMANY"), QStringLiteral("Fed. Rep. of Germany")},
        {QStringLiteral("FEDERAL REPUBLIC OF GERMANY"), QStringLiteral("Fed. Rep. of Germany")},
        {QStringLiteral("KOREA"), QStringLiteral("Republic of Korea")},
        {QStringLiteral("SOUTH KOREA"), QStringLiteral("Republic of Korea")},
        {QStringLiteral("SLOVAKIA"), QStringLiteral("Slovak Republic")},
        {QStringLiteral("CZECHIA"), QStringLiteral("Czech Republic")},
        {QStringLiteral("TURKEY"), QStringLiteral("Asiatic Turkey")},
        {QStringLiteral("TRINIDAD AND TOBAGO"), QStringLiteral("Trinidad & Tobago")},
        {QStringLiteral("BALEARIC IS."), QStringLiteral("Balearic Islands")},
        {QStringLiteral("CANARY IS."), QStringLiteral("Canary Islands")},
        {QStringLiteral("MADEIRA IS."), QStringLiteral("Madeira Islands")},
        {QStringLiteral("CAYMAN IS."), QStringLiteral("Cayman Islands")},
        {QStringLiteral("VIRGIN IS."), QStringLiteral("US Virgin Islands")}};
    return kNames.value(name.trimmed().toUpper(), name.trimmed());
}

const QHash<QString, QString>& provinces()
{
    static const QHash<QString, QString> all{
        {QStringLiteral("AB"), QStringLiteral("Alberta")}, {QStringLiteral("BC"), QStringLiteral("British Columbia")},
        {QStringLiteral("MB"), QStringLiteral("Manitoba")}, {QStringLiteral("NB"), QStringLiteral("New Brunswick")},
        {QStringLiteral("NL"), QStringLiteral("Newfoundland and Labrador")}, {QStringLiteral("NS"), QStringLiteral("Nova Scotia")},
        {QStringLiteral("NT"), QStringLiteral("Northwest Territories")}, {QStringLiteral("NU"), QStringLiteral("Nunavut")},
        {QStringLiteral("ON"), QStringLiteral("Ontario")}, {QStringLiteral("PE"), QStringLiteral("Prince Edward Island")},
        {QStringLiteral("QC"), QStringLiteral("Quebec")}, {QStringLiteral("SK"), QStringLiteral("Saskatchewan")},
        {QStringLiteral("YT"), QStringLiteral("Yukon")}};
    return all;
}

// The ADIF 3.1.4 Mode enumeration with the submodes and older names that logs
// have as a mode. Not the sidebands, which services refuse as a mode, nor what
// a radio calls its modes.
bool isMode(const QString& name)
{
    static const QSet<QString> kNames = [] {
        QSet<QString> out;
        const QString words = QStringLiteral(
            "AM ARDOP ATV C4FM CHIP CLO CONTESTI CW DIGITALVOICE DOMINO DSTAR DYNAMIC FAX FM FSK441 FSK FT8 HELL ISCAT JT4 "
            "JT6M JT9 JT44 JT65 MFSK MSK144 MT63 OLIVIA OPERA PAC PAX PKT PSK PSK2K Q15 QRA64 ROS RTTY RTTYM SSB SSTV T10 "
            "THOR THRB TOR V4 VOI WINMOR WSPR "
            "AMTORFEC ASCI CHIP64 CHIP128 DOMINOEX DOMINOF FMHELL FSK31 GTOR HELL80 HFSK JT4A JT4B JT4C JT4D JT4E JT4F JT4G "
            "JT65A JT65B JT65B2 JT65C JT65C2 MFSK4 MFSK8 MFSK11 MFSK16 MFSK22 MFSK31 MFSK32 MFSK64 MFSK128 PAC2 PAC3 PAC4 "
            "PAX2 PCW PSK10 PSK31 PSK63 PSK63F PSK125 PSK220 PSK250 PSK500 PSK1000 PSKAM10 PSKAM31 PSKAM50 PSKFEC31 PSKHELL "
            "QPSK31 QPSK63 QPSK125 QPSK250 QPSK500 THRBX SITORB NAVTEX AMTOR PACTOR PACKET CLOVER "
            "FREEDV DMR M17 "
            "FT4 FT2 FST4 FST4W JS8 Q65 JTMS FSQCALL FSQ SCAMP VARA IMDPSK QRSS TTY");
        for (const QString& word : words.split(u' ')) { out.insert(word); }
        // These have a space in them.
        for (const char* name : {"VARA HF", "VARA FM", "VARA FM 1200", "VARA FM 9600", "VARA SATELLITE"}) {
            out.insert(QString::fromLatin1(name));
        }
        return out;
    }();
    return kNames.contains(name);
}

// What a radio or another program calls a mode that ADIF has under another
// name, with its submode. Not known for a name that several modes go by, such
// as "DIGU" or "DATA".
std::optional<QPair<QString, QString>> modeMeant(const QString& name)
{
    static const QHash<QString, QPair<QString, QString>> kNames{
        {QStringLiteral("USB"), {QStringLiteral("SSB"), QStringLiteral("USB")}},
        {QStringLiteral("LSB"), {QStringLiteral("SSB"), QStringLiteral("LSB")}},
        {QStringLiteral("DSB"), {QStringLiteral("SSB"), {}}},
        {QStringLiteral("CWL"), {QStringLiteral("CW"), {}}},
        {QStringLiteral("CWU"), {QStringLiteral("CW"), {}}},
        {QStringLiteral("CWR"), {QStringLiteral("CW"), {}}},
        {QStringLiteral("SAM"), {QStringLiteral("AM"), {}}},
        {QStringLiteral("NFM"), {QStringLiteral("FM"), {}}},
        {QStringLiteral("WFM"), {QStringLiteral("FM"), {}}},
        {QStringLiteral("D-STAR"), {QStringLiteral("DIGITALVOICE"), QStringLiteral("DSTAR")}},
        {QStringLiteral("RADE"), {QStringLiteral("DIGITALVOICE"), QStringLiteral("FREEDV")}}};
    const auto known = kNames.constFind(name);
    return known == kNames.cend() ? std::nullopt : std::optional(*known);
}

QString inWords(double mhz) { return QString::number(mhz, 'g', 12) + QStringLiteral(" MHz"); }

bool isOwn(const QString& call, const QSet<QString>& own)
{
    for (const QString& part : call.split(u'/', Qt::SkipEmptyParts)) {
        if (own.contains(part)) { return true; }
    }
    return own.contains(call);
}

void addOwn(QSet<QString>& own, const QString& call)
{
    const QString text = call.trimmed().toUpper();
    if (text.isEmpty()) { return; }
    own.insert(text);
    // Of "EA8/W1ABC/P" the callsign itself is the longest part.
    QString longest;
    for (const QString& part : text.split(u'/', Qt::SkipEmptyParts)) {
        if (part.size() > longest.size()) { longest = part; }
    }
    own.insert(longest);
}

// Everything that one contact tells by itself.
QVector<LogProblem> problemsOf(const LogContact& contact, QSet<QString> own)
{
    QVector<LogProblem> out;
    const LogEntry& entry = contact.entry;
    const QString call = entry.call.trimmed().toUpper();
    const auto found = [&](const char* rule, const QString& words) -> LogProblem& {
        out.append({contact.uid, QString::fromLatin1(rule), words, std::nullopt, {}, contact.id, contact.rev, call, entry.timeOn});
        return out.last();
    };
    const auto fix = [&contact](LogProblem& problem, const QString& field, const QString& value, const QString& words) {
        problem.fix = ContactChange{contact.uid, LogAction::Edit, contact.rev, {{field, value}}};
        problem.fixWords = words;
    };

    const QString band = ContactFields::normalized(QStringLiteral("BAND"), entry.band);
    if (entry.freqMHz > 0.0 && !band.isEmpty()) {
        const QString actual = ContactFields::bandOf(entry.freqMHz);
        if (actual.isEmpty()) {
            found(kBand, QStringLiteral("%1, but %2 is not in an amateur band").arg(band, inWords(entry.freqMHz)));
        } else if (actual != band) {
            fix(found(kBand, QStringLiteral("%1, but %2").arg(band, inWords(entry.freqMHz))), QStringLiteral("BAND"), actual,
                QStringLiteral("Set band to %1").arg(actual));
        }
    }

    addOwn(own, contact.field(QStringLiteral("STATION_CALLSIGN")));
    addOwn(own, contact.field(QStringLiteral("OPERATOR")));
    if (isOwn(call, own)) { found(kOwnCall, QStringLiteral("You logged yourself")); }

    const ContactFields::Derived derived = ContactFields::derive(entry);
    const QString corrected = QString::fromLatin1(ContactFields::kCountryCorrected);
    const bool isCorrected = contact.field(corrected).trimmed().compare(u"Y", Qt::CaseInsensitive) == 0;
    if (!entry.country.trimmed().isEmpty() && !isCorrected && !derived.entityPrefix.isEmpty()) {
        // As if the operator had said so.
        LogEntry said = entry;
        said.country = countryAsListed(entry.country);
        said.extras.append({corrected, QStringLiteral("Y")});
        const ContactFields::Derived recorded = ContactFields::derive(said);
        if (!recorded.entityPrefix.isEmpty() && recorded.entityPrefix != derived.entityPrefix) {
            found(kCountry, QStringLiteral("%1, but the callsign says %2").arg(recorded.country, derived.country));
        }
    }

    const std::optional<MapGeometry::GridSquare> square = MapGeometry::gridSquare(derived.grid.left(6));
    const std::optional<GeoPosition> country = ContactFields::countryPosition(derived.entityPrefix);
    if (square && country) {
        const double km = GreatCircle::distanceKm(square->middle(), *country);
        if (km > reachKm(derived.entityPrefix)) {
            found(kFarGrid, QStringLiteral("%1, but grid %2 is %3 miles away")
                                .arg(derived.country, derived.grid,
                                     QLocale(QLocale::English, QLocale::UnitedStates).toString(qRound64(km / kKmPerMile))));
        }
    }

    const QString state = contact.field(QStringLiteral("STATE")).trimmed();
    const bool american = QStringList{QStringLiteral("K"), QStringLiteral("KL"), QStringLiteral("KH6")}.contains(derived.entityPrefix);
    if (!state.isEmpty() && (american || derived.entityPrefix == u"VE")) {
        const QHash<QString, QString>& known = american ? ContactFields::usStates() : provinces();
        const QString code = state.toUpper();
        if (!known.contains(code) && !(american && code == u"DC")) {
            LogProblem& problem = found(kState, american ? QStringLiteral("State is \"%1\"").arg(state)
                                                         : QStringLiteral("Province is \"%1\"").arg(state));
            for (auto it = known.cbegin(); it != known.cend(); ++it) {
                if (it.value().compare(state, Qt::CaseInsensitive) == 0) {
                    fix(problem, QStringLiteral("STATE"), it.key(),
                        (american ? QStringLiteral("Set state to %1") : QStringLiteral("Set province to %1")).arg(it.key()));
                }
            }
        }
    }

    const QString mode = (entry.mode.trimmed().isEmpty() ? entry.submode : entry.mode).trimmed();
    if (mode.isEmpty()) {
        found(kMode, QStringLiteral("Mode is blank"));
    } else if (const auto meant = modeMeant(mode.toUpper())) {
        LogProblem& problem = found(kMode, QStringLiteral("Mode is \"%1\", which other logs do not take").arg(mode));
        QMap<QString, QString> fields{{QStringLiteral("MODE"), meant->first}};
        // One that is there already says more.
        const bool more = !entry.mode.trimmed().isEmpty() && !entry.submode.trimmed().isEmpty();
        if (!more && meant->second != entry.submode.trimmed().toUpper()) { fields.insert(QStringLiteral("SUBMODE"), meant->second); }
        problem.fix = ContactChange{contact.uid, LogAction::Edit, contact.rev, fields};
        problem.fixWords = QStringLiteral("Set mode to %1").arg(meant->second.isEmpty() ? meant->first : meant->first + u' ' + meant->second);
    } else if (!isMode(mode.toUpper())) {
        static const QSet<QString> kSetting{QStringLiteral("DIGU"), QStringLiteral("DIGL"), QStringLiteral("DATA"),
                                            QStringLiteral("DIGITAL"), QStringLiteral("PHONE"), QStringLiteral("DV")};
        found(kMode, (kSetting.contains(mode.toUpper()) ? QStringLiteral("Mode is \"%1\", which other logs do not take")
                                                        : QStringLiteral("Mode is \"%1\"")).arg(mode));
    }

    if (entry.freqMHz <= 0.0) { found(kNoFrequency, QStringLiteral("Frequency is blank")); }

    const QString grid = entry.gridSquare.trimmed();
    if (grid.isEmpty()) {
        found(kNoGrid, QStringLiteral("Grid is blank"));
    } else if (!square) {
        found(kNoGrid, QStringLiteral("\"%1\" is not a grid square").arg(grid));
    }
    return out;
}

QString text(const QUuid& uid) { return uid.toString(QUuid::WithoutBraces); }

} // namespace

const QVector<LogChecks::Rule>& LogChecks::rules()
{
    static const QVector<Rule> all{
        {QString::fromLatin1(kBand), QStringLiteral("Band and frequency disagree")},
        {QString::fromLatin1(kOwnCall), QStringLiteral("Contacts with your own callsign")},
        {QString::fromLatin1(kCountry), QStringLiteral("Filed under the wrong country")},
        {QString::fromLatin1(kFarGrid), QStringLiteral("Grid is nowhere near the country")},
        {QString::fromLatin1(kState), QStringLiteral("State is not a real state")},
        {QString::fromLatin1(kMode), QStringLiteral("Mode is not a real mode")},
        {QString::fromLatin1(kDuplicate), QStringLiteral("Possible duplicates")},
        {QString::fromLatin1(kNoFrequency), QStringLiteral("No frequency")},
        {QString::fromLatin1(kNoGrid), QStringLiteral("No grid square")}};
    return all;
}

QString LogChecks::titleOf(const QString& rule)
{
    for (const Rule& known : rules()) {
        if (known.id == rule) { return known.title; }
    }
    return {};
}

LogChecks::Page LogChecks::check(LogbookStore& store, qint64 afterId, int contacts, const QStringList& ownCalls)
{
    Page out;
    out.lastId = afterId;
    store.m_error.clear();
    if (!store.hasHistory()) {
        store.fail(QStringLiteral("This logbook cannot be checked until it is upgraded."));
        return out;
    }
    const QVector<LogContact> rows = store.readContacts(QStringLiteral("id>? AND deleted_at IS NULL ORDER BY id LIMIT ?"),
                                                        {afterId, contacts});
    if (!store.m_error.isEmpty()) { return out; }
    const qint64 lastId = rows.isEmpty() ? afterId : rows.last().id;

    QSet<QString> own;
    for (const QString& call : ownCalls) { addOwn(own, call); }
    for (const QJsonObject& location : store.locations()) { addOwn(own, location.value("callsign").toString()); }
    if (!store.m_error.isEmpty()) { return out; }

    // The latest before it with the same station on the same band.
    QHash<qint64, qint64> earlier;
    QSet<std::pair<qint64, QString>> fine;
    {
        QSqlQuery query(store.m_db);
        if (!store.ask(query, "SELECT a.id,a.utc-max(b.utc) FROM contacts a JOIN contacts b ON b.callsign=a.callsign "
                              "AND b.utc BETWEEN a.utc-? AND a.utc WHERE a.id>? AND a.id<=? AND a.deleted_at IS NULL "
                              "AND b.deleted_at IS NULL AND b.id<>a.id AND (b.utc<a.utc OR b.id<a.id) "
                              "AND b.band IS a.band AND b.mode_group IS a.mode_group GROUP BY a.id",
                       {kDuplicateSec, afterId, lastId})) { return out; }
        while (query.next()) { earlier.insert(query.value(0).toLongLong(), query.value(1).toLongLong()); }
        if (!store.ask(query, "SELECT c.id,f.rule FROM contacts c JOIN checks_fine f ON f.uid=c.uid AND f.rev=c.rev "
                              "WHERE c.id>? AND c.id<=?", {afterId, lastId})) { return out; }
        while (query.next()) { fine.insert({query.value(0).toLongLong(), query.value(1).toString()}); }
    }

    // In the order of rules().
    const auto place = [](const LogProblem& problem) {
        const QVector<Rule>& all = rules();
        return std::find_if(all.cbegin(), all.cend(), [&problem](const Rule& rule) { return rule.id == problem.rule; }) - all.cbegin();
    };
    for (const LogContact& contact : rows) {
        QVector<LogProblem> found = problemsOf(contact, own);
        const bool yourself = std::any_of(found.cbegin(), found.cend(), [](const LogProblem& one) { return one.rule == QLatin1StringView(kOwnCall); });
        if (earlier.contains(contact.id) && !yourself) {
            const qint64 minutes = earlier.value(contact.id) / 60;
            const QString ago = minutes == 0 ? QStringLiteral("less than a minute")
                : minutes == 1               ? QStringLiteral("1 minute")
                                             : QStringLiteral("%1 minutes").arg(minutes);
            found.append({contact.uid, QString::fromLatin1(kDuplicate),
                          QStringLiteral("Same callsign, band and kind of mode %1 earlier").arg(ago), std::nullopt, {}, contact.id,
                          contact.rev, contact.entry.call.trimmed().toUpper(), contact.entry.timeOn});
        }
        std::stable_sort(found.begin(), found.end(), [&place](const LogProblem& a, const LogProblem& b) { return place(a) < place(b); });
        for (const LogProblem& problem : std::as_const(found)) {
            if (!fine.contains({contact.id, problem.rule})) { out.problems.append(problem); }
        }
    }

    // For LogFilter::check. Of this connection to the log only, so nothing is
    // written to the file.
    {
        QSqlQuery query(store.m_db);
        if (!store.ask(query, "DELETE FROM temp.check_findings WHERE uid IN (SELECT uid FROM contacts WHERE id>? AND id<=?)",
                       {afterId, lastId})) {
            out.problems.clear();
            return out;
        }
        for (const LogProblem& problem : std::as_const(out.problems)) {
            if (!store.ask(query, "INSERT OR REPLACE INTO temp.check_findings(rule,uid,rev) VALUES(?,?,?)",
                           {problem.rule, text(problem.uid), problem.rev})) {
                out.problems.clear();
                return out;
            }
        }
    }
    out.lastId = lastId;
    out.more = rows.size() == contacts;
    return out;
}

bool LogChecks::setFine(LogbookStore& store, const LogProblem& problem, bool fine)
{
    if (!store.beginRows()) { return false; }
    QSqlQuery query(store.m_db);
    const QString uid = text(problem.uid);
    // What was said of an earlier revision counts for nothing any more.
    const bool ok = fine
        ? store.ask(query, "INSERT OR REPLACE INTO checks_fine(uid,rule,rev) VALUES(?,?,?)", {uid, problem.rule, problem.rev})
            && store.ask(query, "DELETE FROM temp.check_findings WHERE uid=? AND rule=?", {uid, problem.rule})
        : store.ask(query, "DELETE FROM checks_fine WHERE uid=? AND rule=?", {uid, problem.rule})
            && store.ask(query, "INSERT OR REPLACE INTO temp.check_findings(rule,uid,rev) VALUES(?,?,?)",
                         {problem.rule, uid, problem.rev});
    query.finish();
    if (!ok) {
        store.m_db.rollback();
        return false;
    }
    return store.commit(false);
}

QVector<LogProblem> nextProblems(LogbookStore& store, qint64 afterId, int limit)
{
    QVector<LogProblem> out;
    if (limit <= 0) { return out; }
    LogChecks::Page page;
    page.lastId = afterId;
    do {
        page = LogChecks::check(store, page.lastId, LogbookStore::kBatch);
        for (const LogProblem& problem : std::as_const(page.problems)) {
            if (out.size() >= limit && problem.uid != out.last().uid) { return out; } // The next call finds it.
            out.append(problem);
        }
        QThread::yieldCurrentThread();
    } while (page.more && out.size() < limit);
    return out;
}

} // namespace NereusSDR
