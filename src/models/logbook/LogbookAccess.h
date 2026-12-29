// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook access.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QJsonObject>
#include <QObject>

#include <functional>

namespace NereusSDR {

class LogbookWorker;

// The station log as the rest of a window uses it, the same whether the log is
// this program's own or a paired Core's. Used on the main thread, where every
// answer comes back.
class NEREUS_CORE_EXPORT LogbookAccess : public QObject {
    Q_OBJECT
public:
    // Of the Core. Contacts can be read, added and changed in every state; what
    // the Core does not take yet waits.
    enum class State { Ready, NeedsNewerCore, NotConnected };

    using QObject::QObject;

    virtual State state() const = 0;
    // Why Core requests cannot be made now, for the operator. Empty when they can.
    virtual QString unavailableReason() const = 0;
    // This computer's copy, or the log itself. Read from it, and change it with
    // apply() and undo() only. Null in a window without a log.
    virtual LogbookWorker* log() const = 0;
    // Changes that the Core has not confirmed.
    virtual int waiting() const = 0;
    // The state of the station's log as LogbookFacade describes it, with
    // "waiting" as above, "problem" when the copy here has one, and "notices",
    // the latest things the Core did not do, newest last. "onlyHere" counts the
    // contacts of LogbookStore::onlyHere(), when there are any.
    virtual QJsonObject document() const = 0;
    // Saves here at once, also without a Core. A set without an identity gets one.
    virtual void apply(ChangeSet set, std::function<void(ApplyResult)> done) = 0;
    virtual void undo(const QUuid& groupId, std::function<void(ApplyResult)> done) = 0;
    // A request that only the Core can answer: a logbook.exchange.v2 request
    // without "v". The answer has "ok" and, when that is false, a "reason".
    // "unknown" says that the Core does not know the request, and "unanswered"
    // that it was sent and the Core may have done it.
    virtual void ask(const QJsonObject& request, std::function<void(QJsonObject)> done) = 0;
    // Something wrote to the log's file without this.
    virtual void wake() = 0;

signals:
    void changed();         // A contact, or its history.
    void documentChanged();
    void stateChanged();
};

} // namespace NereusSDR
