// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of what eQSL has and is to get.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceQueue.h"

#include <QDateTime>
#include <QSet>
#include <QString>
#include <QVector>

#include <optional>

namespace NereusSDR {

class LogbookStore;

// What the log keeps for eQSL beside the queue: whether contacts are sent and
// from which on, the location nicknames, what eQSL has, and how far its inbox
// was read. For the log's thread: make one for each use. Where a function
// returns false or nothing, the store's error() says why.
class NEREUS_CORE_EXPORT EqslLog {
public:
    static constexpr auto kService = "eqsl";
    static constexpr auto kDestination = "https://www.eqsl.cc";

    explicit EqslLog(LogbookStore& store) : m_store(store) {}

    // Sending is off until it is turned on.
    std::optional<bool> isOn();
    // How many contacts from before `today` eQSL has not had yet.
    std::optional<int> older(const QDateTime& today);
    // Sends the contacts from `today` on or, with `older`, all that are in the
    // log now too. What was waiting is looked at anew.
    bool turnOn(const QDateTime& today, bool older);
    bool turnOff();
    // Puts what is new in the log in the queue, up to LogbookStore::kBatch
    // contacts at a time. True when there is more. Contacts from a file or
    // from another service are only sent when they were there as `older`.
    std::optional<bool> takeNew();

    // A station location as contacts name it, or an empty name for those that
    // name none, and what eQSL calls it. Nothing is sent without a nickname.
    struct Place {
        QString name, nickname;
        int waiting{0};
    };
    std::optional<QVector<Place>> places();
    bool setNickname(const QString& place, const QString& nickname);

    struct Batch {
        QString nickname; // Of all of them.
        QVector<ServiceQueue::Contact> contacts;
    };
    // Up to `most` contacts to send in one request, without those whose
    // nickname is one of `notThese`. Empty when there are none.
    std::optional<Batch> nextBatch(const QSet<QString>& notThese, int most);
    // eQSL has these, so they are not sent another time.
    bool sent(const QVector<ServiceQueue::Contact>& contacts, const QDateTime& now);

    // Where the inbox of a nickname was read to, as eQSL takes it.
    static QString inbox(const QString& nickname) { return QStringLiteral("inbox#") + nickname; }
    std::optional<QString> since(const QString& nickname);
    bool setSince(const QString& nickname, const QString& since);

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
    std::optional<QString> resume(const QString& destination);
    bool setResume(const QString& destination, const QString& resume);
    LogbookStore& m_store;
};

} // namespace NereusSDR
