// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contest logging.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/Contests.h"
#include "models/logbook/LogbookAccess.h"

#include <QDateTime>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVector>

#include <functional>

namespace NereusSDR {

class ContactInProgress;
class LogbookWorker;

// The contest that the station is in, for every panel and window. The Core has
// it, and a device follows. It only changes what is logged: never the band, the
// frequency or the transmitter.
//
// Contact numbers come from the Core, one for each contact, so that two
// computers never use the same one. Without the Core a contact is logged
// without a number, and the score says how many there are.
class NEREUS_CORE_EXPORT ContestInProgress : public QObject {
    Q_OBJECT
public:
    // How long a contact waits for its number before it is saved without one.
    static constexpr int kNumberMs = 2000;
    // How often the contacts an hour are worked out again.
    static constexpr int kRateMs = 30 * 1000;
    static constexpr int kLatest = 4;

    ContestInProgress(ContactInProgress* contact, std::function<QDateTime()> now);
    void setLogbook(LogbookAccess* logbook); // Not owned.
    LogbookAccess* logbook() const { return m_logbook; }

    // The newest one, also when it has ended.
    const ContestSession& session() const { return m_session; }
    bool isRunning() const { return m_session.isRunning(); }

    // Why a contest cannot be started, changed or ended now. Empty when it can.
    QString unavailableReason() const;
    using Done = std::function<void(QString problem)>; // Empty when it was done.
    void start(ContestSession session, Done done = {});
    void change(ContestSession session, Done done = {}); // The callsign, what is sent, power and bonus.
    void end(Done done = {});
    void resume(Done done = {});

    // The number of the next contact. 0 while there is none.
    int number() const { return m_number; }
    void reserveNumber(); // For the contact that is being entered.
    // Gives the number to the contact that is logged now: at once, or when the
    // Core has answered. 0 when it did not.
    void takeNumber(std::function<void(int)> done);

    // The exchange to expect of a station: what it sent earlier in this contest,
    // or the zone of its callsign.
    QString expected(const QString& call, const QVector<LogContact>& earlier) const;
    // What a contact with this exchange is logged with, by ADIF name.
    QHash<QString, QString> fields(const QString& received) const;
    // Why a contact on this band and in this mode does not count. Empty when it does.
    QString outside(const QString& band, const QString& modeGroup) const;

    bool isScoreKnown() const { return m_scoreKnown; }
    const ContestScore& score() const { return m_score; }
    const QVector<LogContact>& latest() const { return m_latest; } // Newest first.

signals:
    void changed();

private:
    struct Read {
        ContestScore score;
        QVector<LogContact> latest;
    };
    void take(const ContestSession& session, bool fromCore);
    void follow(); // What the Core says.
    void request(const QString& what, QJsonObject more, Done done);
    void giveNumber();
    void readScore();

    ContactInProgress* const m_contact;
    const std::function<QDateTime()> m_now;
    QPointer<LogbookAccess> m_logbook;
    QPointer<LogbookWorker> m_log;
    ContestSession m_session;
    int m_number{0};
    bool m_numberAsked{false};
    std::function<void(int)> m_wantsNumber;
    QTimer m_patience;
    QTimer m_rate;
    ContestScore m_score;
    QVector<LogContact> m_latest;
    bool m_scoreKnown{false};
    bool m_reading{false};
    bool m_readAgain{false};
};

} // namespace NereusSDR
