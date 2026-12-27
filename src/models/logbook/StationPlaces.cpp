// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station locations of the logbook.
#include "StationPlaces.h"

#include "LogbookAccess.h"
#include "core/AppSettings.h"
#include "core/LogCategories.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookWorker.h"

#include <QJsonArray>

#include <algorithm>
#include <utility>

namespace NereusSDR {
namespace {

constexpr auto kInUse = "Logbook/Location";

bool isSame(const QJsonObject& a, const QJsonObject& b)
{
    static const QStringList names{QStringLiteral("name"), QStringLiteral("callsign"), QStringLiteral("grid"),
                                   QStringLiteral("antenna"), QStringLiteral("park"), QStringLiteral("summit")};
    return a.value("watts").toDouble() == b.value("watts").toDouble()
        && std::all_of(names.cbegin(), names.cend(), [&](const QString& name) { return a.value(name).toString() == b.value(name).toString(); });
}

} // namespace

StationPlaces::StationPlaces(LogbookAccess* logbook, QObject* parent) : QObject(parent), m_logbook(logbook)
{
    if (!logbook) { return; }
    connect(logbook, &LogbookAccess::stateChanged, this, [this] {
        readHere();
        refresh();
        emit changed(); // Whether they can be changed.
    });
    readHere();
    refresh();
}

QJsonObject StationPlaces::place(const QString& id) const
{
    const auto found = std::find_if(m_all.cbegin(), m_all.cend(), [&id](const QJsonObject& row) { return row.value("id").toString() == id; });
    return id.isEmpty() || found == m_all.cend() ? QJsonObject() : *found;
}

QString StationPlaces::inUse() const
{
    const QString id = AppSettings::instance().value(QLatin1String(kInUse)).toString();
    return place(id).isEmpty() ? QString() : id;
}

void StationPlaces::use(const QString& id)
{
    if (place(id).isEmpty() || id == inUse()) { return; }
    AppSettings::instance().setValue(QLatin1String(kInUse), id);
    emit changed();
}

QString StationPlaces::problem() const
{
    if (!m_logbook) { return tr("There is no logbook in this window."); }
    return m_logbook->state() == LogbookAccess::State::NotConnected ? tr("Connect to the Core to change these.")
                                                                    : m_logbook->unavailableReason();
}

void StationPlaces::readHere()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        set({});
        return;
    }
    log->ask<QVector<QJsonObject>>(this, [](LogbookStore& store) { return store.locations(); }, [this](const QVector<QJsonObject>& all) {
        if (!m_fromCore) { set(all); }
    });
}

void StationPlaces::refresh()
{
    if (problem().isEmpty()) { ask({{"type", "locations"}, {"action", "list"}}, {}); }
}

void StationPlaces::save(const QJsonObject& place, std::function<void(QString)> done)
{
    const bool first = m_all.isEmpty();
    QJsonObject asked = place;
    asked.remove("contacts");
    ask({{"type", "locations"}, {"action", "save"}, {"location", asked}},
        [this, first, id = place.value("id").toString(), done = std::move(done)](const QString& reason) {
        // The only place there is needs no choosing.
        if (reason.isEmpty() && first) { use(id); }
        if (done) { done(reason); }
    });
}

void StationPlaces::remove(const QString& id, std::function<void(QString)> done)
{
    ask({{"type", "locations"}, {"action", "remove"}, {"id", id}}, std::move(done));
}

void StationPlaces::ask(const QJsonObject& request, std::function<void(QString)> done)
{
    if (!m_logbook) {
        if (done) { done(problem()); }
        return;
    }
    m_logbook->ask(request, [self = QPointer<StationPlaces>(this), done = std::move(done)](const QJsonObject& answer) {
        if (!self) { return; }
        const bool ok = answer.value("ok").toBool();
        if (ok && answer.value("locations").isArray()) { self->take(answer); }
        if (!done) { return; }
        done(ok                               ? QString()
             : answer.value("unknown").toBool() ? tr("This Core needs an update to keep your locations.")
                                                : answer.value("reason").toString());
    });
}

void StationPlaces::take(const QJsonObject& answer)
{
    QVector<QJsonObject> all;
    for (const QJsonValue& row : answer.value("locations").toArray()) { all.append(row.toObject()); }
    m_fromCore = true;
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (log) {
        // Into the copy here, before anybody reads one from it. In the Core's
        // own log there is nothing to do.
        log->ask<bool>(this, [all](LogbookStore& store) {
            QHash<QString, QJsonObject> here;
            for (const QJsonObject& row : store.locations()) { here.insert(row.value("id").toString(), row); }
            bool ok = true;
            for (const QJsonObject& row : all) {
                const QJsonObject old = here.take(row.value("id").toString());
                if (old.isEmpty() || !isSame(old, row)) { ok = store.saveLocation(row) && ok; }
            }
            for (auto it = here.cbegin(); it != here.cend(); ++it) { ok = store.removeLocation(it.key()) && ok; }
            if (!ok) { qCWarning(lcLogbook) << "the station locations could not be kept here:" << store.error(); }
            return ok;
        }, {});
    }
    set(all);
}

void StationPlaces::set(const QVector<QJsonObject>& all)
{
    if (all == m_all) { return; }
    m_all = all;
    emit changed();
}

QString StationPlaces::inWords(const QJsonObject& place, const QString& between)
{
    const QString name = place.value("name").toString();
    const QString grid = place.value("grid").toString().toUpper();
    return grid.isEmpty() ? name : name + between + grid;
}

QMap<QString, QString> StationPlaces::fieldsOf(const QJsonObject& place)
{
    QMap<QString, QString> out;
    if (place.isEmpty()) { return out; }
    out.insert(QString::fromLatin1(ContactFields::kLocation), place.value("id").toString());
    const QString call = place.value("callsign").toString().toUpper();
    const QString grid = place.value("grid").toString();
    if (!call.isEmpty()) { out.insert(QStringLiteral("STATION_CALLSIGN"), call); }
    if (!grid.isEmpty()) { out.insert(QStringLiteral("MY_GRIDSQUARE"), grid); }
    return out;
}

} // namespace NereusSDR
