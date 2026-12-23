// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of which contact is which in Wavelog.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceQueue.h"
#include "core/wavelog/WavelogV2Client.h"

#include <QJsonArray>

#include <optional>

namespace NereusSDR {

// Which contact of the log is which in one Wavelog account, and what is known
// of the account. It is all in the log. For the log's thread, like the queue it
// writes together with.
//
// `place` is the account: the address of its version 2 and the number of its
// user. Another account, or another server, has links of its own, and those of
// the one before stay in the log unused.
class NEREUS_CORE_EXPORT WavelogLinks {
public:
    using Values = WavelogFields::Values;
    struct Link {
        qint64 number{0}; // Wavelog's own for the contact.
        Values wavelog;   // What Wavelog last reported.
        // What the log had then, for the fields where that was something else and
        // nobody has to do anything about it: Wavelog fills in or shortens some.
        Values ours;
        // It was deleted in Wavelog because it was deleted here. The number is
        // of no more use, and a restored contact is added again.
        bool gone{false};
        // What both sides agreed on for a field, as the log spells it.
        QString agreed(const QString& field) const { return ours.contains(field) ? ours.value(field) : wavelog.value(field); }
    };
    // Fields that the log has changed since `link`.
    static Values changedHere(const Link& link, const Values& now);

    WavelogLinks(ServiceQueue& queue, const QString& place) : m_queue(queue), m_place(place) {}

    // The operator has answered the first look at both logs. Until then nothing
    // is sent.
    std::optional<bool> logsCompared();
    bool setLogsCompared(bool compared);
    // Corrections and deletions wait where the queue does from now on.
    bool begin();

    // Nothing inside when the contact has no link. Nothing at all when the log
    // cannot say.
    std::optional<std::optional<Link>> linkOf(const QUuid& uid);
    // Whether another contact of ours has this number.
    std::optional<bool> isTaken(qint64 number, const QUuid& except);

    // What is about to be sent. Written first, so that a contact is never added
    // a second time when no answer comes.
    bool trying(const ServiceQueue::Contact& contact, int station);
    struct Tried {
        int station{0};
        Values sent;
    };
    static Tried triedIn(const ServiceQueue::Contact& contact);
    // It was not done, and that is certain.
    bool untried(const ServiceQueue::Contact& contact);

    // Wavelog has `contact` as `reported`. What was changed here since `sent`
    // still waits to be sent as a change, or as a deletion.
    bool linked(const ServiceQueue::Contact& contact, const Values& sent, const QJsonObject& reported, const QDateTime& now);
    // Wavelog has it no more, as it should be.
    bool removed(const ServiceQueue::Contact& contact, const QDateTime& now);
    // Looks for the contact in what Wavelog found, no further than `withinSec`
    // from its time, and links the nearest one.
    enum class Match { Linked, Taken, None };
    struct Found {
        Match match{Match::None};
        QJsonObject contact;
    };
    std::optional<Found> match(const ServiceQueue::Contact& contact, const Values& sent, const QJsonArray& found, int withinSec);

private:
    std::optional<QJsonObject> state();
    bool save(const QJsonObject& state);
    // The log has no such contact any more.
    bool drop(const ServiceQueue::Contact& contact);
    ServiceQueue& m_queue;
    const QString m_place;
};

} // namespace NereusSDR
