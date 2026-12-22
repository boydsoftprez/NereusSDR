// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook database layout.
#pragma once
#include "core/logbook/LogTypes.h"

#include <QByteArray>
#include <QPair>
#include <QSqlDatabase>
#include <QSqlError>
#include <QVariant>
#include <QVector>

#include <functional>

namespace NereusSDR::LogbookSchema {

constexpr int kVersion = 2;
// How long one statement waits for another window or program using the file.
constexpr int kBusyWaitMs = 2000;

// The permanent identity of a contact known only by its stored ADIF text:
// everything written by schema 1, and everything exchanged by the version 1
// messages. The Core and each device work it out on their own and agree.
NEREUS_CORE_EXPORT QUuid identityFor(const QByteArray& storedAdif);

// Where a test can make the upgrade fail, in order.
enum UpgradeStep {
    SpaceChecked = 1,
    CopyMade,
    TablesCreated,
    ContactsCopied,
    CountsChecked,
    BeforeCommit
};

struct UpgradeResult {
    bool ok{false};
    // The old log is still in use, at schema 1. Contacts can be read and
    // added there. The next upgrade that succeeds carries them over.
    bool readOnly{false};
    QString reason;
    QString copyPath; // The dated copy of the old file.
    // The old file is damaged, or may be. It can be read as far as it goes and
    // nothing may be written to it.
    bool damaged{false};
};
// Upgrades an open schema 1 log in one transaction, after copying it beside
// itself. Any failure leaves the file at schema 1 with every contact. When
// neither readOnly nor damaged is set the log was not looked at (it is busy, or
// from a newer version) and must not be used.
// `faultForTest` returns true to fail after the step it is given.
NEREUS_CORE_EXPORT UpgradeResult upgrade(QSqlDatabase& db, const QString& path,
                                         const std::function<bool(int step)>& faultForTest = {});

// Free space needed to upgrade a file: twice its size and 50 MB.
NEREUS_CORE_EXPORT bool hasRoom(qint64 fileBytes, qint64 freeBytes);

// Lays out an empty log inside the caller's transaction. A device's copy
// starts with no book identity and takes the Core's.
NEREUS_CORE_EXPORT bool create(QSqlDatabase& db, bool deviceCopy, QString* reason);

constexpr int kUnreadable = -1;
constexpr int kBusy = -2;
// The file's layout, or one of the two above.
NEREUS_CORE_EXPORT int version(QSqlDatabase& db);
// Why a file of that version cannot be used here. Empty when it can.
NEREUS_CORE_EXPORT QString versionProblem(int version);
// What to tell the operator about a database error.
NEREUS_CORE_EXPORT QString plainReason(const QSqlError& error);

// Every column of `contacts` worked out from the record, with its value, in
// one fixed order. Excludes id, uid, rev, deleted_at and adif.
NEREUS_CORE_EXPORT QVector<QPair<QString, QVariant>> searchColumns(const LogEntry& entry);

// One spelling for text that is searched, whatever its capital letters and
// however its accents are stored. `search_text` holds it.
NEREUS_CORE_EXPORT QString searchable(const QString& text);

} // namespace NereusSDR::LogbookSchema
