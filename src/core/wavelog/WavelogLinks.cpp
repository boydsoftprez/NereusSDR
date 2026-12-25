// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of which contact is which in Wavelog.
#include "WavelogLinks.h"
#include "WavelogCompare.h"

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

QString WavelogLinks::settled(const QString& reported, const QByteArray& adif)
{
    QJsonObject json = objectIn(reported);
    const QJsonObject asked = json.value(QStringLiteral("asked")).toObject();
    const Values before = valuesIn(json.value(QStringLiteral("ours")));
    Values ours = WavelogFields::differences(valuesIn(json.value(QStringLiteral("wavelog"))), WavelogFields::ofRecord(adif));
    ours.removeIf([&asked](const auto& field) { return asked.contains(field.key()); });
    for (auto it = before.cbegin(); it != before.cend(); ++it) {
        if (asked.contains(it.key())) { ours.insert(it.key(), it.value()); }
    }
    json.insert(QStringLiteral("ours"), jsonOf(ours));
    return textOf(json);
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
    const auto rows = m_queue.rows(QStringLiteral("SELECT contact_number,reported,coalesce(json_extract(was,'$.left'),0) "
                                                  "FROM wavelog_links WHERE destination=? AND uid=?"),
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
    out.leftOut = out.gone && rows->first().at(2).toBool();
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

// A number below 0 stands for none. The links of one account are few enough of
// those to count down.
bool WavelogLinks::freeNumber(qint64 number, const QUuid& except)
{
    return m_queue.run(QStringLiteral("DELETE FROM wavelog_links WHERE destination=? AND contact_number=? AND uid<>? AND reported='' "
                                      "AND NOT EXISTS(SELECT 1 FROM contacts c WHERE c.uid=wavelog_links.uid)"),
                       {m_place, number, text(except)})
        && m_queue.run(QStringLiteral("UPDATE wavelog_links SET contact_number=(SELECT min(0,min(contact_number)) FROM wavelog_links "
                                      "WHERE destination=?)-1 WHERE destination=? AND contact_number=? AND uid<>?"),
                       {m_place, m_place, number, text(except)});
}

bool WavelogLinks::put(const QUuid& uid, const Link& link, bool leftOut)
{
    QJsonObject json{{QStringLiteral("wavelog"), jsonOf(link.wavelog)}, {QStringLiteral("ours"), jsonOf(link.ours)}};
    if (!link.asked.isEmpty()) { json.insert(QStringLiteral("asked"), link.asked); }
    if (leftOut) { json.insert(QStringLiteral("left"), true); }
    // Another contact of ours that had the number keeps what is known of it.
    return freeNumber(link.number, uid)
        && m_queue.run(QStringLiteral("DELETE FROM wavelog_links WHERE destination=? AND uid=?"), {m_place, text(uid)})
        && m_queue.run(QStringLiteral("INSERT INTO wavelog_links(destination,contact_number,uid,reported,was) VALUES(?,?,?,?,?)"),
                       {m_place, link.number, text(uid), leftOut ? QStringLiteral("") : textOf(json),
                        leftOut ? QVariant(textOf(json)) : QVariant()});
}

bool WavelogLinks::forget(const QUuid& uid)
{
    return m_queue.run(QStringLiteral("UPDATE wavelog_links SET was=CASE WHEN reported='' THEN was ELSE reported END,reported='' "
                                      "WHERE destination=? AND uid=?"), {m_place, text(uid)});
}

bool WavelogLinks::leaveOut(qint64 number, const Values& there, bool unsure)
{
    const QJsonObject json{{QStringLiteral("wavelog"), jsonOf(there)}, {QStringLiteral("left"), true}};
    // One that is known keeps what it was when it was last in step.
    return m_queue.run(QStringLiteral("INSERT INTO wavelog_links(destination,contact_number,uid,reported,was) VALUES(?,?,?,'',?) "
                                      "ON CONFLICT(destination,contact_number) DO UPDATE SET was=coalesce(was,excluded.was) "
                                      "WHERE reported=''"),
                       {m_place, number, text(QUuid::createUuid()), textOf(json)})
        && m_queue.run(QStringLiteral("UPDATE wavelog_links SET was=json_set(was,'$.left',json('true'),'$.unsure',json(?),'$.call',?,'$.at',?) "
                                      "WHERE destination=? AND contact_number=? AND reported=''"),
                       {unsure ? QStringLiteral("true") : QStringLiteral("false"), there.value(QStringLiteral("call")),
                        there.value(QStringLiteral("time_on")), m_place, number});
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
    // One that was taken out of this log meanwhile stays out.
    if (rows->isEmpty() || !*known || (*known)->gone) { return drop(contact); }
    Link link = **known;
    const Values there = WavelogFields::ofWavelog(reported);
    const Values here = WavelogFields::ofRecord(contact.adif);
    QStringList names = fields.keys();
    // They go together, and Wavelog fills in an end that is not there.
    if (names.contains(QStringLiteral("time_on")) || names.contains(QStringLiteral("time_off"))) {
        names << QStringLiteral("time_on") << QStringLiteral("time_off");
    }
    names.removeIf([&link](const QString& field) { return link.asked.contains(field); });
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
        return forget(contact.uid)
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
        // Wavelog goes by the main mode alone.
        const bool mode = WavelogCompare::mainMode(sent.value(QStringLiteral("mode")))
            == WavelogCompare::mainMode(one.value(QStringLiteral("mode")).toString());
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
