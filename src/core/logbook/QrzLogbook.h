// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original client of the QRZ logbook.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"
#include "core/logbook/ServiceHttp.h"
#include "core/logbook/ServiceLog.h"
#include "core/logbook/ServiceQueue.h"
#include "core/logbook/SignInStore.h"

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>

#include <functional>
#include <memory>
#include <optional>

namespace NereusSDR {

class LogbookService;
struct ConfirmationReport;

// The operator's logbook at QRZ: sends contacts there once that is turned on,
// takes in its confirmations every night while there is a key, and compares the
// two logs. The key is the logbook's own, and not the sign-in that stations are
// looked up with. It only ever goes in the body of a request.
//
// A contact goes to QRZ once. One that is corrected or deleted here later is not
// changed there, which the state says.
class NEREUS_CORE_EXPORT QrzLogbook final : public QObject, public LogService {
    Q_OBJECT
public:
    static constexpr auto kService = "qrzLogbook";
    static constexpr auto kDestination = "https://logbook.qrz.com/api";
    static constexpr int kPage = 250;   // Contacts asked for at a time.
    static constexpr int kMostRows = 64; // In one answer.

    // Without a store there is no key and none can be kept.
    QrzLogbook(LogbookService* logbook, std::unique_ptr<SignInStore> signIns, QObject* parent = nullptr);
    ~QrzLogbook() override;

    // LogService. What "do" takes:
    //   state               also how a comparison and bringing in are going
    //   signIn, test        "key". "test" without it tries the one in use.
    //   signOut             turns sending off too
    //   set                 "enabled", with "older" to turn it on: whether to
    //                       send the contacts from before today too. Without
    //                       that nothing changes, and the answer has
    //                       "needsStart" and how many "older" ones there are.
    //                       Or "confirmations", whether they come every night.
    //                       Or "acceptCallsign" true: the key is right although
    //                       it belongs to another callsign than the station's.
    //   retry               tries everything again now
    //   checkConfirmations  now, with "all" for every one that QRZ has
    //   compare             begins to read the logbook at QRZ. Changes nothing.
    //   compared            "compare" (its id), "list" and "after": rows of
    //                       onlyThere, onlyHere, different, added or changed
    //   stop                forgets the comparison
    //   bringIn             "compare", "contacts", "confirmations" and "use"
    // No answer holds the key.
    QString id() const override { return QString::fromLatin1(kService); }
    void work() override;
    void request(const QJsonObject& request, const LogDevice& device,
                 std::function<void(QJsonObject)> answer) override;

    // One answer of QRZ.
    struct Reply {
        // Nothing means that it refused because it has nothing to give.
        enum class Kind { Ok, Refused, Duplicate, Nothing, Bad } kind{Kind::Bad};
        ServiceProblem problem{ServiceProblem::BadAnswer}; // None unless the key or the answer is no good.
        QString reason;
        QString logId;
        QString callsign;   // Whose logbook it is, when it says so,
        QString book;       // and QRZ's number of it.
        qint64 lastId{-1};  // The highest that it names.
        int count{0};
        QByteArray adif;
        // It gave all the records that it says it gives, and the last one whole.
        bool whole{false};
    };
    static Reply read(const QByteArray& body);
    // What the log keeps about sending to it. For the log's thread.
    static ServiceLog logIn(LogbookStore& store);
    // A contact as it is sent, without what is nobody else's business.
    static QByteArray recordFor(const QByteArray& adif);

    // The address of a stand-in for QRZ, and the wait between two requests.
    void setEndpointForTest(const QUrl& endpoint, int pauseMs)
    {
        m_endpoint = endpoint;
        m_pauseMs = pauseMs;
    }
    void setClock(std::function<QDateTime()> now) { m_now = std::move(now); } // Local time.
    void setStationCall(std::function<QString()> call) { m_stationCall = std::move(call); }

private:
    struct Look;
    struct Fetched;
    struct Trial;
    struct Compare;
    struct Bring;
    // How something went. Nothing else is asked of QRZ before the log has it.
    using Outcome = std::function<bool(LogbookStore&)>;

    void use(const std::optional<SignIn>& signIn, bool replaced);
    void cancel();
    ServiceQueue::Key key() const;
    QString option(const char* name) const;
    bool isOtherCallsign() const;
    static QString accountOf(const SignIn& signIn);
    static std::optional<Look> lookIn(LogbookStore& store, const ServiceQueue::Key& key, const QDateTime& now);
    void step();
    void looked(const Look& look);
    void sleep(const Look& look);
    void rest(int ms);
    void note(Outcome outcome);
    void writeOutcome();
    void keyRefused();
    QString clean(const QString& words, const QString& secret) const;

    // `toFile` for an answer that can be long.
    void ask(const QString& secret, const char* action, const QList<QPair<QByteArray, QByteArray>>& more, bool toFile,
             std::function<void(const ServiceReply&)> done);
    template <class T> void letGo(std::shared_ptr<T>& thing);
    void send(const ServiceQueue::Contact& contact, qint64 rev);
    void readConfirmations(const QString& since);
    void takeConfirmations(const std::shared_ptr<Fetched>& fetched, const QDateTime& began);
    void confirmationsFailed(ServiceProblem problem, int retryAfterSec = 0);
    void confirmationsDone(const QDateTime& began, const ConfirmationReport& report);
    void readPage();
    void pageArrived(const ServiceReply& reply);
    void pageRead(ServiceProblem problem, const Reply& said, int fresh, bool any);
    void compareFailed(const QString& problem);
    void compareLogs();

    QString problemIn(const Look& look) const;
    void tellState(std::function<void(QJsonObject)> answer);
    void tellCompared(const QJsonObject& request, std::function<void(QJsonObject)> answer);
    void trySignIn(const QJsonObject& request, bool keep, const LogDevice& device, std::function<void(QJsonObject)> answer,
                   int waited = 0);
    void tried(const ServiceReply& reply);
    void signOut(const LogDevice& device, std::function<void(QJsonObject)> answer);
    void changeSettings(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer);
    void changeOption(const QString& name, const QJsonValue& value, const LogDevice& device,
                      std::function<void(QJsonObject)> answer);
    void startCompare(std::function<void(QJsonObject)> answer);
    void bringIn(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer);
    void planBring(const std::shared_ptr<Bring>& bring);
    void bringNext(const std::shared_ptr<Bring>& bring);
    void retry(std::function<void(QJsonObject)> answer);

    QPointer<LogbookService> m_logbook;
    std::shared_ptr<SignInStore> m_signIns;
    std::unique_ptr<SignInWorker> m_signInWork;
    std::function<QDateTime()> m_now;
    std::function<QString()> m_stationCall;
    QUrl m_endpoint;
    int m_pauseMs{1000}; // From one request to the next.
    ServiceHttp m_http;
    QTimer m_timer;

    std::optional<SignIn> m_signIn;
    bool m_loaded{false};
    bool m_replaced{false}; // The queue does not know of a new key yet.
    bool m_refused{false};
    bool m_busy{false};
    bool m_again{false}; // Something may have changed while it was busy.
    int m_turn{0};       // Moves on when what was being done is given up.
    std::optional<Outcome> m_outcome;
    QString m_notSaved;    // Why the log could not note an outcome.
    QString m_notRead;     // Why confirmations could not be saved.
    QDateTime m_readAfter; // They are not asked for before this.
    bool m_checkNow{false}; // The operator asked for the confirmations.
    bool m_checkAll{false};
    int m_confirmed{0}; // At the last look.
    int m_notInLog{0};
    std::unique_ptr<Trial> m_trial;
    std::shared_ptr<Compare> m_compare;
    std::shared_ptr<Bring> m_bring; // The last one, for its result.
};

} // namespace NereusSDR
