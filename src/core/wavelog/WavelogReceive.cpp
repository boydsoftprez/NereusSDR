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
#include <utility>

namespace NereusSDR {
namespace {

using Values = WavelogFields::Values;

constexpr int kBatch = 64;
constexpr int kSamples = 20;       // Of each kind in the first look.
constexpr int kUnsureShown = 100;
constexpr int kLongestShown = 200; // Letters of one value in a question.
constexpr int kNearSec = 3 * 60;   // Wide enough for WavelogCompare to decide.
constexpr auto kSettled = "settled"; // The answer of a question that nobody has to answer any more.
// ContactFields::kLocation, which comes with the log pane.
const QString kLocation = QStringLiteral("APP_NEREUS_LOCATION");
const QString kDoNotSend = QStringLiteral("doNotSend");
const QString kStations = QStringLiteral("stations");
const QString kTimeOn = QStringLiteral("time_on");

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
    enum Kind { Nothing, Added, Corrected, Back };
    QUuid uid;
    Kind kind{Nothing};
    ContactChange change;
    QByteArray adif; // Of the contact after it.
    Link link;
    Values toSend;
    QString call;
    bool deleted{false}; // It is and stays in Deleted.
    bool ask{false};
    bool settled{false}; // An open question about it is over.
    bool isNews{false};  // There is something to write.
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

const QVector<LogQuestion>& WavelogReceive::openQuestions()
{
    if (!m_open) {
        m_open = m_store.openQuestions();
        m_open->removeIf([](const LogQuestion& one) { return one.kind == QuestionKind::SameContact; });
    }
    return *m_open;
}

std::optional<LogQuestion> WavelogReceive::questionOf(const QUuid& uid)
{
    for (const LogQuestion& one : openQuestions()) {
        if (one.kind == QuestionKind::BothChanged && one.contacts.contains(uid)
            && one.details.value(QStringLiteral("account")).toString() == account()) { return one; }
    }
    return std::nullopt;
}

bool WavelogReceive::close(const LogQuestion& question, const QString& answer)
{
    LogQuestion closed = question;
    closed.answer = answer;
    m_open.reset();
    return m_store.saveQuestion(closed);
}

// The table of what happens to each field, for a contact that both sides have.
// Nothing is written.
std::optional<WavelogReceive::Prepared> WavelogReceive::prepare(const QUuid& uid, const Ours& ours, const QJsonObject& reported,
                                                                const std::optional<Link>& before, bool bringIn, bool send,
                                                                const QJsonObject& picks)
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
        out.kind = ours.deleted ? Prepared::Back : Prepared::Corrected;
        out.adif = LogbookStore::recordFrom(with(record, out.change.fields));
        out.deleted = false;
    }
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
            if (!out.deleted) { out.toSend.insert(one.field, mine); }
        } else if (!WavelogFields::same(one.field, mine, one.now)) {
            out.link.ours.insert(one.field, mine);
        }
    }
    const bool asks = !out.link.asked.isEmpty();
    const bool isOpen = asks || (before && !before->asked.isEmpty()) ? questionOf(uid).has_value() : false;
    out.ask = asks && (!before || before->asked != out.link.asked || !isOpen);
    out.settled = !asks && isOpen;
    const bool isWaiting = ours.row > 0 && ours.action == u"change";
    out.isNews = !before || !taken.isEmpty() || out.ask || out.settled || before->asked != out.link.asked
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
    for (const QJsonObject& location : m_store.locations()) {
        const QString id = location.value(QStringLiteral("id")).toString();
        if (map.value(id).toInt() == station) { found.append(id); }
    }
    if (!m_store.error().isEmpty()) { return std::nullopt; }
    // With two of ours for one of theirs nobody can say which it was.
    if (!found.isEmpty()) { return found.size() == 1 ? found.first() : QStringLiteral(""); }
    if (!stations.contains(station)) { return QStringLiteral(""); }
    const QJsonObject theirs = stations.value(station);
    const QString id = text(uidOf(QStringLiteral("station"), station));
    const auto word = [&theirs](const char* name) { return theirs.value(QLatin1StringView(name)).toString().trimmed(); };
    const QString name = word("name");
    QJsonObject ours{{QStringLiteral("id"), id}, {QStringLiteral("callsign"), word("callsign")},
                     {QStringLiteral("name"), name.isEmpty() ? QStringLiteral("Wavelog %1").arg(station) : name},
                     {QStringLiteral("grid"), ContactFields::normalized(QStringLiteral("GRIDSQUARE"), word("gridsquare"))},
                     {QStringLiteral("park"), word("pota")}, {QStringLiteral("summit"), word("sota")}};
    if (const QJsonValue watts = theirs.value(QStringLiteral("power")); watts.isDouble()) { ours.insert(QStringLiteral("watts"), watts); }
    map.insert(id, station);
    if (!m_store.saveLocation(ours) || !m_links.remember({{kStations, map}})) { return std::nullopt; }
    return id;
}

std::optional<WavelogReceive::Prepared> WavelogReceive::newContact(qint64 number, const QJsonObject& reported,
                                                                   const QMap<int, QJsonObject>& stations)
{
    const QUuid uid = uidOf(QStringLiteral("contact"), number);
    Link link;
    link.number = number;
    link.wavelog = WavelogFields::ofWavelog(reported);
    const auto ours = oursOf(uid);
    if (!ours) { return std::nullopt; }
    if (*ours) {
        // It was added and then this was interrupted.
        std::optional<Prepared> out = prepare(uid, **ours, reported, link);
        if (out) { out->isNews = true; }
        return out;
    }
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

// Which contact of ours is this one of Wavelog's that has no link?
std::optional<WavelogReceive::Kin> WavelogReceive::kinOf(const WavelogRun& run, qint64 number, QUuid& uid)
{
    const Values there = WavelogFields::ofWavelog(run.contacts.value(number));
    if (!WavelogCompare::isWhole(there)) { return Kin::Unsure; }
    const auto alike = [&there](const Values& other) {
        return WavelogCompare::compareLogs({other}, {there}).onlyWavelog.isEmpty();
    };
    // Sent, and the answer was lost. The sending finds out about that one.
    if (std::any_of(run.tried.cbegin(), run.tried.cend(), alike)) { return Kin::Leave; }
    const QString call = there.value(QStringLiteral("call"));
    const QDateTime at = timeIn(there.value(kTimeOn));
    const auto rows = m_queue.rows(QStringLiteral(
        "SELECT c.uid,c.adif FROM contacts c WHERE c.callsign=? AND c.utc BETWEEN ? AND ? AND c.deleted_at IS NULL AND NOT EXISTS("
        "SELECT 1 FROM wavelog_links l WHERE l.destination=? AND l.uid=c.uid AND l.reported<>'')"),
        {call, at.toSecsSinceEpoch() - kNearSec, at.toSecsSinceEpoch() + kNearSec, m_setup.place});
    if (!rows) { return std::nullopt; }
    if (rows->isEmpty()) { return Kin::New; }
    QVector<Values> ours;
    for (const QVariantList& row : *rows) { ours.append(WavelogFields::ofRecord(row.at(1).toByteArray())); }
    QVector<Values> theirs{there};
    for (const qint64 other : run.unlinked.value(call)) {
        const QJsonObject& contact = run.contacts.value(other);
        const QDateTime then = timeIn(contact.value(QStringLiteral("qso_date")).toString());
        if (other != number && then.isValid() && std::abs(then.secsTo(at)) <= 2 * kNearSec) {
            theirs.append(WavelogFields::ofWavelog(contact));
        }
    }
    const WavelogCompare::FirstLook found = WavelogCompare::compareLogs(ours, theirs);
    for (const auto* list : {&found.same, &found.different}) {
        for (const WavelogCompare::FirstLook::Pair& pair : *list) {
            if (pair.theirs != 0) { continue; }
            uid = QUuid(rows->at(pair.ours).first().toString());
            return Kin::Pair;
        }
    }
    return found.onlyWavelog.contains(0) ? Kin::New : Kin::Unsure;
}

std::optional<WavelogReceive::Prepared> WavelogReceive::prepareNumber(const WavelogRun& run, qint64 number, Kin& kin)
{
    const QJsonObject reported = run.contacts.value(number);
    QUuid uid = run.linked.value(number);
    std::optional<Link> link;
    kin = Kin::Pair;
    if (uid.isNull()) {
        const std::optional<Kin> found = kinOf(run, number, uid);
        if (!found) { return std::nullopt; }
        kin = *found;
        if (kin != Kin::Pair) { return Prepared(); }
    } else {
        const auto known = m_links.linkOf(uid);
        if (!known) { return std::nullopt; }
        link = *known;
        if (link && WavelogCompare::isAnother(link->wavelog, WavelogFields::ofWavelog(reported))) {
            kin = Kin::Another;
            return Prepared();
        }
    }
    const auto ours = oursOf(uid);
    if (!ours) { return std::nullopt; }
    if (!*ours) { return Prepared(); } // No longer in the log at all.
    const std::optional<Prepared> out = prepare(uid, **ours, reported, link);
    return out ? out : Prepared();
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
        : kind == Prepared::Back         ? QStringLiteral("Came back, because it was corrected in Wavelog after it was deleted here")
                                         : QStringLiteral("Corrected in Wavelog");
    for (const Prepared& one : std::as_const(all)) {
        if (one.kind == kind) { set.changes.append(one.change); }
    }
    if (set.changes.isEmpty()) { return true; }
    if (m_setup.backups) { m_setup.backups->beforeChange(m_store, set, m_setup.now); }
    const ApplyResult whole = m_store.apply(set);
    if (whole.status == Status::Failed) { return false; }
    if (whole.status != Status::Refused) { return true; }
    // One that the log will not take does not hold up the others.
    const QVector<ContactChange> changes = std::exchange(set.changes, {});
    for (const ContactChange& change : changes) {
        set.opId = QUuid::createUuid();
        set.changes = {change};
        const ApplyResult result = m_store.apply(set);
        if (result.status == Status::Failed) { return false; }
        if (result.status != Status::Refused) { continue; }
        qCWarning(lcLogbook) << "A contact from Wavelog was not taken in:" << result.reason;
        m_reasons.append(result.reason);
        all.removeIf([&change](const Prepared& one) { return one.uid == change.uid; });
    }
    return true;
}

// First the contacts, then the questions, then what is known of Wavelog. When
// this is interrupted, what is done already is found to be the same next time.
bool WavelogReceive::commit(QVector<Prepared>& all, const QString& title)
{
    m_reasons.clear();
    for (const int kind : {Prepared::Added, Prepared::Corrected, Prepared::Back}) {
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
        // Not read again: a first look can ask thousands.
        m_open->removeIf([&question](const LogQuestion& other) { return other.id == question.id; });
        m_open->append(question);
    }
    return m_queue.write([&] {
        return std::all_of(all.cbegin(), all.cend(), [this](const Prepared& one) {
            if (!m_links.put(one.uid, one.link)) { return false; }
            if (one.deleted) { return true; } // Its deletion waits as it is.
            const QVariantList key{m_queue.m_service, m_queue.m_destination, text(one.uid)};
            // What Wavelog refused before stays refused until it is changed.
            return one.toSend.isEmpty()
                ? m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE service=? AND destination=? AND uid=?"), key)
                : m_queue.run(QStringLiteral("INSERT INTO service_queue(service,destination,uid,action) VALUES(?,?,?,'change') "
                                             "ON CONFLICT(service,destination,uid) DO UPDATE SET tried=NULL,"
                                             "last_refusal=CASE WHEN action='change' THEN last_refusal END,action='change'"), key);
        });
    });
}

bool WavelogReceive::startPlan(WavelogRun& run)
{
    const auto known = m_links.state();
    const auto links = m_queue.rows(QStringLiteral("SELECT contact_number,uid,reported='' FROM wavelog_links WHERE destination=?"),
                                    {m_setup.place});
    const auto tried = m_queue.rows(QStringLiteral("SELECT tried FROM service_queue q WHERE service=? AND tried IS NOT NULL AND NOT EXISTS("
                                                   "SELECT 1 FROM wavelog_links l WHERE l.destination=? AND l.uid=q.uid AND l.reported<>'')"),
                                    {m_queue.m_service, m_setup.place});
    if (!known || !links || !tried) { return false; }
    run.floor = known->value(QStringLiteral("floor")).toInteger();
    for (const QVariantList& row : *links) {
        const qint64 number = row.at(0).toLongLong();
        if (row.at(2).toBool()) {
            run.unused.insert(number);
        } else {
            const QUuid uid(row.at(1).toString());
            run.linked.insert(number, uid);
            run.links.append({number, uid});
        }
    }
    for (const QVariantList& row : *tried) {
        ServiceQueue::Contact contact;
        contact.tried = row.first().toString().toUtf8();
        const Values sent = WavelogLinks::triedIn(contact).sent;
        if (!sent.isEmpty()) { run.tried.append(sent); }
    }
    run.numbers = run.contacts.keys();
    for (const qint64 number : std::as_const(run.numbers)) {
        if (!run.linked.contains(number) && !run.unused.contains(number)) {
            run.unlinked[callOf(run.contacts.value(number))].append(number);
        }
    }
    run.planned = true;
    return true;
}

bool WavelogReceive::plan(WavelogRun& run)
{
    const auto fail = [&run] {
        run.failed = true;
        return false;
    };
    if (run.stopped) { return false; }
    if (!run.planned) { return startPlan(run) || fail(); }
    if (!run.counted) {
        const qsizetype end = std::min<qsizetype>(run.at + kBatch, run.numbers.size());
        for (; run.at < end; ++run.at) {
            const qint64 number = run.numbers.at(run.at);
            const bool isLinked = run.linked.contains(number);
            if (!isLinked && (number <= run.floor || run.unused.contains(number))) { continue; }
            Kin kin = Kin::Leave;
            const std::optional<Prepared> one = prepareNumber(run, number, kin);
            if (!one) { return fail(); }
            if (kin == Kin::New) {
                run.todo.append(number);
                run.touched.append(uidOf(QStringLiteral("contact"), number));
                const int station = run.contacts.value(number).value(QStringLiteral("station_id")).toInt();
                if (!run.unknownStations.contains(station)) {
                    const auto location = locationOf(station, {});
                    if (!location) { return fail(); }
                    if (location->isEmpty() && station > 0) { run.unknownStations.insert(station); }
                }
            } else if (kin == Kin::Another) {
                run.others.insert(number);
            } else if (kin == Kin::Unsure) {
                ++run.unsure;
            } else if (one->isNews) {
                run.todo.append(number);
                if (one->kind != Prepared::Nothing) { run.touched.append(one->uid); }
            }
        }
        if (run.at < run.numbers.size()) { return true; }
        run.counted = true;
        run.at = 0;
        return run.whole;
    }
    // Everything we know to be there, against what there is.
    QSet<QUuid> asked;
    for (const LogQuestion& one : openQuestions()) {
        if (one.kind == QuestionKind::GoneFromWavelog && one.details.value(QStringLiteral("account")).toString() == account()) {
            asked += QSet<QUuid>(one.contacts.cbegin(), one.contacts.cend());
        }
    }
    const qsizetype end = std::min<qsizetype>(run.at + kBatch, run.links.size());
    for (; run.at < end; ++run.at) {
        const auto& [number, uid] = run.links.at(run.at);
        if (run.contacts.contains(number) && !run.others.contains(number)) { continue; }
        const auto ours = oursOf(uid);
        const auto link = m_links.linkOf(uid);
        if (!ours || !link || !*link) { return fail(); }
        if (!*ours) { continue; }
        if ((*ours)->deleted) {
            // One whose deletion still waits is looked at when that is sent.
            if ((*ours)->row == 0) { run.removed.append(uid); }
            continue;
        }
        run.notThere.insert(uid);
        if (!asked.contains(uid)) { run.missing.append({uid, number, (*link)->wavelog, run.others.contains(number)}); }
    }
    run.at = std::min<qsizetype>(run.at, run.links.size());
    if (run.at < run.links.size()) { return true; }
    run.at = 0;
    return false;
}

bool WavelogReceive::apply(WavelogRun& run)
{
    const auto fail = [&run] {
        run.failed = true;
        return false;
    };
    if (run.stopped || run.failed) { return false; }
    if (!run.begun) {
        run.begun = true;
        run.at = 0;
        if (m_setup.backups && run.touched.size() >= LogbookBackups::kLargeChange) {
            // Told of all of it at once, so that the copy is from before it.
            ChangeSet all;
            all.opId = QUuid::createUuid();
            all.groupId = m_setup.group;
            all.source = LogSource::Wavelog;
            for (const QUuid& uid : std::as_const(run.touched)) { all.changes.append({uid, LogAction::Edit, 0, {}}); }
            m_setup.backups->beforeChange(m_store, all, m_setup.now);
        }
        return true;
    }
    if (run.at >= run.todo.size()) { return finish(run) ? false : fail(); }
    QVector<Prepared> batch;
    const qsizetype end = std::min<qsizetype>(run.at + kBatch, run.todo.size());
    for (; run.at < end; ++run.at) {
        const qint64 number = run.todo.at(run.at);
        Kin kin = Kin::Leave;
        std::optional<Prepared> one = prepareNumber(run, number, kin); // Again: the log may have changed.
        if (one && kin == Kin::New) { one = newContact(number, run.contacts.value(number), run.stations); }
        if (!one) { return fail(); }
        const bool isTwice = std::any_of(batch.cbegin(), batch.cend(), [&one](const Prepared& other) { return other.uid == one->uid; });
        if (one->isNews && !isTwice) { batch.append(*one); }
    }
    if (!commit(batch)) { return fail(); }
    for (const Prepared& one : std::as_const(batch)) {
        run.added += one.kind == Prepared::Added ? 1 : 0;
        run.corrected += one.kind == Prepared::Corrected ? 1 : 0;
        run.broughtBack += one.kind == Prepared::Back ? 1 : 0;
        run.questions += one.ask ? 1 : 0;
    }
    return true;
}

bool WavelogReceive::askAboutMissing(WavelogRun& run)
{
    QVector<QUuid> uids;
    QStringList calls, times;
    for (const WavelogRun::Missing& one : std::as_const(run.missing)) {
        const auto ours = oursOf(one.uid);
        if (!ours) { return false; }
        if (!*ours || (*ours)->deleted) { continue; } // Deleted here meanwhile.
        const Values here = WavelogFields::ofRecord((*ours)->adif);
        uids.append(one.uid);
        calls.append(here.value(QStringLiteral("call")));
        times.append(here.value(kTimeOn));
    }
    const auto ask = [this](const QVector<QUuid>& contacts, QJsonObject details) {
        details.insert(QStringLiteral("account"), account());
        details.insert(QStringLiteral("count"), contacts.size());
        m_open.reset();
        return m_store.saveQuestion({QUuid::createUuid(), QuestionKind::GoneFromWavelog, contacts, details, m_setup.now, {}});
    };
    if (uids.size() >= kManyMissing) {
        const QString words = QStringLiteral("%1 contacts are gone from Wavelog at once. Check Wavelog first: they may have been "
                                             "removed by mistake, or this key may no longer see them.").arg(uids.size());
        if (!ask(uids, {{"checkFirst", true}, {"words", words}, {"calls", QJsonArray::fromStringList(calls.mid(0, kSamples))}})) {
            return false;
        }
        ++run.questions;
    } else {
        for (qsizetype i = 0; i < uids.size(); ++i) {
            if (!ask({uids.at(i)}, {{"call", calls.at(i)}, {"at", times.at(i)}})) { return false; }
            ++run.questions;
        }
    }
    for (const QUuid& uid : std::as_const(uids)) {
        if (const auto open = questionOf(uid); open && !close(*open, QString::fromLatin1(kSettled))) { return false; }
    }
    // A correction of one that is not there has nowhere to go. All of it goes
    // when the answer is to put the contact back.
    for (qsizetype i = 0; i < uids.size(); i += kBatch) {
        const bool ok = m_queue.write([&] {
            for (const QUuid& uid : uids.mid(i, kBatch)) {
                if (!m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE service=? AND destination=? AND uid=? AND action='change'"),
                                 {m_queue.m_service, m_queue.m_destination, text(uid)})) { return false; }
            }
            return true;
        });
        if (!ok) { return false; }
    }
    return true;
}

// Questions that nobody has to answer any more. With `notThere`, also those
// about contacts that Wavelog has again or that are gone here too.
bool WavelogReceive::closeStale(const QSet<QUuid>* notThere)
{
    const QVector<LogQuestion> open = openQuestions();
    for (const LogQuestion& one : open) {
        const bool isOurs = one.details.value(QStringLiteral("account")).toString() == account();
        const bool isOver = !isOurs || (notThere && one.kind == QuestionKind::GoneFromWavelog
            && std::none_of(one.contacts.cbegin(), one.contacts.cend(), [&](const QUuid& uid) { return notThere->contains(uid); }));
        if (isOver && !close(one, QString::fromLatin1(kSettled))) { return false; }
    }
    return true;
}

bool WavelogReceive::finish(WavelogRun& run)
{
    if (run.whole && (!closeStale(&run.notThere) || !askAboutMissing(run))) { return false; }
    if (!run.removed.isEmpty()) {
        const bool ok = m_queue.write([&] {
            return std::all_of(run.removed.cbegin(), run.removed.cend(), [this](const QUuid& uid) {
                return m_queue.run(QStringLiteral("UPDATE wavelog_links SET reported='' WHERE destination=? AND uid=?"),
                                   {m_setup.place, text(uid)});
            });
        });
        if (!ok) { return false; }
    }
    const auto known = m_links.state();
    if (!known) { return false; }
    const qint64 now = m_setup.now.toSecsSinceEpoch();
    const qint64 last = run.contacts.isEmpty() ? 0 : run.contacts.lastKey();
    QJsonObject news{{"lookedAt", now}, {"seen", std::max(known->value(QStringLiteral("seen")).toInteger(), last)}};
    if (run.whole) {
        news.insert(QStringLiteral("readAt"), now);
        news.insert(QStringLiteral("left"), run.unsure);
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
    if (!*ours) {
        out.refused = QStringLiteral("This contact is no longer in the log.");
        return out;
    }
    if (link && WavelogCompare::isAnother(link->wavelog, WavelogFields::ofWavelog(reported))) {
        out.isAnother = true;
        return out;
    }
    if (!link && (*ours)->deleted) {
        // One that Wavelog had already is not ours to delete there.
        if (!m_links.untried(contact)) { return std::nullopt; }
        out.contact.deleted = true;
        return out;
    }
    out.callBefore = link ? link->wavelog.value(QStringLiteral("call")) : QString();
    std::optional<Prepared> one = prepare(contact.uid, **ours, reported, link);
    if (!one || !WavelogCompare::isWhole(WavelogFields::ofWavelog(reported))) {
        out.refused = QStringLiteral("Wavelog did not say enough about this contact, so nothing was sent.");
        return out;
    }
    if (one->isNews) {
        QVector<Prepared> batch{*one};
        if (!commit(batch)) { return std::nullopt; }
        if (batch.isEmpty()) {
            out.refused = m_reasons.value(0);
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

bool WavelogReceive::startLook(WavelogLook& look)
{
    const auto links = m_queue.rows(QStringLiteral("SELECT contact_number,uid,reported FROM wavelog_links WHERE destination=? AND reported<>''"),
                                    {m_setup.place});
    if (!links) { return false; }
    QSet<qint64> numbers;
    for (const QVariantList& row : *links) {
        const qint64 number = row.at(0).toLongLong();
        look.links.insert(QUuid(row.at(1).toString()), number);
        numbers.insert(number);
    }
    for (auto it = look.contacts.cbegin(); it != look.contacts.cend(); ++it) {
        if (!numbers.contains(it.key())) { look.theirs.append(it.key()); }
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
    if (look.phase == 0) {
        ++look.phase;
        return startLook(look) || fail();
    }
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
            look.locations.append(LogbookStore::fieldsIn(adif).value(kLocation).trimmed());
        }
        look.phase += rows->size() < kBatch ? 1 : 0;
        return true;
    }
    if (look.phase == 2) {
        const qsizetype end = std::min<qsizetype>(look.at + kBatch, look.theirs.size());
        for (; look.at < end; ++look.at) {
            look.theirsValues.append(WavelogFields::ofWavelog(look.contacts.value(look.theirs.at(look.at))));
        }
        look.phase += look.at < look.theirs.size() ? 0 : 1;
        return true;
    }
    look.found = WavelogCompare::compareLogs(look.oursValues, look.theirsValues);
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

bool WavelogReceive::match(WavelogLook& look)
{
    const auto fail = [&look] {
        look.failed = true;
        return false;
    };
    if (look.stopped || look.failed) { return false; }
    const WavelogCompare::FirstLook& found = look.found;
    const qsizetype pairs = found.same.size() + found.different.size();
    const qsizetype adds = pairs + (look.bringIn ? found.onlyWavelog.size() : 0);
    const qsizetype sends = adds + found.onlyHere.size();
    const qsizetype all = sends + found.unsure.ours.size();
    if (look.at < all) {
        QVector<Prepared> batch;
        QVector<QUuid> send, leave;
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
                const auto one = newContact(number, look.contacts.value(number), look.stations);
                if (!one) { return fail(); }
                batch.append(*one);
            } else if (i < sends) {
                const qsizetype place = found.onlyHere.at(i - adds);
                const bool isNotSent = map.value(look.locations.at(place)).toString() == kDoNotSend;
                (look.send && !isNotSent ? send : leave).append(look.ours.at(place));
            } else {
                leave.append(look.ours.at(found.unsure.ours.at(i - sends)));
            }
        }
        if (!batch.isEmpty() && !commit(batch)) { return fail(); }
        for (const Prepared& one : std::as_const(batch)) {
            one.kind == Prepared::Added ? ++look.broughtIn : ++look.linked;
            look.questions += one.ask ? 1 : 0;
        }
        const bool ok = (send.isEmpty() && leave.isEmpty()) || m_queue.write([&] {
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
    if (!closeStale(nullptr)
        || !m_links.remember({{"compared", true}, {"floor", last}, {"seen", last}, {"lookedAt", now}, {"readAt", now},
                              {"left", found.unsure.theirs.size()}})) { return fail(); }
    return false;
}

std::optional<WavelogReceive::Asked> WavelogReceive::asked(const QUuid& question, const QString& choice)
{
    Asked out;
    const bool merges = choice == u"merge";
    for (const LogQuestion& one : openQuestions()) {
        if (one.id == question) { out.question = one; }
    }
    if (!m_store.error().isEmpty()) { return std::nullopt; }
    if (out.question.id.isNull()) {
        const auto rows = m_queue.rows(QStringLiteral("SELECT answer FROM questions WHERE id=?"), {text(question)});
        if (!rows) { return std::nullopt; }
        const QString before = rows->isEmpty() ? QString() : rows->first().first().toString();
        out.answered = !before.isEmpty() && before == choice;
        out.reason = rows->isEmpty()  ? QStringLiteral("That question is no longer in the log.")
            : before.isEmpty()        ? QStringLiteral("This question cannot be answered like that.")
                                      : QStringLiteral("This question was already answered.");
        return out;
    }
    if (merges != (out.question.kind == QuestionKind::BothChanged)) {
        out.reason = QStringLiteral("This question cannot be answered like that.");
        return out;
    }
    if (out.question.details.value(QStringLiteral("account")).toString() != account()) {
        out.reason = QStringLiteral("This question is about another Wavelog than the one in use.");
        return out;
    }
    for (const QUuid& uid : std::as_const(out.question.contacts)) {
        const auto ours = oursOf(uid);
        const auto link = m_links.linkOf(uid);
        if (!ours || !link) { return std::nullopt; }
        if (!*ours || (*ours)->deleted || !*link || (*link)->gone) { continue; } // That was settled in another way.
        out.contacts.append({uid, (*link)->number, (*link)->wavelog, false});
    }
    return out;
}

WavelogReceive::Outcome WavelogReceive::merge(const Asked& asked, const QJsonObject& reported, const QJsonObject& picks,
                                              const QString& shownState)
{
    const QUuid uid = asked.contacts.value(0).uid;
    const auto ours = oursOf(uid);
    const auto link = m_links.linkOf(uid);
    if (!ours || !link) { return {}; }
    if (!*ours || !*link) { return {false, QStringLiteral("This contact is no longer in the log.")}; }
    if (WavelogCompare::isAnother((*link)->wavelog, WavelogFields::ofWavelog(reported))) {
        return {false, QStringLiteral("This contact is no longer in Wavelog. Nothing was changed.")};
    }
    std::optional<Prepared> now = prepare(uid, **ours, reported, *link);
    if (!now || !WavelogCompare::isWhole(WavelogFields::ofWavelog(reported))) { return {false, QStringLiteral("Wavelog did not say enough about this contact. Nothing was changed.")}; }
    const QString state = asked.question.details.value(QStringLiteral("state")).toString();
    if (now->link.asked != (*link)->asked || (!shownState.isEmpty() && shownState != state)) {
        QVector<Prepared> batch{*now};
        if (now->isNews && !commit(batch)) { return {}; }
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
    if (!commit(batch, title)) { return {}; }
    if (batch.isEmpty()) { return {false, m_reasons.value(0)}; }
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

bool WavelogReceive::putBack(const QVector<QUuid>& contacts)
{
    return m_queue.write([&] {
        for (const QUuid& uid : contacts) {
            // Its number there is of no more use, so it is added like a new one.
            if (!m_queue.run(QStringLiteral("UPDATE wavelog_links SET reported='' WHERE destination=? AND uid=?"),
                             {m_setup.place, text(uid)})
                || !m_queue.run(QStringLiteral("INSERT INTO service_queue(service,destination,uid,action) VALUES(?,?,?,'add') "
                                               "ON CONFLICT(service,destination,uid) DO UPDATE SET action='add',tried=NULL,last_refusal=NULL"),
                                {m_queue.m_service, m_queue.m_destination, text(uid)})) { return false; }
        }
        return true;
    });
}

// The one place that deletes a contact because of Wavelog.
bool WavelogReceive::deleteHere(const QVector<QUuid>& contacts, int ofAll)
{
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
        if (!ours) { return false; }
        if (*ours && !(*ours)->deleted) { set.changes.append({uid, LogAction::Delete, (*ours)->rev, {}}); }
    }
    if (set.changes.isEmpty()) { return true; }
    if (m_setup.backups) {
        // Of all that this answer deletes, before the first of it.
        ChangeSet whole = set;
        while (whole.changes.size() < ofAll) { whole.changes.append({QUuid::createUuid(), LogAction::Delete, 0, {}}); }
        m_setup.backups->beforeChange(m_store, whole, m_setup.now);
    }
    const ApplyResult result = m_store.apply(set);
    if (result.status == ApplyResult::Status::Failed || result.status == ApplyResult::Status::Refused) { return false; }
    return m_queue.write([&] {
        for (const QUuid& uid : contacts) {
            const QVariantList key{m_queue.m_service, m_queue.m_destination, text(uid)};
            if (!m_queue.run(QStringLiteral("UPDATE wavelog_links SET reported='' WHERE destination=? AND uid=?"),
                             {m_setup.place, text(uid)})
                || !m_queue.run(QStringLiteral("DELETE FROM service_queue WHERE service=? AND destination=? AND uid=?"), key)) { return false; }
        }
        return true;
    });
}

QJsonArray WavelogReceive::locations()
{
    const QJsonObject map = m_links.state().value_or(QJsonObject()).value(kStations).toObject();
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
        if (!ours.contains(it.key())) { return QStringLiteral("That station location is no longer in this log."); }
        const bool isNotSent = it.value().toString() == kDoNotSend;
        if (!isNotSent && !it.value().isNull() && !stations.contains(it.value().toInt())) {
            return QStringLiteral("That station location is not in this Wavelog. Choose another one.");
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
    if (!known) { return std::nullopt; }
    const QJsonValue goes = known->value(kStations).toObject().value(location);
    if (goes.toString() == kDoNotSend) { return Station{-1, {}}; }
    if (goes.toInt() > 0) { return Station{goes.toInt(), {}}; }
    for (const QJsonObject& one : m_store.locations()) {
        if (one.value(QStringLiteral("id")).toString() == location) {
            return Station{std::nullopt, one.value(QStringLiteral("name")).toString()};
        }
    }
    return Station{std::nullopt, {}};
}

} // namespace NereusSDR
