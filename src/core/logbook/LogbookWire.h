// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook messages.
#pragma once
#include "core/LogbookStore.h"
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QJsonObject>
#include <QString>

#include <functional>
#include <optional>

namespace NereusSDR::LogbookWire {

// Version 2 of what a device and the Core say to each other about the log, as
// the text of logbook.exchange.v2. docs/architecture/2026-09-23-station-link-v1.md
// describes every message.
constexpr int kVersion = 2;

// One request may change this many contacts, in changes that together take
// this many bytes, and be this long. One contact alone may take more. A reply's contacts or changes stop at the
// same two limits, but one is always sent, however large it is.
constexpr int kMaxContacts = LogbookStore::kBatch;
constexpr qsizetype kMaxBatchBytes = 192 * 1024;
constexpr qsizetype kMaxRequestBytes = 256 * 1024;
constexpr int kMaxTitle = 200; // Characters. A longer title is cut.

// Who asks. The Core fills this in from the pairing. Nothing in a message says
// who sent it, and a message that tries is not listened to.
struct Asker {
    LogDevice device;
    // Where new contacts are to be uploaded, as LogbookStore::apply takes it.
    QString destination;
    // Runs before each change set is applied. For the backup.
    std::function<void(LogbookStore& store, const ChangeSet& set)> beforeChange;
};

struct Answer {
    QString text;
    bool changed{false}; // The log was changed.
    // Set, with no text, for a request that LogbookService::request answers.
    QJsonObject forService{};
    bool document{false}; // What LogbookFacade says is different, and the contacts are not.
};

// On the log's thread. A request that is too long is not parsed.
NEREUS_CORE_EXPORT Answer answer(LogbookStore& store, const QString& request, const Asker& asker);
// Longer than kMaxRequestBytes, and what is answered then. It has "tooLarge",
// so a device that sent one change alone knows that it is that change.
NEREUS_CORE_EXPORT bool isTooLong(const QString& request);
NEREUS_CORE_EXPORT QString tooLarge();
// {"v":2,"error":words}, for a request that was not answered. It names no
// change, so a device keeps everything it was sending.
NEREUS_CORE_EXPORT QString refusal(const QString& words);
// To a request that this version does not know. readReply() marks it with
// "unknown", so a window can say what the Core lacks.
constexpr char kUnknownRequest[] = "This logbook does not know that request.";
// What LogbookService::request answered, as the reply to `request`.
NEREUS_CORE_EXPORT QString serviceReply(const QJsonObject& request, const QJsonObject& answer);

// One entry of a request's "changes". Nothing when it cannot be read.
NEREUS_CORE_EXPORT std::optional<ChangeSet> changeSetFrom(const QJsonObject& json);
// What a device was answered to a request of the service's: the answer, or one
// with "ok" false and the "reason" where there was an error.
NEREUS_CORE_EXPORT QJsonObject readReply(const QString& text);

NEREUS_CORE_EXPORT QJsonObject toJson(const ChangeSet& set);
// One entry of a reply's "changes".
NEREUS_CORE_EXPORT QJsonObject toJson(const LogChange& change);
NEREUS_CORE_EXPORT std::optional<LogChange> changeFrom(const QJsonObject& json);
// One entry of a reply's "questions", which are all those that are open, oldest
// first, up to kMaxQuestions.
constexpr int kMaxQuestions = 100;
constexpr int kMaxQuestionContacts = 20; // Of each, the first ones.
NEREUS_CORE_EXPORT QJsonObject toJson(const LogQuestion& question);
NEREUS_CORE_EXPORT std::optional<LogQuestion> questionFrom(const QJsonObject& json);

} // namespace NereusSDR::LogbookWire
