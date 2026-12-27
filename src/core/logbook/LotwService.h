// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original LoTW client.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/Confirmations.h"
#include "core/logbook/LogTypes.h"
#include "core/logbook/LotwLog.h"
#include "core/logbook/ServiceHttp.h"
#include "core/logbook/ServiceQueue.h"
#include "core/logbook/SignInStore.h"

#include <QDateTime>
#include <QHash>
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

// LoTW takes only contacts that TQSL has signed, so this lends them to a
// computer that has it (LotwSigner) and hears how it went. The confirmations it
// reads itself, every night while there is a sign-in. LoTW wants the password
// in the address, so no address is ever logged, shown or kept.
class NEREUS_CORE_EXPORT LotwService final : public QObject, public LogService {
    Q_OBJECT
public:
    // Without a store there is no sign-in and none can be made. Contacts can be
    // sent without one.
    LotwService(LogbookService* logbook, std::unique_ptr<SignInStore> signIns, QObject* parent = nullptr);
    ~LotwService() override;

    // LogService. "signIn" and "test" take "user" and "password", and "test"
    // without them tries the ones in use. "set" takes "location" and one of
    // "tqsl", the name of a station location in TQSL, or "send" false for "Do
    // not send", or neither to choose again later. With "tqsl" the "callsign"
    // and the "grid" of that location, because another computer can have one of
    // the same name. Or it takes "enabled", and to turn it on also "older", as
    // eQSL does.
    //
    // "take" lends up to LotwLog::kMostLent contacts of one location. It takes
    // "locations", those that TQSL has on that computer, and "stations", each of
    // these with "name", "callsign" and "grid", or "tqsl" false when it has no
    // TQSL. The answer has "lease", "location", "contacts", "adif"
    // and "until", or an empty "lease". "waitSec" says when to ask again.
    // "report" takes "lease" and "outcome", a name of TqslOutcome. "counted" is
    // false when the lease had ended and the contacts were lent again.
    //
    // "since" reads the confirmations now, from "date" on when there is one, or
    // all of them when that is empty. "retry" tries everything again now, and
    // with "leftOut" also what TQSL left out before.
    // No answer holds a user or a password.
    QString id() const override { return QString::fromLatin1(LotwLog::kService); }
    void work() override;
    void request(const QJsonObject& request, const LogDevice& device,
                 std::function<void(QJsonObject)> answer) override;

    // Whether that is a whole report, and the last date that it names, as LoTW
    // writes it, or empty.
    static QString lastDateIn(const QByteArray& report);

    // A stand-in for the page with the report.
    void setEndpointForTest(const QUrl& endpoint) { m_endpoint = endpoint; }
    void setClock(std::function<QDateTime()> now) { m_now = std::move(now); } // Local time.

private:
    struct Look;
    struct Trial;
    using Answer = std::function<void(QJsonObject)>;
    // How something went. Nothing else is asked of LoTW before the log has it.
    using Outcome = std::function<bool(LogbookStore&)>;

    void use(const std::optional<SignIn>& signIn, bool replaced);
    void cancel();
    ServiceQueue::Key key() const;
    static std::optional<Look> lookIn(LogbookStore& store, const ServiceQueue::Key& key, const QDateTime& now);
    void step();
    void looked(const Look& look);
    void note(Outcome outcome);
    void writeOutcome();
    void passwordRefused();

    static ServiceProblem problemIn(const ServiceReply& reply);
    // `toFile` for one that can be long.
    void askReport(const SignIn& signIn, const QString& since, bool toFile, std::function<void(const ServiceReply&)> done);
    void check(const QString& since);
    void readReport(const ServiceReply& report);
    void takeIn(const NextConfirmations& next, std::function<void(ConfirmationReport)> done);
    void checkFailed(ServiceProblem problem, int retryAfterSec = 0);
    void checkDone(const QString& last, const ConfirmationReport& report);

    // Puts what is new in the log in the queue first.
    void fill(std::function<void()> then);
    void lend(const QJsonObject& request, const LogDevice& device, Answer answer);
    void settle(const QJsonObject& request, const LogDevice& device, Answer answer);
    void readSince(const QJsonObject& request, const LogDevice& device, Answer answer);
    void retry(bool leftOut, const LogDevice& device, Answer answer);
    void changeSettings(const QJsonObject& request, const LogDevice& device, Answer answer);
    void trySignIn(const QJsonObject& request, bool keep, const LogDevice& device, Answer answer);
    void tried(const ServiceReply& reply);
    void signOut(const LogDevice& device, Answer answer);
    void tellState(Answer answer);
    QString sendingProblem(const Look& look, bool& stopped) const;
    QString readingProblem(const Look& look, bool& stopped) const;
    bool isOffered(const QString& tqsl) const;

    QPointer<LogbookService> m_logbook;
    std::shared_ptr<SignInStore> m_signIns;
    std::unique_ptr<SignInWorker> m_signInWork;
    std::function<QDateTime()> m_now;
    QUrl m_endpoint;
    ServiceHttp m_http;
    QTimer m_timer;

    std::optional<SignIn> m_signIn;
    bool m_loaded{false};
    bool m_replaced{false}; // The log does not know of a new sign-in yet.
    bool m_refused{false};
    bool m_busy{false};
    bool m_again{false};
    int m_turn{0};         // Moves on when what was being done is given up.
    std::optional<Outcome> m_outcome;
    QString m_notSaved;    // Why the log could not note an outcome.
    QString m_notRead;     // Why confirmations could not be saved.
    QDateTime m_readAfter; // They are not asked for before this.
    bool m_checkNow{false};
    int m_confirmed{0};    // At the last look at the confirmations.
    int m_notInLog{0};
    std::unique_ptr<Trial> m_trial;

    // When a computer last asked for contacts of a TQSL station location. An
    // empty name is one that takes any.
    QHash<QString, QDateTime> m_offered;
    QDateTime m_missing;   // When one said that it has no TQSL.
};

} // namespace NereusSDR
