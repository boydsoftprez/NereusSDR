// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Wavelog v1 client interface.
#pragma once
#include "core/NereusCoreExport.h"

#include "core/LogbookStore.h"
#include "core/logbook/ServiceHttp.h"
#include "core/logbook/ServiceQueue.h"
#include "core/logbook/SignInStore.h"
#include <QDateTime>
#include <QMap>
#include <QPointer>
#include <QTimer>

#include <functional>
#include <memory>

namespace NereusSDR {
class LogbookService;
class WavelogSync;

// Sends new contacts through Wavelog's version 1 interface.
class NEREUS_CORE_EXPORT WavelogUploads final : public QObject, public LogService {
    Q_OBJECT
public:
    explicit WavelogUploads(WavelogSync* sync, QString path = LogbookStore::defaultPath());
    ~WavelogUploads() override;

    // LogService. "test" and "signIn" take "server" and "key", and "signIn"
    // also "station" and "enabled". Either tries them first, and what is in use
    // stays so unless "signIn" gets through. "test" without them tries the ones
    // in use, and answers the "stations" of the key. "set" takes "station",
    // "enabled" or both.
    QString id() const override { return QStringLiteral("wavelog"); }
    void work() override { wake(); }
    void request(const QJsonObject& request, std::function<void(QJsonObject)> answer) override;
    // The log that this program keeps on its own thread. The queue is then
    // read there, and nothing here waits for it. Once it is gone, nothing is
    // sent until there is another.
    void setLogbook(LogbookService* logbook);
    void reset();
    void restore();
    void enableServiceStation(int stationId, bool enabled = true);
    // Where the sign-in is kept. `managed` when it is the Core's own store and
    // an older desktop may set it with wavelog.configure.v1.
    void setSignIns(std::unique_ptr<SignInStore> store, bool managed);
    SignInStore* signIns() const { return m_signIns.get(); }
    bool serviceManaged() const { return m_managed; }
    // The operator entered a key, which may be the same one again.
    void signInReplaced();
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
    bool busy() const { return m_sending || m_reading; }

signals:
    void changed();
    void confirmed(qint64 id, const QString& call);

private:
    void cancel();
    void sendNext();
    void show(const QString& target, const std::optional<ServiceQueue::Look>& look);
    void send(const QString& target, const ServiceQueue::Contact& contact);
    // Notes in the queue how it went, and then goes on.
    void note(const QString& target, std::function<bool(ServiceQueue&)> outcome, std::function<void()> after = {});
    void lookAgain(int ms, const QString& status);
    QString words(ServiceProblem problem) const { return problemText(id(), problem, m_waiting, m_missing); }
    using Stations = QMap<int, QString>;
    void askStations(const QString& server, const QString& key, std::function<void(ServiceProblem, Stations)> done);
    void tryKey(const QJsonObject& request, bool keep, std::function<void(QJsonObject)> answer);
    void tellState(std::function<void(QJsonObject)> answer);
    bool changeSettings(const QJsonObject& request);
    // Runs `work` on the queue and then `done`, on this thread, with what it
    // returned. On the log's own thread when there is one.
    template <class R> void inLog(std::function<R(LogbookStore&)> work, std::function<void(R)> done);
    enum class Trouble { None, Waiting, Stopped };
    void report(const QString& status, Trouble trouble = Trouble::None);
    QUrl api(const QString& method) const;
    static QUrl apiOf(QUrl radio, const QString& method);
    WavelogSync* const m_sync;
    const QString m_path;
    ServiceHttp m_http;
    bool m_sending = false;   // Waiting for Wavelog.
    std::function<void()> m_givenUp; // Answers a request that is dropped.
    std::unique_ptr<SignInStore> m_signIns;
    bool m_managed = false;
    bool m_replaced = false;  // A key was entered and the queue does not know yet.
    std::function<QDateTime()> m_now;
    QPointer<LogbookService> m_logbook;
    bool m_ownFile = true;    // There has been no such log.
    bool m_reading = false;   // Waiting for the log.
    bool m_wakeAgain = false; // Something was added meanwhile.
    int m_turn = 0;           // Moves on when what was being done is given up.
    QTimer m_timer;
    QMap<int, QString> m_stations;
    int m_station = 0;
    bool m_enabled = false;
    int m_waiting = 0;
    QString m_missing;        // The permission that the key lacks.
    QString m_status;
    Trouble m_trouble = Trouble::None;
    QDateTime m_lastSuccess;
};
} // namespace NereusSDR
