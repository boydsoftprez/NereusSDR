// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of what a logging service has and is to get.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceQueue.h"

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

namespace NereusSDR {

class LogbookStore;

// What the log keeps for one service beside its queue: whether contacts are
// sent and from which on, what the service has, and how far it was read. For
// the log's thread: make one for each use. Where a function returns false or
// nothing, the store's error() says why.
class NEREUS_CORE_EXPORT ServiceLog {
public:
    // A record with one of `marks` in it was sent by another program. A service
    // that has a contact for some other reason says so in `lacks`, SQL about
    // `c`, a contact.
    ServiceLog(LogbookStore& store, const QString& service, const QString& destination, const QStringList& marks,
               const QString& lacks = {});

    // Sending is off until it is turned on.
    std::optional<bool> isOn();
    // How many contacts from before `today` the service has not had yet.
    std::optional<int> older(const QDateTime& today);
    // Sends the contacts from `today` on or, with `older`, all that are in the
    // log now too. What was waiting is looked at anew.
    bool turnOn(const QDateTime& today, bool older);
    bool turnOff();
    // Puts what is new in the log in the queue, up to LogbookStore::kBatch
    // contacts at a time. True when there is more. Contacts from a file or
    // from another service are only sent when they were there as `older`.
    std::optional<bool> takeNew();

    // A contact the service has, so it is not sent another time.
    struct Sent {
        QUuid uid;
        qint64 rev{0};  // As it was sent. 0 when that is not known.
        QString number; // The service's own.
    };
    bool sent(const QVector<Sent>& contacts, const QDateTime& now);
    // The number the service gave a contact, or empty.
    std::optional<QString> numberOf(const QUuid& uid);
    // Those that were corrected or deleted here after they were sent, the
    // latest contact first. Marks of confirmations are no corrections.
    struct Changed {
        QUuid uid;
        bool deleted{false};
    };
    std::optional<QVector<Changed>> changedSince();

    std::optional<QString> resume(const QString& destination);
    bool setResume(const QString& destination, const QString& resume);

protected:
    LogbookStore& m_store;
    const QString m_service, m_destination;

private:
    struct Sending {
        bool on{false};
        qint64 from{0};    // Seconds. No contact from before this.
        qint64 after{0};   // The last contact that was looked at.
        qint64 olderTo{0}; // The last one that was in the log when it was turned on.
    };
    std::optional<Sending> sending();
    bool save(const Sending& sending);
    bool clearQueue();
    QString m_notSent; // SQL about `c`, a contact.
};

} // namespace NereusSDR
