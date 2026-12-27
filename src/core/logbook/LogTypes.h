// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook types.
#pragma once
#include "core/GreatCircle.h"
#include "core/NereusCoreExport.h"
#include "models/LogEntry.h"

#include <QDate>
#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVector>

#include <atomic>
#include <memory>
#include <optional>

namespace NereusSDR {

enum class LogAction { Add, Edit, Delete, Restore };
enum class LogSource { Operator, OldDevice, Wavelog, QrzLogbook, Eqsl, Lotw, Wsjtx, Import, Backup };

// One contact in the station log. `uid` is its permanent identity on every
// device; `id` is only this file's row number.
struct NEREUS_CORE_EXPORT LogContact {
    qint64 id{0};
    QUuid uid;
    qint64 rev{0};
    QDateTime deletedAt; // Invalid unless the contact is in Deleted.
    LogEntry entry;
    // The record as the log holds it, with everything LogEntry has no place
    // for. Empty when it was not read from a log.
    QByteArray adif;
    // The value stored under an ADIF name (upper case), as the ADIF record
    // spells it. Empty when the contact does not have it.
    QString field(const QString& adifName) const;
};

// What is asked of one contact.
struct ContactChange {
    QUuid uid;
    LogAction action{LogAction::Edit};
    // The revision this was based on. 0 when that is not known, which counts
    // as older than every change already made.
    qint64 baseRev{0};
    // By ADIF name, only what changed. An empty value removes the field.
    QMap<QString, QString> fields;
};

// Who makes a change: a paired device, or nobody named on the Core itself.
struct LogDevice {
    LogDevice() = default;
    LogDevice(const QString& pairedName, const QString& pairedId = {}) : name(pairedName), id(pairedId) {}
    LogDevice(const char* pairedName) : name(QString::fromUtf8(pairedName)) {}
    QString name; // To show. Several devices can have the same one.
    // The pairing's own. It tells devices apart, and stays in this log: it is
    // never sent to a device or written to the program's log.
    QString id;
    // Set when the device is removed from the Core. What it asked for and has
    // not been started is then left.
    std::shared_ptr<const std::atomic<bool>> removed;
    bool isRemoved() const { return removed && removed->load(); }
};

// Changes that are saved together or not at all.
struct ChangeSet {
    QUuid opId; // Applied once, however often it arrives.
    // What Undo reverses as one. Several sets of one device and source may
    // share it. When null the set is a group of its own and its opId names the
    // group.
    QUuid groupId;
    // The group this set reverses. The log works out the changes for itself,
    // so `changes` is not read.
    QUuid undoes;
    QString device;
    QString deviceId; // LogDevice::id.
    QString title;
    LogSource source{LogSource::Operator};
    // When the change was made, as its device says. Only shown: `seq` is the
    // order and revisions decide who wins. A time that is still to come is
    // left out.
    QDateTime madeAt;
    // Made on a device that had no connection to the Core.
    bool offline{false};
    QVector<ContactChange> changes;
};

struct ApplyResult {
    enum class Status {
        Applied,
        AlreadyApplied,
        // Saved, but `blocking` were not deleted, and `reason` says why. The
        // history has a note for each. Sending it again says the same.
        Kept,
        Refused, // Asking again will not help until something else changes.
        Failed   // Nothing was saved. The same set may be tried again.
    };
    Status status{Status::Failed};
    qint64 headSeq{0};
    QString reason; // For the operator, when refused, failed or kept.
    QVector<QUuid> blocking;
};

// One entry in the history. An Edit without fields records why a change that
// arrived was not made; `title` says so.
struct LogChange {
    qint64 seq{0};
    QUuid uid;
    qint64 rev{0};
    LogAction action{LogAction::Edit};
    QMap<QString, QPair<QString, QString>> fields; // Before and after.
    QDateTime at;     // When this log saved it.
    QDateTime madeAt; // When it was made, for the operator. `at` when not known.
    QString device;
    LogSource source{LogSource::Operator};
    QUuid groupId, opId, undoes;
    QString title;
};

struct LogGroup {
    QUuid groupId;
    QString title, device;
    LogSource source{LogSource::Operator};
    QDateTime at;
    int contacts{0};
    bool undone{false};
    QString cannotUndo; // Why not. Empty when Undo works.
};

// Contacts by how far away they were, measured between the middles of the grid
// squares. A contact without a square has no distance.
struct NEREUS_CORE_EXPORT LogDistance {
    QString from; // Where a contact was made from that does not say so itself.
    bool miles{true}; // What the two ends are in. Kilometers otherwise.
    int atLeast{0}, below{0}; // 0 for `below` means no limit.
    bool unknown{false}; // Only those whose distance is not known.
    // In those units. `mine` is the operator's own square in the contact, and
    // `from` takes its place when it is none.
    std::optional<double> to(const QString& grid, const QString& mine) const;
    bool holds(const QString& grid, const QString& mine) const { return holds(to(grid, mine)); }
    bool holds(const std::optional<double>& distance) const; // As to() has it.
    QJsonObject toJson() const;
    static LogDistance fromJson(const QJsonObject& json);
    bool operator==(const LogDistance&) const = default;
};

// Which contacts to show or count. Values in one list are alternatives;
// everything else set here must hold as well.
struct NEREUS_CORE_EXPORT LogFilter {
    // Words that must all appear, each in the callsign, name, place, country,
    // grid or comment. Capital letters make no difference.
    QString text;
    // Band and country as the log names them, mode group as
    // ContactFields::modeGroup does. A grid also finds the squares inside it.
    QStringList bands, modeGroups, countries, continents, states, grids, locations;
    QDateTime from, to; // Both ends are included. Invalid means no limit.
    QString contestId;
    QString park, summit; // At either station.
    int confirmed{-1};    // 1 confirmed for awards (LoTW or a card), 0 not, -1 both.
    bool deleted{false};  // Only the contacts in Deleted. They are left out otherwise.
    bool needsYou{false}; // Only contacts with an open question.
    // "country", "band" or "state": only the first contact with each country,
    // with each country on each further band, or with each further one of the
    // United States. It is the first of the whole log, whatever else is set here.
    QString first;
    QString check;        // One of LogChecks::rules(). It finds what the last check of the log here found.
    // The contacts that count for an award, named as awardId() does, or only for
    // these entries of it (AwardRow::key). `confirmed` is then as that award
    // counts it. A name that is no award finds nothing.
    QString award;
    QStringList awardEntries;
    // For the figures of the statistics. All of these must hold.
    int hour{-1}; // Of the day, UTC. -1 for any.
    QVector<LogDistance> distances;
    // Details a contact does not have, or has as something the log does not
    // know: "band", "modeGroup" and "country".
    QStringList missing;
    QVector<QUuid> contacts; // Only these.
    QJsonObject toJson() const;
    static LogFilter fromJson(const QJsonObject& json);
};

// `column` is utc, callsign, band, freq_hz, mode, mode_group, country,
// continent, state, cq_zone, itu_zone, grid, park, my_park, summit, my_summit,
// contest_id, confirmed or deleted_at. Any other name sorts by utc. Blanks come
// last, and contacts that are equal come newest first.
struct LogSort {
    QString column{QStringLiteral("utc")};
    bool descending{true};
};

struct LogPage {
    QVector<LogContact> rows;
    qint64 total{0}; // Of the whole filter, not of this page.
};

// The contacts of one place on one band, for a map.
struct LogPlace {
    // A grid square of LogPlaces::gridLength characters, or fewer where that is
    // all the contacts say. "=" and an entity prefix for a country.
    QString at;
    bool isCountry() const { return at.startsWith(u'='); }
    GeoPosition position; // The middle of the square, or the country's.
    QString band, country;
    QString callsign; // Only when it is one contact.
    qint64 firstUtc{0}, lastUtc{0}; // Seconds.
    int contacts{0};
    bool confirmed{false}; // At least one of them, for awards.
};

struct LogPlaces {
    QVector<LogPlace> rows; // The one with the newest contact last.
    int gridLength{6}; // 4 when there would be too many places otherwise.
    qint64 total{0};     // Of the whole filter.
    qint64 atCountry{0}; // Those without a grid square, shown at their country.
    qint64 nowhere{0};   // Those with neither. They have no row.
    QVector<QPair<QDate, int>> months; // Contacts in each month that has any, oldest first.
    QVector<qint64> newCountries;      // When each country was first worked, oldest first.
};

// How many contacts each choice of a filter would show, with the rest of that
// filter as it is. By name as the filter takes it.
struct LogChoices {
    struct Month {
        int month{0}; // Years times 12, and the month counted from 0. UTC.
        QString band;
        qint64 contacts{0};
    };
    QMap<QString, qint64> bands, modeGroups, countries, continents;
    QVector<Month> months; // Whatever dates the filter has. Oldest first.
    QStringList allBands;  // Every band in the log.
    qint64 all{0}, deleted{0}; // In the log and in Deleted, without a filter.
};

// Countries are DXCC entities, states the 50 of the United States (the
// District of Columbia counts as Maryland) and zones CQ zones, as the awards
// count them: LoTW and cards confirm, eQSL and QRZ do not, and countries and
// states on 60m are left out.
struct LogTotals {
    qint64 contacts{0};
    int countries{0}, countriesConfirmed{0}, states{0}, statesConfirmed{0}, zones{0}, zonesConfirmed{0};
};

// What a contact with a station would be. Of newCountry, newBand, newMode and
// needQsl at most one is set, the first that holds: a country never worked, not
// on this band, not in this mode group on this band, or worked and not confirmed.
// needQsl is also set for a state that is not confirmed, which needState names.
struct WorkedStatus {
    bool newCountry{false}, newBand{false}, newMode{false}, dupe{false}, needQsl{false};
    QString country; // Empty when the callsign does not tell.
    QDateTime dupeAt;
    QString needState;
};

// A band and mode group on which a country was worked.
struct WorkedOn {
    QString band, modeGroup;
    bool confirmed{false}; // For awards.
    bool operator==(const WorkedOn&) const = default;
};

enum class QuestionKind { SameContact, BothChanged, GoneFromWavelog };
struct LogQuestion {
    QUuid id;
    QuestionKind kind{QuestionKind::SameContact};
    QVector<QUuid> contacts;
    QJsonObject details;
    QDateTime askedAt;
    QString answer; // Empty while the question is open.
};

} // namespace NereusSDR
