// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Wavelog service of the station log.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"
#include "core/logbook/ServiceQueue.h"
#include "core/wavelog/WavelogLinks.h"
#include "core/wavelog/WavelogReceive.h"
#include "core/wavelog/WavelogV2Client.h"

#include <QDateTime>
#include <QDeadlineTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <functional>
#include <memory>
#include <optional>

namespace NereusSDR {

class LogbookStore;
class WavelogUploads;

// Wavelog as a service of the station log. With a version 2 key it keeps the
// account in step with the log: new contacts, corrections and deletions, both
// ways. What both sides changed becomes a question, and so does a contact that is
// gone from Wavelog. Nothing is deleted here without an answer. A version 1 key can only add, and WavelogUploads does that. It also
// keeps the one timer, so there is never more than one request at a time.
class NEREUS_CORE_EXPORT WavelogMirror final : public QObject, public LogService {
    Q_OBJECT
public:
    explicit WavelogMirror(WavelogUploads* uploads);

    QString id() const override { return QStringLiteral("wavelog"); }
    void work() override;
    // Beside what WavelogUploads::request takes, for a key of version 2:
    //   checkNow      reads and compares the whole log now
    //   firstLook     compares both logs and changes nothing
    //   match         {"bringIn":true,"send":true} matches them as shown
    //   locations     station locations here and in Wavelog, and which is which
    //   mapLocations  {"map":{"<our id>":3,"<our id>":"doNotSend"}}
    //   answer        {"question","choice":"merge|putBack|deleteHere|firstLook",
    //                 "fields"}
    // An older key does the two about locations as well.
    // docs/architecture/2026-09-23-station-link-v1.md has the answers. They are
    // done one after the other, between two contacts that are sent.
    void request(const QJsonObject& request, const LogDevice& device,
                 std::function<void(QJsonObject)> answer) override;

    // Looks for new contacts every 5 minutes, and reads the whole log every
    // hour. This says whether it is time, and is asked twice a minute.
    static constexpr int kLookSec = 5 * 60;
    static constexpr int kReadSec = 60 * 60;
    void checkTime();

    // The key in use is one of version 2.
    bool inUse() const;
    // The account of the key, once Wavelog has said. It is the `place` of
    // WavelogLinks.
    QString place() const { return m_place; }
    // What a key of version 1 cannot do, for the operator.
    QString version1Note() const;

private:
    friend class WavelogUploads;
    // One look at the log.
    struct View {
        ServiceQueue::Look look;
        bool compared{false};
        QJsonObject known; // As WavelogLinks::state().
        std::optional<WavelogLinks::Link> link; // Of the next contact.
        WavelogReceive::Station station; // Where that goes, if it is new.
    };
    static std::optional<View> view(ServiceQueue& queue, const QString& place, const ServiceQueue::Takes& takes,
                                    const QDateTime& now);
    ServiceQueue::Takes takes() const;
    void step(const QString& target, const View& view);
    // Ask about the key again before the next contact.
    void forget();
    void forgetKey();
    void cancel();
    // Answers everything that was asked and not begun.
    void refuseJobs(const QString& reason);
    // For the answer to "state".
    QJsonObject checkState(const QJsonObject& known) const;

    using Contact = ServiceQueue::Contact;
    using Answer = WavelogV2Client::Answer;
    using Write = std::function<bool(WavelogLinks&, ServiceQueue&)>;
    void ready();
    bool can(const char* permission) const;
    QStringList lacking() const;
    QString cannotCompare() const;
    void askToken(const QString& target);
    void add(const QString& target, const Contact& contact, int station);
    void added(const QString& target, const Contact& contact, int station, const Answer& answer);
    void find(const QString& target, const Contact& contact, const WavelogLinks::Tried& tried,
              const std::optional<QString>& refusedAs);
    void compare(const QString& target, const Contact& contact, const WavelogLinks::Link& link);
    void remove(const QString& target, const Contact& contact, qint64 number);
    void change(const QString& target, qint64 number, const WavelogReceive::Settled& settled);
    void noLongerThere(const QString& target, const Contact& contact);
    // Writes that `contact` is about to be sent, and only then runs `send`.
    void trying(const QString& target, const Contact& contact, int station, std::function<void()> send);
    // `sent` when `answer` is to something that was to change Wavelog.
    void fail(const QString& target, const Contact& contact, const Answer& answer, bool sent);
    void note(const QString& target, Write write, std::function<void()> after = {}, const QString& taken = {});
    void refuse(const QString& target, const Contact& contact, const QString& reason, bool notThere);
    void learnAge();

    // WavelogReceiveMirror.cpp: what comes from Wavelog.
    struct Job {
        QJsonObject request;
        LogDevice device;
        std::function<void(QJsonObject)> answer;
    };
    using Then = std::function<void()>;
    // True when a look or a reading was due and has begun.
    bool lookIfDue(const QString& target, const View& view);
    void startJob(const QString& target, const View& view);
    // What was asked about the locations, with a key of version 1.
    void startOlderJob(const QString& target);
    void answerJob(const QJsonObject& answer);
    void endJob(const QJsonObject& answer);
    void endJobWithHead(const QString& target, QJsonObject answer);
    void failJob(const QString& target, const Answer& answer);
    void failLook(const QString& target, const std::optional<Answer>& answer);
    void lookLater();
    void logFailed();
    WavelogReceive::Setup setup() const;
    void readAll(const QString& target, std::shared_ptr<WavelogReading> reading, qint64 sinceId,
                 std::function<void(const QMap<qint64, QJsonObject>&)> then);
    void askStations(const QString& target, std::function<void(const QMap<int, QJsonObject>&)> then);
    void takeIn(const QString& target, const std::shared_ptr<WavelogRun>& run);
    void confirmMissing(const QString& target, const std::shared_ptr<WavelogRun>& run, const WavelogReceive::Setup& with,
                        qsizetype next);
    void finishTakingIn(const QString& target, const std::shared_ptr<WavelogRun>& run, const WavelogReceive::Setup& with);
    void lookAtBoth(const QString& target, std::function<void(std::shared_ptr<WavelogLook>)> then);
    void match(const QString& target, const std::shared_ptr<WavelogLook>& look);
    void answerQuestion(const QString& target);
    void mergeAnswer(const QString& target, const WavelogReceive::Asked& asked);
    void goneAnswer(const QString& target, const WavelogReceive::Asked& asked);
    // `alike` are numbers of Wavelog that may be one of them, come back.
    void settleGone(const QString& target, const WavelogReceive::Asked& asked, const QVector<QUuid>& still,
                    const QHash<QUuid, QVector<qint64>>& alike = {});
    void useWavelogs(const QString& target, const WavelogReceive::Asked& asked);
    void lookAgainAsFirst(const QString& target, const WavelogReceive::Asked& asked);
    // Work on the log's thread, while nothing is asked of Wavelog. When what is
    // being done was given up meanwhile, `then` does not run.
    void batches(const QString& target, const WavelogReceive::Setup& with, std::function<bool(WavelogReceive&)> next, Then then);
    template <class R>
    void onLog(const QString& target, const WavelogReceive::Setup& with, std::function<R(WavelogReceive&)> work,
               std::function<void(const R&)> then)
    {
        const auto result = std::make_shared<R>();
        batches(target, with, [work = std::move(work), result](WavelogReceive& receive) {
            *result = work(receive);
            return false;
        }, [then = std::move(then), result] { then(*result); });
    }

    WavelogUploads& m_uploads;
    WavelogV2Client m_client;
    WavelogV2Client m_age; // Asks only whether there is a version 2.
    QString m_place;
    QStringList m_scopes;
    QDeadlineTimer m_known; // For how long what the key may do counts as known.
    bool m_tooOld{false};   // It takes no corrections and deletions.
    bool m_ageAsked{false};
    bool m_hasNoVersion2{false};
    QTimer m_tick;
    QDateTime m_nextLook;     // Of either kind. Invalid until that is known.
    QDateTime m_lookAgainAt;  // After one that failed.
    int m_failedLooks{0};
    QString m_lookProblem;    // Why the last one did not count.
    bool m_readNow{false};    // Something is not there any more.
    QString m_shown;          // The first look the operator has seen, by its signature.
    QList<Job> m_jobs;
    std::optional<Job> m_job; // Being done.
    std::function<void()> m_stopWork; // What the log's thread is doing.
};

} // namespace NereusSDR
