// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook access.
#pragma once
#include "models/logbook/LogbookAccess.h"

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QTimer>

#include <memory>
#include <optional>

namespace NereusSDR {

class StationClient;
struct SessionMessage;

// A paired Core's log, as this computer's copy of it. Changes are made in the
// copy and wait in its outbox. They are exchanged when something changes on
// either side: a version 2 Core says so itself and is never asked on a timer. A
// version 1 Core cannot, and only takes new contacts.
class NEREUS_CORE_EXPORT RemoteLogbookAccess final : public LogbookAccess {
    Q_OBJECT
public:
    // How often a version 1 Core is asked.
    static constexpr qint64 kOldCoreMs = 30 * 1000;
    static constexpr int kMostNotices = 20;

    // `identity` is the paired Core's. `clock` counts milliseconds; with one,
    // time passes only when checkTime() is called.
    RemoteLogbookAccess(const QString& path, const QByteArray& identity, QObject* parent = nullptr,
                        std::function<qint64()> clock = {});
    ~RemoteLogbookAccess() override;
    void setClient(StationClient* client);

    State state() const override;
    QString unavailableReason() const override;
    LogbookWorker* log() const override { return m_log.get(); }
    int waiting() const override { return m_waiting; }
    QJsonObject document() const override;
    void apply(ChangeSet set, std::function<void(ApplyResult)> done) override;
    void undo(const QUuid& groupId, std::function<void(ApplyResult)> done) override;
    void ask(const QJsonObject& request, std::function<void(QJsonObject)> done) override;
    void wake() override;
    // Where the copy stands, for the operator.
    QString status() const { return m_status; }

public slots:
    void checkTime();

signals:
    // The Core did not do something that was asked here, and why.
    void notice(const QString& words);
    void statusChanged(const QString& status);

private:
    struct Prepared;
    struct Taken;
    struct Question {
        QJsonObject request;
        std::function<void(QJsonObject)> done;
        qint64 answerBy{0};
    };
    enum class Sent { Nothing, Contacts, Changes, Page };

    void linkChanged();
    void documentArrived();
    void sessionOver();
    void want();
    void step();
    void send(const Prepared& prepared);
    void received(const SessionMessage& message);
    void takeContacts(const SessionMessage& message);
    void takeChanges(const QJsonObject& reply);
    void takePage(const QJsonObject& reply);
    void taken(const Taken& result);
    void notDone(const QString& words);
    void sendQuestions();
    void finish(const Question& question, const QJsonObject& answer);
    void look();
    void countOnlyHere();
    void setWaiting(int waiting);
    void setStatus(const QString& status);
    void tell(const QStringList& notices);
    void setTimer();
    bool isLinked() const;
    qint64 now() const;

    const QByteArray m_identity;
    const std::function<qint64()> m_clock;
    QPointer<StationClient> m_client;
    std::unique_ptr<LogbookWorker> m_log;
    QTimer m_timer;
    State m_state{State::NotConnected};
    QString m_status;
    QString m_problem; // Of the copy.
    QStringList m_notices;
    int m_waiting{0};
    int m_onlyHere{0};
    // One count at a time, however often the log changes.
    bool m_counting{false};
    bool m_countAgain{false};

    // One exchange at a time: prepared from the copy, sent, taken in.
    bool m_busy{false};
    bool m_wanted{false};
    bool m_firstOfSession{true};
    bool m_copyAgain{false}; // The Core said that this copy does not match.
    bool m_copying{false};
    qint64 m_nextPage{0};
    int m_most{0}; // Changes in one message.
    Sent m_sent{Sent::Nothing};
    QJsonObject m_request;
    quint32 m_requestId{0};
    quint32 m_epoch{0};
    std::optional<qint64> m_answerBy;
    std::optional<qint64> m_askAgainAt;
    qint64 m_pause{0};
    // What of the Core's log was seen last.
    QString m_heldBook;
    qint64 m_heldSeq{-1};
    int m_seenQuestions{0};

    QHash<quint32, Question> m_asked;
    QList<Question> m_toAsk;
};

} // namespace NereusSDR
