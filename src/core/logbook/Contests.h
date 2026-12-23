// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original contest logging. The rules were read on
// 22 December 2026: cqww.com/rules.htm (2026) and
// www.arrl.org/field-day-rules (2026, revised 1 March 2026).
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

namespace NereusSDR {

class LogbookStore;

// One running of a contest by this station. The Core keeps it, and every
// device sees the same. Its contacts are those with its CONTEST_ID from
// `started` on, so last year's never count.
struct NEREUS_CORE_EXPORT ContestSession {
    QString id;
    qint64 rev{0};
    QString contest; // As ADIF names it in CONTEST_ID.
    QDateTime started;
    QDateTime ended; // Invalid while it runs.
    QString call;    // The callsign used in it.
    QString sent;    // "05", or "3A CT". Without the report.
    int power{1};    // ARRL Field Day: 1, 2 or 5.
    int bonus{0};    // ARRL Field Day: points added after the multiplier.
    bool isKnown() const { return !id.isEmpty(); }
    bool isRunning() const { return isKnown() && !ended.isValid(); }
    bool operator==(const ContestSession&) const = default;
    QJsonObject toJson() const;
    static ContestSession fromJson(const QJsonObject& json); // Not known when it cannot be read.
};

struct ContestScore {
    struct Band {
        QString band;
        int contacts{0}, points{0}, multipliers{0};
    };
    QVector<Band> bands; // The contest's own that have a contact, longest wave first.
    // Contacts and points leave out what does not count.
    int contacts{0}, points{0};
    int multipliers{0}; // Zones and countries of all bands together, or the power multiplier.
    int bonus{0};
    qint64 total{0};
    int dupes{0};
    int outside{0};    // On a band or in a mode the contest does not have.
    int unplaced{0};   // No country is known, so no points could be given.
    int unnumbered{0}; // Logged while the Core could not give a number.
    int perHour10{0}, perHour60{0}; // Contacts an hour, by the last 10 and 60 minutes.
    QString problem;   // Why there is no score. For the operator.
};

namespace Contests {

inline constexpr auto kCqWwSsb = "CQ-WW-SSB";
inline constexpr auto kCqWwCw = "CQ-WW-CW";
inline constexpr auto kFieldDay = "ARRL-FIELD-DAY";

NEREUS_CORE_EXPORT bool isKnown(const QString& contest);
inline bool isFieldDay(const QString& contest) { return contest == QLatin1StringView(kFieldDay); }
NEREUS_CORE_EXPORT QString nameOf(const QString& contest); // "CQ World Wide SSB"
NEREUS_CORE_EXPORT QStringList bands(const QString& contest);
// Whether a contact on this band and in this mode group can count.
NEREUS_CORE_EXPORT bool counts(const QString& contest, const QString& band, const QString& modeGroup);

// The ARRL and RAC sections, by abbreviation.
NEREUS_CORE_EXPORT const QMap<QString, QString>& sections();

// An exchange as it is logged: "5" is "05", "3a,ct" is "3A CT". Empty when it
// cannot be one, and exchangeProblem() then says why.
NEREUS_CORE_EXPORT QString exchange(const QString& contest, const QString& typed);
NEREUS_CORE_EXPORT QString exchangeProblem(const QString& contest, const QString& typed);
// Why this cannot be started or changed to. Empty when it can.
NEREUS_CORE_EXPORT QString problem(const ContestSession& session);

// The score of the newest running of a contest in this log.
NEREUS_CORE_EXPORT ContestScore score(LogbookStore& store, const QString& contestId);
NEREUS_CORE_EXPORT ContestScore score(LogbookStore& store, const ContestSession& session, const QDateTime& now);

} // namespace Contests

// The contests in a log. On the log's thread.
class NEREUS_CORE_EXPORT ContestBook final {
public:
    // The newest, or the newest running of one contest. It may have ended.
    static std::optional<ContestSession> latest(LogbookStore& store, const QString& contest = {});
    // Answers a "contest" request of logbook.exchange.v2. `do` is
    //   state
    //   start    with `contest`, a session. Its id is made by who asks, so that
    //            asking again starts nothing twice. Refused while one runs.
    //   change   the same: callsign, what is sent, power and bonus.
    //   end, resume, number   with `id`. `number` gives the next contact
    //            number, which is never given again.
    // The answer has `ok`, `reason`, `number` and always the newest `contest`.
    static QJsonObject answer(LogbookStore& store, const QJsonObject& request, const QDateTime& now);
    // Keeps what the Core said in a device's copy of its log, for when there
    // is no connection. Does nothing in the Core's own log.
    static void remember(LogbookStore& store, const ContestSession& session);
    static ContestScore score(LogbookStore& store, const ContestSession& session, const QDateTime& now);

private:
    static bool nextNumber(LogbookStore& store, const QString& id, int& number);
};

} // namespace NereusSDR
