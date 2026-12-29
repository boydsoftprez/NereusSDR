// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook backups.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QJsonArray>
#include <QObject>
#include <QSet>
#include <QTimer>

#include <functional>
#include <optional>

namespace NereusSDR {

class LogbookStore;
class LogbookWorker;

struct BackupEntry {
    QString id; // The file's name without its ending.
    QDateTime at;
    QString why; // For the operator: "Nightly", "Before an import".
    qint64 bytes{0};
    qint64 contacts{0}; // Outside Deleted.
};

// What restoring a backup would do to the log as it is now.
struct BackupPreview {
    int bringsBack{0};
    int movesToDeleted{0};
    int changes{0};
    QVector<QUuid> samples; // A few of each, in that order.
    QStringList words;      // Of each of them: "K1ABC, 2026-03-14, 20m SSB".
    // Contacts in the backup without a callsign or a time. They stay behind.
    int leftOut{0};
};

// Some contacts of a backup, for a file.
struct BackupPart {
    QJsonArray records; // As ADIF, each as an export writes it.
    int unreadable{0};  // Those that are no contact any more, and are not in it.
    qint64 next{0};     // Where to go on. 0 when these are the last.
};

// Whole copies of the log in one folder. Copies are made and read on the log's
// thread. `now` gives local time and is called on the thread this lives on.
// The worker must be deleted before this is.
class NEREUS_CORE_EXPORT LogbookBackups final : public QObject {
    Q_OBJECT
public:
    static constexpr int kNightlyKept = 14;
    static constexpr int kWeeklyKept = 8; // The first of each week, from Monday.
    static constexpr int kBeforeChangeKept = 10;
    static constexpr int kAskedForKept = 10;
    static constexpr int kLargeChange = 20;
    static constexpr qint64 kSpareBytes = 500LL * 1024 * 1024;

    LogbookBackups(LogbookWorker& worker, const QString& folder, std::function<QDateTime()> now,
                   QObject* parent = nullptr);

    // Makes one now if the last is over a day old, then one each night at 03:00.
    void start();
    // Makes the nightly one if it is due. Asked every minute.
    void checkTime();

    // Newest first.
    QVector<BackupEntry> entries() const { return m_entries; }
    // Why no new backups are made. Empty when they are.
    QString problem() const { return m_problem; }

    // As entries(), but after everything asked before this is done.
    void list(QObject* context, std::function<void(QVector<BackupEntry>)> done);
    // One the operator asked for. An empty reason means it was made.
    void make(QObject* context, std::function<void(QString reason)> done, const LogDevice& device = {});
    // Nothing, with the reason, when the backup cannot be restored.
    void preview(const QString& id, QObject* context,
                 std::function<void(std::optional<BackupPreview>, QString reason)> done);
    // The contacts of a backup outside Deleted, in as many parts as it takes.
    // `after` is 0 and then the `next` of the part before. Each is as large as
    // a reply to a device may be. Only reads.
    void contacts(const QString& id, qint64 after, QObject* context,
                  std::function<void(std::optional<BackupPart>, QString reason)> done);
    // One change group, which Undo reverses. A second request with the same
    // `opId` changes nothing.
    void restore(const QString& id, const QUuid& opId, const LogDevice& device, QObject* context,
                 std::function<void(ApplyResult)> done);
    // The newest in a folder, without looking into it. On any thread.
    static std::optional<BackupEntry> newestIn(const QString& folder);
    // For a log that is missing or damaged: puts a copy of this backup in its
    // place, as another log to the devices, which may have more than it. A
    // damaged file stays beside it under another name. The reason when that was
    // not done, and then everything is as it was.
    void useInstead(const QString& id, const LogDevice& device, QObject* context, std::function<void(QString reason)> done);
    // For a log that is damaged: the newest backup that is whole.
    void findNewestGood(QObject* context, std::function<void(std::optional<BackupEntry>)> done);

    // On the log's thread, before a set is applied: makes a backup before an
    // import and before one action reaches 20 contacts. An action is a group,
    // however many sets it comes in, and has one backup. Empty, or the reason
    // when one was needed and could not be made. The next set of the action
    // tries again.
    QString beforeChange(LogbookStore& store, const ChangeSet& set, const QDateTime& now);
    // The same for an action that will reach so many contacts, before its first.
    QString beforeChange(LogbookStore& store, const QUuid& group, qsizetype contacts, const QDateTime& now);

    // The free space the next backups find.
    void setFreeBytesForTest(qint64 bytes);
    // Where a test can make useInstead() fail, in order. True fails after it.
    enum UseStep { Copied = 1, MadeOwn, MovedAside };
    void setUseFaultForTest(std::function<bool(int step)> fault);

signals:
    void changed();

private:
    enum class Kind { Nightly, Weekly, Asked, Import, Restore, Change };
    struct File {
        Kind kind;
        BackupEntry entry;
    };
    static std::optional<File> fileOf(const QString& path);
    static QString wordsFor(Kind kind);
    void makeNightly(bool onlyIfOld);

    // The rest runs on the log's thread.
    static QVector<File> filesIn(const QString& path);
    QVector<File> files() const { return filesIn(m_folder); }
    QVector<BackupEntry> allEntries() const;
    QString pathOf(const QString& id) const; // Empty when there is none.
    // The reason it was not made, or empty. `keep` is never removed.
    QString makeNow(LogbookStore& store, Kind kind, const QDateTime& now, const QString& keep = {});
    void removeOld(const QStringList& keep, const QDateTime& now);
    void say(const QString& problem);

    LogbookWorker& m_worker;
    const QString m_folder;
    std::function<QDateTime()> m_now;
    QTimer m_timer;
    QDateTime m_next;
    QVector<BackupEntry> m_entries;
    QString m_problem;
    // On the log's thread only.
    std::optional<qint64> m_freeBytesForTest;
    std::function<bool(int)> m_useFaultForTest;
    QSet<QUuid> m_backedUp; // Groups that have had their backup.
};

} // namespace NereusSDR
