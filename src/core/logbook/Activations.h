// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original parks and summits. What counts was read on
// 23 December 2026 in POTA's rules, docs.pota.app/docs/rules.html.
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

// Operating from a park or a summit, from Activate to Finish. It belongs to the
// computer that is there, not to the station: contacts that another one logs at
// home are not from the park. So it is kept in this computer's log only.
struct NEREUS_CORE_EXPORT Activation {
    enum class Program { Pota, Sota };
    QString id;
    Program program{Program::Pota};
    QString reference; // Parks with commas between them, or one summit.
    QDateTime startUtc;
    QDateTime endUtc; // Invalid while it runs.
    QString grid;     // Where it is. Empty when the operator did not say.
    bool isKnown() const { return !id.isEmpty(); }
    bool isRunning() const { return isKnown() && !endUtc.isValid(); }
    bool operator==(const Activation&) const = default;
    // {"id","program":"POTA|SOTA","reference","startUtc","endUtc","grid"}
    QJsonObject toJson() const;
    static std::optional<Activation> fromJson(const QJsonObject& json);
};

// Every UTC day of an activation counts by itself, also the part of the first
// day before Activate was pressed.
struct ActivationProgress {
    struct Day {
        QDate date;
        int counted{0};    // Contacts for a park, different stations for a summit.
        int duplicates{0}; // For a park only.
        bool operator==(const Day&) const = default;
    };
    int needed{0};
    QVector<Day> days;  // Those with a contact, oldest first.
    int contacts{0};    // In all, with the ones that do not count.
    int bothPlaces{0};  // Park to park, or summit to summit.
    int incomplete{0};  // Without a band or a mode. The program does not take them.
    QString problem;    // Why nothing could be counted. For the operator.
    Day on(const QDate& date) const;
    bool isComplete(const QDate& date) const { return needed > 0 && on(date).counted >= needed; }
};

// The parks or summits of other stations that are in the log.
struct HuntedPlaces {
    QMap<QString, int> contactsWith; // By reference. A contact with two parks is in both.
    int contacts{0};   // Each once.
    int bothPlaces{0}; // Those made from a park to a park, or from a summit to one.
};

namespace Activations {

inline constexpr int kParkContacts = 10;  // In one UTC day.
inline constexpr int kSummitStations = 4; // Different ones.

// "US-0001,US-0002" as a list, each once. What follows an @ is a state, as in
// "US-0001@US-MI", and is not part of the name.
NEREUS_CORE_EXPORT QStringList placesIn(const QString& references);
// Where a contact was made from, and where the other station was.
NEREUS_CORE_EXPORT QStringList ownPlaces(const LogContact& contact, Activation::Program program);
NEREUS_CORE_EXPORT QStringList theirPlaces(const LogContact& contact, Activation::Program program);
// Takes the station's own grid out of a contact, and what else says where it
// is, but not the park, the summit or the callsign.
NEREUS_CORE_EXPORT void leaveOutOwnGrid(QMap<QString, QString>& fields);

// What the operator typed as it is kept. Empty when it is no such reference.
NEREUS_CORE_EXPORT QString reference(Activation::Program program, const QString& typed);

NEREUS_CORE_EXPORT ActivationProgress progress(LogbookStore& store, const QString& activationId);
NEREUS_CORE_EXPORT ActivationProgress progress(LogbookStore& store, const Activation& activation, const QDateTime& now);
// The same from the contacts that ActivationBook::nextContacts gave.
NEREUS_CORE_EXPORT ActivationProgress progressOf(const Activation& activation, const QVector<LogContact>& contacts);
NEREUS_CORE_EXPORT HuntedPlaces hunted(LogbookStore& store, Activation::Program program);

} // namespace Activations

// The activations in a log. On the log's thread.
class NEREUS_CORE_EXPORT ActivationBook final {
public:
    // The newest of a program, which may have ended.
    static std::optional<Activation> latest(LogbookStore& store, Activation::Program program);
    static std::optional<Activation> find(LogbookStore& store, const QString& id);
    static bool save(LogbookStore& store, const Activation& activation);
    // The next contacts for a file, oldest first and up to LogbookStore::kBatch
    // of the log looked at: those of the activation or, without one, those with
    // a summit that were not made from one. `after` is where to go on, and
    // starts out empty. False when there are no more.
    struct Place {
        qint64 utc{-1}, id{0};
    };
    static bool nextContacts(LogbookStore& store, const std::optional<Activation>& activation, const QDateTime& now,
                             Place& after, QVector<LogContact>& contacts);
    static HuntedPlaces hunted(LogbookStore& store, Activation::Program program);
};

} // namespace NereusSDR
