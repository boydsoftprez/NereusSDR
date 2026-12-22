// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook types.
#pragma once
#include "core/NereusCoreExport.h"
#include "models/LogEntry.h"

#include <QDateTime>
#include <QMap>
#include <QPair>
#include <QString>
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

} // namespace NereusSDR
