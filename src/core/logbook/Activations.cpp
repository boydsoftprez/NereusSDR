// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original parks and summits.
#include "Activations.h"

#include "ContactFields.h"
#include "ParkNames.h"
#include "SummitList.h"
#include "core/LogbookStore.h"

#include <QRegularExpression>
#include <QSet>
#include <QSqlError>
#include <QSqlQuery>
#include <QTimeZone>

#include <algorithm>

namespace NereusSDR {
namespace {

using Program = Activation::Program;

QString nameOf(Program program) { return program == Program::Pota ? QStringLiteral("POTA") : QStringLiteral("SOTA"); }

QString timeText(const QDateTime& at) { return at.isValid() ? at.toUTC().toString(Qt::ISODate) : QString(); }

QDateTime dayStart(const QDate& date) { return QDateTime(date, QTime(0, 0), QTimeZone::utc()); }

// SSB is one mode, whichever sideband. FT4 and JS8 are two, though both are MFSK.
QString modeOf(const LogEntry& entry)
{
    const QString mode = entry.mode.trimmed().toUpper();
    const QString submode = entry.submode.trimmed().toUpper();
    if (mode == u"SSB" || mode == u"USB" || mode == u"LSB" || submode == u"USB" || submode == u"LSB") { return QStringLiteral("SSB"); }
    return submode.isEmpty() ? mode : submode;
}

QString bandOf(const LogEntry& entry)
{
    const QString band = ContactFields::normalized(QStringLiteral("BAND"), entry.band);
    return band.isEmpty() ? ContactFields::bandOf(entry.freqMHz) : band;
}

// K1ABC/P and W4/K1ABC are the station K1ABC.
QString stationOf(const QString& call)
{
    QString out;
    for (const QString& part : call.trimmed().toUpper().split(u'/')) {
        if (part.size() > out.size()) { out = part; }
    }
    return out;
}

} // namespace

QJsonObject Activation::toJson() const
{
    return {{"id", id}, {"program", nameOf(program)}, {"reference", reference}, {"startUtc", timeText(startUtc)},
            {"endUtc", timeText(endUtc)}, {"grid", grid}};
}

std::optional<Activation> Activation::fromJson(const QJsonObject& json)
{
    Activation out;
    out.id = json.value("id").toString();
    const QString program = json.value("program").toString();
    out.program = program == u"SOTA" ? Program::Sota : Program::Pota;
    out.reference = json.value("reference").toString();
    const auto time = [&json](const char* name) {
        return QDateTime::fromString(json.value(QLatin1StringView(name)).toString(), Qt::ISODate).toUTC();
    };
    out.startUtc = time("startUtc");
    out.endUtc = time("endUtc");
    out.grid = json.value("grid").toString();
    if (out.id.isEmpty() || out.reference.isEmpty() || !out.startUtc.isValid() || (program != u"POTA" && program != u"SOTA")) {
        return std::nullopt;
    }
    return out;
}

ActivationProgress::Day ActivationProgress::on(const QDate& date) const
{
    const auto found = std::find_if(days.cbegin(), days.cend(), [&date](const Day& day) { return day.date == date; });
    return found == days.cend() ? Day{date} : *found;
}

namespace Activations {

QStringList placesIn(const QString& references)
{
    QStringList out;
    for (const QString& one : references.toUpper().split(u',')) {
        const QString place = one.section(u'@', 0, 0).trimmed();
        if (!place.isEmpty() && !out.contains(place)) { out << place; }
    }
    return out;
}

QStringList ownPlaces(const LogContact& contact, Program program)
{
    if (program == Program::Sota) { return placesIn(contact.field(QStringLiteral("MY_SOTA_REF"))); }
    const QString park = contact.entry.myPotaRef.trimmed();
    return placesIn(park.isEmpty() ? contact.field(QStringLiteral("MY_POTA_REF")) : park);
}

QStringList theirPlaces(const LogContact& contact, Program program)
{
    if (program == Program::Sota) { return placesIn(contact.field(QStringLiteral("SOTA_REF"))); }
    const QString park = contact.entry.potaRef.trimmed();
    return placesIn(park.isEmpty() ? contact.field(QStringLiteral("POTA_REF")) : park);
}

void leaveOutOwnGrid(QMap<QString, QString>& fields)
{
    for (const char* const name : {"MY_GRIDSQUARE", "MY_GRIDSQUARE_EXT", "MY_VUCC_GRIDS", "MY_LAT", "MY_LON", "MY_ALTITUDE",
                                   "MY_STATE", "MY_CNTY", "MY_CITY", "MY_STREET", "MY_POSTAL_CODE", "MY_ARRL_SECT"}) {
        fields.remove(QString::fromLatin1(name));
    }
}

QString reference(Program program, const QString& typed)
{
    static const QRegularExpression between(QStringLiteral("[,;\\s]+"));
    QStringList parts = typed.toUpper().split(between, Qt::SkipEmptyParts);
    parts.removeDuplicates();
    if (program == Program::Sota) {
        return parts.size() == 1 && SummitList::summitIn(parts.first()) == parts.first() ? parts.first() : QString();
    }
    for (const QString& part : std::as_const(parts)) {
        if (ParkNames::parksIn(part) != part) { return {}; }
    }
    return parts.join(u',');
}

ActivationProgress progress(LogbookStore& store, const QString& activationId)
{
    const std::optional<Activation> found = ActivationBook::find(store, activationId);
    if (found) { return progress(store, *found, QDateTime::currentDateTimeUtc()); }
    ActivationProgress none;
    none.problem = store.error().isEmpty() ? QStringLiteral("This activation is not in the logbook.") : store.error();
    return none;
}

ActivationProgress progress(LogbookStore& store, const Activation& activation, const QDateTime& now)
{
    QVector<LogContact> contacts;
    ActivationBook::Place after;
    while (ActivationBook::nextContacts(store, activation, now, after, contacts)) {}
    ActivationProgress out = progressOf(activation, store.error().isEmpty() ? contacts : QVector<LogContact>());
    out.problem = store.error();
    return out;
}

ActivationProgress progressOf(const Activation& activation, const QVector<LogContact>& contacts)
{
    ActivationProgress out;
    const Program program = activation.program;
    out.needed = program == Program::Pota ? kParkContacts : kSummitStations;
    const QStringList places = placesIn(activation.reference);
    // What counts, by day and then by park. With several parks at once the one
    // with the fewest contacts decides.
    struct Tally {
        QSet<QString> counted;
        int all{0};
    };
    QMap<QDate, QHash<QString, Tally>> days;
    for (const LogContact& contact : contacts) {
        ++out.contacts;
        QStringList theirs = theirPlaces(contact, program);
        if (!theirs.isEmpty()) { ++out.bothPlaces; }
        const QString band = bandOf(contact.entry);
        const QString mode = modeOf(contact.entry);
        if (band.isEmpty() || mode.isEmpty()) {
            ++out.incomplete;
            continue;
        }
        theirs.sort();
        // POTA's rules: a contact is a duplicate when callsign, band, mode, UTC
        // day and both parks are the same. A summit needs different stations.
        const QString key = program == Program::Sota ? stationOf(contact.entry.call)
            : QStringList{contact.entry.call.trimmed().toUpper(), band, mode, theirs.join(u',')}.join(u'|');
        QHash<QString, Tally>& day = days[contact.entry.timeOn.toUTC().date()];
        for (const QString& place : ownPlaces(contact, program)) {
            if (!places.contains(place)) { continue; }
            day[place].counted.insert(key);
            ++day[place].all;
        }
    }
    for (auto it = days.cbegin(); it != days.cend(); ++it) {
        Tally least = it.value().value(places.first());
        for (const QString& place : places) {
            const Tally tally = it.value().value(place);
            if (tally.counted.size() < least.counted.size()) { least = tally; }
        }
        const int counted = static_cast<int>(least.counted.size());
        out.days.append({it.key(), counted, program == Program::Pota ? least.all - counted : 0});
    }
    return out;
}

HuntedPlaces hunted(LogbookStore& store, Program program) { return ActivationBook::hunted(store, program); }

} // namespace Activations

std::optional<Activation> ActivationBook::latest(LogbookStore& store, Program program)
{
    std::optional<Activation> out;
    for (const QJsonObject& row : store.readRows(QStringLiteral("activations"))) {
        const std::optional<Activation> one = Activation::fromJson(row);
        if (one && one->program == program && (!out || one->startUtc >= out->startUtc)) { out = one; }
    }
    return out;
}

std::optional<Activation> ActivationBook::find(LogbookStore& store, const QString& id)
{
    for (const QJsonObject& row : store.readRows(QStringLiteral("activations"))) {
        if (row.value("id").toString() == id) { return Activation::fromJson(row); }
    }
    return std::nullopt;
}

bool ActivationBook::save(LogbookStore& store, const Activation& activation)
{
    return store.saveRow(QStringLiteral("activations"), activation.toJson());
}

bool ActivationBook::nextContacts(LogbookStore& store, const std::optional<Activation>& activation, const QDateTime& now,
                                  Place& after, QVector<LogContact>& contacts)
{
    store.m_error.clear();
    if (!store.hasHistory()) {
        store.fail("Parks and summits can be counted once this logbook is upgraded.");
        return false;
    }
    const bool parks = activation && activation->program == Program::Pota;
    QString which = QStringLiteral("deleted_at IS NULL AND (utc>? OR (utc=? AND id>?)) AND ");
    QVariantList values{after.utc, after.utc, after.id};
    if (activation) {
        const QDateTime last = activation->endUtc.isValid() ? activation->endUtc : now;
        which += (parks ? QStringLiteral("my_park") : QStringLiteral("my_summit")) + QStringLiteral(" IS NOT NULL AND utc>=? AND utc<?");
        // Whole days, as both programs count them. The clock of another computer
        // may be a little ahead.
        values << dayStart(activation->startUtc.toUTC().date()).toSecsSinceEpoch()
               << dayStart(last.toUTC().date().addDays(1)).toSecsSinceEpoch();
    } else {
        which += QStringLiteral("summit IS NOT NULL AND my_summit IS NULL");
    }
    values << LogbookStore::kBatch;
    const QVector<LogContact> rows = store.readContacts(which + QStringLiteral(" ORDER BY utc,id LIMIT ?"), values);
    if (rows.isEmpty() || !store.m_error.isEmpty()) { return false; }
    // A contact without a time is kept at 0.
    const QDateTime reached = rows.last().entry.timeOn;
    after = {reached.isValid() ? reached.toSecsSinceEpoch() : 0, rows.last().id};
    const QStringList places = activation ? Activations::placesIn(activation->reference) : QStringList();
    for (const LogContact& row : rows) {
        const QStringList own = activation ? Activations::ownPlaces(row, activation->program) : QStringList();
        if (!activation || std::any_of(own.cbegin(), own.cend(), [&places](const QString& one) { return places.contains(one); })) {
            contacts.append(row);
        }
    }
    return rows.size() == LogbookStore::kBatch;
}

HuntedPlaces ActivationBook::hunted(LogbookStore& store, Program program)
{
    HuntedPlaces out;
    store.m_error.clear();
    if (!store.hasHistory()) { return out; }
    const QString theirs = program == Program::Pota ? QStringLiteral("park") : QStringLiteral("summit");
    QSqlQuery query(store.m_db);
    if (!store.ask(query, "SELECT " + theirs + ",count(*),count(my_" + theirs + ") FROM contacts WHERE deleted_at IS NULL AND "
                              + theirs + " IS NOT NULL GROUP BY " + theirs)) {
        return out;
    }
    while (query.next()) {
        const QStringList places = Activations::placesIn(query.value(0).toString());
        if (places.isEmpty()) { continue; }
        const int contacts = query.value(1).toInt();
        for (const QString& place : places) { out.contactsWith[place] += contacts; }
        out.contacts += contacts;
        out.bothPlaces += query.value(2).toInt();
    }
    if (query.lastError().isValid()) { store.failDatabase(query.lastError(), false); }
    return out;
}

} // namespace NereusSDR
