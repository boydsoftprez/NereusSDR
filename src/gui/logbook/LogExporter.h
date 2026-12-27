// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original export of logged contacts.
#pragma once

#include "core/logbook/Cabrillo.h"
#include "core/logbook/LogTypes.h"
#include "gui/NereusGuiExport.h"

#include <QStringList>
#include <QUuid>
#include <QVector>

#include <functional>
#include <optional>

class QObject;

namespace NereusSDR {

class LogbookAccess;

// Writes contacts to a file on the log's thread, a few at a time.
namespace LogExporter {

struct Job {
    QString path;
    // Every contact the filter finds, or with `picked` only these.
    LogFilter filter;
    LogSort sort{QStringLiteral("utc"), false};
    bool picked{false};
    QVector<QUuid> contacts;
    QStringList csvColumns; // Empty for ADIF.
    // For a contest log. The filter is then its contacts and the order that of time.
    std::optional<CabrilloHeader> cabrillo;
};
// Answers with what was written, in words. The file is there complete or not
// at all, and one that was there before is replaced only by a complete one.
NEREUS_GUI_EXPORT void run(LogbookAccess* logbook, QObject* context, const Job& job,
                           std::function<void(bool ok, QString words)> done);

// Writes every contact of one of the Core's backups to an ADIF file on this
// computer, as run() writes one. They come in parts. Only reads the backup.
// `choose` gives the file, and is asked once the Core has sent the first part;
// without one nothing is written.
enum class Saved { Yes, No, NotChosen, CoreTooOld };
NEREUS_GUI_EXPORT void saveBackup(LogbookAccess* logbook, QObject* context, const QString& id,
                                  std::function<QString()> choose, std::function<void(Saved, QString words)> done);

} // namespace LogExporter
} // namespace NereusSDR
