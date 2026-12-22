// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook types.
#pragma once
#include "core/NereusCoreExport.h"
#include "models/LogEntry.h"

#include <QDateTime>
#include <QJsonObject>
#include <QMap>
#include <QPair>
#include <QString>
#include <QStringList>
#include <QUuid>
#include <QVector>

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

// Changes that are saved together or not at all.
struct ChangeSet {
    QUuid opId; // Applied once, however often it arrives.
    // What Undo reverses as one. Several sets may share it. When null the set
    // is a group of its own and its opId names the group.
    QUuid groupId;
    // The group this set reverses. The log works out the changes for itself,
    // so `changes` is not read.
    QUuid undoes;
    QString device;
    QString title;
    LogSource source{LogSource::Operator};
    QVector<ContactChange> changes;
};

struct ApplyResult {
    enum class Status {
        Applied,
        AlreadyApplied,
        Refused, // Asking again will not help until something else changes.
        Failed   // Nothing was saved. The same set may be tried again.
    };
    Status status{Status::Failed};
    qint64 headSeq{0};
    QString reason; // For the operator, when refused or failed.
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
    QDateTime at;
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
    QString check;        // A Check log finding. Until there are any, a name here finds nothing.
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

// Countries are DXCC entities, states the 50 of the United States (the
// District of Columbia counts as Maryland) and zones CQ zones. LoTW and cards
// confirm them. eQSL and QRZ do not.
struct LogTotals {
    qint64 contacts{0};
    int countries{0}, countriesConfirmed{0}, states{0}, statesConfirmed{0}, zones{0}, zonesConfirmed{0};
};

// What a contact with a station would be. Of newCountry, newBand, newMode and
// needQsl at most one is set, the first that holds: a country never worked, not
// on this band, not in this mode group on this band, or worked and not confirmed.
struct WorkedStatus {
    bool newCountry{false}, newBand{false}, newMode{false}, dupe{false}, needQsl{false};
    QString country; // Empty when the callsign does not tell.
    QDateTime dupeAt;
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
