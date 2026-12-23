// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of what LoTW has and is to get.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/TqslRunner.h"

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVector>

#include <optional>

namespace NereusSDR {

class LogbookStore;

// What the log keeps for LoTW beside the queue: whether contacts are sent and
// from which on, the TQSL station location of each location, what is lent to a
// computer with TQSL, what LoTW has, and how far its confirmations were read.
// For the log's thread: make one for each use. Where a function returns false
// or nothing, the store's error() says why.
class NEREUS_CORE_EXPORT LotwLog {
public:
    static constexpr auto kService = "lotw";
    static constexpr auto kDestination = "https://lotw.arrl.org";
    // Where ServiceQueue keeps how reading the confirmations went.
    static constexpr auto kConfirmations = "confirmations";
    static constexpr int kMostLent = 500;
    static constexpr int kLeaseSec = 15 * 60;

    explicit LotwLog(LogbookStore& store) : m_store(store) {}

    // Sending is off until it is turned on.
    std::optional<bool> isOn();
    // How many contacts from before `today` were not sent to LoTW yet.
    std::optional<int> older(const QDateTime& today);
    // Sends the contacts from `today` on or, with `older`, all that are in the
    // log now too.
    bool turnOn(const QDateTime& today, bool older);
    bool turnOff();
    // Puts what is new in the log in the queue, up to LogbookStore::kBatch
    // contacts at a time. True when there is more. Contacts from a file or
    // from another service are only sent when they were there as `older`.
    std::optional<bool> takeNew();

    // A station location as contacts name it, or an empty name for those that
    // name none.
    struct Place {
        QString name;
        // The station location in TQSL. An empty one is "Do not send", and none
        // is that the operator has not chosen yet. Neither is ever lent.
        std::optional<QString> tqsl;
        int waiting{0};
    };
    std::optional<QVector<Place>> places();
    bool setPlace(const QString& place, const std::optional<QString>& tqsl);

    // How sending with one TQSL station location goes.
    struct Course {
        QString tqsl;
        std::optional<TqslOutcome::Kind> last; // How the last run ended.
        QDateTime nextTry;                     // Invalid when there is no wait.
        QDateTime lastSuccess;
        int ready{0};      // Contacts that can be lent now.
        QDateTime lentUntil; // The first lease that ends. Invalid without one.
    };
    // Contacts go once a day, all that are there then: `night` is when the last
    // day began.
    std::optional<QVector<Course>> courses(const QDateTime& now, const QDateTime& night);

    struct Lot {
        QUuid lease;
        QString tqsl;
        QByteArray adif;
        int contacts{0};
        QDateTime until;
    };
    // Lends contacts of one of these TQSL station locations, or of any. No
    // contact is lent twice at a time. Null, without an error, when there are
    // none now.
    std::optional<Lot> lend(const QDateTime& now, const QDateTime& night, const std::optional<QStringList>& tqsl);
    enum class Settled {
        Done,
        Before,    // This was reported already.
        LentAgain, // It ended, and another computer has some of these now.
        Unknown
    };
    // How the run with that lease ended. One that ended late still counts while
    // nobody else has any of its contacts. A contact that was changed meanwhile
    // is sent again.
    std::optional<Settled> settle(const QUuid& lease, TqslOutcome::Kind kind, const QDateTime& now, const QDateTime& night);
    // The operator wants everything to be sent now.
    bool sendNow();

    // The last date that LoTW gave, or empty for all confirmations.
    std::optional<QString> since();
    bool setSince(const QString& since);

private:
    struct Sending {
        bool on{false};
        qint64 from{0};    // Seconds. No contact from before this.
        qint64 after{0};   // The last contact that was looked at.
        qint64 olderTo{0}; // The last one that was in the log when it was turned on.
        qint64 day{0};     // When the day began whose contacts may go.
        qint64 upTo{0};    // The last of them.
    };
    std::optional<Sending> sending();
    bool save(const Sending& sending);
    bool run(const QString& sql, const QVariantList& values = {});
    // All of it or nothing.
    template <class F> bool write(F changes);
    bool clearQueue();
    std::optional<QString> resume(const QString& destination);
    bool storeResume(const QString& destination, const QString& resume);
    LogbookStore& m_store;
};

} // namespace NereusSDR
