// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original record of what LoTW has and is to get.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceLog.h"
#include "core/logbook/TqslRunner.h"

#include <QByteArray>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVector>

#include <optional>

namespace NereusSDR {

// What the log keeps for LoTW: the same as for any service, the TQSL station
// location of each location, and what is lent to a computer with TQSL.
class NEREUS_CORE_EXPORT LotwLog : public ServiceLog {
public:
    static constexpr auto kService = "lotw";
    static constexpr auto kDestination = "https://lotw.arrl.org";
    // Where ServiceQueue keeps how reading the confirmations went.
    static constexpr auto kConfirmations = "confirmations";
    static constexpr int kMostLent = 500;
    static constexpr int kLeaseSec = 15 * 60;

    explicit LotwLog(LogbookStore& store);

    // What is lent stays so, because it may be on its way to LoTW.
    bool turnOn(const QDateTime& today, bool older);
    bool turnOff();

    // A station location as contacts name it, or an empty name for those that
    // name none.
    struct Place {
        QString name;
        // The station location in TQSL. An empty one is "Do not send", and none
        // is that the operator has not chosen yet. Neither is ever lent.
        std::optional<QString> tqsl;
        int waiting{0};
    };
    std::optional<QVector<Place>> places();
    bool setPlace(const QString& place, const std::optional<QString>& tqsl);

    // How sending with one TQSL station location goes.
    struct Course {
        QString tqsl;
        std::optional<TqslOutcome::Kind> last; // How the last run ended.
        QDateTime nextTry;                     // Invalid when there is no wait.
        QDateTime lastSuccess;
        int ready{0};      // Contacts that can be lent now.
        QDateTime lentUntil; // The first lease that ends. Invalid without one.
    };
    // Contacts go once a day, all that are there then: `night` is when the last
    // day began.
    std::optional<QVector<Course>> courses(const QDateTime& now, const QDateTime& night);

    struct Lot {
        QUuid lease;
        QString tqsl;
        QByteArray adif;
        int contacts{0};
        QDateTime until;
    };
    // Lends contacts of one of these TQSL station locations, or of any. No
    // contact is lent twice at a time. Null, without an error, when there are
    // none now.
    std::optional<Lot> lend(const QDateTime& now, const QDateTime& night, const std::optional<QStringList>& tqsl);
    enum class Settled {
        Done,
        Before,    // This was reported already.
        LentAgain, // It ended, and another computer has some of these now.
        Unknown
    };
    // How the run with that lease ended. One that ended late still counts while
    // nobody else has any of its contacts. A contact that was changed meanwhile
    // is sent again.
    std::optional<Settled> settle(const QUuid& lease, TqslOutcome::Kind kind, const QDateTime& now, const QDateTime& night);
    // The operator wants everything to be sent now.
    bool sendNow();

    // Contacts that TQSL left out of what it sent. It says only that LoTW had
    // them or that they are outside the dates of the certificate. They count as
    // sent, so they do not go every day, until sendLeftOut().
    struct LeftOut {
        int all{0};  // Each of these was left out,
        int some{0}; // and of these at least one, but TQSL does not say which.
        struct Contact {
            QUuid uid;
            QString call;
            QDateTime at;
        };
        QVector<Contact> contacts; // The latest ones.
    };
    std::optional<LeftOut> leftOut(int most);
    bool sendLeftOut();

    // Whose station a location in TQSL is, as the operator chose it. Another
    // computer can have one with the same name. Empty when it is not known.
    struct Station {
        QString callsign, grid;
    };
    std::optional<Station> stationOf(const QString& place);
    bool setStation(const QString& place, const Station& station);

    // The last date that LoTW gave, or empty for all confirmations.
    std::optional<QString> since();
    bool setSince(const QString& since);

private:
    // Contacts go once a day.
    struct Day {
        qint64 began{0}; // Seconds. 0 when all of them may go.
        qint64 upTo{0};  // The last contact that may go.
    };
    std::optional<Day> day();
    bool saveDay(const Day& day); // Inside a write.
    bool run(const QString& sql, const QVariantList& values = {});
    // All of it or nothing.
    template <class F> bool write(F changes);
    bool storeResume(const QString& destination, const QString& resume);
};

} // namespace NereusSDR
