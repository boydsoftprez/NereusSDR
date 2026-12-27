// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original eQSL client.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/EqslLog.h"
#include "core/logbook/LogTypes.h"
#include "core/logbook/ServiceHttp.h"
#include "core/logbook/ServiceQueue.h"
#include "core/logbook/SignInStore.h"

#include <QDateTime>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QTimer>
#include <QUrl>

#include <functional>
#include <memory>
#include <optional>

namespace NereusSDR {

class LogbookService;
struct ConfirmationReport;

// Sends contacts to eQSL once that is turned on, and takes in the
// confirmations of its inbox every night while there is a sign-in. The password
// only ever goes in the body of a request.
class NEREUS_CORE_EXPORT EqslService final : public QObject, public LogService {
    Q_OBJECT
public:
    static constexpr int kMostInOne = 50; // Contacts in one request.

    // Without a store there is no sign-in and none can be made.
    EqslService(LogbookService* logbook, std::unique_ptr<SignInStore> signIns, QObject* parent = nullptr);
    ~EqslService() override;

    // LogService. "signIn" and "test" take "user" and "password", and "test"
    // without them tries the ones in use. "set" takes "enabled" or "location"
    // and "nickname". Turning it on also needs "older", whether to send the
    // contacts from before today too; without that nothing changes, and the
    // answer has "needsStart" and how many "older" ones there are.
    // "checkInbox" asks for confirmations now, with "all" for every one that
    // eQSL has. No answer holds a user or a password.
    QString id() const override { return QString::fromLatin1(EqslLog::kService); }
    void work() override;
    void request(const QJsonObject& request, const LogDevice& device,
                 std::function<void(QJsonObject)> answer) override;

    // What eQSL said to contacts that were sent together. `refusals` has one
    // entry for each: empty when eQSL has it, or why it did not take it.
    struct Answer {
        // Unsure is an answer that does not say which contact it is about.
        // Ask again with one at a time.
        enum class Kind { Read, Unsure, PasswordRefused, UnknownNickname, Bad } kind{Kind::Bad};
        QStringList refusals;
    };
    static Answer readAnswer(const QByteArray& page, const QVector<QByteArray>& contacts);
    // The file with the contacts, as eQSL takes it.
    static QByteArray fileOf(const QVector<QByteArray>& contacts, const QString& nickname);
    // The file that an answer of the inbox links to, on the same host only.
    static QUrl fileIn(const QByteArray& page, const QUrl& from);

    // The folder of the two pages at a stand-in for eQSL.
    void setEndpointForTest(const QUrl& endpoint) { m_endpoint = endpoint; }
    void setClock(std::function<QDateTime()> now) { m_now = std::move(now); } // Local time.

private:
    struct Look;
    struct Trial;
    // How something went. Nothing else is asked of eQSL before the log has it.
    using Outcome = std::function<bool(LogbookStore&)>;
    using Page = std::function<void(ServiceProblem, QByteArray)>;

    void use(const std::optional<SignIn>& signIn, bool replaced);
    void cancel();
    ServiceQueue::Key key() const;
    static std::optional<Look> lookIn(LogbookStore& store, const ServiceQueue::Key& key, const QDateTime& now);
    void step();
    void looked(const Look& look);
    void sleep(const Look& look);
    void note(Outcome outcome);
    void writeOutcome();
    void passwordRefused();

    void send(const EqslLog::Batch& batch);
    void checkInbox(const QString& nickname, const QString& since);
    void readFile(const QString& nickname, const QDateTime& began, const ServiceReply& file);
    void inboxFailed(const QString& nickname, ServiceProblem problem, int retryAfterSec = 0);
    void inboxDone(const QString& nickname, const QDateTime& began, const ConfirmationReport& report);
    QNetworkRequest requestFor(const QUrl& url) const;
    void askInbox(const SignIn& signIn, const QString& nickname, const QString& since,
                  std::function<void(const ServiceReply&)> done);

    QString problemIn(const Look& look) const;
    void tellState(std::function<void(QJsonObject)> answer);
    void trySignIn(const QJsonObject& request, bool keep, const LogDevice& device, std::function<void(QJsonObject)> answer);
    void tried(const ServiceReply& reply);
    void signOut(const LogDevice& device, std::function<void(QJsonObject)> answer);
    void changeSettings(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer);
    void retry(std::function<void(QJsonObject)> answer);

    QPointer<LogbookService> m_logbook;
    std::shared_ptr<SignInStore> m_signIns;
    std::unique_ptr<SignInWorker> m_signInWork;
    std::function<QDateTime()> m_now;
    QUrl m_endpoint;
    ServiceHttp m_http;
    QTimer m_timer;

    std::optional<SignIn> m_signIn;
    bool m_loaded{false};
    bool m_replaced{false}; // The queue does not know of a new sign-in yet.
    bool m_refused{false};
    bool m_busy{false};
    bool m_again{false}; // Something may have changed while it was busy.
    int m_turn{0};       // Moves on when what was being done is given up.
    std::optional<Outcome> m_outcome;
    QString m_notSaved;  // Why the log could not note an outcome.
    QString m_notRead;   // Why confirmations could not be saved.
    QDateTime m_readAfter; // They are not asked for before this.
    int m_one{0};        // This many contacts still go one at a time.
    QSet<QString> m_unknown; // Nicknames that eQSL does not have.
    bool m_checkNow{false};  // The operator asked for the inbox.
    bool m_checkAll{false};
    QSet<QString> m_checked; // Since then.
    QString m_since;         // Of the inbox that is being read.
    int m_confirmed{0};      // At the last look at the inbox.
    int m_notInLog{0};
    std::unique_ptr<Trial> m_trial;
};

} // namespace NereusSDR
