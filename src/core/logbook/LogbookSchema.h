// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook database layout.
#pragma once
#include "core/logbook/LogTypes.h"

#include <QByteArray>
#include <QPair>
#include <QSqlDatabase>
#include <QVariant>
#include <QVector>

#include <functional>

namespace NereusSDR::LogbookSchema {

constexpr int kVersion = 2;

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
};
// Upgrades an open schema 1 log in one transaction, after copying it beside
// itself. Any failure leaves the file at schema 1 with every contact.
// `faultForTest` returns true to fail after the step it is given.
NEREUS_CORE_EXPORT UpgradeResult upgrade(QSqlDatabase& db, const QString& path,
                                         const std::function<bool(int step)>& faultForTest = {});

// Free space needed to upgrade a file: twice its size and 50 MB.
NEREUS_CORE_EXPORT bool hasRoom(qint64 fileBytes, qint64 freeBytes);

// Lays out an empty log inside the caller's transaction. A device's copy
// starts with no book identity and takes the Core's.
NEREUS_CORE_EXPORT bool create(QSqlDatabase& db, bool deviceCopy, QString* reason);

// -1 when the file cannot be read.
NEREUS_CORE_EXPORT int version(QSqlDatabase& db);

// Every column of `contacts` worked out from the record, with its value, in
// one fixed order. Excludes id, uid, rev, deleted_at and adif.
NEREUS_CORE_EXPORT QVector<QPair<QString, QVariant>> searchColumns(const LogEntry& entry);

} // namespace NereusSDR::LogbookSchema
