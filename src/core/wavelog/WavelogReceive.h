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
    QSet<int> unknownStations; // Of new contacts.

    bool failed{false}; // The log could not be read or written.
    int added{0}, corrected{0}, broughtBack{0}, questions{0};
    int unsure{0}; // New ones that could be more than one of ours. Left alone.

private:
    friend class WavelogReceive;
    bool planned{false}, begun{false}, counted{false};
    qsizetype at{0};
    QVector<qint64> numbers, todo;
    QVector<std::pair<qint64, QUuid>> links;
    QHash<qint64, QUuid> linked;
    QSet<qint64> unused; // Numbers that we deleted there.
    QSet<qint64> others; // Numbers that stand for another contact now.
    QHash<QString, QVector<qint64>> unlinked; // By callsign.
    QVector<WavelogFields::Values> tried;
    qint64 floor{0};
    QVector<QUuid> touched, removed;
    QSet<QUuid> notThere; // Every contact that is missing, asked about or not.
};

// The first look at both logs, and matching them.
struct WavelogLook {
    QMap<qint64, QJsonObject> contacts;
    std::atomic<bool> stopped{false};
    QMap<int, QJsonObject> stations;
    bool bringIn{false}, send{false}; // The operator's two boxes.

    QJsonObject said;     // The answer to the operator.
    QString signature;    // The same for the same two logs, but for contacts that are only here.
    QSet<int> unknownStations;
    bool failed{false};
    int linked{0}, broughtIn{0}, queued{0}, questions{0};

private:
    friend class WavelogReceive;
    int phase{0};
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
// but deleteHere(), which is the operator's answer.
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
    };
    std::optional<Settled> settle(const ServiceQueue::Contact& contact, const QJsonObject& reported);

    // Once Wavelog has the new callsign of a contact whose country is another
    // one now, its history says that Wavelog still shows the old one.
    bool noteCountry(const QUuid& uid, const QString& before, const QString& after);

    bool look(WavelogLook& look);
    // After look(), with the same one.
    bool match(WavelogLook& look);

    // An open question that `choice` answers. With a reason when it does not.
    struct Asked {
        QString reason;
        bool answered{false}; // Like this, before.
        LogQuestion question;
        QVector<WavelogRun::Missing> contacts; // With a number while Wavelog may have it.
    };
    std::optional<Asked> asked(const QUuid& question, const QString& choice);
    struct Outcome {
        bool ok{false};
        QString reason; // Empty and not ok: the log could not be written.
    };
    // The same detail changed on both sides: "ours" or "theirs" for each ADIF
    // name in `picks`. `shown` is `state` in the details of what was shown.
    Outcome merge(const Asked& asked, const QJsonObject& reported, const QJsonObject& picks, const QString& shown);
    // Contacts that Wavelog has no more, up to 64 at a time.
    bool putBack(const QVector<QUuid>& contacts);
    bool deleteHere(const QVector<QUuid>& contacts, int ofAll);
    bool close(const LogQuestion& question, const QString& answer);

    // Station locations of ours with where each goes in Wavelog.
    QJsonArray locations();
    // Nothing when it was saved, or why not.
    QString mapLocations(const QJsonObject& map, const QSet<int>& stations);
    // The station location of Wavelog for a new contact: 0 for the chosen one,
    // -1 not to be sent, or none, with the name of ours, when nobody has said.
    struct Station {
        std::optional<int> id;
        QString name;
    };
    std::optional<Station> stationFor(const QByteArray& adif);

private:
    using Values = WavelogFields::Values;
    using Link = WavelogLinks::Link;
    struct Ours;
    struct Prepared;
    enum class Kin { New, Pair, Unsure, Leave, Another };
    std::optional<std::optional<Ours>> oursOf(const QUuid& uid);
    std::optional<Prepared> prepare(const QUuid& uid, const Ours& ours, const QJsonObject& reported,
                                    const std::optional<Link>& before, bool bringIn = true, bool send = true,
                                    const QJsonObject& picks = {});
    std::optional<Prepared> newContact(qint64 number, const QJsonObject& reported, const QMap<int, QJsonObject>& stations);
    std::optional<Prepared> prepareNumber(const WavelogRun& run, qint64 number, Kin& kin);
    std::optional<Kin> kinOf(const WavelogRun& run, qint64 number, QUuid& uid);
    bool commit(QVector<Prepared>& all, const QString& title = {});
    bool commitChanges(QVector<Prepared>& all, int kind, const QString& title);
    bool startPlan(WavelogRun& run);
    bool finish(WavelogRun& run);
    bool askAboutMissing(WavelogRun& run);
    bool startLook(WavelogLook& look);
    bool describe(WavelogLook& look);
    bool closeStale(const QSet<QUuid>* notThere);
    const QVector<LogQuestion>& openQuestions();
    std::optional<LogQuestion> questionOf(const QUuid& uid);
    std::optional<QString> locationOf(int station, const QMap<int, QJsonObject>& stations);
    QString account() const;
    QUuid uidOf(const QString& what, qint64 number) const;

    ServiceQueue& m_queue;
    LogbookStore& m_store;
    const Setup m_setup;
    WavelogLinks m_links;
    std::optional<QVector<LogQuestion>> m_open;
    QStringList m_reasons; // Why commit() left contacts out.
};

} // namespace NereusSDR
