// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original queue of contacts for the logging services.
#pragma once
#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QDateTime>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVariant>
#include <QVector>

#include <functional>
#include <optional>

namespace NereusSDR {

class LogbookStore;
struct LogDevice;

// What keeps a service from working. It is stored by name.
enum class ServiceProblem { None, KeyRefused, NoAnswer, KeyLacksPermission, TooOld, PasswordRefused,
                            SubscriptionEnded, CertificateExpired, ProgramMissing, NotHeard, BadAnswer, StorageFull,
                            StationRefused, AnswerTooLarge,
                            LogsNotCompared }; // Nothing is sent before the operator has seen both logs.

// The service as the operator knows it, or empty when there is no such id. The
// ids are wavelog, qrz, qrzLogbook, eqsl, lotw, wsjtx, cluster, pota and sota.
NEREUS_CORE_EXPORT QString serviceName(const QString& id);
// The service refused the sign-in. No request is made with that one again.
NEREUS_CORE_EXPORT bool isSignInRefused(ServiceProblem problem);
// What to tell the operator, and the only place where that is written. It ends
// with how many contacts wait, and says that nothing is lost only when they
// are kept here. A count below 0 is one that is not known. The service "core"
// is the Core as a device sees it. `missing` names a permission that a key
// lacks, when that is known. For TooOld it is not empty when the service cannot
// use the key at all.
NEREUS_CORE_EXPORT QString problemText(const QString& service, ServiceProblem problem, qint64 waiting,
                                       const QString& missing = {});
// Which problem such words are about, as a device has only the words. None when
// they are other words.
NEREUS_CORE_EXPORT ServiceProblem problemIn(const QString& service, const QString& text);

// One logging service on the program that owns the log. It lives on that
// program's main thread and waits for nothing there.
class NEREUS_CORE_EXPORT LogService {
public:
    virtual ~LogService() = default;
    virtual QString id() const = 0;
    // Does what is due, one request at a time. Called when there may be work.
    virtual void work() = 0;
    // How it is, for the document that every device has: "id", "state",
    // "problem" and "waiting". Empty for a service that is only asked. One that
    // is told calls LogbookService::serviceChanged() when it is different.
    virtual QJsonObject told() const { return {}; }
    // {"service":"<id>","do":"state|set|test|signIn|signOut|retry"} and what
    // each of them needs. The answer has "ok" and, when that is false, a
    // "reason" for the operator. It never holds a key or a password.
    // Nothing is kept or removed for a device that is no longer paired when it
    // comes to that.
    virtual void request(const QJsonObject& request, const LogDevice& device,
                         std::function<void(QJsonObject)> answer) = 0;
};

// What waits for one service and destination, and how sending it has gone. All
// of it is in the log, so a restart changes nothing. For the log's thread: make
// one for each use. Where a function returns false or nothing, the store's
// error() says why.
class NEREUS_CORE_EXPORT ServiceQueue {
    friend class WavelogLinks; // Writes what it knows of a contact together with the queue.
    friend class WavelogReceive;
public:
    // What the service is told to know who asks. A refusal is about this, so it
    // is kept with a salted fingerprint of the secret, too short to find the
    // secret with. One that is about another secret does not count.
    struct Key {
        QString account; // Where the secret is used, for all destinations there.
        QString secret;
        bool refused{false}; // Known already, which saves the time to compare.
    };
    struct Contact {
        qint64 row{0};
        qint64 id{0}; // The log's own number.
        QUuid uid;
        QString action; // "add", "change" or "remove"
        int attempts{0};
        QByteArray adif;
        qint64 rev{0};
        bool deleted{false};
        QByteArray tried; // Not empty when it was sent before and no answer came.
    };
    // What the service takes just now. Everything else still waits and counts.
    struct Takes {
        QStringList actions{QStringLiteral("add"), QStringLiteral("change"), QStringLiteral("remove")};
        bool tried{true}; // Also those that may be there already.
    };
    struct Refusal {
        QUuid uid;
        QString call;
        int attempts{0};
        QString reason;
    };
    struct Status {
        int waiting{0}; // Those that were refused too.
        int refused{0};
        int attempts{0}; // Failures since something last went well.
        ServiceProblem problem{ServiceProblem::None};
        QDateTime nextAttempt; // Invalid when nothing has to be waited for.
        QDateTime lastSuccess;
    };
    struct Look {
        Status status;
        // What to send now. Nothing while the service has to be left alone.
        std::optional<Contact> next;
    };

    ServiceQueue(LogbookStore& store, const QString& service, const QString& destination, const Key& key);
    // Without a key, a refusal is about `destination` alone.
    ServiceQueue(LogbookStore& store, const QString& service, const QString& destination);

    std::optional<Look> look(const QDateTime& now, const Takes& takes);
    std::optional<Look> look(const QDateTime& now) { return look(now, Takes()); }
    // Contacts that the service will not take, in the order they were logged.
    std::optional<QVector<Refusal>> refusals();
    // The operator wants these to go to the service, whoever logged them. One
    // that waits already, or is in the service's log, is not added twice.
    struct Added {
        int waiting{0}; // Of these, now.
        int there{0};   // Of these, in the service's log already.
        int missing{0}; // Of these, not in this log.
    };
    std::optional<Added> add(const QVector<QUuid>& contacts);
    // The service has it.
    bool sent(const Contact& contact, const QDateTime& now);
    // The service will not take this one, for the reason it gave. Others go on.
    // `notThere` when that also says that nothing of it has arrived.
    bool refused(const Contact& contact, const QString& reason, bool notThere = false);
    // Nothing got through. The next try is after a wait that grows, or after
    // `retryAfterSec` when the service named one. After a refused sign-in there
    // is no next try until signInReplaced() or another key, and after a refused
    // station also none until retry(). `contact` can be an empty one.
    bool failed(const Contact& contact, ServiceProblem problem, const QDateTime& now, int retryAfterSec = 0);
    // The operator asks for everything to be tried now, refused contacts too.
    // A refused sign-in stays refused.
    bool retry();
    bool signInReplaced();
    // Whether the service refused this key before. Nothing when the log cannot
    // say.
    std::optional<bool> isKeyRefused();
    // How many contacts wait for this service at every destination but this.
    std::optional<int> waitingElsewhere();

    static int waitSec(int attempts); // After this many failures.
    // The kind of a problem as it is stored, without what it is about.
    // "other" for one that is not known, and empty for none.
    static QString kindOf(const QString& stored);

private:
    // The problem stored for `place`, if it is about this key.
    std::optional<ServiceProblem> stoppedAt(const QString& place);
    bool write(const std::function<bool()>& changes);
    bool run(const QString& sql, const QVariantList& values = {});
    // Every row of the answer. Nothing when the log cannot say.
    std::optional<QVector<QVariantList>> rows(const QString& sql, const QVariantList& values = {});
    bool noteSuccess(const QDateTime& now);
    LogbookStore& m_store;
    const QString m_service;
    const QString m_destination;
    const Key m_key;
};

} // namespace NereusSDR
