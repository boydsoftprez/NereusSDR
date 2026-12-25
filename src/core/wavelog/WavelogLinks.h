// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of which contact is which in Wavelog.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceQueue.h"
#include "core/wavelog/WavelogV2Client.h"

#include <QJsonArray>
#include <QJsonObject>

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
        // Fields that both sides changed, each with ours and Wavelog's value as
        // the operator was asked about them. Until there is an answer they keep
        // what was agreed on before, and are not sent.
        QJsonObject asked;
        // It was deleted in Wavelog because it was deleted here. The number is
        // of no more use, and a restored contact is added again.
        bool gone{false};
        // Gone, but Wavelog has it still: it was taken out of this log alone.
        bool leftOut{false};
        // What both sides agreed on for a field, as the log spells it.
        QString agreed(const QString& field) const { return ours.contains(field) ? ours.value(field) : wavelog.value(field); }
    };
    // Fields that the log has changed since `link`, but for those that wait for
    // an answer.
    static Values changedHere(const Link& link, const Values& now);
    // `reported` as the table has it, with every difference to `adif` settled
    // but for those the operator is asked about. Nothing of it is sent.
    static QString settled(const QString& reported, const QByteArray& adif);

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
    // Wavelog has taken `fields` of a contact that has a link. Whatever else is
    // different in `reported` was changed there meanwhile, and is found by the
    // next reading.
    bool changed(const ServiceQueue::Contact& contact, const Values& fields, const QJsonObject& reported, const QDateTime& now);
    // Wavelog has it no more, as it should be.
    bool removed(const ServiceQueue::Contact& contact, const QDateTime& now);
    // The log has no such contact any more, or it is not to be sent.
    bool drop(const ServiceQueue::Contact& contact);
    // Looks for the contact in what Wavelog found, in the minute of its time.
    // Wavelog 3.2.6 takes no second one then: Logbook_model.php, import(),
    // compares the time to the minute, and every way to add a contact with a key
    // goes through it. A free one comes before one that another of ours has.
    enum class Match { Linked, Taken, None };
    struct Found {
        Match match{Match::None};
        QJsonObject contact;
    };
    std::optional<Found> match(const ServiceQueue::Contact& contact, const Values& sent, const QJsonArray& found);

    // What else is known of the account, by name:
    //   compared   as logsCompared()
    //   floor      the highest number the first look saw
    //   bringIn    whether the operator wanted what was only in Wavelog. If not,
    //              one up to `floor` that nothing is known of is not taken in.
    //   refilled   so many contacts have another callsign or start at once that
    //              nothing is sent or changed until the operator has answered
    //   seen       the highest number a look for new contacts has seen
    //   lookedAt, readAt   when, in seconds: a look, and a reading of it all
    //   left       how many of its contacts could not be told apart from ours
    //   stations   the station location of Wavelog, or "doNotSend", for the id of
    //              each location of ours
    std::optional<QJsonObject> state();
    // Changes only what is in `news`.
    bool remember(const QJsonObject& news);

private:
    friend class WavelogReceive;
    bool save(const QJsonObject& state);
    // Within a write of the queue. With `leftOut` it is noted as left out.
    bool put(const QUuid& uid, const Link& link, bool leftOut = false);
    // Its number is of no more use. What Wavelog had is kept, to know a contact
    // that gets the same number by it.
    bool forget(const QUuid& uid);
    // A contact of Wavelog that is not in this log and is to stay out.
    bool leaveOut(qint64 number, const Values& there, bool unsure);
    // Whoever had the number is found by its contact from now on.
    bool freeNumber(qint64 number, const QUuid& except);
    // Has the queue as the contact is by now.
    bool settleRow(const ServiceQueue::Contact& contact, bool deleted, bool changed);
    ServiceQueue& m_queue;
    const QString m_place;
};

} // namespace NereusSDR
