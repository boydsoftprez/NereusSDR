// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook messages.
#include "LogbookWire.h"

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
    if (request.value("book").toString() != book || after > known) { return {resync()}; }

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
    out.text = textOf(QJsonObject{{"v", kVersion}, {"type", "exchange"}, {"book", book}, {"head", head},
                                  {"more", sent < later.size()},
                                  {"results", results}, {"changes", rows}});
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

Answer answer(LogbookStore& store, const QString& request, const Asker& asker)
{
    const QByteArray bytes = request.toUtf8();
    if (bytes.size() > kMaxRequestBytes) { return {tooLarge(), false, {}}; }
    const QJsonObject json = QJsonDocument::fromJson(bytes).object();
    const QString type = json.value("type").toString();
    if (json.value("v").toInt() != kVersion || type.isEmpty()) { return {refusal(QString::fromLatin1(kUnread))}; }
    if (type == "exchange") { return exchange(store, json, asker); }
    if (type == "snapshot") { return snapshot(store, json); }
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
