// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of which contact is which in Wavelog.
#include "WavelogLinks.h"

#include <QDateTime>
#include <QJsonDocument>

#include <utility>

namespace NereusSDR {
namespace {

using Values = WavelogLinks::Values;

QJsonObject jsonOf(const Values& values)
{
    QJsonObject out;
    for (auto it = values.cbegin(); it != values.cend(); ++it) { out.insert(it.key(), it.value()); }
    return out;
}

Values valuesIn(const QJsonValue& json)
{
    Values out;
    const QJsonObject object = json.toObject();
    for (auto it = object.begin(); it != object.end(); ++it) { out.insert(it.key(), it.value().toString()); }
    return out;
}

QString textOf(const QJsonObject& json) { return QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)); }
QJsonObject objectIn(const QString& text) { return QJsonDocument::fromJson(text.toUtf8()).object(); }

QString text(const QUuid& uid) { return uid.toString(QUuid::WithoutBraces); }

} // namespace

Values WavelogLinks::changedHere(const Link& link, const Values& now)
{
    Values before = link.wavelog;
    for (auto it = link.ours.cbegin(); it != link.ours.cend(); ++it) { before.insert(it.key(), it.value()); }
    Values out = WavelogFields::differences(before, now);
    out.removeIf([&link](const auto& field) { return link.asked.contains(field.key()); });
    return out;
}

std::optional<QJsonObject> WavelogLinks::state()
{
    const auto rows = m_queue.rows(QStringLiteral("SELECT resume FROM service_state WHERE service=? AND destination=?"),
                                   {m_queue.m_service, m_place});
    if (!rows) { return std::nullopt; }
    return rows->isEmpty() ? QJsonObject() : objectIn(rows->first().first().toString());
}

bool WavelogLinks::save(const QJsonObject& state)
{
    return m_queue.run(QStringLiteral("INSERT INTO service_state(service,destination,resume) VALUES(?,?,?) "
                                      "ON CONFLICT(service,destination) DO UPDATE SET resume=excluded.resume"),
                       {m_queue.m_service, m_place, textOf(state)});
}

std::optional<bool> WavelogLinks::logsCompared()
{
    const std::optional<QJsonObject> known = state();
    if (!known) { return std::nullopt; }
    return known->value(QStringLiteral("compared")).toBool();
}

bool WavelogLinks::setLogsCompared(bool compared)
{
    std::optional<QJsonObject> known = state();
    if (!known) { return false; }
    known->insert(QStringLiteral("compared"), compared);
    known->insert(QStringLiteral("queue"), m_queue.m_destination);
    return m_queue.write([&] { return save(*known); });
}

bool WavelogLinks::remember(const QJsonObject& news)
{
    std::optional<QJsonObject> known = state();
    if (!known) { return false; }
    for (auto it = news.begin(); it != news.end(); ++it) { known->insert(it.key(), it.value()); }
    return m_queue.write([&] { return save(*known); });
}

bool WavelogLinks::begin()
{
    std::optional<QJsonObject> known = state();
    if (!known) { return false; }
    const QString before = known->value(QStringLiteral("queue")).toString();
    if (before == m_queue.m_destination) { return true; }
    known->insert(QStringLiteral("queue"), m_queue.m_destination);
    return m_queue.write([&] {
        // A new contact goes to the station location it was logged for. What
        // happens to one that is there already does not depend on that.
        return save(*known)
            && m_queue.run(QStringLiteral("UPDATE OR IGNORE service_queue SET destination=? WHERE service=? AND destination IN(?,?) "
                                          "AND action<>'add' AND uid IN(SELECT uid FROM wavelog_links WHERE destination=?)"),
                           {m_queue.m_destination, m_queue.m_service, before, m_place, m_place});
    });
}

std::optional<std::optional<WavelogLinks::Link>> WavelogLinks::linkOf(const QUuid& uid)
{
    const auto rows = m_queue.rows(QStringLiteral("SELECT contact_number,reported FROM wavelog_links WHERE destination=? AND uid=?"),
                                   {m_place, text(uid)});
    if (!rows) { return std::nullopt; }
    if (rows->isEmpty()) { return std::optional<Link>(); }
    const QString reported = rows->first().at(1).toString();
    const QJsonObject json = objectIn(reported);
    Link out;
    out.number = rows->first().at(0).toLongLong();
    out.wavelog = valuesIn(json.value(QStringLiteral("wavelog")));
    out.ours = valuesIn(json.value(QStringLiteral("ours")));
    out.asked = json.value(QStringLiteral("asked")).toObject();
    out.gone = reported.isEmpty();
    return std::optional<Link>(out);
}

std::optional<bool> WavelogLinks::isTaken(qint64 number, const QUuid& except)
{
    const auto rows = m_queue.rows(QStringLiteral("SELECT count(*) FROM wavelog_links WHERE destination=? AND contact_number=? "
                                                  "AND uid<>? AND reported<>''"), {m_place, number, text(except)});
    if (!rows) { return std::nullopt; }
    return rows->first().first().toInt() > 0;
}

bool WavelogLinks::trying(const ServiceQueue::Contact& contact, int station)
{
    const QJsonObject tried{{QStringLiteral("station"), station},
                            {QStringLiteral("sent"), jsonOf(WavelogFields::ofRecord(contact.adif))}};
    return m_queue.write([&] {
        return m_queue.run(QStringLiteral("UPDATE service_queue SET tried=? WHERE id=?"), {textOf(tried), contact.row});
    });
}

WavelogLinks::Tried WavelogLinks::triedIn(const ServiceQueue::Contact& contact)
{
    const QJsonObject json = QJsonDocument::fromJson(contact.tried).object();
    return {json.value(QStringLiteral("station")).toInt(), valuesIn(json.value(QStringLiteral("sent")))};
}

bool WavelogLinks::untried(const ServiceQueue::Contact& contact)
{
    return m_queue.write([&] {
        // One that has no link and was deleted meanwhile has nothing to delete
        // in Wavelog. It waits like any other new one, in case it is restored.
        return m_queue.run(QStringLiteral("UPDATE service_queue SET tried=NULL,action=CASE WHEN EXISTS(SELECT 1 FROM wavelog_links l "
                                          "WHERE l.destination=? AND l.uid=service_queue.uid AND l.reported<>'') "
                                          "THEN action ELSE 'add' END WHERE id=?"), {m_place, contact.row});
    });
}

bool WavelogLinks::drop(const ServiceQueue::Contact& contact)
{
    return m_queue.write([&] {
        return m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE id=?"), {contact.row});
    });
}

bool WavelogLinks::put(const QUuid& uid, const Link& link)
{
    QJsonObject json{{QStringLiteral("wavelog"), jsonOf(link.wavelog)}, {QStringLiteral("ours"), jsonOf(link.ours)}};
    if (!link.asked.isEmpty()) { json.insert(QStringLiteral("asked"), link.asked); }
    // Only a number that is of no more use can be in the way here.
    return m_queue.run(QStringLiteral("DELETE FROM wavelog_links WHERE destination=? AND (uid=? OR (contact_number=? AND reported=''))"),
                       {m_place, text(uid), link.number})
        && m_queue.run(QStringLiteral("INSERT INTO wavelog_links(destination,contact_number,uid,reported) VALUES(?,?,?,?)"),
                       {m_place, link.number, text(uid), textOf(json)});
}

bool WavelogLinks::settleRow(const ServiceQueue::Contact& contact, bool deleted, bool changed)
{
    return deleted || changed
        ? m_queue.run(QStringLiteral("UPDATE service_queue SET action=?,tried=NULL,last_refusal=NULL WHERE id=?"),
                      {deleted ? QStringLiteral("remove") : QStringLiteral("change"), contact.row})
        : m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE id=?"), {contact.row});
}

bool WavelogLinks::linked(const ServiceQueue::Contact& contact, const Values& sent, const QJsonObject& reported,
                          const QDateTime& now)
{
    const auto rows = m_queue.rows(QStringLiteral("SELECT adif,deleted_at IS NOT NULL FROM contacts WHERE uid=?"), {text(contact.uid)});
    const qint64 number = reported.value(QStringLiteral("id")).toInteger();
    if (!rows || number <= 0) { return false; }
    if (rows->isEmpty()) { return drop(contact); }
    Link link;
    link.number = number;
    link.wavelog = WavelogFields::ofWavelog(reported);
    link.ours = WavelogFields::differences(link.wavelog, sent);
    const bool deleted = rows->first().at(1).toBool();
    const bool changed = !changedHere(link, WavelogFields::ofRecord(rows->first().at(0).toByteArray())).isEmpty();
    return m_queue.write([&] {
        return put(contact.uid, link) && settleRow(contact, deleted, changed) && m_queue.noteSuccess(now);
    });
}

bool WavelogLinks::changed(const ServiceQueue::Contact& contact, const Values& fields, const QJsonObject& reported,
                           const QDateTime& now)
{
    const auto rows = m_queue.rows(QStringLiteral("SELECT adif,deleted_at IS NOT NULL FROM contacts WHERE uid=?"), {text(contact.uid)});
    const auto known = linkOf(contact.uid);
    if (!rows || !known) { return false; }
    if (rows->isEmpty() || !*known) { return drop(contact); }
    Link link = **known;
    const Values there = WavelogFields::ofWavelog(reported);
    const Values here = WavelogFields::ofRecord(contact.adif);
    QStringList names = fields.keys();
    // They go together, and Wavelog fills in an end that is not there.
    if (names.contains(QStringLiteral("time_on")) || names.contains(QStringLiteral("time_off"))) {
        names << QStringLiteral("time_on") << QStringLiteral("time_off");
    }
    for (const QString& field : std::as_const(names)) {
        const QString value = there.value(field);
        value.isEmpty() ? void(link.wavelog.remove(field)) : void(link.wavelog.insert(field, value));
        WavelogFields::same(field, here.value(field), value) ? void(link.ours.remove(field))
                                                             : void(link.ours.insert(field, here.value(field)));
    }
    const bool deleted = rows->first().at(1).toBool();
    const bool changed = !changedHere(link, WavelogFields::ofRecord(rows->first().at(0).toByteArray())).isEmpty();
    return m_queue.write([&] {
        return put(contact.uid, link) && settleRow(contact, deleted, changed) && m_queue.noteSuccess(now);
    });
}

bool WavelogLinks::removed(const ServiceQueue::Contact& contact, const QDateTime& now)
{
    const auto rows = m_queue.rows(QStringLiteral("SELECT deleted_at IS NOT NULL FROM contacts WHERE uid=?"), {text(contact.uid)});
    if (!rows) { return false; }
    if (rows->isEmpty()) { return drop(contact); }
    const bool restored = !rows->first().first().toBool();
    return m_queue.write([&] {
        return m_queue.run(QStringLiteral("UPDATE wavelog_links SET reported='' WHERE destination=? AND uid=?"), {m_place, text(contact.uid)})
            && (restored ? m_queue.run(QStringLiteral("UPDATE service_queue SET action='add',tried=NULL,last_refusal=NULL WHERE id=?"),
                                       {contact.row})
                         : m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE id=?"), {contact.row}))
            && m_queue.noteSuccess(now);
    });
}

std::optional<WavelogLinks::Found> WavelogLinks::match(const ServiceQueue::Contact& contact, const Values& sent,
                                                       const QJsonArray& found)
{
    constexpr int kToTheMinute = 16; // "2026-01-31 14:05"
    const QString at = sent.value(QStringLiteral("time_on")).left(kToTheMinute);
    Found out;
    for (const QJsonValue& value : found) {
        const QJsonObject one = value.toObject();
        const Values has = WavelogFields::ofWavelog(one);
        const auto equal = [&](const char* name) {
            const QString field = QString::fromLatin1(name);
            return WavelogFields::same(field, has.value(field), sent.value(field));
        };
        // Wavelog may keep the mode as FT8 or as MFSK with FT8 below it.
        const bool mode = equal("mode")
            || sent.value(QStringLiteral("mode")).compare(one.value(QStringLiteral("mode")).toString(), Qt::CaseInsensitive) == 0;
        const QString then = has.value(QStringLiteral("time_on")).left(kToTheMinute);
        if (!equal("call") || !equal("band") || !mode || at.size() != kToTheMinute || then != at) { continue; }
        const std::optional<bool> taken = isTaken(one.value(QStringLiteral("id")).toInteger(), contact.uid);
        if (!taken) { return std::nullopt; }
        if (*taken && out.match != Match::None) { continue; }
        out.match = *taken ? Match::Taken : Match::Linked;
        out.contact = one;
        if (!*taken) { break; }
    }
    return out;
}

} // namespace NereusSDR
