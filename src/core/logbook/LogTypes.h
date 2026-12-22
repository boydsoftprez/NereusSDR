// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook types.
#pragma once
#include "core/NereusCoreExport.h"
#include "models/LogEntry.h"

#include <QDateTime>
#include <QString>
#include <QUuid>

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

} // namespace NereusSDR
