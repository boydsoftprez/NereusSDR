// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook messages.
#include "LogbookWire.h"
#include "Contests.h"
#include "EqslLog.h"
#include "LotwLog.h"
#include "QrzLogbook.h"
#include "ServiceQueue.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>

namespace NereusSDR::LogbookWire {
namespace {

using Status = ApplyResult::Status;

constexpr auto kUnread = "The Core could not read this logbook request.";
constexpr auto kTooMuch = "This logbook request is too large. Send fewer contacts at a time.";
constexpr auto kTooMuchChange = "This change is too large to save at once.";
constexpr auto kUnreadChange = "The Core could not read this change.";
constexpr auto kMakeAgain = "This copy of the logbook no longer matches the Core and has to be copied again.";
constexpr auto kEarlierFailed = "An earlier change could not be saved, so this one was not tried.";

QByteArray bytesOf(const QJsonObject& json) { return QJsonDocument(json).toJson(QJsonDocument::Compact); }
QString textOf(const QJsonObject& json) { return QString::fromUtf8(bytesOf(json)); }
QString textOf(const QUuid& id) { return id.isNull() ? QString() : id.toString(QUuid::WithoutBraces); }
QString textOf(const QDateTime& at) { return at.isValid() ? at.toUTC().toString(Qt::ISODate) : QString(); }

QString nameOf(Status status)
{
    switch (status) {
    case Status::Applied: return QStringLiteral("applied");
    case Status::AlreadyApplied: return QStringLiteral("already");
    case Status::Kept: return QStringLiteral("kept");
    case Status::Refused: return QStringLiteral("refused");
    case Status::Failed: break;
    }
    return QStringLiteral("failed");
}

QString resync()
{
    return textOf(QJsonObject{{"v", kVersion}, {"error", QString::fromLatin1(kMakeAgain)}, {"resync", true}});
}

// Why nothing can be shared from this log, or empty. One that could not be
// upgraded has no history to share and cannot keep a device's identities, and
// what a damaged one holds must not replace a device's good copy.
QString problemWith(LogbookStore& store)
{
    if (!store.upgradeNotice().isEmpty()) { return store.upgradeNotice(); }
    return store.error();
}

// Adds to `rows` until the limits are met. False when this one is left out.
bool fits(QJsonArray& rows, qsizetype& bytes, const QJsonObject& row)
{
    const qsizetype size = bytesOf(row).size() + 1;
    if (rows.size() >= kMaxContacts || (!rows.isEmpty() && bytes + size > kMaxBatchBytes)) { return false; }
    rows.append(row);
    bytes += size;
    return true;
}

Answer exchange(LogbookStore& store, const QJsonObject& request, const Asker& asker)
{
    const qint64 after = request.value("after").toInteger(-1);
    const QJsonArray changes = request.value("changes").toArray();
    if (after < 0 || !request.value("book").isString() || !request.value("changes").isArray()) {
        return {refusal(QString::fromLatin1(kUnread))};
    }
    qsizetype contacts = 0;
    for (const QJsonValue& change : changes) { contacts += change.toObject().value("contacts").toArray().size(); }
    // One change that is too much is refused by itself further down, so that it
    // does not hold up the ones after it for ever.
    const bool tooMuch = changes.size() > kMaxContacts || contacts > kMaxContacts
        || (contacts > 1 && QJsonDocument(changes).toJson(QJsonDocument::Compact).size() > kMaxBatchBytes);
    if (tooMuch && changes.size() > 1) { return {tooLarge(), false, {}}; }
    const QString book = store.book();
    if (book.isEmpty() || !store.upgradeNotice().isEmpty()) { return {refusal(problemWith(store))}; }
    const qint64 known = store.headSeq();
    if (!store.error().isEmpty()) { return {refusal(problemWith(store))}; }
    if (request.value("book").toString() != book) { return {resync()}; }
    // The device is further on than this log, or its last change is not the one
    // that is here under that number. So an older file took this log's place
    // while nobody saw it, and it has to be another log to every device.
    const QUuid last(request.value("last").toString());
    const QVector<LogChange> here = last.isNull() || after == 0 ? QVector<LogChange>() : store.changesSince(after - 1, 1);
    if (!store.error().isEmpty()) { return {refusal(problemWith(store))}; }
    if (after > known || (!here.isEmpty() && here.first().seq == after && here.first().opId != last)) {
        if (!store.startNewBook()) { return {refusal(problemWith(store))}; }
        return {resync()};
    }

    Answer out;
    QJsonArray results;
    bool failed = false;
    for (const QJsonValue& change : changes) {
        std::optional<ChangeSet> set = changeSetFrom(change.toObject());
        ApplyResult result{Status::Refused, 0, QString::fromLatin1(kUnreadChange), {}};
        if (failed) {
            // It may depend on the one that was not saved.
            result = {Status::Failed, 0, QString::fromLatin1(kEarlierFailed), {}};
        } else if (tooMuch) {
            result.reason = QString::fromLatin1(kTooMuchChange);
        } else if (set) {
            set->device = asker.device.name;
            set->deviceId = asker.device.id;
            if (asker.beforeChange) { asker.beforeChange(store, *set); }
            result = store.apply(*set, asker.destination);
        }
        failed = failed || result.status == Status::Failed;
        out.changed = out.changed || result.status == Status::Applied || result.status == Status::Kept;
        results.append(QJsonObject{{"op", change.toObject().value("op").toString()}, {"status", nameOf(result.status)},
                                   {"reason", result.reason}});
    }

    if (!store.upgradeNotice().isEmpty()) {
        // Found to be damaged just now. A device keeps its changes on an error,
        // and lets go of one that was refused.
        out.text = refusal(problemWith(store));
        return out;
    }

    // The head is read first. A change that another part of the program makes
    // after that is sent now or shows as a later head, and is never missed.
    qint64 head = store.headSeq();
    const QVector<LogChange> later = store.changesSince(after, kMaxContacts + 1);
    if (!store.error().isEmpty()) {
        // What was applied is found applied when the device sends it again.
        out.text = refusal(problemWith(store));
        return out;
    }
    QJsonArray rows;
    qsizetype bytes = 0;
    qsizetype sent = 0;
    while (sent < later.size() && fits(rows, bytes, toJson(later.at(sent)))) { ++sent; }
    head = std::max(head, later.isEmpty() ? known : later.last().seq);
    const bool more = sent < later.size();
    QJsonObject reply{{"v", kVersion}, {"type", "exchange"}, {"book", book}, {"head", head}, {"more", more},
                      {"results", results}, {"changes", rows}};
    if (!more) {
        // They may be about contacts that the device has only now.
        QJsonArray questions;
        for (const LogQuestion& question : store.openQuestions().mid(0, kMaxQuestions)) { questions.append(toJson(question)); }
        reply.insert("questions", questions);
    }
    out.text = textOf(reply);
    return out;
}

Answer snapshot(LogbookStore& store, const QJsonObject& request)
{
    const qint64 after = request.value("after").toInteger(-1);
    if (after < 0) { return {refusal(QString::fromLatin1(kUnread))}; }
    const QString book = store.book();
    if (book.isEmpty() || !store.upgradeNotice().isEmpty()) { return {refusal(problemWith(store))}; }
    // Before the rows, so that a contact that changes from here on is either
    // in them or among the changes after this head.
    const qint64 head = store.headSeq();
    if (!store.error().isEmpty()) { return {refusal(problemWith(store))}; }
    const QVector<LogbookStore::CopyRow> contacts = store.rowsToCopy(after, kMaxContacts + 1);
    if (!store.error().isEmpty()) { return {refusal(problemWith(store))}; }
    QJsonArray rows;
    qsizetype bytes = 0;
    qsizetype sent = 0;
    for (; sent < contacts.size(); ++sent) {
        const LogbookStore::CopyRow& contact = contacts.at(sent);
        QString adif = QString::fromUtf8(contact.adif);
        if (adif.toUtf8() != contact.adif) {
            // Not UTF-8, as other programs write it. The lengths in the record
            // count bytes, so it is written again.
            adif = QString::fromUtf8(LogbookStore::recordFrom(LogbookStore::fieldsIn(contact.adif)));
        }
        if (!fits(rows, bytes, {{"n", contact.number}, {"uid", textOf(contact.uid)}, {"rev", contact.rev},
                                {"deleted", textOf(contact.deletedAt)}, {"adif", adif}})) { break; }
    }
    const qint64 next = sent < contacts.size() ? contacts.at(sent - 1).number : 0;
    return {textOf(QJsonObject{{"v", kVersion}, {"type", "snapshot"}, {"book", book}, {"head", head}, {"rows", rows},
                               {"next", next}})};
}

// What happened to one contact, newest first.
Answer history(LogbookStore& store, const QJsonObject& request)
{
    const QUuid uid(request.value("uid").toString());
    if (uid.isNull()) { return {refusal(QString::fromLatin1(kUnread))}; }
    const QVector<LogChange> changes = store.historyOf(uid);
    if (!problemWith(store).isEmpty()) { return {refusal(problemWith(store))}; }
    QJsonArray rows;
    qsizetype bytes = 0;
    qsizetype sent = 0;
    while (sent < changes.size() && fits(rows, bytes, toJson(changes.at(changes.size() - 1 - sent)))) { ++sent; }
    return {textOf(QJsonObject{{"v", kVersion}, {"type", "history"}, {"ok", true}, {"changes", rows},
                               {"more", sent < changes.size()}})};
}

// Contacts the operator chose go to every logging service that is turned on.
// `destination` is Wavelog's, or empty while that is off. With "names" true
// nothing is sent, and the answer only says which services those are.
Answer sendToServices(LogbookStore& store, const QJsonObject& request, const QString& destination)
{
    if (!store.upgradeNotice().isEmpty()) { return {refusal(problemWith(store))}; }
    const QString wavelog = QStringLiteral("wavelog");
    QJsonArray services;
    if (!destination.isEmpty()) { services.append(wavelog); }
    struct Log {
        const char* service;
        ServiceLog log;
    };
    Log logs[]{{EqslLog::kService, EqslLog(store)}, {LotwLog::kService, LotwLog(store)}, {QrzLogbook::kService, QrzLogbook::logIn(store)}};
    for (Log& one : logs) {
        const std::optional<bool> isOn = one.log.isOn();
        if (!isOn) { return {refusal(problemWith(store))}; }
        if (*isOn) { services.append(QString::fromLatin1(one.service)); }
    }
    if (request.value("names").toBool()) {
        return {textOf(QJsonObject{{"v", kVersion}, {"type", "send"}, {"ok", true}, {"services", services}})};
    }
    QVector<QUuid> contacts;
    for (const QJsonValue& uid : request.value("uids").toArray()) {
        contacts.append(QUuid(uid.toString()));
        if (contacts.last().isNull()) { return {refusal(QString::fromLatin1(kUnread))}; }
    }
    if (contacts.isEmpty()) { return {refusal(QString::fromLatin1(kUnread))}; }
    if (contacts.size() > kMaxContacts) { return {tooLarge()}; }
    if (services.isEmpty()) {
        return {textOf(QJsonObject{{"v", kVersion}, {"type", "send"}, {"ok", false},
                                   {"reason", "No logging service is set up to take contacts."}})};
    }
    // Each contact counts once: it waits for a service, or all have it.
    int waiting = 0, there = 0, missing = 0;
    QStringList to; // Not those that have them all already.
    for (const QUuid& contact : std::as_const(contacts)) {
        ServiceQueue::Added all;
        const auto count = [&all, &to](const QString& service, const std::optional<ServiceQueue::Added>& added) {
            if (!added) { return false; }
            if (added->waiting > 0 && !to.contains(service)) { to.append(service); }
            all.waiting += added->waiting;
            all.there += added->there;
            all.missing += added->missing;
            return true;
        };
        if (!destination.isEmpty() && !count(wavelog, ServiceQueue(store, wavelog, destination).add({contact}))) {
            return {refusal(problemWith(store))};
        }
        for (Log& one : logs) {
            const QString service = QString::fromLatin1(one.service);
            if (services.contains(service) && !count(service, one.log.add({contact}))) {
                return {refusal(problemWith(store))};
            }
        }
        (all.waiting > 0 ? waiting : all.there > 0 ? there : missing) += all.waiting + all.there + all.missing > 0 ? 1 : 0;
    }
    return {textOf(QJsonObject{{"v", kVersion}, {"type", "send"}, {"ok", true}, {"services", services},
                               {"to", QJsonArray::fromStringList(to)}, {"waiting", waiting}, {"there", there}, {"missing", missing}}),
            waiting > 0, {}};
}

// The contest the station is in.
Answer contest(LogbookStore& store, const QJsonObject& request)
{
    if (!store.upgradeNotice().isEmpty()) { return {refusal(problemWith(store))}; }
    QJsonObject reply = ContestBook::answer(store, request, QDateTime::currentDateTimeUtc());
    reply.insert("v", kVersion);
    reply.insert("type", "contest");
    const QString what = request.value("do").toString();
    Answer out{textOf(reply), false, {}};
    out.document = what != u"state" && what != u"number";
    return out;
}

} // namespace

bool isTooLong(const QString& request)
{
    return request.size() > kMaxRequestBytes || request.toUtf8().size() > kMaxRequestBytes;
}

QString tooLarge()
{
    return textOf(QJsonObject{{"v", kVersion}, {"error", QString::fromLatin1(kTooMuch)}, {"tooLarge", true}});
}

QString refusal(const QString& words)
{
    return textOf(QJsonObject{{"v", kVersion},
                              {"error", words.isEmpty() ? QStringLiteral("The Core cannot read its logbook.") : words}});
}

QString serviceReply(const QJsonObject& request, const QJsonObject& answer)
{
    if (answer.value("unknown").toBool()) { return refusal(answer.value("reason").toString()); }
    QJsonObject reply = answer;
    reply.insert("v", kVersion);
    reply.insert("type", request.value("type"));
    return textOf(reply);
}

QJsonObject readReply(const QString& text)
{
    const QJsonObject json = QJsonDocument::fromJson(text.toUtf8()).object();
    if (!json.isEmpty() && !json.contains("error")) { return json; }
    const QString reason = json.value("error").toString();
    QJsonObject out{{"ok", false}, {"reason", reason.isEmpty() ? QStringLiteral("The Core did not answer.") : reason}};
    if (reason == QLatin1StringView(kUnknownRequest)) { out.insert("unknown", true); }
    return out;
}

Answer answer(LogbookStore& store, const QString& request, const Asker& asker)
{
    const QByteArray bytes = request.toUtf8();
    if (bytes.size() > kMaxRequestBytes) { return {tooLarge(), false, {}}; }
    const QJsonObject json = QJsonDocument::fromJson(bytes).object();
    const QString type = json.value("type").toString();
    if (json.value("v").toInt() != kVersion || type.isEmpty()) { return {refusal(QString::fromLatin1(kUnread))}; }
    if (type == "exchange") { return exchange(store, json, asker); }
    if (type == "snapshot") { return snapshot(store, json); }
    if (type == "history") { return history(store, json); }
    if (type == "contest") { return contest(store, json); }
    if (type == "send") { return sendToServices(store, json, asker.destination); }
    return {{}, false, json};
}

std::optional<ChangeSet> changeSetFrom(const QJsonObject& json)
{
    ChangeSet set;
    set.opId = QUuid(json.value("op").toString());
    set.groupId = QUuid(json.value("group").toString());
    set.undoes = QUuid(json.value("undoes").toString());
    set.title = json.value("title").toString().left(kMaxTitle);
    if (!set.title.isEmpty() && set.title.back().isHighSurrogate()) { set.title.chop(1); }
    set.madeAt = QDateTime::fromString(json.value("at").toString(), Qt::ISODate);
    set.offline = json.value("offline").toBool();
    // The only two that a device may name.
    const QString source = json.value("source").toString(QStringLiteral("operator"));
    if (source == LogbookStore::nameOf(LogSource::Import)) {
        set.source = LogSource::Import;
    } else if (source != LogbookStore::nameOf(LogSource::Operator)) {
        return std::nullopt;
    }
    // A name that is there and is not one would otherwise mean "none".
    if (set.opId.isNull() || set.groupId.isNull() != json.value("group").toString().isEmpty()
        || set.undoes.isNull() != json.value("undoes").toString().isEmpty()) { return std::nullopt; }
    const QJsonArray contacts = json.value("contacts").toArray();
    if (contacts.isEmpty() == set.undoes.isNull()) { return std::nullopt; } // An undo names no contacts.
    for (const QJsonValue& item : contacts) {
        const QJsonObject contact = item.toObject();
        const std::optional<LogAction> action = LogbookStore::actionNamed(contact.value("action").toString());
        ContactChange change;
        change.uid = QUuid(contact.value("uid").toString());
        if (!action || change.uid.isNull()) { return std::nullopt; }
        change.action = *action;
        change.baseRev = std::max<qint64>(0, contact.value("base").toInteger(0));
        const QJsonObject fields = contact.value("fields").toObject();
        for (auto field = fields.constBegin(); field != fields.constEnd(); ++field) {
            if (!field.value().isString()) { return std::nullopt; }
            change.fields.insert(field.key(), field.value().toString());
        }
        set.changes.append(change);
    }
    return set;
}

QJsonObject toJson(const ChangeSet& set)
{
    QJsonArray contacts;
    for (const ContactChange& change : set.changes) {
        QJsonObject fields;
        for (auto field = change.fields.constBegin(); field != change.fields.constEnd(); ++field) {
            fields.insert(field.key(), field.value());
        }
        contacts.append(QJsonObject{{"uid", textOf(change.uid)}, {"action", LogbookStore::nameOf(change.action)},
                                    {"base", change.baseRev}, {"fields", fields}});
    }
    const LogSource source = set.source == LogSource::Import ? LogSource::Import : LogSource::Operator;
    QJsonObject json{{"op", textOf(set.opId)}, {"group", textOf(set.groupId)}, {"undoes", textOf(set.undoes)},
                     {"title", set.title}, {"at", textOf(set.madeAt)}, {"source", LogbookStore::nameOf(source)},
                     {"contacts", contacts}};
    if (set.offline) { json.insert("offline", true); }
    return json;
}

std::optional<LogChange> changeFrom(const QJsonObject& json)
{
    LogChange change;
    change.seq = json.value("seq").toInteger();
    change.uid = QUuid(json.value("uid").toString());
    change.rev = json.value("rev").toInteger();
    const std::optional<LogAction> action = LogbookStore::actionNamed(json.value("action").toString());
    if (change.seq <= 0 || change.uid.isNull() || change.rev <= 0 || !action) { return std::nullopt; }
    change.action = *action;
    const QJsonObject fields = json.value("fields").toObject();
    for (auto field = fields.constBegin(); field != fields.constEnd(); ++field) {
        const QJsonArray values = field.value().toArray();
        change.fields.insert(field.key(), {values.at(0).toString(), values.at(1).toString()});
    }
    change.at = QDateTime::fromString(json.value("received").toString(), Qt::ISODate);
    change.madeAt = QDateTime::fromString(json.value("at").toString(), Qt::ISODate);
    if (!change.at.isValid()) { return std::nullopt; }
    change.device = json.value("device").toString();
    change.source = LogbookStore::sourceNamed(json.value("source").toString());
    change.groupId = QUuid(json.value("group").toString());
    change.opId = QUuid(json.value("op").toString());
    change.undoes = QUuid(json.value("undoes").toString());
    change.title = json.value("title").toString();
    return change;
}

QJsonObject toJson(const LogQuestion& question)
{
    QJsonArray contacts;
    // One question can be about thousands, and `details` has their count.
    for (const QUuid& uid : question.contacts.mid(0, kMaxQuestionContacts)) { contacts.append(textOf(uid)); }
    return {{"id", textOf(question.id)}, {"kind", LogbookStore::nameOf(question.kind)}, {"contacts", contacts},
            {"details", question.details}, {"at", textOf(question.askedAt)}};
}

std::optional<LogQuestion> questionFrom(const QJsonObject& json)
{
    LogQuestion question;
    question.id = QUuid(json.value("id").toString());
    const std::optional<QuestionKind> kind = LogbookStore::questionNamed(json.value("kind").toString());
    for (const QJsonValue& uid : json.value("contacts").toArray()) { question.contacts.append(QUuid(uid.toString())); }
    if (question.id.isNull() || !kind || question.contacts.isEmpty()) { return std::nullopt; }
    question.kind = *kind;
    question.details = json.value("details").toObject();
    question.askedAt = QDateTime::fromString(json.value("at").toString(), Qt::ISODate);
    return question;
}

QJsonObject toJson(const LogChange& change)
{
    QJsonObject fields;
    for (auto field = change.fields.constBegin(); field != change.fields.constEnd(); ++field) {
        fields.insert(field.key(), QJsonArray{field.value().first, field.value().second});
    }
    return {{"seq", change.seq}, {"uid", textOf(change.uid)}, {"rev", change.rev},
            {"action", LogbookStore::nameOf(change.action)}, {"fields", fields}, {"at", textOf(change.madeAt)},
            {"received", textOf(change.at)},
            {"device", change.device}, {"source", LogbookStore::nameOf(change.source)},
            {"group", textOf(change.groupId)}, {"op", textOf(change.opId)}, {"undoes", textOf(change.undoes)},
            {"title", change.title}};
}

} // namespace NereusSDR::LogbookWire
