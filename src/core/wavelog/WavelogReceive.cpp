// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original taking in of what Wavelog has.
#include "WavelogReceive.h"
#include "core/LogCategories.h"
#include "core/LogbookStore.h"
#include "core/logbook/ContactFields.h"
#include "core/logbook/LogbookBackups.h"

#include <QCryptographicHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimeZone>

#include <algorithm>
#include <limits>
#include <utility>

namespace NereusSDR {
namespace {

using Values = WavelogFields::Values;

constexpr int kBatch = 64;
constexpr int kSamples = 20;       // Of each kind in the first look.
constexpr int kUnsureShown = 100;
constexpr int kLongestShown = 200; // Letters of one value in a question.
constexpr int kNearSec = 3 * 60;   // Wide enough for WavelogCompare to decide.
constexpr int kRows = 1024;       // Of what only has to be read.
constexpr int kCompared = 256;    // Contacts of both logs.
constexpr auto kSettled = "settled"; // The answer of a question that nobody has to answer any more.
// ContactFields::kLocation, which comes with the log pane.
const QString kLocation = QStringLiteral("APP_NEREUS_LOCATION");
const QString kDoNotSend = QStringLiteral("doNotSend");
const QString kStations = QStringLiteral("stations");
const QString kTimeOn = QStringLiteral("time_on");
const QString kTimeOff = QStringLiteral("time_off");
const QString kCall = QStringLiteral("call");
const QString kRefilled = QStringLiteral("refilled");
const QString kCorrected = QStringLiteral("corrected");
const QString kState = QStringLiteral("state");
const QString kUseWavelog = QStringLiteral("useWavelog");
constexpr auto kNoBackup = "No backup could be made, so nothing was changed. %1";

QString text(const QUuid& uid) { return uid.toString(QUuid::WithoutBraces); }

QDateTime timeIn(const QString& at)
{
    QDateTime out = QDateTime::fromString(at, at.size() == 16 ? QStringLiteral("yyyy-MM-dd HH:mm")
                                                              : QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    out.setTimeZone(QTimeZone::utc());
    return out;
}

QString shown(const QString& value)
{
    return value.size() <= kLongestShown ? value : value.left(kLongestShown) + QChar(0x2026);
}

QString callOf(const QJsonObject& contact) { return contact.value(QStringLiteral("call")).toString().trimmed().toUpper(); }

QMap<QString, QString> with(QMap<QString, QString> record, const QMap<QString, QString>& changes)
{
    for (auto it = changes.cbegin(); it != changes.cend(); ++it) {
        it.value().isEmpty() ? void(record.remove(it.key())) : void(record.insert(it.key(), it.value()));
    }
    return record;
}

void put(Values& values, const QString& field, const QString& value)
{
    value.isEmpty() ? void(values.remove(field)) : void(values.insert(field, value));
}

} // namespace

struct WavelogReceive::Ours {
    qint64 id{0};
    QByteArray adif;
    qint64 rev{0};
    bool deleted{false};
    qint64 row{0}; // In the queue, or 0.
    QString action;
    QByteArray tried;
    int attempts{0};
};

struct WavelogReceive::Prepared {
    enum Kind { Nothing, Added, Corrected, Back, Filled, Again };
    QUuid uid;
    Kind kind{Nothing};
    ContactChange change;
    QByteArray adif; // Of the contact after it.
    Link link;
    Values toSend;
    Values whole; // As WavelogFields::toChange() needs it.
    QString call;
    bool deleted{false}; // It is and stays in Deleted.
    bool ask{false};
    bool settled{false}; // An open question about it is over.
    bool isNews{false};  // There is something to write.
    bool isMoved{false}; // Wavelog has it under another number now.
    bool isLeftOut{false}; // It stays in Deleted, and that is noted.
    bool isStrange{false}; // Wavelog has another callsign or start for it.
};

WavelogReceive::WavelogReceive(ServiceQueue& queue, const Setup& setup)
    : m_queue(queue), m_store(queue.m_store), m_setup(setup), m_links(queue, setup.place)
{
}

// Stands for the account in what devices see. The address is not for them.
QString WavelogReceive::account() const
{
    return QString::fromLatin1(QCryptographicHash::hash(m_setup.place.toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
}

// The same contact or location of Wavelog always gets the same identity here,
// so one that was half taken in is not added twice.
QUuid WavelogReceive::uidOf(const QString& what, qint64 number) const
{
    static const QUuid space(QStringLiteral("6f1c0f0a-5a0e-4c52-9f0e-1f6a5d8c7b21"));
    return QUuid::createUuidV5(space, m_setup.place + u'/' + what + u'/' + QString::number(number));
}

std::optional<std::optional<WavelogReceive::Ours>> WavelogReceive::oursOf(const QUuid& uid)
{
    const auto rows = m_queue.rows(QStringLiteral(
        "SELECT c.id,c.adif,c.rev,c.deleted_at IS NOT NULL,q.id,q.action,q.tried,q.attempts FROM contacts c "
        "LEFT JOIN service_queue q ON q.uid=c.uid AND q.service=? AND q.destination=? WHERE c.uid=?"),
        {m_queue.m_service, m_queue.m_destination, text(uid)});
    if (!rows) { return std::nullopt; }
    if (rows->isEmpty()) { return std::optional<Ours>(); }
    const QVariantList& row = rows->first();
    return std::optional<Ours>(Ours{row.at(0).toLongLong(), row.at(1).toByteArray(), row.at(2).toLongLong(), row.at(3).toBool(),
                                    row.at(4).toLongLong(), row.at(5).toString(), row.at(6).toString().toUtf8(), row.at(7).toInt()});
}

std::optional<LogQuestion> WavelogReceive::questionOf(const QUuid& uid)
{
    const std::optional<LogQuestion> open = m_store.changeQuestionAbout(uid);
    return open && open->details.value(QStringLiteral("account")).toString() == account() ? open : std::nullopt;
}

bool WavelogReceive::close(const LogQuestion& question, const QString& answer)
{
    LogQuestion closed = question;
    closed.answer = answer;
    return m_store.saveQuestion(closed);
}

// The table of what happens to each field, for a contact that both sides have.
// Nothing is written.
std::optional<WavelogReceive::Prepared> WavelogReceive::prepare(const QUuid& uid, const Ours& ours, const QJsonObject& reported,
                                                                const std::optional<Link>& before, bool bringIn, bool send,
                                                                const QJsonObject& picks, bool isMoved)
{
    using namespace WavelogCompare;
    const Values there = WavelogFields::ofWavelog(reported);
    const QMap<QString, QString> record = LogbookStore::fieldsIn(ours.adif);
    const Values here = WavelogFields::ofRecord(ours.adif);
    Prepared out;
    out.uid = uid;
    out.call = here.value(QStringLiteral("call"));
    out.adif = ours.adif;
    out.deleted = ours.deleted;
    out.isMoved = isMoved;
    if (before) { out.link = *before; }
    out.link.number = reported.value(QStringLiteral("id")).toInteger();
    // Half a contact says nothing about the other half.
    if (!isWhole(there)) {
        if (!before) { return std::nullopt; }
        return out;
    }
    Values last = before ? before->wavelog : Values();
    Values agreed = before ? before->ours : Values();
    if (before && !ours.tried.isEmpty()) {
        // It was sent and the answer was lost. Where Wavelog has what was sent,
        // that was us.
        ServiceQueue::Contact asked;
        asked.tried = ours.tried;
        const Values sent = WavelogLinks::triedIn(asked).sent;
        const Values changed = WavelogFields::differences(last, there);
        for (auto it = changed.cbegin(); it != changed.cend(); ++it) {
            if (sent.isEmpty() || !reports(reported, it.key()) || !WavelogFields::same(it.key(), sent.value(it.key()), it.value())) {
                continue;
            }
            put(last, it.key(), it.value());
            agreed.remove(it.key());
        }
    }
    if (before && ours.deleted) {
        // Deleted while the operator was asked about it, so knowing of that.
        for (auto it = before->asked.begin(); it != before->asked.end(); ++it) {
            if (WavelogFields::same(it.key(), it.value()[1].toString(), there.value(it.key()))) {
                put(last, it.key(), there.value(it.key()));
                agreed.remove(it.key());
            }
        }
    }
    QStringList fields = here.keys() + there.keys() + last.keys() + agreed.keys();
    fields.sort();
    fields.removeDuplicates();
    struct One {
        QString field, now, agreed;
        FieldDecision decision;
    };
    QVector<One> all;
    QStringList taken;
    for (const QString& field : std::as_const(fields)) {
        const QString was = last.value(field);
        const QString now = reports(reported, field) ? there.value(field) : was;
        const QString settled = agreed.contains(field) ? agreed.value(field) : was;
        FieldDecision decision = decide(field, here.value(field), now, was, settled);
        // Two that were never compared, or one that was entered there again: a
        // moment is no difference, and what is missing there is not taken away.
        if ((!before || (isMoved && decision == FieldDecision::Take)) && isAlike(field, here.value(field), now)) {
            decision = FieldDecision::Nothing;
        }
        if (isMoved && decision == FieldDecision::Take && (now.isEmpty() || isWavelogsOwn(field, there))) {
            decision = FieldDecision::Nothing;
        }
        if (!before && ((decision == FieldDecision::Take && (!bringIn || isWavelogsOwn(field, there)))
                        || (decision == FieldDecision::Send && !send))) {
            decision = FieldDecision::Nothing;
        }
        if (decision == FieldDecision::Ask && picks.contains(field.toUpper())) {
            decision = picks.value(field.toUpper()).toString() == u"theirs" ? FieldDecision::Take : FieldDecision::Send;
        }
        if (ours.deleted) {
            // It comes back with everything that was corrected there, and with
            // what was changed here before.
            decision = !WavelogFields::same(field, now, was) ? FieldDecision::Take : decision;
        }
        if (decision == FieldDecision::Take) { taken.append(field); }
        all.append({field, now, settled, decision});
    }
    if (!taken.isEmpty()) {
        out.change = {uid, ours.deleted ? LogAction::Restore : LogAction::Edit, ours.rev, adifOf(taken, reported)};
        out.kind = ours.deleted ? Prepared::Back : before ? Prepared::Corrected : Prepared::Filled;
        out.adif = LogbookStore::recordFrom(with(record, out.change.fields));
        out.deleted = false;
    }
    // Wavelog takes both times or none, so neither goes while one is asked about.
    const auto isTime = [](const QString& field) { return field == kTimeOn || field == kTimeOff; };
    const bool holdsTimes = std::any_of(all.cbegin(), all.cend(), [&isTime](const One& one) {
        return isTime(one.field) && one.decision == FieldDecision::Ask;
    });
    const Values after = WavelogFields::ofRecord(out.adif);
    out.link.wavelog.clear();
    out.link.ours.clear();
    out.link.asked = {};
    for (const One& one : std::as_const(all)) {
        const QString mine = after.value(one.field);
        if (one.decision == FieldDecision::Ask) {
            put(out.link.wavelog, one.field, last.value(one.field));
            if (!WavelogFields::same(one.field, one.agreed, last.value(one.field))) { out.link.ours.insert(one.field, one.agreed); }
            out.link.asked.insert(one.field, QJsonArray{mine, one.now});
            continue;
        }
        put(out.link.wavelog, one.field, one.now);
        if (one.decision == FieldDecision::Send) {
            if (!picks.contains(one.field.toUpper()) && !WavelogFields::same(one.field, one.agreed, one.now)) {
                out.link.ours.insert(one.field, one.agreed);
            }
            if (!out.deleted && !(holdsTimes && isTime(one.field))) { out.toSend.insert(one.field, mine); }
        } else if (!WavelogFields::same(one.field, mine, one.now)) {
            out.link.ours.insert(one.field, mine);
        }
    }
    out.whole = there;
    for (auto it = out.toSend.cbegin(); it != out.toSend.cend(); ++it) { put(out.whole, it.key(), it.value()); }
    // An end that Wavelog only made from the start goes along with it.
    if (out.toSend.contains(kTimeOn) && !out.toSend.contains(kTimeOff) && isWavelogsOwn(kTimeOff, there)) { out.whole.remove(kTimeOff); }
    const bool asks = !out.link.asked.isEmpty();
    const bool isOpen = asks || (before && !before->asked.isEmpty()) ? questionOf(uid).has_value() : false;
    out.ask = asks && (!before || before->asked != out.link.asked || !isOpen);
    out.settled = !asks && isOpen;
    const bool isWaiting = ours.row > 0 && ours.action == u"change";
    out.isNews = !before || before->number != out.link.number || !taken.isEmpty() || out.ask || out.settled || before->asked != out.link.asked
        || !WavelogFields::differences(before->wavelog, out.link.wavelog).isEmpty()
        || !WavelogFields::differences(before->ours, out.link.ours).isEmpty() || before->ours.keys() != out.link.ours.keys()
        || (!out.deleted && (out.toSend.isEmpty() ? ours.row > 0 : !isWaiting));
    return out;
}

std::optional<QString> WavelogReceive::locationOf(int station, const QMap<int, QJsonObject>& stations)
{
    if (station <= 0) { return QStringLiteral(""); }
    const std::optional<QJsonObject> known = m_links.state();
    if (!known) { return std::nullopt; }
    QJsonObject map = known->value(kStations).toObject();
    QStringList found;
    const QString own = text(uidOf(QStringLiteral("station"), station));
    bool isHere = false;
    for (const QJsonObject& location : m_store.locations()) {
        const QString id = location.value(QStringLiteral("id")).toString();
        isHere = isHere || id == own;
        if (map.value(id).toInt() == station) { found.append(id); }
    }
    if (!m_store.error().isEmpty()) { return std::nullopt; }
    // With two of ours for one of theirs nobody can say which it was.
    if (!found.isEmpty()) { return found.size() == 1 ? found.first() : QStringLiteral(""); }
    // It was made for this one, and the operator has sent it elsewhere since.
    if (isHere) { return own; }
    if (!stations.contains(station)) { return QStringLiteral(""); }
    const QJsonObject theirs = stations.value(station);
    const auto word = [&theirs](const char* name) { return WavelogFields::plainLine(theirs.value(QLatin1StringView(name)).toString()); };
    const QString name = word("name");
    QJsonObject ours{{QStringLiteral("id"), own}, {QStringLiteral("callsign"), word("callsign")},
                     {QStringLiteral("name"), name.isEmpty() ? QStringLiteral("Wavelog %1").arg(station) : name},
                     {QStringLiteral("grid"), ContactFields::normalized(QStringLiteral("GRIDSQUARE"), word("gridsquare"))},
                     {QStringLiteral("park"), word("pota")}, {QStringLiteral("summit"), word("sota")}};
    if (const QJsonValue watts = theirs.value(QStringLiteral("power")); watts.isDouble()) { ours.insert(QStringLiteral("watts"), watts); }
    map.insert(own, station);
    if (!m_store.saveLocation(ours) || !m_links.remember({{kStations, map}})) { return std::nullopt; }
    return own;
}

// The identity is the same each time, so one that was half taken in is not added
// twice. Wavelog may have used the number before, for a contact that is in this
// log still. Then the callsign and the time are part of it.
std::optional<WavelogReceive::Prepared> WavelogReceive::newContact(qint64 number, const QJsonObject& reported,
                                                                   const QMap<int, QJsonObject>& stations, bool bringBack)
{
    const Values there = WavelogFields::ofWavelog(reported);
    const auto known = m_queue.rows(QStringLiteral("SELECT l.uid,coalesce(json_extract(l.was,'$.call'),json_extract(l.was,'$.wavelog.call')),"
                                                   "coalesce(json_extract(l.was,'$.at'),json_extract(l.was,'$.wavelog.time_on')) "
                                                   "FROM wavelog_links l JOIN contacts c ON c.uid=l.uid "
                                                   "WHERE l.destination=? AND l.contact_number=? AND l.reported=''"),
                                    {m_setup.place, number});
    if (!known) { return std::nullopt; }
    QVector<QUuid> names;
    // The one that was left out under this number, if it is still that one there.
    QUuid before;
    if (bringBack && !known->isEmpty()) {
        const QVariantList& row = known->first();
        const Values was{{kCall, row.at(1).toString()}, {kTimeOn, row.at(2).toString()}};
        if (!was.value(kCall).isEmpty() && !WavelogCompare::isAnother(was, there)) { before = QUuid(row.at(0).toString()); }
    }
    if (!before.isNull()) { names.append(before); }
    names << uidOf(QStringLiteral("contact"), number)
          << uidOf(QStringLiteral("contact/") + there.value(kCall) + u'/' + there.value(kTimeOn), number);
    Link link;
    link.number = number;
    link.wavelog = there;
    for (const QUuid& uid : std::as_const(names)) {
        const auto ours = oursOf(uid);
        const auto linked = m_links.linkOf(uid);
        if (!ours || !linked) { return std::nullopt; }
        if (!*ours) {
            const std::optional<QString> location = locationOf(reported.value(QStringLiteral("station_id")).toInt(), stations);
            if (!location) { return std::nullopt; }
            Prepared out;
            out.uid = uid;
            out.kind = Prepared::Added;
            out.isNews = true;
            out.call = callOf(reported);
            out.change = {uid, LogAction::Add, 0, WavelogCompare::adifOf(reported)};
            if (!location->isEmpty()) { out.change.fields.insert(kLocation, *location); }
            out.adif = LogbookStore::recordFrom(out.change.fields);
            link.ours = WavelogFields::differences(link.wavelog, WavelogFields::ofRecord(out.adif));
            out.link = link;
            return out;
        }
        if (*linked && !(*linked)->gone) { continue; } // It is another contact of Wavelog's.
        const Values here = WavelogFields::ofRecord((*ours)->adif);
        const bool isSame = uid == before || WavelogCompare::compareLogs({here}, {there}).onlyWavelog.isEmpty();
        if (!isSame) { continue; }
        if (!(*ours)->deleted) { return prepare(uid, **ours, reported, {}); } // Added, and then this was interrupted.
        Prepared out;
        out.uid = uid;
        out.isNews = true;
        out.call = callOf(reported);
        out.adif = (*ours)->adif;
        if (bringBack) {
            out.kind = Prepared::Again;
            out.change = {uid, LogAction::Restore, (*ours)->rev, WavelogCompare::adifOf(reported)};
            out.adif = LogbookStore::recordFrom(with(LogbookStore::fieldsIn(out.adif), out.change.fields));
        } else {
            out.isLeftOut = true; // Undone before its number was noted.
            out.deleted = true;
        }
        link.ours = WavelogFields::differences(link.wavelog, WavelogFields::ofRecord(out.adif));
        out.link = link;
        return out;
    }
    return Prepared(); // Nobody can say which one it is.
}

bool WavelogReceive::isStranger(const Link& link, const Ours& ours, const Values& there)
{
    if (!WavelogCompare::isAnother(link.wavelog, there)) { return false; }
    // Unless that is how we have it, or sent it and got no answer.
    const auto isIt = [&there](const Values& one) {
        return WavelogFields::same(kCall, one.value(kCall), there.value(kCall))
            && WavelogFields::same(kTimeOn, one.value(kTimeOn), there.value(kTimeOn));
    };
    ServiceQueue::Contact asked;
    asked.tried = ours.tried;
    return !isIt(WavelogFields::ofRecord(ours.adif)) && !isIt(WavelogLinks::triedIn(asked).sent);
}

// Which contact of ours is this one of Wavelog's that has no link?
std::optional<WavelogReceive::Match> WavelogReceive::matchOf(const WavelogRun& run, qint64 number)
{
    const Values there = WavelogFields::ofWavelog(run.contacts.value(number));
    if (!WavelogCompare::isWhole(there)) { return Match{Kin::Unsure, {}, 0}; }
    const auto alike = [&there](const Values& other) {
        return WavelogCompare::compareLogs({other}, {there}).onlyWavelog.isEmpty();
    };
    // Sent, and the answer was lost. The sending finds out about that one.
    if (std::any_of(run.tried.cbegin(), run.tried.cend(), alike)) { return Match{Kin::Leave, {}, 0}; }
    const QString call = there.value(kCall);
    const QDateTime at = timeIn(there.value(kTimeOn));
    const auto rows = m_queue.rows(QStringLiteral(
        "SELECT c.uid,c.adif,coalesce(l.contact_number,0) FROM contacts c LEFT JOIN wavelog_links l "
        "ON l.destination=? AND l.uid=c.uid AND l.reported<>'' WHERE c.callsign=? AND c.utc BETWEEN ? AND ? AND c.deleted_at IS NULL"),
        {m_setup.place, call, at.toSecsSinceEpoch() - kNearSec, at.toSecsSinceEpoch() + kNearSec});
    if (!rows) { return std::nullopt; }
    // One that is linked counts too, unless Wavelog has it where it was.
    QVector<Match> who;
    QVector<Values> ours;
    for (const QVariantList& row : *rows) {
        const qint64 from = row.at(2).toLongLong();
        if (from == number || (from > 0 && run.contacts.contains(from) && !run.others.contains(from))) { continue; }
        // Only a whole reading can say that the old number is gone.
        const bool isKnown = from <= 0 || run.whole || run.others.contains(from);
        who.append({isKnown ? Kin::Pair : Kin::Leave, QUuid(row.at(0).toString()), from});
        ours.append(WavelogFields::ofRecord(row.at(1).toByteArray()));
    }
    // What was left alone there can be meant as well. A short look has not read it.
    QVector<Values> left;
    QVector<qint64> leftNumbers;
    for (const qint64 other : run.leftOut.value(call)) {
        const QDateTime then = timeIn(run.unused.value(other).at);
        if (other == number || run.others.contains(other) || std::abs(then.secsTo(at)) > 2 * kNearSec) { continue; }
        const auto was = m_queue.rows(QStringLiteral("SELECT was FROM wavelog_links WHERE destination=? AND contact_number=? AND reported=''"),
                                      {m_setup.place, other});
        if (!was) { return std::nullopt; }
        if (was->isEmpty()) { continue; }
        Values values;
        const QJsonObject json = QJsonDocument::fromJson(was->first().first().toString().toUtf8()).object()
                                     .value(QStringLiteral("wavelog")).toObject();
        for (auto it = json.begin(); it != json.end(); ++it) { values.insert(it.key(), it.value().toString()); }
        values.insert(kCall, call);
        values.insert(kTimeOn, run.unused.value(other).at);
        left.append(values);
        leftNumbers.append(other);
    }
    if (!ours.isEmpty()) {
        QVector<Values> theirs{there};
        for (const qint64 other : run.unlinked.value(call)) {
            const QJsonObject& contact = run.contacts.value(other);
            const QDateTime then = timeIn(contact.value(QStringLiteral("qso_date")).toString());
            if (other != number && then.isValid() && std::abs(then.secsTo(at)) <= 2 * kNearSec) {
                theirs.append(WavelogFields::ofWavelog(contact));
            }
        }
        if (!run.whole) { theirs += left; }
        const WavelogCompare::FirstLook found = WavelogCompare::compareLogs(ours, theirs);
        for (const auto* list : {&found.same, &found.different}) {
            for (const WavelogCompare::FirstLook::Pair& pair : *list) {
                if (pair.theirs == 0) { return who.at(pair.ours); }
            }
        }
        if (!found.onlyWavelog.contains(0)) { return Match{Kin::Unsure, {}, 0}; }
    }
    // One that was left out may have come back under another number.
    for (qsizetype i = 0; i < left.size(); ++i) {
        const qint64 other = leftNumbers.at(i);
        if (run.contacts.contains(other) || !alike(left.at(i))) { continue; }
        return Match{run.whole ? Kin::LeftOut : Kin::Leave, {}, other};
    }
    return Match{Kin::New, {}, 0};
}

std::optional<WavelogReceive::Prepared> WavelogReceive::prepareNumber(const WavelogRun& run, qint64 number, Match& match)
{
    const QJsonObject reported = run.contacts.value(number);
    std::optional<Link> link;
    match = {Kin::Pair, run.others.contains(number) ? QUuid() : run.linked.value(number), 0};
    if (match.uid.isNull()) {
        const std::optional<Match> found = matchOf(run, number);
        if (!found) { return std::nullopt; }
        match = *found;
        if (match.kin != Kin::Pair) { return Prepared(); }
    }
    const auto known = m_links.linkOf(match.uid);
    const auto ours = oursOf(match.uid);
    if (!known || !ours) { return std::nullopt; }
    if (!*ours) { return Prepared(); } // No longer in the log at all.
    if (*known && !(*known)->gone) { link = *known; }
    const Values there = WavelogFields::ofWavelog(reported);
    const bool isMoved = link && link->number != number;
    if (!isMoved && run.linked.contains(number) && !run.others.contains(number)) {
        if (!link) { // Taken out of this log meanwhile.
            match.kin = Kin::Leave;
            return Prepared();
        }
        if (isStranger(*link, **ours, there)) {
            match.kin = Kin::Another;
            return Prepared();
        }
    }
    std::optional<Prepared> out = prepare(match.uid, **ours, reported, link, true, true, {}, isMoved);
    if (!out) { return Prepared(); }
    if (link && !isMoved && WavelogCompare::isWhole(there)) {
        const Values here = WavelogFields::ofRecord((*ours)->adif);
        for (const QString& field : {kCall, kTimeOn}) {
            const QString now = there.value(field);
            out->isStrange = out->isStrange || (!WavelogFields::same(field, link->wavelog.value(field), now)
                                                && !WavelogFields::same(field, here.value(field), now));
        }
    }
    return out;
}

// Nobody adds to what the operator has taken back.
bool WavelogReceive::wasUndone()
{
    const auto rows = m_queue.rows(QStringLiteral("SELECT 1 FROM changes WHERE undoes=? LIMIT 1"), {text(m_setup.group)});
    return rows && !rows->isEmpty();
}

bool WavelogReceive::commitChanges(QVector<Prepared>& all, int kind, const QString& title)
{
    using Status = ApplyResult::Status;
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = m_setup.group;
    set.source = LogSource::Wavelog;
    set.device = m_setup.device.name;
    set.deviceId = m_setup.device.id;
    set.title = !title.isEmpty()         ? title
        : kind == Prepared::Added        ? QStringLiteral("Added in Wavelog")
        : kind == Prepared::Filled       ? QString::fromLatin1(LogbookStore::kFilledFromWavelog)
        : kind == Prepared::Again        ? QString::fromLatin1(LogbookStore::kBroughtFromWavelog)
        : kind == Prepared::Back         ? QStringLiteral("Came back, because it was corrected in Wavelog after it was deleted here")
                                         : QStringLiteral("Corrected in Wavelog");
    for (const Prepared& one : std::as_const(all)) {
        if (one.kind == kind) { set.changes.append(one.change); }
    }
    if (set.changes.isEmpty()) { return true; }
    if (const QString reason = m_setup.backups ? m_setup.backups->beforeChange(m_store, set, m_setup.now) : QString(); !reason.isEmpty()) {
        m_stopped = QString::fromLatin1(kNoBackup).arg(reason);
        return false;
    }
    const auto stops = [this](const ApplyResult& result) {
        if (result.status == Status::Refused && result.blocking.isEmpty()) { m_stopped = result.reason; }
        return result.status == Status::Failed || !m_stopped.isEmpty();
    };
    const ApplyResult whole = m_store.apply(set);
    if (stops(whole)) { return false; }
    if (whole.status != Status::Refused) { return true; }
    // One that the log will not take does not hold up the others.
    const QVector<ContactChange> changes = std::exchange(set.changes, {});
    for (const ContactChange& change : changes) {
        set.opId = QUuid::createUuid();
        set.changes = {change};
        const ApplyResult result = m_store.apply(set);
        if (stops(result)) { return false; }
        if (result.status != Status::Refused) { continue; }
        // The reason can name the station. The Wavelog page shows it.
        qCWarning(lcLogbook) << "A contact from Wavelog was not taken in:" << LogbookStore::nameOf(change.action);
        const auto one = std::find_if(all.cbegin(), all.cend(), [&change](const Prepared& other) { return other.uid == change.uid; });
        m_notTaken.append({one->call, WavelogFields::ofRecord(one->adif).value(kTimeOn), result.reason});
        all.removeIf([&change](const Prepared& one) { return one.uid == change.uid; });
    }
    return true;
}

// First the contacts, then the questions, then what is known of Wavelog. When
// this is interrupted, what is done already is found to be the same next time.
bool WavelogReceive::commit(QVector<Prepared>& all, const QString& title)
{
    m_notTaken.clear();
    for (const int kind : {Prepared::Added, Prepared::Again, Prepared::Filled, Prepared::Corrected, Prepared::Back}) {
        if (!commitChanges(all, kind, title)) { return false; }
    }
    for (const Prepared& one : std::as_const(all)) {
        if (!one.ask && !one.settled) { continue; }
        const std::optional<LogQuestion> open = questionOf(one.uid);
        if (one.settled) {
            if (open && !close(*open, QString::fromLatin1(kSettled))) { return false; }
            continue;
        }
        QJsonArray lines;
        for (auto it = one.link.asked.begin(); it != one.link.asked.end(); ++it) {
            lines.append(QJsonObject{{"field", it.key().toUpper()}, {"ours", shown(it.value()[0].toString())},
                                     {"theirs", shown(it.value()[1].toString())}});
        }
        const QByteArray state = QCryptographicHash::hash(QJsonDocument(one.link.asked).toJson(QJsonDocument::Compact),
                                                          QCryptographicHash::Sha256).toHex().left(16);
        const Values here = WavelogFields::ofRecord(one.adif);
        LogQuestion question;
        question.id = open ? open->id : QUuid::createUuid();
        question.kind = QuestionKind::BothChanged;
        question.contacts = {one.uid};
        question.askedAt = open ? open->askedAt : m_setup.now;
        question.details = {{"account", account()}, {"call", one.call}, {"at", here.value(kTimeOn)},
                            {"lines", lines}, {"state", QString::fromLatin1(state)}};
        if (!m_store.saveQuestion(question)) { return false; }
    }
    return m_queue.write([&] {
        return std::all_of(all.cbegin(), all.cend(), [this](const Prepared& one) {
            if (!m_links.put(one.uid, one.link, one.isLeftOut)) { return false; }
            if (one.deleted) { return true; } // Its deletion waits as it is.
            const QVariantList key{m_queue.m_service, m_queue.m_destination, text(one.uid)};
            // What Wavelog refused before stays refused until it is changed, but
            // for one that it has under another number now.
            return one.toSend.isEmpty()
                ? m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE service=? AND destination=? AND uid=?"), key)
                : m_queue.run(QStringLiteral("INSERT INTO service_queue(service,destination,uid,action) VALUES(?,?,?,'change') "
                                             "ON CONFLICT(service,destination,uid) DO UPDATE SET tried=NULL,"
                                             "last_refusal=CASE WHEN action='change' AND NOT ? THEN last_refusal END,action='change'"),
                              key + QVariantList{one.isMoved});
        });
    });
}

bool WavelogReceive::startPlan(WavelogRun& run)
{
    if (!run.after) {
        const auto known = m_links.state();
        // Of this server only: what another one did not answer says nothing here.
        const QString server = m_setup.place.left(m_setup.place.lastIndexOf(QStringLiteral("v2#")));
        const auto tried = m_queue.rows(QStringLiteral("SELECT tried FROM service_queue q WHERE service=? AND tried IS NOT NULL "
                                                       "AND substr(destination,1,length(?))=? AND NOT EXISTS("
                                                       "SELECT 1 FROM wavelog_links l WHERE l.destination=? AND l.uid=q.uid AND l.reported<>'')"),
                                        {m_queue.m_service, server, server, m_setup.place});
        if (!known || !tried) { return false; }
        run.floor = known->value(QStringLiteral("floor")).toInteger();
        run.bringIn = known->value(QStringLiteral("bringIn")).toBool(true);
        for (const QVariantList& row : *tried) {
            ServiceQueue::Contact contact;
            contact.tried = row.first().toString().toUtf8();
            const Values sent = WavelogLinks::triedIn(contact).sent;
            if (!sent.isEmpty()) { run.tried.append(sent); }
        }
        run.after = std::numeric_limits<qint64>::min();
    }
    const auto links = m_queue.rows(QStringLiteral(
        "SELECT contact_number,uid,reported='',coalesce(json_extract(was,'$.call'),json_extract(was,'$.wavelog.call')),"
        "coalesce(json_extract(was,'$.at'),json_extract(was,'$.wavelog.time_on')),coalesce(json_extract(was,'$.left'),0),"
        "coalesce(json_extract(was,'$.unsure'),0) FROM wavelog_links WHERE destination=? AND contact_number>? "
        "ORDER BY contact_number LIMIT ?"), {m_setup.place, *run.after, kRows});
    if (!links) { return false; }
    for (const QVariantList& row : *links) {
        const qint64 number = row.at(0).toLongLong();
        run.after = number;
        if (!row.at(2).toBool()) {
            const QUuid uid(row.at(1).toString());
            run.linked.insert(number, uid);
            run.links.append({number, uid});
        } else if (number > 0) {
            const WavelogRun::Unused one{row.at(3).toString(), row.at(4).toString(), row.at(5).toBool(), row.at(6).toBool()};
            run.unused.insert(number, one);
            if (one.left) { run.leftOut[one.call].append(number); }
        }
    }
    if (links->size() == kRows) { return true; }
    run.numbers = run.contacts.keys();
    run.phase = WavelogRun::Phase::Index;
    return true;
}

void WavelogReceive::noteCorrection(WavelogRun& run, const Prepared& one)
{
    if (one.kind != Prepared::Corrected && one.kind != Prepared::Filled && one.kind != Prepared::Back) { return; }
    run.corrections.append(one.uid);
    QCryptographicHash hash(QCryptographicHash::Sha256);
    hash.addData(one.uid.toByteArray());
    for (auto it = one.change.fields.cbegin(); it != one.change.fields.cend(); ++it) {
        hash.addData(it.key().toUtf8() + '=' + it.value().toUtf8() + '\n');
    }
    run.becomes += hash.result();
}

// Nothing is done with so many until the operator says so, about just these.
void WavelogReceive::holdMany(WavelogRun& run)
{
    if (run.refilled || run.corrections.size() < kManyMissing) { return; }
    run.state = QString::fromLatin1(QCryptographicHash::hash(run.becomes, QCryptographicHash::Sha256).toHex().left(16));
    if (run.state == run.allowed) { return; }
    run.manyCorrected = true;
    run.todo.clear();
    run.missing.clear();
    run.moved.clear();
    run.unknownStations.clear();
    run.touched = 0;
}

// Those whose number has a link: what was corrected, and which numbers stand for
// another contact now.
bool WavelogReceive::planLinks(WavelogRun& run)
{
    const qsizetype end = std::min<qsizetype>(run.at + kBatch, run.links.size());
    for (; run.at < end; ++run.at) {
        const auto& [number, uid] = run.links.at(run.at);
        if (!run.contacts.contains(number)) { continue; }
        Match match;
        const std::optional<Prepared> one = prepareNumber(run, number, match);
        if (!one) { return false; }
        if (match.kin == Kin::Another) {
            run.others.insert(number);
            run.loose.append(number);
            run.unlinked[callOf(run.contacts.value(number))].append(number);
            run.strange.append(uid);
            continue;
        }
        if (one->isStrange) { run.strange.append(uid); }
        if (one->isNews) {
            run.todo.append(number);
            run.touched += one->kind != Prepared::Nothing ? 1 : 0;
            noteCorrection(run, *one);
        }
    }
    if (run.at < run.links.size()) { return true; }
    run.at = 0;
    run.phase = WavelogRun::Phase::Loose;
    if (run.strange.size() >= kManyMissing) {
        run.refilled = true;
        run.todo.clear();
        run.touched = 0;
        run.phase = WavelogRun::Phase::Planned;
    }
    return true;
}

bool WavelogReceive::planLoose(WavelogRun& run)
{
    const qsizetype end = std::min<qsizetype>(run.at + kBatch, run.loose.size());
    for (; run.at < end; ++run.at) {
        const qint64 number = run.loose.at(run.at);
        const Values there = WavelogFields::ofWavelog(run.contacts.value(number));
        const QString call = there.value(kCall);
        const QString at = there.value(kTimeOn);
        if (const auto known = run.unused.constFind(number); known != run.unused.cend() && !run.others.contains(number)) {
            // It stays out for as long as it is the contact it was.
            if (known->call.isEmpty() || !WavelogCompare::isAnother({{kCall, known->call}, {kTimeOn, known->at}}, there)) {
                run.unsure += known->unsure ? 1 : 0;
                if (WavelogCompare::isWhole(there) && !known->call.isEmpty() && (call != known->call || at != known->at)) {
                    run.changed.append({number, number, call, at});
                }
                continue;
            }
        }
        Match match;
        const std::optional<Prepared> one = prepareNumber(run, number, match);
        if (!one) { return false; }
        if (match.kin == Kin::New && number <= run.floor && !run.bringIn) {
            ++run.unsure; // It was there when the operator wanted none of them.
        } else if (match.kin == Kin::New) {
            run.todo.append(number);
            ++run.touched;
            const int station = run.contacts.value(number).value(QStringLiteral("station_id")).toInt();
            if (!run.unknownStations.contains(station)) {
                const auto location = locationOf(station, {});
                if (!location) { return false; }
                if (location->isEmpty() && station > 0) { run.unknownStations.insert(station); }
            }
        } else if (match.kin == Kin::LeftOut) {
            run.changed.append({match.from, number, call, at});
        } else if (match.kin == Kin::Unsure) {
            ++run.unsure;
        } else if (match.kin == Kin::Pair) {
            if (match.from != 0) {
                run.elsewhere.insert(match.uid);
                if (match.from > 0 && !run.contacts.contains(match.from)) { run.moved.append(match.from); }
            }
            if (one->isNews) {
                run.todo.append(number);
                run.touched += one->kind != Prepared::Nothing ? 1 : 0;
                noteCorrection(run, *one);
            }
        }
    }
    if (run.at < run.loose.size()) { return true; }
    run.at = 0;
    run.phase = run.whole ? WavelogRun::Phase::Missing : WavelogRun::Phase::Planned;
    return true;
}

// Everything we know to be there, against what there is.
bool WavelogReceive::planMissing(WavelogRun& run)
{
    if (run.at == 0) {
        for (const LogQuestion& one : m_store.openQuestions(QuestionKind::GoneFromWavelog)) {
            if (one.details.value(QStringLiteral("account")).toString() == account() && !one.details.value(kRefilled).toBool()) {
                run.asked += QSet<QUuid>(one.contacts.cbegin(), one.contacts.cend());
            }
        }
        if (!m_store.error().isEmpty()) { return false; }
    }
    const qsizetype end = std::min<qsizetype>(run.at + kBatch, run.links.size());
    for (; run.at < end; ++run.at) {
        const auto& [number, uid] = run.links.at(run.at);
        const bool isAnother = number <= 0 || run.others.contains(number);
        if ((run.contacts.contains(number) && !isAnother) || run.elsewhere.contains(uid)) { continue; }
        const auto ours = oursOf(uid);
        const auto link = m_links.linkOf(uid);
        if (!ours || !link) { return false; }
        if (!*ours || !*link || (*link)->gone) { continue; }
        if ((*ours)->deleted) {
            // One whose deletion still waits is looked at when that is sent.
            if ((*ours)->row == 0) { run.removed.append(uid); }
            continue;
        }
        run.notThere.insert(uid);
        if (!run.asked.contains(uid)) { run.missing.append({uid, number, (*link)->wavelog, isAnother}); }
    }
    if (run.at < run.links.size()) { return true; }
    run.at = 0;
    run.phase = WavelogRun::Phase::Planned;
    return true;
}

bool WavelogReceive::plan(WavelogRun& run)
{
    using Phase = WavelogRun::Phase;
    if (run.stopped || run.phase == Phase::Planned) { return false; }
    bool ok = true;
    if (run.phase == Phase::Start) {
        ok = startPlan(run);
    } else if (run.phase == Phase::Index) {
        const qsizetype end = std::min<qsizetype>(run.at + kRows, run.numbers.size());
        for (; run.at < end; ++run.at) {
            const qint64 number = run.numbers.at(run.at);
            if (run.linked.contains(number)) { continue; }
            run.loose.append(number);
            run.unlinked[callOf(run.contacts.value(number))].append(number);
        }
        if (run.at == run.numbers.size()) {
            run.at = 0;
            run.phase = Phase::Links;
        }
    } else if (run.phase == Phase::Links) {
        ok = planLinks(run);
    } else if (run.phase == Phase::Loose) {
        ok = planLoose(run);
    } else if (run.phase == Phase::Missing) {
        ok = planMissing(run);
    }
    if (ok && run.phase == Phase::Planned) { holdMany(run); }
    run.failed = !ok;
    return ok && run.phase != Phase::Planned;
}

bool WavelogReceive::apply(WavelogRun& run)
{
    using Phase = WavelogRun::Phase;
    if (run.stopped || run.failed || run.phase == Phase::Done) { return false; }
    m_stopped.clear();
    bool ok = true;
    if (run.phase == Phase::Planned) {
        run.at = 0;
        run.phase = run.refilled || run.manyCorrected ? Phase::Ask : Phase::Apply;
        // Told of all of it at once, so that the copy is from before it.
        const QString reason = m_setup.backups ? m_setup.backups->beforeChange(m_store, m_setup.group, run.touched, m_setup.now) : QString();
        if (!reason.isEmpty()) {
            m_stopped = QStringLiteral("Wavelog has something new for %1 contacts. ").arg(run.touched)
                + QString::fromLatin1(kNoBackup).arg(reason);
            ok = false;
        }
    } else if (run.phase == Phase::Apply) {
        ok = applySome(run);
    } else {
        ok = finish(run);
    }
    run.refused = m_stopped;
    run.failed = !ok && m_stopped.isEmpty();
    return ok && run.phase != Phase::Done;
}

bool WavelogReceive::applySome(WavelogRun& run)
{
    if (run.at >= run.todo.size()) {
        run.at = 0;
        run.phase = WavelogRun::Phase::Stale;
        return true;
    }
    if (wasUndone()) {
        m_stopped = QStringLiteral("This was undone while it was being done, so it stopped.");
        return false;
    }
    QVector<Prepared> batch;
    const qsizetype end = std::min<qsizetype>(run.at + kBatch, run.todo.size());
    for (; run.at < end; ++run.at) {
        const qint64 number = run.todo.at(run.at);
        Match match;
        std::optional<Prepared> one = prepareNumber(run, number, match); // Again: the log may have changed.
        if (one && match.kin == Kin::New) {
            one = newContact(number, run.contacts.value(number), run.stations, false);
            run.unsure += one && !one->isNews ? 1 : 0;
        }
        if (!one) { return false; }
        const bool isTwice = std::any_of(batch.cbegin(), batch.cend(), [&one](const Prepared& other) { return other.uid == one->uid; });
        if (one->isNews && !isTwice) { batch.append(*one); }
    }
    const bool ok = commit(batch);
    run.notTaken += m_notTaken;
    if (!ok) { return false; }
    for (const Prepared& one : std::as_const(batch)) {
        run.added += one.kind == Prepared::Added ? 1 : 0;
        run.corrected += one.kind == Prepared::Corrected || one.kind == Prepared::Filled ? 1 : 0;
        run.broughtBack += one.kind == Prepared::Back ? 1 : 0;
        run.questions += one.ask ? 1 : 0;
    }
    return true;
}

// Who is asked about, up to 64 at a time. What still waits to be sent about one
// has nowhere to go: all of it goes when the answer is to put the contact back.
bool WavelogReceive::collectMissing(WavelogRun& run)
{
    QVector<QUuid> some;
    const qsizetype end = std::min<qsizetype>(run.at + kBatch, run.missing.size());
    for (; run.at < end; ++run.at) {
        const QUuid uid = run.missing.at(run.at).uid;
        const auto ours = oursOf(uid);
        if (!ours) { return false; }
        if (!*ours || (*ours)->deleted) { continue; } // Deleted here meanwhile.
        const Values here = WavelogFields::ofRecord((*ours)->adif);
        some.append(uid);
        run.askingCalls.append(here.value(kCall));
        run.askingTimes.append(here.value(kTimeOn));
        if (const auto open = questionOf(uid); open && !close(*open, QString::fromLatin1(kSettled))) { return false; }
    }
    run.asking += some;
    return m_queue.write([&] {
        return std::all_of(some.cbegin(), some.cend(), [this](const QUuid& uid) {
            return m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE service=? AND destination=? AND uid=? AND action='change'"),
                               {m_queue.m_service, m_queue.m_destination, text(uid)});
        });
    });
}

bool WavelogReceive::askAboutMissing(WavelogRun& run)
{
    const auto ask = [this, &run](const QVector<QUuid>& contacts, QJsonObject details) {
        details.insert(QStringLiteral("account"), account());
        details.insert(QStringLiteral("count"), contacts.size());
        ++run.questions;
        return m_store.saveQuestion({QUuid::createUuid(), QuestionKind::GoneFromWavelog, contacts, details, m_setup.now, {}});
    };
    if (run.asking.size() >= kManyMissing) {
        const QString words = QStringLiteral("%1 contacts are gone from Wavelog at once. Check Wavelog first: they may have been "
                                             "removed by mistake, or this key may no longer see them.").arg(run.asking.size());
        return ask(run.asking, {{"checkFirst", true}, {"words", words},
                                {"calls", QJsonArray::fromStringList(run.askingCalls.mid(0, kSamples))}});
    }
    for (qsizetype i = 0; i < run.asking.size(); ++i) {
        if (!ask({run.asking.at(i)}, {{"call", run.askingCalls.at(i)}, {"at", run.askingTimes.at(i)}})) { return false; }
    }
    return true;
}

// One question, of a kind that every device can show and answer.
bool WavelogReceive::askAboutRefill(WavelogRun& run)
{
    const QVector<LogQuestion> open = m_store.openQuestions(QuestionKind::GoneFromWavelog);
    if (!m_store.error().isEmpty()) { return false; }
    const auto asked = std::find_if(open.cbegin(), open.cend(), [this](const LogQuestion& one) {
        return one.details.value(kRefilled).toBool() && one.details.value(QStringLiteral("account")).toString() == account();
    });
    const bool isAsked = asked != open.cend();
    // What is asked has to be what the operator reads, so it follows Wavelog.
    if (!isAsked || (run.manyCorrected && asked->details.value(kState).toString() != run.state)
        || asked->details.value(kCorrected).toBool() != run.manyCorrected) {
        const QVector<QUuid>& contacts = run.manyCorrected ? run.corrections : run.strange;
        QStringList calls;
        for (const QUuid& uid : contacts.mid(0, kSamples)) {
            const auto ours = oursOf(uid);
            if (!ours) { return false; }
            if (*ours) { calls.append(WavelogFields::ofRecord((*ours)->adif).value(kCall)); }
        }
        const QString words = (run.manyCorrected
            ? QStringLiteral("Wavelog has other details for %1 contacts at once than when both logs last agreed. You may have corrected "
                             "them there, or an older backup of Wavelog was restored. Nothing was changed here or there, and nothing "
                             "is sent until you answer. Keep the contacts to look at both logs again as the first time.")
            : QStringLiteral("Wavelog has another callsign or start time for %1 contacts at once. It may have been "
                             "replaced or filled again. Nothing was changed here or there, and nothing is sent until "
                             "you answer. Keep the contacts to look at both logs again as the first time.")).arg(contacts.size());
        QJsonObject details{{"account", account()}, {"count", contacts.size()}, {"checkFirst", true}, {kRefilled, true},
                            {"words", words}, {"calls", QJsonArray::fromStringList(calls)}};
        if (run.manyCorrected) {
            details.insert(kCorrected, true);
            details.insert(kState, run.state);
        }
        if (!m_store.saveQuestion({isAsked ? asked->id : QUuid::createUuid(), QuestionKind::GoneFromWavelog, contacts, details,
                                   isAsked ? asked->askedAt : m_setup.now, {}})) {
            return false;
        }
        run.questions += isAsked ? 0 : 1;
    }
    const qint64 now = m_setup.now.toSecsSinceEpoch();
    return m_links.remember({{kRefilled, true}, {"lookedAt", now}, {"readAt", now}});
}

// Questions that nobody has to answer any more: those about another account, and
// whether Wavelog was filled again unless it is `refilled`. With `notThere`, also
// those about contacts that Wavelog has again or that are gone here too.
bool WavelogReceive::closeStale(const QSet<QUuid>* notThere, bool refilled)
{
    const bool ok = m_queue.write([&] {
        return m_queue.run(QStringLiteral("UPDATE questions SET answer=?,answered_at=? WHERE answer IS NULL "
                                          "AND kind IN('both-changed','gone-from-wavelog') "
                                          "AND coalesce(json_extract(details,'$.account'),'')<>?"),
                           {QString::fromLatin1(kSettled), m_setup.now.toSecsSinceEpoch(), account()});
    });
    if (!ok) { return false; }
    const QVector<LogQuestion> open = m_store.openQuestions(QuestionKind::GoneFromWavelog);
    if (!m_store.error().isEmpty()) { return false; }
    for (const LogQuestion& one : open) {
        const bool isOver = one.details.value(kRefilled).toBool() ? !refilled
            : notThere && std::none_of(one.contacts.cbegin(), one.contacts.cend(),
                                       [&](const QUuid& uid) { return notThere->contains(uid); });
        if (isOver && !close(one, QString::fromLatin1(kSettled))) { return false; }
    }
    return true;
}

bool WavelogReceive::finish(WavelogRun& run)
{
    using Phase = WavelogRun::Phase;
    if (run.phase == Phase::Stale) {
        run.phase = Phase::Ask;
        if (!run.answers.isNull()) {
            const std::optional<LogQuestion> open = m_store.openQuestion(run.answers);
            if (!m_store.error().isEmpty() || (open && !close(*open, kUseWavelog))) { return false; }
        }
        return !run.whole || closeStale(&run.notThere, false);
    }
    if (run.phase == Phase::Ask) {
        if (run.refilled || run.manyCorrected) {
            run.phase = Phase::Done;
            return askAboutRefill(run);
        }
        if (run.at < run.missing.size()) { return collectMissing(run); }
        run.at = 0;
        run.phase = Phase::Removed;
        return askAboutMissing(run);
    }
    if (run.phase == Phase::Removed) {
        const QVector<QUuid> some = run.removed.mid(run.at, kBatch);
        run.at += some.size();
        if (run.at >= run.removed.size()) {
            run.at = 0;
            run.phase = Phase::LeftOut;
        }
        return some.isEmpty() || m_queue.write([&] {
            return std::all_of(some.cbegin(), some.cend(), [this](const QUuid& uid) { return m_links.forget(uid); });
        });
    }
    if (run.at < run.changed.size()) {
        const QVector<WavelogRun::Changed> some = run.changed.mid(run.at, kBatch);
        run.at += some.size();
        return m_queue.write([&] {
            for (const WavelogRun::Changed& one : some) {
                if ((one.from != one.to && !m_links.freeNumber(one.to, {}))
                    || !m_queue.run(QStringLiteral("UPDATE wavelog_links SET contact_number=?,was=json_set(was,'$.call',?,'$.at',?) "
                                                   "WHERE destination=? AND contact_number=? AND reported=''"),
                                    {one.to, one.call, one.at, m_setup.place, one.from})) { return false; }
            }
            return true;
        });
    }
    run.phase = Phase::Done;
    const auto known = m_links.state();
    if (!known) { return false; }
    const qint64 now = m_setup.now.toSecsSinceEpoch();
    const qint64 last = run.contacts.isEmpty() ? 0 : run.contacts.lastKey();
    QJsonObject news{{"lookedAt", now}, {"seen", std::max(known->value(QStringLiteral("seen")).toInteger(), last)}};
    if (run.whole) {
        news.insert(QStringLiteral("readAt"), now);
        news.insert(QStringLiteral("left"), run.unsure + run.notTaken.size());
        news.insert(kRefilled, false);
    }
    return m_links.remember(news);
}

std::optional<WavelogReceive::Settled> WavelogReceive::settle(const ServiceQueue::Contact& contact, const QJsonObject& reported)
{
    const auto ours = oursOf(contact.uid);
    const auto known = m_links.linkOf(contact.uid);
    if (!ours || !known) { return std::nullopt; }
    Settled out;
    out.contact = contact;
    std::optional<Link> link = *known;
    if (link && link->gone) { link.reset(); }
    const Values there = WavelogFields::ofWavelog(reported);
    if (!*ours) {
        out.refused = QStringLiteral("This contact is no longer in the log.");
        return out;
    }
    if (link && isStranger(*link, **ours, there)) {
        out.isAnother = true;
        return out;
    }
    if (!link && (*ours)->deleted) {
        // One that Wavelog had already, maybe, or that was only taken out of
        // this log. It is not ours to delete there, and does not come back.
        out.isLeftOut = true;
        Link left;
        left.number = reported.value(QStringLiteral("id")).toInteger();
        left.wavelog = there;
        left.ours = WavelogFields::differences(there, WavelogFields::ofRecord((*ours)->adif));
        const bool isKnown = *known && (*known)->number == left.number;
        const bool ok = m_queue.write([&] {
            return (isKnown || m_links.put(contact.uid, left, true))
                && m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE id=?"), {contact.row});
        });
        return ok ? std::optional<Settled>(out) : std::nullopt;
    }
    out.callBefore = link ? link->wavelog.value(QStringLiteral("call")) : QString();
    std::optional<Prepared> one = prepare(contact.uid, **ours, reported, link);
    if (!one || !WavelogCompare::isWhole(WavelogFields::ofWavelog(reported))) {
        out.refused = QStringLiteral("Wavelog did not say enough about this contact, so nothing was sent.");
        return out;
    }
    if (one->isNews) {
        QVector<Prepared> batch{*one};
        if (!commit(batch) && m_stopped.isEmpty()) { return std::nullopt; }
        if (batch.isEmpty() || !m_stopped.isEmpty()) {
            out.refused = m_stopped.isEmpty() ? m_notTaken.value(0).reason : m_stopped;
            return out;
        }
    }
    const auto after = oursOf(contact.uid);
    if (!after || !m_queue.write([&] { return m_queue.noteSuccess(m_setup.now); })) { return std::nullopt; }
    if (*after) {
        const Ours& now = **after;
        out.contact.adif = now.adif;
        out.contact.rev = now.rev;
        out.contact.deleted = now.deleted;
        out.contact.row = now.row;
        out.contact.tried = now.tried;
        out.contact.action = now.action;
    }
    out.toSend = one->toSend;
    out.whole = one->whole;
    return out;
}

bool WavelogReceive::noteCountry(const QUuid& uid, const QString& before, const QString& after)
{
    const auto countryOf = [](const QString& call) {
        LogEntry entry;
        entry.call = call;
        return ContactFields::derive(entry).country;
    };
    const QString old = before.isEmpty() ? QString() : countryOf(before);
    if (old.isEmpty() || old == countryOf(after)) { return true; }
    ChangeSet note;
    note.opId = m_setup.group;
    note.source = LogSource::Wavelog;
    note.title = QStringLiteral("Wavelog has the new callsign and still shows the old country, %1").arg(old);
    note.changes.append({uid, LogAction::Edit, 0, {}});
    return m_store.note(note).status != ApplyResult::Status::Failed;
}

bool WavelogReceive::noteNotKept(const QUuid& uid, const Values& sent, const QJsonObject& reported)
{
    const Values there = WavelogFields::ofWavelog(reported);
    QStringList fields;
    for (auto it = sent.cbegin(); it != sent.cend(); ++it) {
        if (WavelogCompare::reports(reported, it.key()) && !WavelogFields::same(it.key(), it.value(), there.value(it.key()))) {
            fields.append(it.key().toUpper());
        }
    }
    if (fields.isEmpty()) { return true; }
    ChangeSet note;
    note.opId = QUuid::createUuid();
    note.source = LogSource::Wavelog;
    note.title = QStringLiteral("Wavelog did not keep this as it was sent: %1").arg(fields.join(QStringLiteral(", ")));
    note.changes.append({uid, LogAction::Edit, 0, {}});
    return m_store.note(note).status != ApplyResult::Status::Failed;
}

bool WavelogReceive::startLook(WavelogLook& look)
{
    if (look.after == 0) {
        const auto known = m_links.state();
        if (!known) { return false; }
        const bool isRefilled = known->value(kRefilled).toBool();
        look.isNew = !known->value(QStringLiteral("compared")).toBool() || isRefilled;
        look.phase = isRefilled ? 1 : 0; // No number means what it did.
        look.after = isRefilled ? 0 : std::numeric_limits<qint64>::min();
        return true;
    }
    // Until the logs were matched, the only links that count are of those that
    // were deleted here and have to be deleted there. Matching makes the others
    // again, with what the operator chose this time.
    const auto links = m_queue.rows(QStringLiteral("SELECT contact_number,uid FROM wavelog_links l WHERE destination=? AND reported<>'' "
                                                   "AND contact_number>? AND (NOT ? OR EXISTS(SELECT 1 FROM contacts c WHERE c.uid=l.uid "
                                                   "AND c.deleted_at IS NOT NULL)) ORDER BY contact_number LIMIT ?"),
                                    {m_setup.place, look.after, look.isNew, kRows});
    if (!links) { return false; }
    for (const QVariantList& row : *links) {
        look.after = row.at(0).toLongLong();
        look.links.insert(QUuid(row.at(1).toString()), look.after);
        look.contacts.contains(look.after) ? void(look.linkedNumbers.insert(look.after)) : void();
    }
    if (links->size() < kRows) {
        look.after = 0;
        look.phase = 1;
    }
    return true;
}

bool WavelogReceive::look(WavelogLook& look)
{
    const auto fail = [&look] {
        look.failed = true;
        return false;
    };
    if (look.stopped) { return false; }
    const auto placeOf = [&look](const Values& values) -> WavelogLook::Call& {
        const QString call = values.value(kCall);
        auto place = look.places.constFind(call);
        if (place == look.places.cend()) {
            place = look.places.insert(call, look.calls.size());
            look.calls.append(WavelogLook::Call());
        }
        return look.calls[*place];
    };
    if (look.phase == 0) { return startLook(look) || fail(); }
    if (look.phase == 1) {
        const auto rows = m_queue.rows(QStringLiteral("SELECT id,uid,adif FROM contacts WHERE id>? AND deleted_at IS NULL ORDER BY id LIMIT ?"),
                                       {look.after, kBatch});
        if (!rows) { return fail(); }
        for (const QVariantList& row : *rows) {
            look.after = row.at(0).toLongLong();
            ++look.here;
            const QUuid uid(row.at(1).toString());
            if (look.links.contains(uid)) {
                if (!look.contacts.contains(look.links.value(uid))) { continue; }
                questionOf(uid) ? ++look.different : ++look.same;
                continue;
            }
            const QByteArray adif = row.at(2).toByteArray();
            look.ours.append(uid);
            look.oursValues.append(WavelogFields::ofRecord(adif));
            placeOf(look.oursValues.last()).ours.append(look.ours.size() - 1);
            look.locations.append(LogbookStore::fieldsIn(adif).value(kLocation).trimmed());
        }
        look.phase += rows->size() < kBatch ? 1 : 0;
        return true;
    }
    if (look.phase == 2) {
        const auto start = look.contacts.upperBound(look.lastNumber);
        int done = 0;
        for (auto it = start; it != look.contacts.cend() && done < kBatch; ++it, ++done) {
            look.lastNumber = it.key();
            if (look.linkedNumbers.contains(it.key())) { continue; }
            look.theirs.append(it.key());
            look.theirsValues.append(WavelogFields::ofWavelog(it.value()));
            placeOf(look.theirsValues.last()).theirs.append(look.theirs.size() - 1);
        }
        look.phase += done < kBatch ? 1 : 0;
        return true;
    }
    using WavelogCompare::FirstLook;
    if (look.phase == 3) {
        // Contacts with different callsigns have nothing to do with each other.
        QVector<qsizetype> mine, others;
        while (look.at < look.calls.size() && mine.size() + others.size() < kCompared) {
            const WavelogLook::Call& call = look.calls.at(look.at++);
            mine += call.ours;
            others += call.theirs;
        }
        QVector<Values> ours, theirs;
        for (const qsizetype i : std::as_const(mine)) { ours.append(look.oursValues.at(i)); }
        for (const qsizetype i : std::as_const(others)) { theirs.append(look.theirsValues.at(i)); }
        const FirstLook some = WavelogCompare::compareLogs(ours, theirs);
        const auto pairs = [&](const QVector<FirstLook::Pair>& from, QVector<FirstLook::Pair>& to) {
            for (const FirstLook::Pair& one : from) { to.append({mine.at(one.ours), others.at(one.theirs), one.fields}); }
        };
        const auto places = [](const QVector<qsizetype>& from, const QVector<qsizetype>& in, QVector<qsizetype>& to) {
            for (const qsizetype i : from) { to.append(in.at(i)); }
        };
        pairs(some.same, look.found.same);
        pairs(some.different, look.found.different);
        places(some.onlyHere, mine, look.found.onlyHere);
        places(some.onlyWavelog, others, look.found.onlyWavelog);
        places(some.unsure.ours, mine, look.found.unsure.ours);
        places(some.unsure.theirs, others, look.found.unsure.theirs);
        look.phase += look.at < look.calls.size() ? 0 : 1;
        return true;
    }
    const auto byOurs = [](const FirstLook::Pair& a, const FirstLook::Pair& b) { return a.ours < b.ours; };
    FirstLook& all = look.found;
    std::sort(all.same.begin(), all.same.end(), byOurs);
    std::sort(all.different.begin(), all.different.end(), byOurs);
    for (QVector<qsizetype>* list : {&all.onlyWavelog, &all.onlyHere, &all.unsure.ours, &all.unsure.theirs}) {
        std::sort(list->begin(), list->end());
    }
    look.at = 0;
    if (!describe(look)) { return fail(); }
    return false;
}

bool WavelogReceive::describe(WavelogLook& look)
{
    const WavelogCompare::FirstLook& found = look.found;
    const auto known = m_links.state();
    if (!known) { return false; }
    const auto rowOf = [](const Values& values) {
        return QJsonObject{{"call", values.value(QStringLiteral("call"))}, {"at", values.value(kTimeOn)},
                           {"band", values.value(QStringLiteral("band"))}, {"mode", values.value(QStringLiteral("mode"))}};
    };
    const auto ours = [&](qsizetype i) {
        QJsonObject row = rowOf(look.oursValues.at(i));
        row.insert(QStringLiteral("uid"), text(look.ours.at(i)));
        return row;
    };
    const auto theirs = [&](qsizetype i) {
        QJsonObject row = rowOf(look.theirsValues.at(i));
        row.insert(QStringLiteral("number"), look.theirs.at(i));
        return row;
    };
    const auto rows = [](const QVector<qsizetype>& places, int most, const auto& row) {
        QJsonArray out;
        for (const qsizetype i : places.mid(0, most)) { out.append(row(i)); }
        return out;
    };
    QJsonArray different;
    for (const auto& pair : found.different.mid(0, kSamples)) {
        QJsonArray lines;
        for (const QString& field : pair.fields) {
            lines.append(QJsonObject{{"field", field.toUpper()}, {"ours", shown(look.oursValues.at(pair.ours).value(field))},
                                     {"theirs", shown(look.theirsValues.at(pair.theirs).value(field))}});
        }
        QJsonObject row = ours(pair.ours);
        row.insert(QStringLiteral("number"), look.theirs.at(pair.theirs));
        row.insert(QStringLiteral("lines"), lines);
        different.append(row);
    }
    // Contacts that would go to Wavelog from a location nobody has mapped.
    const QJsonObject map = known->value(kStations).toObject();
    QMap<QString, int> unmapped;
    int notSent = 0;
    for (const qsizetype i : found.onlyHere) {
        const QString location = look.locations.at(i);
        if (location.isEmpty() || map.value(location).toInt() > 0) { continue; }
        map.value(location).toString() == kDoNotSend ? void(++notSent) : void(++unmapped[location]);
    }
    QJsonArray places;
    if (!unmapped.isEmpty()) {
        QMap<QString, QString> names;
        for (const QJsonObject& one : m_store.locations()) { names.insert(one.value("id").toString(), one.value("name").toString()); }
        for (auto it = unmapped.cbegin(); it != unmapped.cend(); ++it) {
            places.append(QJsonObject{{"id", it.key()}, {"name", names.value(it.key())}, {"contacts", it.value()}});
        }
    }
    for (const qsizetype i : found.onlyWavelog) {
        look.unknownStations.insert(look.contacts.value(look.theirs.at(i)).value(QStringLiteral("station_id")).toInt());
    }
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (const QVector<qsizetype>* list : {&found.onlyWavelog, &found.unsure.theirs}) {
        for (const qsizetype i : *list) { hash.addData(QByteArray::number(look.theirs.at(i)) + ','); }
        hash.addData(";");
    }
    for (const auto& pair : found.different) { hash.addData(QByteArray::number(look.theirs.at(pair.theirs)) + ','); }
    hash.addData(";");
    // What would be sent.
    for (const qsizetype i : found.onlyHere) { hash.addData(text(look.ours.at(i)).toLatin1() + ','); }
    hash.addData(";");
    // All of them: one that was the same and is gone now would be sent again.
    for (auto it = look.contacts.keyBegin(); it != look.contacts.keyEnd(); ++it) { hash.addData(QByteArray::number(*it) + ','); }
    look.signature = QString::fromLatin1(hash.result().toHex());
    look.said = {{"ok", true},
                 {"compared", known->value(QStringLiteral("compared")).toBool()},
                 {"here", look.here},
                 {"wavelog", look.contacts.size()},
                 {"same", look.same + found.same.size()},
                 {"onlyWavelog", found.onlyWavelog.size()},
                 {"onlyHere", found.onlyHere.size()},
                 {"different", look.different + found.different.size()},
                 {"unsure", QJsonObject{{"here", found.unsure.ours.size()}, {"wavelog", found.unsure.theirs.size()}}},
                 {"doNotSend", notSent},
                 {"unmapped", places},
                 {"samples", QJsonObject{{"onlyWavelog", rows(found.onlyWavelog, kSamples, theirs)},
                                         {"onlyHere", rows(found.onlyHere, kSamples, ours)},
                                         {"different", different},
                                         {"unsureHere", rows(found.unsure.ours, kUnsureShown, ours)},
                                         {"unsureWavelog", rows(found.unsure.theirs, kUnsureShown, theirs)}}}};
    return true;
}

// What an earlier match has begun and not finished counts no more, and neither
// does what was known before Wavelog was filled again.
bool WavelogReceive::beginMatch(WavelogLook& look)
{
    look.begun = true;
    if (!look.isNew) { return true; }
    const auto known = m_links.state();
    if (!known) { return false; }
    const bool isRefilled = known->value(kRefilled).toBool();
    return m_queue.write([&] {
        return m_queue.run(QStringLiteral("DELETE FROM wavelog_links WHERE destination=? AND (? OR NOT EXISTS(SELECT 1 FROM contacts c "
                                          "WHERE c.uid=wavelog_links.uid AND c.deleted_at IS NOT NULL))"), {m_setup.place, isRefilled})
            && m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE service=? AND destination=? AND (action='change' OR "
                                          "(? AND action='remove'))"), {m_queue.m_service, m_queue.m_destination, isRefilled});
    });
}

bool WavelogReceive::match(WavelogLook& look)
{
    const auto fail = [this, &look] {
        look.refused = m_stopped;
        look.failed = m_stopped.isEmpty();
        return false;
    };
    m_stopped.clear();
    if (look.stopped || look.failed) { return false; }
    if (!look.begun) { return beginMatch(look) || fail(); }
    if (wasUndone()) {
        m_stopped = QStringLiteral("This was undone while the logs were matched, so it stopped. Look at both logs again.");
        return fail();
    }
    const WavelogCompare::FirstLook& found = look.found;
    const qsizetype pairs = found.same.size() + found.different.size();
    const qsizetype adds = pairs + (look.bringIn ? found.onlyWavelog.size() : 0);
    const qsizetype sends = adds + found.onlyHere.size();
    const qsizetype unsent = sends + found.unsure.ours.size();
    const qsizetype unsure = unsent + found.unsure.theirs.size();
    const qsizetype all = unsure + (look.bringIn ? 0 : found.onlyWavelog.size());
    if (look.at < all) {
        QVector<Prepared> batch;
        QVector<QUuid> send, leave;
        QVector<std::pair<qsizetype, bool>> alone; // Of Wavelog's, and whether it is unsure.
        const std::optional<QJsonObject> known = m_links.state();
        if (!known) { return fail(); }
        const QJsonObject map = known->value(kStations).toObject();
        const qsizetype end = std::min(look.at + kBatch, all);
        for (; look.at < end; ++look.at) {
            const qsizetype i = look.at;
            if (i < pairs) {
                const auto& pair = i < found.same.size() ? found.same.at(i) : found.different.at(i - found.same.size());
                const QUuid uid = look.ours.at(pair.ours);
                const auto ours = oursOf(uid);
                if (!ours) { return fail(); }
                if (!*ours || (*ours)->deleted) { continue; } // Deleted since the logs were read.
                const auto one = prepare(uid, **ours, look.contacts.value(look.theirs.at(pair.theirs)), {}, look.bringIn, look.send);
                if (one) { batch.append(*one); }
            } else if (i < adds) {
                const qint64 number = look.theirs.at(found.onlyWavelog.at(i - pairs));
                const auto one = newContact(number, look.contacts.value(number), look.stations, true);
                if (!one) { return fail(); }
                one->isNews ? batch.append(*one) : alone.append({found.onlyWavelog.at(i - pairs), true});
            } else if (i < sends) {
                const qsizetype place = found.onlyHere.at(i - adds);
                const bool isNotSent = map.value(look.locations.at(place)).toString() == kDoNotSend;
                (look.send && !isNotSent ? send : leave).append(look.ours.at(place));
            } else if (i < unsent) {
                leave.append(look.ours.at(found.unsure.ours.at(i - sends)));
            } else {
                i < unsure ? alone.append({found.unsure.theirs.at(i - unsent), true})
                           : alone.append({found.onlyWavelog.at(i - unsure), false});
            }
        }
        const bool isDone = batch.isEmpty() || commit(batch);
        if (!batch.isEmpty() || !m_notTaken.isEmpty()) { look.notTaken += std::exchange(m_notTaken, {}); }
        if (!isDone) { return fail(); }
        for (const Prepared& one : std::as_const(batch)) {
            one.kind == Prepared::Added || one.kind == Prepared::Again ? ++look.broughtIn : ++look.linked;
            look.questions += one.ask ? 1 : 0;
        }
        const bool ok = (send.isEmpty() && leave.isEmpty() && alone.isEmpty()) || m_queue.write([&] {
            for (const auto& [place, isUnsure] : std::as_const(alone)) {
                if (!m_links.leaveOut(look.theirs.at(place), look.theirsValues.at(place), isUnsure)) { return false; }
                look.alone += isUnsure ? 1 : 0;
            }
            for (const QUuid& uid : std::as_const(send)) {
                if (!m_queue.run(QStringLiteral("INSERT INTO service_queue(service,destination,uid,action) VALUES(?,?,?,'add') "
                                                "ON CONFLICT(service,destination,uid) DO UPDATE SET last_refusal=NULL"),
                                 {m_queue.m_service, m_queue.m_destination, text(uid)})) { return false; }
            }
            for (const QUuid& uid : std::as_const(leave)) {
                if (!m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE service=? AND destination=? AND uid=?"),
                                 {m_queue.m_service, m_queue.m_destination, text(uid)})) { return false; }
            }
            return true;
        });
        if (!ok) { return fail(); }
        look.queued += int(send.size());
        return true;
    }
    // Only now is anything sent, or looked for in Wavelog.
    const qint64 now = m_setup.now.toSecsSinceEpoch();
    const qint64 last = look.contacts.isEmpty() ? 0 : look.contacts.lastKey();
    if (!closeStale(nullptr, false)
        || !m_links.remember({{"compared", true}, {kRefilled, false}, {"bringIn", look.bringIn}, {"floor", last}, {"seen", last},
                              {"lookedAt", now}, {"readAt", now}, {"left", look.alone + look.notTaken.size()}})) { return fail(); }
    return false;
}

bool WavelogReceive::findAsked(Asked& asked, const QUuid& question, const QString& choice)
{
    const auto fail = [&asked] {
        asked.failed = true;
        return false;
    };
    const auto refuse = [&asked](const QString& reason) {
        asked.reason = reason;
        return false;
    };
    const QString cannot = QStringLiteral("This question cannot be answered like that.");
    if (!asked.begun) {
        asked.begun = true;
        const std::optional<LogQuestion> open = m_store.openQuestion(question);
        const auto known = m_links.state();
        if (!m_store.error().isEmpty() || !known) { return fail(); }
        if (!open) {
            const auto rows = m_queue.rows(QStringLiteral("SELECT answer FROM questions WHERE id=?"), {text(question)});
            if (!rows) { return fail(); }
            const QString before = rows->isEmpty() ? QString() : rows->first().first().toString();
            asked.answered = !before.isEmpty() && before == choice;
            return refuse(rows->isEmpty()  ? QStringLiteral("That question is no longer in the log.")
                          : before.isEmpty() ? cannot : QStringLiteral("This question was already answered."));
        }
        asked.question = *open;
        asked.isRefilled = open->details.value(kRefilled).toBool();
        const bool fits = open->kind == QuestionKind::BothChanged ? choice == u"merge"
            : open->kind != QuestionKind::GoneFromWavelog || choice == u"merge" ? false
            : choice == kUseWavelog ? asked.isRefilled && open->details.value(kCorrected).toBool()
                                    : asked.isRefilled || choice != u"firstLook";
        if (!fits) { return refuse(cannot); }
        if (open->details.value(QStringLiteral("account")).toString() != account()) {
            return refuse(QStringLiteral("This question is about another Wavelog than the one in use."));
        }
        asked.usesWavelog = choice == kUseWavelog;
        if (asked.isRefilled) {
            return choice == u"deleteHere"
                ? refuse(QStringLiteral("Nothing is deleted for this question. Keep the contacts, and look at both logs again."))
                : false;
        }
        if (known->value(kRefilled).toBool()) {
            return refuse(QStringLiteral("So many contacts are different in Wavelog that it may have been filled again. "
                                         "Answer the question about that first."));
        }
    }
    const qsizetype end = std::min<qsizetype>(asked.at + kBatch, asked.question.contacts.size());
    for (; asked.at < end; ++asked.at) {
        const QUuid uid = asked.question.contacts.at(asked.at);
        const auto ours = oursOf(uid);
        const auto link = m_links.linkOf(uid);
        if (!ours || !link) { return fail(); }
        if (!*ours || (*ours)->deleted || !*link || (*link)->gone) { continue; } // That was settled in another way.
        asked.contacts.append({uid, (*link)->number, (*link)->wavelog, false});
    }
    return asked.at < asked.question.contacts.size();
}

std::optional<bool> WavelogReceive::isFree(const QVector<qint64>& numbers, const QUuid& uid)
{
    for (const qint64 number : numbers) {
        const std::optional<bool> taken = m_links.isTaken(number, uid);
        if (!taken) { return std::nullopt; }
        if (!*taken) { return true; }
    }
    return false;
}

bool WavelogReceive::startAgain(const LogQuestion& question, const QString& choice)
{
    std::optional<QJsonObject> known = m_links.state();
    if (!known) { return false; }
    for (const char* name : {"compared", "refilled", "floor", "seen", "left"}) { known->remove(QLatin1StringView(name)); }
    const bool ok = m_queue.write([&] {
        // Every contact here stays. What had to be sent about one is found by
        // the first look, and nothing is deleted there by an old number.
        return m_queue.run(QStringLiteral("DELETE FROM wavelog_links WHERE destination=?"), {m_setup.place})
            && m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE service=? AND destination=? AND action<>'add'"),
                           {m_queue.m_service, m_queue.m_destination})
            && m_queue.run(QStringLiteral("UPDATE questions SET answer=?,answered_at=? WHERE answer IS NULL AND id<>? "
                                          "AND kind IN('both-changed','gone-from-wavelog') AND json_extract(details,'$.account')=?"),
                           {QString::fromLatin1(kSettled), m_setup.now.toSecsSinceEpoch(), text(question.id), account()})
            && m_links.save(*known);
    });
    return ok && close(question, choice);
}

WavelogReceive::Outcome WavelogReceive::merge(const Asked& asked, const QJsonObject& reported, const QJsonObject& picks,
                                              const QString& shownState)
{
    const QUuid uid = asked.contacts.value(0).uid;
    const auto ours = oursOf(uid);
    const auto link = m_links.linkOf(uid);
    if (!ours || !link) { return {}; }
    if (!*ours || !*link) { return {false, QStringLiteral("This contact is no longer in the log.")}; }
    if ((*link)->gone || isStranger(**link, **ours, WavelogFields::ofWavelog(reported))) {
        return {false, QStringLiteral("This contact is no longer in Wavelog. Nothing was changed.")};
    }
    std::optional<Prepared> now = prepare(uid, **ours, reported, *link);
    if (!now || !WavelogCompare::isWhole(WavelogFields::ofWavelog(reported))) { return {false, QStringLiteral("Wavelog did not say enough about this contact. Nothing was changed.")}; }
    const QString state = asked.question.details.value(QStringLiteral("state")).toString();
    if (now->link.asked != (*link)->asked || (!shownState.isEmpty() && shownState != state)) {
        QVector<Prepared> batch{*now};
        if (now->isNews && !commit(batch)) { return {false, m_stopped}; }
        return {false, QStringLiteral("This contact was changed meanwhile. Look at the question again.")};
    }
    for (auto it = now->link.asked.begin(); it != now->link.asked.end(); ++it) {
        const QString pick = picks.value(it.key().toUpper()).toString();
        if (pick != u"ours" && pick != u"theirs") { return {false, QStringLiteral("Choose one of the two for every line.")}; }
    }
    std::optional<Prepared> settled = prepare(uid, **ours, reported, *link, true, true, picks);
    if (!settled) { return {}; }
    settled->isNews = true;
    settled->settled = false; // It is closed below, with the answer.
    const bool changes = settled->kind != Prepared::Nothing;
    QVector<Prepared> batch{*settled};
    const QString title = QStringLiteral("Settled with Wavelog: %1").arg(settled->call);
    if (!commit(batch, title)) { return {false, m_stopped}; }
    if (batch.isEmpty()) { return {false, m_notTaken.value(0).reason}; }
    if (!changes) {
        ChangeSet note;
        note.opId = m_setup.group;
        note.source = LogSource::Wavelog;
        note.device = m_setup.device.name;
        note.deviceId = m_setup.device.id;
        note.title = title;
        note.changes.append({uid, LogAction::Edit, 0, {}});
        if (m_store.note(note).status == ApplyResult::Status::Failed) { return {}; }
    }
    return {close(asked.question, QStringLiteral("merge")), {}};
}

WavelogReceive::Outcome WavelogReceive::putBack(const QVector<QUuid>& contacts, int ofAll)
{
    const QString reason = m_setup.backups ? m_setup.backups->beforeChange(m_store, m_setup.group, ofAll, m_setup.now) : QString();
    if (!reason.isEmpty()) { return {false, QString::fromLatin1(kNoBackup).arg(reason)}; }
    const bool ok = m_queue.write([&] {
        for (const QUuid& uid : contacts) {
            // Its number there is of no more use, so it is added like a new one.
            if (!m_links.forget(uid)
                || !m_queue.run(QStringLiteral("INSERT INTO service_queue(service,destination,uid,action) VALUES(?,?,?,'add') "
                                               "ON CONFLICT(service,destination,uid) DO UPDATE SET action='add',tried=NULL,last_refusal=NULL"),
                                {m_queue.m_service, m_queue.m_destination, text(uid)})) { return false; }
        }
        return true;
    });
    return {ok, {}};
}

// The one place that deletes a contact because of Wavelog.
WavelogReceive::Outcome WavelogReceive::deleteHere(const QVector<QUuid>& contacts, int ofAll)
{
    // Of all that this answer deletes, before the first of it.
    const QString noBackup = m_setup.backups ? m_setup.backups->beforeChange(m_store, m_setup.group, ofAll, m_setup.now) : QString();
    if (!noBackup.isEmpty()) { return {false, QStringLiteral("No backup could be made, so nothing was deleted. %1").arg(noBackup)}; }
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = m_setup.group;
    set.source = LogSource::Wavelog; // It is gone there, so nothing goes back.
    set.device = m_setup.device.name;
    set.deviceId = m_setup.device.id;
    set.title = ofAll == 1 ? QStringLiteral("Deleted here too, as in Wavelog")
                           : QStringLiteral("Deleted %1 contacts here too, as in Wavelog").arg(ofAll);
    for (const QUuid& uid : contacts) {
        const auto ours = oursOf(uid);
        if (!ours) { return {}; }
        if (*ours && !(*ours)->deleted) { set.changes.append({uid, LogAction::Delete, (*ours)->rev, {}}); }
    }
    if (set.changes.isEmpty()) { return {true, {}}; }
    const ApplyResult result = m_store.apply(set);
    if (result.status == ApplyResult::Status::Refused) { return {false, result.reason}; } // Undone meanwhile.
    if (result.status == ApplyResult::Status::Failed) { return {}; }
    const bool ok = m_queue.write([&] {
        return std::all_of(contacts.cbegin(), contacts.cend(), [this](const QUuid& uid) {
            return m_links.forget(uid)
                && m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE service=? AND destination=? AND uid=?"),
                               {m_queue.m_service, m_queue.m_destination, text(uid)});
        });
    });
    return {ok, {}};
}

QJsonArray WavelogReceive::locations()
{
    return locationsBy(m_links.state().value_or(QJsonObject()).value(kStations).toObject());
}

QJsonArray WavelogReceive::locationsBy(const QJsonObject& map)
{
    QJsonArray out;
    for (const QJsonObject& one : m_store.locations()) {
        QJsonObject row;
        for (const char* name : {"id", "name", "callsign", "grid", "park", "summit"}) {
            row.insert(QLatin1StringView(name), one.value(QLatin1StringView(name)).toString());
        }
        // 0 when nobody has said.
        const QJsonValue goes = map.value(one.value(QStringLiteral("id")).toString());
        row.insert(QStringLiteral("wavelog"), goes.isUndefined() ? QJsonValue(0) : goes);
        out.append(row);
    }
    return out;
}

QString WavelogReceive::mapLocations(const QJsonObject& asked, const QSet<int>& stations)
{
    const QString no = QStringLiteral("The logbook could not be changed. Try again in a moment.");
    const std::optional<QJsonObject> known = m_links.state();
    if (!known) { return no; }
    QSet<QString> ours;
    for (const QJsonObject& one : m_store.locations()) { ours.insert(one.value(QStringLiteral("id")).toString()); }
    QJsonObject map = known->value(kStations).toObject();
    if (asked.isEmpty()) { return QStringLiteral("The Core could not read this request."); }
    for (auto it = asked.begin(); it != asked.end(); ++it) {
        if (!ours.contains(it.key())) { return QStringLiteral("That location is no longer in this log."); }
        const bool isNotSent = it.value().toString() == kDoNotSend;
        if (!isNotSent && !it.value().isNull() && !stations.contains(it.value().toInt())) {
            return QStringLiteral("That location is not in this Wavelog. Choose another one.");
        }
        it.value().isNull() ? void(map.remove(it.key())) : void(map.insert(it.key(), it.value()));
    }
    // Contacts that waited for this go now.
    return m_links.remember({{kStations, map}}) && m_queue.retry() ? QString() : no;
}

std::optional<WavelogReceive::Station> WavelogReceive::stationFor(const QByteArray& adif)
{
    const QString location = LogbookStore::fieldsIn(adif).value(kLocation).trimmed();
    if (location.isEmpty()) { return Station{0, {}}; }
    const std::optional<QJsonObject> known = m_links.state();
    return known ? stationIn(m_store, known->value(kStations).toObject(), location) : std::nullopt;
}

std::optional<WavelogReceive::Station> WavelogReceive::stationFor(ServiceQueue& queue, const QByteArray& adif)
{
    const QString location = LogbookStore::fieldsIn(adif).value(kLocation).trimmed();
    if (location.isEmpty()) { return Station{0, {}}; }
    const std::optional<QJsonObject> map = mapOfAll(queue);
    if (!map) { return std::nullopt; }
    // Nobody ever said where anything goes, as with only this kind of key.
    return map->isEmpty() ? Station{0, {}} : stationIn(queue.m_store, *map, location);
}

QString WavelogReceive::accountsAt(const ServiceQueue& queue)
{
    return queue.m_destination.left(queue.m_destination.lastIndexOf(QStringLiteral("qso#"))) + QStringLiteral("v2#");
}

std::optional<QJsonObject> WavelogReceive::mapOfAll(ServiceQueue& queue)
{
    const QString accounts = accountsAt(queue);
    const auto rows = queue.rows(QStringLiteral("SELECT resume FROM service_state WHERE service=? AND substr(destination,1,length(?))=?"),
                                 {queue.m_service, accounts, accounts});
    if (!rows) { return std::nullopt; }
    QJsonObject map;
    for (const QVariantList& row : *rows) {
        const QJsonObject one = QJsonDocument::fromJson(row.first().toString().toUtf8()).object().value(kStations).toObject();
        for (auto it = one.begin(); it != one.end(); ++it) {
            // What one of them does not send stays here.
            if (map.value(it.key()).toString() != kDoNotSend) { map.insert(it.key(), it.value()); }
        }
    }
    return map;
}

QJsonArray WavelogReceive::locationsForOlderKey(int station)
{
    const QJsonObject map = mapOfAll(m_queue).value_or(QJsonObject());
    QJsonArray out = locationsBy(map);
    if (!map.isEmpty()) { return out; }
    for (QJsonValueRef one : out) {
        QJsonObject row = one.toObject();
        row.insert(QStringLiteral("wavelog"), station);
        one = row;
    }
    return out;
}

QString WavelogReceive::mapLocationsForOlderKey(const QJsonObject& asked, QSet<int> stations, bool listed, int station)
{
    const QString no = QStringLiteral("The logbook could not be changed. Try again in a moment.");
    const std::optional<QJsonObject> before = mapOfAll(m_queue);
    if (!before) { return no; }
    QSet<QString> ours;
    for (const QJsonObject& one : m_store.locations()) { ours.insert(one.value(QStringLiteral("id")).toString()); }
    QJsonObject news;
    if (!listed) {
        stations.insert(station);
        for (const QJsonValue& one : *before) { stations.insert(one.toInt()); }
    }
    if (asked.isEmpty()) { return QStringLiteral("The Core could not read this request."); }
    for (auto it = asked.begin(); it != asked.end(); ++it) {
        if (!ours.contains(it.key())) { return QStringLiteral("That location is no longer in this log."); }
        const bool isNotSent = it.value().toString() == kDoNotSend;
        if (!isNotSent && !it.value().isNull() && (it.value().toInt() <= 0 || !stations.contains(it.value().toInt()))) {
            return QStringLiteral("That location is not in this Wavelog. Choose another one.");
        }
        // 0 is nobody has said. Taken out, it could be the last one of the table.
        news.insert(it.key(), it.value().isNull() ? QJsonValue(0) : it.value());
    }
    // Every account at this address counts for such a key, so each is told.
    const QString accounts = accountsAt(m_queue);
    const auto rows = m_queue.rows(QStringLiteral("SELECT destination FROM service_state WHERE service=? AND substr(destination,1,length(?))=?"),
                                   {m_queue.m_service, accounts, accounts});
    if (!rows) { return no; }
    QStringList places;
    for (const QVariantList& row : *rows) { places << row.first().toString(); }
    const QString own = accounts + u'0'; // No user of Wavelog has this number.
    if ((places.isEmpty() || before->isEmpty()) && !places.contains(own)) { places << own; }
    for (const QString& place : std::as_const(places)) {
        WavelogLinks links(m_queue, place);
        const std::optional<QJsonObject> known = links.state();
        if (!known) { return no; }
        QJsonObject map = known->value(kStations).toObject();
        // The first word about one says nothing about the others: they go where
        // they went.
        if (before->isEmpty() && place == own) {
            for (const QString& id : std::as_const(ours)) { map.insert(id, station); }
        }
        for (auto it = news.begin(); it != news.end(); ++it) { map.insert(it.key(), it.value()); }
        if (!links.remember({{kStations, map}})) { return no; }
    }
    // Contacts that waited for this go now.
    return m_queue.retry() ? QString() : no;
}

std::optional<WavelogReceive::Station> WavelogReceive::stationIn(LogbookStore& store, const QJsonObject& map, const QString& location)
{
    const QJsonValue goes = map.value(location);
    if (goes.toString() == kDoNotSend) { return Station{-1, {}}; }
    if (goes.toInt() > 0) { return Station{goes.toInt(), {}}; }
    for (const QJsonObject& one : store.locations()) {
        if (one.value(QStringLiteral("id")).toString() == location) {
            return Station{std::nullopt, one.value(QStringLiteral("name")).toString()};
        }
    }
    return Station{std::nullopt, {}};
}

} // namespace NereusSDR
