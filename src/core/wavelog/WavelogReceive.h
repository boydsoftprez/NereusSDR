// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original taking in of what Wavelog has.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"
#include "core/logbook/ServiceQueue.h"
#include "core/wavelog/WavelogCompare.h"
#include "core/wavelog/WavelogLinks.h"

#include <QHash>
#include <QSet>

#include <atomic>
#include <functional>
#include <optional>

namespace NereusSDR {

class LogbookBackups;
class LogbookStore;

// A contact of Wavelog that the log would not take, for the operator.
struct WavelogNotTaken {
    QString call, at, reason;
};

// One whole reading of Wavelog, or one look for new contacts, on its way into
// the log. Only made from a complete WavelogReading. It is handed back and
// forth between the log's thread and the mirror's, and never used by both.
struct WavelogRun {
    QMap<qint64, QJsonObject> contacts; // By Wavelog's number.
    bool whole{false};                  // A contact that is not in it is not in Wavelog.
    std::atomic<bool> stopped{false};   // Set from outside: nothing more is done.
    QMap<int, QJsonObject> stations;    // Wavelog's, once they were asked for.

    // What plan() found.
    struct Missing {
        QUuid uid;
        qint64 number{0};
        WavelogFields::Values last; // As Wavelog had it.
        bool isAnother{false};      // The number stands for another contact now.
    };
    QVector<Missing> missing;  // Gone from Wavelog, and not asked about yet.
    QVector<qint64> moved;     // Numbers that are gone, of contacts that came back under another one.
    QSet<int> unknownStations; // Of new contacts.
    // So many have another callsign or start at once that nothing is done, and
    // the operator is asked whether Wavelog was filled again.
    bool refilled{false};
    // So many would be corrected here at once that the operator is asked first.
    bool manyCorrected{false};
    QUuid answers;   // The question about that which the operator answered with yes,
    QString allowed; // and `state` in its details.

    bool failed{false}; // The log could not be read or written.
    QString refused;    // Why nothing more was done, in words. Not a failure of the log.
    QVector<WavelogNotTaken> notTaken;
    int added{0}, corrected{0}, broughtBack{0}, questions{0};
    int unsure{0}; // Those that could be more than one of ours. Left alone.

private:
    friend class WavelogReceive;
    enum class Phase { Start, Index, Links, Loose, Missing, Planned, Apply, Stale, Ask, Removed, LeftOut, Done };
    Phase phase{Phase::Start};
    std::optional<qint64> after;
    qsizetype at{0};
    QVector<qint64> numbers, loose, todo;
    QVector<std::pair<qint64, QUuid>> links;
    QHash<qint64, QUuid> linked;
    // Numbers of contacts that are not in the log, as they were known last.
    struct Unused {
        QString call, at;
        bool left{false}; // It is there still, and stays out.
        bool unsure{false};
    };
    QHash<qint64, Unused> unused;
    QHash<QString, QVector<qint64>> leftOut; // By callsign.
    // Those of them that have another number, callsign or start now.
    struct Changed {
        qint64 from{0}, to{0};
        QString call, at;
    };
    QVector<Changed> changed;
    QSet<qint64> others; // Numbers that stand for another contact now.
    QHash<QString, QVector<qint64>> unlinked; // By callsign.
    QVector<WavelogFields::Values> tried;
    qint64 floor{0};
    bool bringIn{true};
    int touched{0};
    QVector<QUuid> corrections; // Contacts of ours that Wavelog has other details of,
    QByteArray becomes;         // and what each would become.
    QString state;              // Stands for these.
    QVector<QUuid> strange; // With another callsign or start than before.
    QVector<QUuid> removed;
    QSet<QUuid> elsewhere; // Came back under another number.
    QSet<QUuid> asked;     // About which there is an open question that they are gone.
    QSet<QUuid> notThere;  // Every contact that is missing, asked about or not.
    QVector<QUuid> asking;
    QStringList askingCalls, askingTimes;
};

// The first look at both logs, and matching them.
struct WavelogLook {
    QMap<qint64, QJsonObject> contacts;
    std::atomic<bool> stopped{false};
    QMap<int, QJsonObject> stations;
    bool bringIn{false}, send{false}; // The operator's two boxes.

    QJsonObject said;     // The answer to the operator.
    QString signature;    // The same for the same two logs.
    QSet<int> unknownStations;
    bool failed{false};
    QString refused; // As in WavelogRun.
    QVector<WavelogNotTaken> notTaken;
    int linked{0}, broughtIn{0}, queued{0}, questions{0};

private:
    friend class WavelogReceive;
    int phase{0};
    bool isNew{true};   // The logs were never matched, or have to be again.
    bool begun{false};
    QHash<QString, qsizetype> places; // In `calls`, by callsign.
    struct Call {
        QVector<qsizetype> ours, theirs;
    };
    QVector<Call> calls;
    QSet<qint64> linkedNumbers; // Those that are not compared again.
    qint64 lastNumber{0};
    int alone{0}; // Of Wavelog's, left alone because nobody can say what they are.
    qint64 after{0};
    qsizetype at{0};
    QHash<QUuid, qint64> links;
    QVector<QUuid> ours;
    QVector<WavelogFields::Values> oursValues;
    QVector<QString> locations;
    QVector<qint64> theirs;
    QVector<WavelogFields::Values> theirsValues;
    int here{0}, same{0}, different{0};
    WavelogCompare::FirstLook found;
};

// Every change that is made to the log because of what Wavelog says is made
// here, for the log's thread: make one for each use. Nothing deletes a contact
// but deleteHere(), which is the operator's answer. A change that reaches 20
// contacts or more is not begun without a backup.
class NEREUS_CORE_EXPORT WavelogReceive {
public:
    // How many contacts missing at once make one question of all of them.
    static constexpr int kManyMissing = 20;
    struct Setup {
        QString place; // As in WavelogLinks.
        QDateTime now;
        LogbookBackups* backups{nullptr}; // One is made before a large change.
        QUuid group;                      // Undo takes back all of it.
        LogDevice device;                 // Who answered, or nobody.
    };
    WavelogReceive(ServiceQueue& queue, const Setup& setup);

    // Each does up to 64 contacts and returns whether there is more. plan()
    // changes nothing. Between the two, the mirror asks Wavelog about each
    // missing contact and about unknown station locations.
    bool plan(WavelogRun& run);
    bool apply(WavelogRun& run);

    // Settles one contact that is about to be sent with what Wavelog has now.
    // Without a link, the two were never compared before.
    struct Settled {
        ServiceQueue::Contact contact; // As it is by now.
        WavelogFields::Values toSend;
        QString refused; // Why nothing could be settled.
        QString callBefore; // As both sides had it.
        bool isAnother{false}; // The number stands for another contact now. Nothing was done.
        bool isLeftOut{false}; // It was taken out of this log meanwhile, and stays there.
        WavelogFields::Values whole; // The contact as Wavelog has it once it has `toSend`.
    };
    std::optional<Settled> settle(const ServiceQueue::Contact& contact, const QJsonObject& reported);

    // Once Wavelog has the new callsign of a contact whose country is another
    // one now, its history says that Wavelog still shows the old one.
    bool noteCountry(const QUuid& uid, const QString& before, const QString& after);
    // The same for what Wavelog did not keep of `sent`.
    bool noteNotKept(const QUuid& uid, const WavelogFields::Values& sent, const QJsonObject& reported);

    bool look(WavelogLook& look);
    // After look(), with the same one.
    bool match(WavelogLook& look);

    // An open question that `choice` answers. With a reason when it does not.
    struct Asked {
        QString reason;
        bool answered{false}; // Like this, before.
        LogQuestion question;
        QVector<WavelogRun::Missing> contacts; // With a number while Wavelog may have it.
        bool isRefilled{false}; // Whether Wavelog was filled again.
        bool usesWavelog{false}; // Yes to the many corrections.
        bool failed{false};     // The log could not be read.

    private:
        friend class WavelogReceive;
        bool begun{false};
        qsizetype at{0};
    };
    // Fills `asked`, up to 64 contacts at a time. Returns whether there is more.
    bool findAsked(Asked& asked, const QUuid& question, const QString& choice);
    struct Outcome {
        bool ok{false};
        QString reason; // Empty and not ok: the log could not be written.
    };
    // The same detail changed on both sides: "ours" or "theirs" for each ADIF
    // name in `picks`. `shown` is `state` in the details of what was shown.
    Outcome merge(const Asked& asked, const QJsonObject& reported, const QJsonObject& picks, const QString& shown);
    // Contacts that Wavelog has no more, up to 64 at a time.
    // Outcomes as above. `ofAll` is how many the answer is about.
    Outcome putBack(const QVector<QUuid>& contacts, int ofAll);
    Outcome deleteHere(const QVector<QUuid>& contacts, int ofAll);
    // Whether one of these numbers of Wavelog stands for no other contact here.
    std::optional<bool> isFree(const QVector<qint64>& numbers, const QUuid& uid);
    // Wavelog was filled again: everything stays, and the logs count as never
    // matched. The question is closed.
    bool startAgain(const LogQuestion& question, const QString& choice);
    bool close(const LogQuestion& question, const QString& answer);

    // Station locations of ours with where each goes in Wavelog.
    QJsonArray locations();
    // Nothing when it was saved, or why not.
    QString mapLocations(const QJsonObject& map, const QSet<int>& stations);
    // The same two for a key that cannot say whose it is, as stationFor() has
    // it for one. `station` is the chosen one, where everything goes while
    // nobody has said anything. When Wavelog did not list its locations, the
    // ones known from before count too.
    QJsonArray locationsForOlderKey(int station);
    QString mapLocationsForOlderKey(const QJsonObject& map, QSet<int> stations, bool listed, int station);
    // The station location of Wavelog for a new contact: 0 for the chosen one,
    // -1 not to be sent, or none, with the name of ours, when nobody has said.
    struct Station {
        std::optional<int> id;
        QString name;
    };
    std::optional<Station> stationFor(const QByteArray& adif);
    // The same for a key that cannot say whose it is, from what is known of
    // every account at that address.
    static std::optional<Station> stationFor(ServiceQueue& queue, const QByteArray& adif);

private:
    using Values = WavelogFields::Values;
    using Link = WavelogLinks::Link;
    struct Ours;
    struct Prepared;
    enum class Kin { New, Pair, Unsure, Leave, LeftOut, Another };
    struct Match {
        Kin kin{Kin::Leave};
        QUuid uid;
        qint64 from{0}; // The number that the contact had before, or 0.
    };
    std::optional<std::optional<Ours>> oursOf(const QUuid& uid);
    std::optional<Prepared> prepare(const QUuid& uid, const Ours& ours, const QJsonObject& reported,
                                    const std::optional<Link>& before, bool bringIn = true, bool send = true,
                                    const QJsonObject& picks = {}, bool isMoved = false);
    // With `bringBack` also one that was left out.
    std::optional<Prepared> newContact(qint64 number, const QJsonObject& reported, const QMap<int, QJsonObject>& stations,
                                       bool bringBack);
    std::optional<Prepared> prepareNumber(const WavelogRun& run, qint64 number, Match& match);
    std::optional<Match> matchOf(const WavelogRun& run, qint64 number);
    // Whether the number of `link` stands for another contact than ours now.
    static bool isStranger(const Link& link, const Ours& ours, const Values& there);
    bool commit(QVector<Prepared>& all, const QString& title = {});
    bool commitChanges(QVector<Prepared>& all, int kind, const QString& title);
    bool startPlan(WavelogRun& run);
    static void noteCorrection(WavelogRun& run, const Prepared& one);
    static void holdMany(WavelogRun& run);
    static std::optional<Station> stationIn(LogbookStore& store, const QJsonObject& map, const QString& location);
    // The `stations` of every account at the address in use.
    static QString accountsAt(const ServiceQueue& queue);
    static std::optional<QJsonObject> mapOfAll(ServiceQueue& queue);
    QJsonArray locationsBy(const QJsonObject& map);
    bool planLinks(WavelogRun& run);
    bool planLoose(WavelogRun& run);
    bool planMissing(WavelogRun& run);
    bool applySome(WavelogRun& run);
    bool finish(WavelogRun& run);
    bool collectMissing(WavelogRun& run);
    bool askAboutMissing(WavelogRun& run);
    bool askAboutRefill(WavelogRun& run);
    bool wasUndone();
    bool startLook(WavelogLook& look);
    bool beginMatch(WavelogLook& look);
    bool describe(WavelogLook& look);
    bool closeStale(const QSet<QUuid>* notThere, bool refilled);
    std::optional<LogQuestion> questionOf(const QUuid& uid);
    std::optional<QString> locationOf(int station, const QMap<int, QJsonObject>& stations);
    QString account() const;
    QUuid uidOf(const QString& what, qint64 number) const;

    ServiceQueue& m_queue;
    LogbookStore& m_store;
    const Setup m_setup;
    WavelogLinks m_links;
    QVector<WavelogNotTaken> m_notTaken; // What commit() left out, and why.
    QString m_stopped; // Why commit() stopped, when the log did not fail.
};

} // namespace NereusSDR
