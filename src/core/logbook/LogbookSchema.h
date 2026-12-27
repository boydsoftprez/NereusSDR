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
#include <optional>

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
// itself. Any failure leaves the file at schema 1 with every contact. A log with
// fewer contacts than a copy made before an earlier upgrade has lost some, and
// is reported as damaged with that copy. When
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

// The answer to a question about the file. Unknown when it could not be asked,
// which is never taken for damage or for its absence.
enum class Answer { No, Yes, Unknown };
// Reads the whole file, which takes seconds for a large log.
NEREUS_CORE_EXPORT Answer isSound(QSqlDatabase& db);
// What to tell the operator about a file that is not.
NEREUS_CORE_EXPORT QString damagedReason();

// Copies the log at `path` to a new file with SQLite's own copy operation,
// checks the copy and waits for the disk to have it. Returns how many contacts
// the copy has outside Deleted, or nothing when it is not a good copy.
NEREUS_CORE_EXPORT std::optional<qint64> makeCopy(const QString& path, const QString& copyPath);
// The same count for an existing copy, or nothing when it is not whole. Never
// writes to it.
NEREUS_CORE_EXPORT std::optional<qint64> soundCopy(const QString& copyPath);
// Makes the log this connection has open a Core's own, inside the caller's
// transaction: it gets another book identity, so every device copies it again. A
// device's copy also loses what only a device keeps, with what it had still to
// send noted as done, and its changes are numbered as a Core numbers them.
NEREUS_CORE_EXPORT bool makeCoresOwn(QSqlDatabase& db);
// The same for a file that nothing has open, and waits for the disk to have it.
NEREUS_CORE_EXPORT bool makeCoresOwn(const QString& path);
// Whether a copy still has all that an older one has: every contact, in Deleted
// or not, and fewer than `mostGone` of them gone to Deleted. False too when that
// cannot be told. Never writes to either.
NEREUS_CORE_EXPORT bool standsInFor(const QString& copyPath, const QString& olderPath, int mostGone);
// Gives each contact of a whole copy that is not in Deleted to `contact`, which
// returns false to stop. Never writes to the copy. False with the reason when
// it could not be read to the end.
NEREUS_CORE_EXPORT bool readCopy(const QString& copyPath,
                                 const std::function<bool(const QUuid& uid, const QByteArray& adif)>& contact,
                                 QString* reason);
// The next contacts of the same, up to `most` after the one numbered `after`,
// each with its number. The copy is checked as a whole with the first, which
// takes seconds for a large one. Nothing, with the reason, when it cannot be read.
NEREUS_CORE_EXPORT std::optional<QVector<std::pair<qint64, QByteArray>>> partOfCopy(const QString& copyPath, qint64 after,
                                                                                    int most, QString* reason);

constexpr int kUnreadable = -1;
constexpr int kBusy = -2;
// The file's layout, or one of the two above.
NEREUS_CORE_EXPORT int version(QSqlDatabase& db);
// Why a file of that version cannot be used here. Empty when it can.
NEREUS_CORE_EXPORT QString versionProblem(int version);
// What to tell the operator about a database error. SQLite's own words are for
// the program's log.
NEREUS_CORE_EXPORT QString plainReason(const QSqlError& error);

// Every column of `contacts` worked out from the record, with its value, in
// one fixed order. Excludes id, uid, rev, deleted_at and adif.
NEREUS_CORE_EXPORT QVector<QPair<QString, QVariant>> searchColumns(const LogEntry& entry);

// One spelling for text that is searched, whatever its capital letters and
// however its accents are stored. `search_text` holds it.
NEREUS_CORE_EXPORT QString searchable(const QString& text);

// For a query: the text of one field of the stored record, or NULL. A record is
// written by this program, with its names in capital letters and the length in
// bytes.
NEREUS_CORE_EXPORT QString recordField(const QByteArray& name);
// Whether the record has that field, for a query: 1 or 0.
NEREUS_CORE_EXPORT QString hasRecordField(const QByteArray& name);

} // namespace NereusSDR::LogbookSchema
