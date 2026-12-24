// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original sending of contacts to Wavelog.
#pragma once
#include "core/NereusCoreExport.h"

#include "core/LogbookStore.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/ServiceHttp.h"
#include "core/logbook/ServiceQueue.h"
#include "core/logbook/SignInStore.h"
#include <QDateTime>
#include <QJsonArray>
#include <QList>
#include <QMap>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <memory>
#include <optional>

namespace NereusSDR {
class LogbookService;
class WavelogMirror;
class WavelogSync;

// Sends contacts to Wavelog, one at a time, in the order of the log's queue. It
// keeps the sign-in, the station and the timer. With a version 1 key it adds
// new contacts itself. With one of version 2, WavelogMirror does the sending.
class NEREUS_CORE_EXPORT WavelogUploads final : public QObject {
    Q_OBJECT
public:
    explicit WavelogUploads(WavelogSync* sync, QString path = LogbookStore::defaultPath());
    ~WavelogUploads() override;

    // LogService::request, by way of the mirror. "test" and "signIn" take "server" and "key", and "signIn"
    // also "station" and "enabled". With a key of version 2 the answer has its
    // "permissions", also when one is missing. Either tries them first, and what is in use
    // stays so unless "signIn" gets through. "test" without them tries the ones
    // in use, and answers the "stations" of the key. "set" takes "station",
    // "enabled" or both.
    QString id() const { return QStringLiteral("wavelog"); }
    void request(const QJsonObject& request, const LogDevice& device,
                 std::function<void(QJsonObject)> answer);
    WavelogMirror* mirror() const { return m_mirror.get(); }
    // The log that holds the queue, on its own thread, so nothing here waits
    // for it. Without one this opens the log at `path` itself. Once the one
    // that was given is gone, nothing is sent until there is another.
    void setLogbook(LogbookService* logbook);
    // Only for what Wavelog said about the key: a paired window's copy of the
    // Core's log.
    void setLog(LogbookWorker* log);
    void reset();
    void restore();
    void enableServiceStation(int stationId, bool enabled = true);
    // Where the sign-in is kept. `managed` when it is the Core's own store and
    // an older desktop may set it with wavelog.configure.v1.
    void setSignIns(std::unique_ptr<SignInStore> store, bool managed);
    SignInStore* signIns() const { return m_signIns.get(); }
    bool serviceManaged() const { return m_managed; }
    // The sign-in that is kept, without holding this thread up. A request that
    // comes meanwhile is answered after it.
    void readSignIn(std::function<void(const std::optional<SignIn>&)> done);
    // The same for keeping one and for removing it.
    void writeSignIn(const SignIn& signIn, std::function<void(bool)> done);
    void forgetSignIn(std::function<void(bool)> done);
    // The operator entered a key, which may be the same one again.
    void signInReplaced();
    // Asks the log whether the key in use was refused before, unless that is
    // known, and then runs `then`: true once WavelogSync::keyState() says.
    void knowKey(std::function<void(bool)> then);
    // Wavelog refused the key in use.
    void keyRefused();
    // What an answer that was not a success means. Only Wavelog's own words are
    // a refusal: a firewall in between uses the same numbers.
    static ServiceProblem problemIn(const ServiceReply& reply);
    void setClock(std::function<QDateTime()> now) { m_now = std::move(now); }
    void loadStations();
    void select(int stationId, bool enabled);
    void wake();
    void retry();
    QString destination() const;
    bool enabled() const { return m_enabled; }
    int station() const { return m_station; }
    const QMap<int, QString>& stations() const { return m_stations; }
    QString status() const { return m_status; }
    // Why contacts are not getting through, for the operator. Empty when they
    // are. `stopped` when only the operator can put it right.
    QString problem() const { return m_trouble == Trouble::None ? QString() : m_status; }
    bool stopped() const { return m_trouble == Trouble::Stopped; }
    // "off", "ok", "waiting" or "broken", with `waiting` contacts to send.
    QString state(int waiting) const;
    // When the station last took a contact.
    QDateTime lastSuccess() const { return m_lastSuccess; }
    bool busy() const { return m_sending || m_reading || m_storing > 0; }
    // A look at the queue can be dropped and made again. These cannot.
    bool mustFinish() const { return m_sending || m_storing > 0 || m_outcome; }

signals:
    void changed();
    void confirmed(qint64 id, const QString& call);

private:
    friend class WavelogMirror;
    static constexpr int kLogRetryMs = 30 * 1000; // When the log could not be used.
    enum class Trouble { None, Waiting, Stopped };
    void cancel();
    void sendNext();
    struct Read; // What a look at the log found.
    void show(const QString& target, const Read& read);
    void nothingToSend(const ServiceQueue::Status& status);
    void send(const QString& target, const ServiceQueue::Contact& contact, int station);
    // How sending something went. Nothing else is sent before the log has it,
    // or the same contact would be sent again and again.
    struct Outcome {
        QString target;
        ServiceQueue::Key key;
        std::function<bool(ServiceQueue&)> write;
        std::function<void()> after; // Once it is written.
        QString taken;               // The call, when Wavelog has the contact.
    };
    void note(Outcome outcome);
    void writeOutcome();
    void lookAgain(int ms, const QString& status, Trouble trouble = Trouble::Waiting);
    QString words(ServiceProblem problem, const QString& missing = {}) const
    {
        return problemText(id(), problem, m_waiting, missing);
    }
    // The same with every contact that waits for Wavelog, wherever it is to go.
    void tell(ServiceProblem problem, const QString& missing, std::function<void(QString)> then);
    void countElsewhere(const QString& target, std::function<void(std::optional<int>)> then);
    ServiceQueue::Key keyInUse() const;
    void retryNow(std::function<void(bool)> done);
    using Stations = QMap<int, QString>;
    void askStations(const QString& server, const QString& key, std::function<void(ServiceProblem, QString missing, Stations)> done);
    void askStations2(const QString& server, const QString& key, std::function<void(ServiceProblem, QString, Stations)> done);
    struct Trial;
    void tryKey(const QJsonObject& request, bool keep, const LogDevice& device, std::function<void(QJsonObject)> answer);
    void tryNow(const Trial& trial);
    void answerTrial(const Trial& trial, ServiceProblem problem, const QString& missing, const Stations& found,
                     const std::optional<QJsonArray>& permissions);
    // Asks first when the key can do less than the one in use.
    void compareKeys(const Trial& trial, const Stations& found, const QJsonObject& more,
                     const std::optional<QJsonArray>& permissions);
    void keepSignIn(const Trial& trial, const Stations& found, const QJsonObject& more);
    void tellState(std::function<void(QJsonObject)> answer);
    void changeSettings(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer);
    void signOut(const LogDevice& device, std::function<void(QJsonObject)> answer);
    // Runs `work` on the log's thread and then `done` on this one with what it
    // returned. False, and neither runs, when the log was closed.
    template <class R> bool inLog(std::function<R(LogbookStore&)> work, std::function<void(R)> done)
    {
        LogbookWorker* const log = openLog();
        if (log) { log->ask<R>(this, std::move(work), std::move(done)); }
        return log != nullptr;
    }
    LogbookWorker* openLog();
    void report(const QString& status, Trouble trouble = Trouble::None);
    QUrl api(const QString& method) const;
    static QUrl apiOf(QUrl radio, const QString& method);
    WavelogSync* const m_sync;
    const QString m_path;
    ServiceHttp m_http;
    std::unique_ptr<WavelogMirror> m_mirror;
    bool m_sending = false;   // Waiting for Wavelog.
    std::function<void()> m_givenUp; // Answers a request that is dropped.
    std::shared_ptr<SignInStore> m_signIns;
    std::unique_ptr<SignInWorker> m_signInWork;
    int m_storing = 0;        // Asked of the store and not done.
    bool m_managed = false;
    bool m_restoring = false; // The kept sign-in is being read.
    QList<std::function<void()>> m_afterRestore;
    bool m_replaced = false;  // A key was entered and the queue does not know yet.
    std::function<QDateTime()> m_now;
    QPointer<LogbookService> m_logbook;
    QPointer<LogbookWorker> m_log;
    std::unique_ptr<LogbookWorker> m_ownLog;
    bool m_logGiven = false;
    std::optional<Outcome> m_outcome;
    int m_outcomes = 0;       // How many there have been, to tell them apart.
    bool m_retryAsked = false; // Once what is being done is done.
    bool m_stationRefused = false;
    QList<std::function<void(bool)>> m_askedKey;
    bool m_reading = false;   // Waiting for the log.
    bool m_wakeAgain = false; // Something was added meanwhile.
    int m_turn = 0;           // Moves on when what was being done is given up.
    QTimer m_timer;
    QMap<int, QString> m_stations;
    int m_station = 0;
    bool m_enabled = false;
    int m_waiting = 0;
    QString m_status;
    Trouble m_trouble = Trouble::None;
    QDateTime m_lastSuccess;
};
} // namespace NereusSDR
