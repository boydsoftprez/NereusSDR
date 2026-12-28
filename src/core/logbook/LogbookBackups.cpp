// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook backups.
#include "LogbookBackups.h"
#include "ContactFields.h"
#include "LogFiles.h"
#include "LogbookSchema.h"
#include "LogbookWire.h"
#include "LogbookWorker.h"
#include "core/AdifLog.h"
#include "core/LogCategories.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QStorageInfo>
#include <QTimeZone>

#include <algorithm>
#include <utility>

namespace NereusSDR {
namespace {

constexpr int kLookMs = 60 * 1000;
constexpr qint64 kDaySeconds = 24 * 60 * 60;
constexpr qint64 kTryAgainSeconds = 60 * 60;
constexpr int kSamplesOfEach = 7;
constexpr auto kNoSpace = "There is not enough free space for new backups.";
constexpr auto kNotMade = "The last backup could not be made.";
constexpr auto kNotThere = "This backup is no longer there.";
constexpr auto kSameAsNow = "This backup is the same as your log now. There is nothing to restore.";
constexpr auto kStampFormat = "yyyyMMdd-HHmmss";
// As the file names spell the kinds, in the order of LogbookBackups::Kind.
constexpr const char* kKindNames[] = {"nightly", "weekly", "asked", "import", "restore", "change"};

QDateTime nextNight(const QDateTime& now)
{
    const QTime at(3, 0);
    QDateTime next(now.date(), at, now.timeZone());
    if (next <= now) { next = QDateTime(now.date().addDays(1), at, now.timeZone()); }
    return next;
}

std::pair<int, int> weekOf(const QDateTime& at, const QTimeZone& zone)
{
    int year = 0;
    const int week = at.toTimeZone(zone).date().weekNumber(&year);
    return {year, week};
}

} // namespace

LogbookBackups::LogbookBackups(LogbookWorker& worker, const QString& folder, std::function<QDateTime()> now,
                               QObject* parent)
    : QObject(parent), m_worker(worker), m_folder(folder), m_now(std::move(now))
{
    m_timer.setInterval(kLookMs);
    connect(&m_timer, &QTimer::timeout, this, &LogbookBackups::checkTime);
}

QString LogbookBackups::wordsFor(Kind kind)
{
    switch (kind) {
    case Kind::Nightly: return QStringLiteral("Nightly");
    case Kind::Weekly: return QStringLiteral("Weekly");
    case Kind::Asked: return QStringLiteral("You asked");
    case Kind::Import: return QStringLiteral("Before an import");
    case Kind::Restore: return QStringLiteral("Before restoring");
    case Kind::Change: return QStringLiteral("Before a large change");
    }
    return {};
}

// Everything the list shows is in the name, so no backup is opened for it and a
// copy moved to another computer keeps it.
std::optional<LogbookBackups::File> LogbookBackups::fileOf(const QString& path)
{
    static const QRegularExpression ours(
        QStringLiteral("^logbook-([0-9]{8}-[0-9]{6})-(nightly|weekly|asked|import|restore|change)-([0-9]+)(_[0-9]+)?$"));
    const QFileInfo info(path);
    const QRegularExpressionMatch match = ours.match(info.completeBaseName());
    if (!match.hasMatch()) { return std::nullopt; }
    QDateTime at = QDateTime::fromString(match.captured(1), QString::fromLatin1(kStampFormat));
    if (!at.isValid()) { return std::nullopt; }
    at = QDateTime(at.date(), at.time(), QTimeZone::utc());
    const QString spelled = match.captured(2);
    const auto name = std::find_if(std::cbegin(kKindNames), std::cend(kKindNames),
                                   [&spelled](const char* known) { return spelled == QLatin1StringView(known); });
    const Kind kind = static_cast<Kind>(std::distance(std::cbegin(kKindNames), name));
    return File{kind, {info.completeBaseName(), at, wordsFor(kind), info.size(), match.captured(3).toLongLong()}};
}

void LogbookBackups::start()
{
    m_next = nextNight(m_now());
    m_timer.start();
    makeNightly(true);
}

void LogbookBackups::checkTime()
{
    const QDateTime now = m_now();
    if (now < m_next) {
        // The clock may have been set back since.
        m_next = std::min(m_next, nextNight(now));
        return;
    }
    m_next = nextNight(now);
    makeNightly(false);
}

void LogbookBackups::makeNightly(bool onlyIfOld)
{
    const QDateTime now = m_now();
    m_worker.ask<QString>(this, [this, now, onlyIfOld](LogbookStore& store) {
        if (QFileInfo(m_worker.path()).size() == 0) { return QString(); } // There is no log to back up.
        if (onlyIfOld) {
            // Left by a crash. Nothing else is making a copy now.
            QDir folder(m_folder);
            for (const QString& name : folder.entryList({"logbook-*.partial", "logbook-*.partial-journal"}, QDir::Files)) {
                folder.remove(name);
            }
            for (const File& file : files()) {
                // One from a clock that was ahead says nothing about today.
                const qint64 age = file.entry.at.secsTo(now);
                if ((file.kind == Kind::Nightly || file.kind == Kind::Weekly) && age >= 0 && age <= kDaySeconds) {
                    say({});
                    return QString();
                }
            }
        }
        return makeNow(store, Kind::Nightly, now);
    }, [this](const QString& reason) {
        if (!reason.isEmpty()) { m_next = std::min(m_next, m_now().addSecs(kTryAgainSeconds)); }
    });
}

void LogbookBackups::list(QObject* context, std::function<void(QVector<BackupEntry>)> done)
{
    m_worker.ask<QVector<BackupEntry>>(context, [this](LogbookStore&) { return allEntries(); }, std::move(done));
}

void LogbookBackups::make(QObject* context, std::function<void(QString)> done, const LogDevice& device)
{
    m_worker.ask<QString>(context, [this, device, now = m_now()](LogbookStore& store) {
        if (device.isRemoved()) { return QString(); }
        return makeNow(store, Kind::Asked, now);
    }, std::move(done));
}

void LogbookBackups::preview(const QString& id, QObject* context,
                             std::function<void(std::optional<BackupPreview>, QString)> done)
{
    using Seen = std::pair<std::optional<BackupPreview>, QString>;
    m_worker.ask<Seen>(context, [this, id](LogbookStore& store) -> Seen {
        const QString path = pathOf(id);
        if (path.isEmpty()) { return {std::nullopt, QString::fromLatin1(kNotThere)}; }
        BackupPreview preview;
        QVector<ContactChange> changes;
        if (!store.differencesFrom(path, changes, preview.leftOut)) { return {std::nullopt, store.error()}; }
        QVector<QUuid> back;
        QVector<QUuid> away;
        QVector<QUuid> different;
        const auto count = [](int& total, QVector<QUuid>& samples, const QUuid& uid) {
            if (++total <= kSamplesOfEach) { samples.append(uid); }
        };
        for (const ContactChange& change : std::as_const(changes)) {
            switch (change.action) {
            case LogAction::Add:
            case LogAction::Restore: count(preview.bringsBack, back, change.uid); break;
            case LogAction::Delete: count(preview.movesToDeleted, away, change.uid); break;
            case LogAction::Edit: count(preview.changes, different, change.uid); break;
            }
        }
        preview.samples = back + away + different;
        for (const QUuid& uid : std::as_const(preview.samples)) {
            const auto change = std::find_if(changes.cbegin(), changes.cend(), [&uid](const ContactChange& one) { return one.uid == uid; });
            QMap<QString, QString> fields = change->fields;
            if (const std::optional<LogContact> here = store.contact(uid)) {
                fields = LogbookStore::fieldsIn(here->adif.isEmpty() ? here->entry.toAdifRecord().toUtf8() : here->adif);
            }
            const QDate day = QDate::fromString(fields.value("QSO_DATE"), QStringLiteral("yyyyMMdd"));
            const QString mode = ContactFields::modeName(fields.value("MODE"), fields.value("SUBMODE"));
            QStringList words{fields.value("CALL").toUpper(), day.toString(Qt::ISODate), (fields.value("BAND").toLower() + u' ' + mode).trimmed()};
            words.removeAll(QString());
            preview.words.append(words.join(QStringLiteral(", ")));
        }
        return {preview, QString()};
    }, [done = std::move(done)](const Seen& seen) {
        if (done) { done(seen.first, seen.second); }
    });
}

void LogbookBackups::contacts(const QString& id, qint64 after, QObject* context,
                              std::function<void(std::optional<BackupPart>, QString)> done)
{
    using Read = std::pair<std::optional<BackupPart>, QString>;
    m_worker.ask<Read>(context, [this, id, after](LogbookStore&) -> Read {
        const QString path = pathOf(id);
        if (path.isEmpty()) { return {std::nullopt, QString::fromLatin1(kNotThere)}; }
        QString reason;
        const auto rows = LogbookSchema::partOfCopy(path, after, LogbookWire::kMaxContacts + 1, &reason);
        if (!rows) { return {std::nullopt, reason}; }
        BackupPart part;
        qsizetype bytes = 0;
        qint64 last = after;
        for (const auto& [number, adif] : *rows) {
            const QVector<LogEntry> read = AdifLog::parse(adif);
            const QString record = read.size() == 1
                ? QString::fromUtf8(LogFiles::adifRecord({number, {}, 0, {}, read.first(), adif})) : QString();
            const qsizetype size = QJsonDocument(QJsonArray{record}).toJson(QJsonDocument::Compact).size();
            const bool full = part.records.size() + part.unreadable >= LogbookWire::kMaxContacts
                || (!part.records.isEmpty() && bytes + size > LogbookWire::kMaxBatchBytes);
            if (full) {
                part.next = last;
                break;
            }
            last = number;
            bytes += size;
            if (record.isEmpty()) {
                ++part.unreadable;
            } else {
                part.records.append(record);
            }
        }
        return {part, QString()};
    }, [done = std::move(done)](const Read& read) {
        if (done) { done(read.first, read.second); }
    });
}

void LogbookBackups::restore(const QString& id, const QUuid& opId, const LogDevice& device, QObject* context,
                             std::function<void(ApplyResult)> done)
{
    m_worker.ask<ApplyResult>(context, [this, id, opId, device, now = m_now()](LogbookStore& store) {
        ApplyResult result;
        result.status = ApplyResult::Status::Refused;
        if (device.isRemoved()) { return result; }
        if (store.hasApplied(opId)) {
            // Answered as it was the first time, whatever the log holds now.
            ChangeSet again;
            again.opId = opId;
            return store.apply(again);
        }
        const QString path = pathOf(id);
        const std::optional<File> file = fileOf(path);
        if (path.isEmpty() || !file) {
            result.reason = QString::fromLatin1(kNotThere);
            return result;
        }
        ChangeSet set;
        int leftOut = 0;
        if (!store.differencesFrom(path, set.changes, leftOut)) {
            result.reason = store.error();
            return result;
        }
        if (leftOut > 0) { qCWarning(lcLogbook) << leftOut << "contacts of a backup are incomplete and stay behind"; }
        if (set.changes.isEmpty()) {
            result.reason = QString::fromLatin1(kSameAsNow);
            return result;
        }
        // Restoring can be undone, so it goes ahead without this one.
        makeNow(store, Kind::Restore, now, id);
        // One set, so that a log is never left half restored.
        set.opId = opId;
        set.device = device.name;
        set.deviceId = device.id;
        set.source = LogSource::Backup;
        set.title = QStringLiteral("Restored the backup of %1")
                        .arg(file->entry.at.toTimeZone(now.timeZone()).toString(QStringLiteral("yyyy-MM-dd HH:mm")));
        return store.apply(set);
    }, std::move(done));
}

std::optional<BackupEntry> LogbookBackups::newestIn(const QString& folder)
{
    const QVector<File> all = filesIn(folder);
    return all.isEmpty() ? std::nullopt : std::optional(all.first().entry);
}

void LogbookBackups::useInstead(const QString& id, const LogDevice& device, QObject* context,
                                std::function<void(QString)> done)
{
    m_worker.replace(context, [this, id, device, log = m_worker.path(), stamp = m_now().toString(QStringLiteral("yyyyMMdd-HHmmss"))] {
        const QString notDone = QStringLiteral("The backup could not be put in place. Nothing was changed.");
        const QString from = pathOf(id);
        if (device.isRemoved()) { return QStringLiteral("This device is no longer paired with the Core."); }
        if (from.isEmpty()) { return QString::fromLatin1(kNotThere); }
        if (!LogbookSchema::soundCopy(from)) { return QStringLiteral("This backup is damaged, so it cannot be used."); }
        const QString fresh = log + QStringLiteral(".fresh");
        const auto faulted = [this](int step) { return m_useFaultForTest && m_useFaultForTest(step); };
        const auto dropFresh = [&fresh] {
            for (const char* const end : {"", "-journal"}) { QFile::remove(fresh + QLatin1StringView(end)); }
        };
        dropFresh();
        if (!QFile::copy(from, fresh) || faulted(Copied)
            || !QFile::setPermissions(fresh, QFile::ReadOwner | QFile::WriteOwner)
            // Devices may have contacts that it lacks, so it is never the log
            // they knew. Nothing was moved yet, should that fail.
            || !LogbookSchema::makeCoresOwn(fresh) || faulted(MadeOwn)) {
            dropFresh();
            return notDone;
        }
        // The log and what SQLite keeps beside it belong together.
        const QString aside = log + QStringLiteral(".damaged-") + stamp;
        QStringList moved;
        for (const char* const end : {"", "-journal", "-wal", "-shm"}) {
            const QString part = QLatin1StringView(end);
            if (!QFileInfo::exists(log + part)) { continue; }
            if (!QFile::rename(log + part, aside + part)) {
                for (const QString& one : std::as_const(moved)) { QFile::rename(aside + one, log + one); }
                dropFresh();
                return notDone;
            }
            moved.append(part);
        }
        if (faulted(MovedAside) || !QFile::rename(fresh, log)) {
            for (const QString& one : std::as_const(moved)) { QFile::rename(aside + one, log + one); }
            dropFresh();
            return notDone;
        }
        return QString();
    }, std::move(done));
}

void LogbookBackups::findNewestGood(QObject* context, std::function<void(std::optional<BackupEntry>)> done)
{
    m_worker.ask<std::optional<BackupEntry>>(context, [this](LogbookStore& store) -> std::optional<BackupEntry> {
        if (!store.damaged()) { return std::nullopt; }
        for (const File& file : files()) {
            if (LogbookSchema::soundCopy(pathOf(file.entry.id))) { return file.entry; }
        }
        return std::nullopt;
    }, std::move(done));
}

QString LogbookBackups::beforeChange(LogbookStore& store, const QUuid& group, qsizetype contacts, const QDateTime& now)
{
    if (contacts < kLargeChange || m_backedUp.contains(group)) { return {}; }
    const QString reason = makeNow(store, Kind::Change, now);
    if (reason.isEmpty()) { m_backedUp.insert(group); }
    return reason;
}

QString LogbookBackups::beforeChange(LogbookStore& store, const ChangeSet& set, const QDateTime& now)
{
    const QUuid group = set.groupId.isNull() ? set.opId : set.groupId;
    if (m_backedUp.contains(group) || store.hasApplied(set.opId)) { return {}; }
    Kind kind = Kind::Change;
    if (set.source == LogSource::Import) {
        kind = Kind::Import;
    } else {
        QSet<QUuid> touched;
        for (const ContactChange& change : set.changes) { touched.insert(change.uid); }
        if (!set.undoes.isNull()) { touched = store.contactsIn(set.undoes); }
        if (!set.groupId.isNull() && touched.size() < kLargeChange) { touched += store.contactsIn(group); }
        if (touched.size() < kLargeChange) { return {}; }
    }
    const QString reason = makeNow(store, kind, now);
    if (reason.isEmpty()) { m_backedUp.insert(group); }
    return reason;
}

void LogbookBackups::setFreeBytesForTest(qint64 bytes)
{
    m_worker.ask<bool>(this, [this, bytes](LogbookStore&) {
        m_freeBytesForTest = bytes;
        return true;
    }, {});
}

void LogbookBackups::setUseFaultForTest(std::function<bool(int step)> fault)
{
    m_worker.ask<bool>(this, [this, fault = std::move(fault)](LogbookStore&) {
        m_useFaultForTest = fault;
        return true;
    }, {});
}

QVector<LogbookBackups::File> LogbookBackups::filesIn(const QString& path)
{
    QVector<File> out;
    const QDir folder(path);
    for (const QString& name : folder.entryList({"logbook-*.sqlite"}, QDir::Files | QDir::NoSymLinks)) {
        if (const std::optional<File> file = fileOf(folder.filePath(name))) { out.append(*file); }
    }
    std::sort(out.begin(), out.end(), [](const File& a, const File& b) {
        return a.entry.at == b.entry.at ? a.entry.id > b.entry.id : a.entry.at > b.entry.at;
    });
    return out;
}

QVector<BackupEntry> LogbookBackups::allEntries() const
{
    QVector<BackupEntry> out;
    for (const File& file : files()) { out.append(file.entry); }
    return out;
}

QString LogbookBackups::pathOf(const QString& id) const
{
    // The id comes from a device, so it is only ever compared.
    for (const File& file : files()) {
        if (file.entry.id == id) { return QDir(m_folder).filePath(id + ".sqlite"); }
    }
    return {};
}

QString LogbookBackups::makeNow(LogbookStore& store, Kind kind, const QDateTime& now, const QString& keep)
{
    const auto notMade = [this](const QString& reason) {
        qCWarning(lcLogbook) << reason;
        say(reason);
        return reason;
    };
    // A copy of a damaged log is not a backup. What is wrong is said there.
    if (store.damaged()) { return store.upgradeNotice(); }
    if (!QFileInfo::exists(m_folder)) {
        QDir().mkpath(m_folder);
        QFile::setPermissions(m_folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    }
    // Negative when the system cannot say. The copy then finds out.
    const qint64 freeBytes = m_freeBytesForTest.value_or(QStorageInfo(m_folder).bytesAvailable());
    if (freeBytes >= 0 && freeBytes < kSpareBytes) { return notMade(QString::fromLatin1(kNoSpace)); }

    if (kind == Kind::Nightly) {
        const QVector<File> before = files();
        const bool first = std::none_of(before.cbegin(), before.cend(), [&now](const File& file) {
            return (file.kind == Kind::Nightly || file.kind == Kind::Weekly) && file.entry.at <= now
                && weekOf(file.entry.at, now.timeZone()) == weekOf(now, now.timeZone());
        });
        if (first) { kind = Kind::Weekly; }
    }
    // It has a name of its own until it is whole and checked.
    QDir folder(m_folder);
    const QString partial = "logbook-" + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".partial";
    const std::optional<qint64> contacts = store.copyTo(folder.filePath(partial));
    QString id;
    if (contacts) {
        const QString stem = QStringLiteral("logbook-%1-%2-%3")
                                 .arg(now.toUTC().toString(QString::fromLatin1(kStampFormat)),
                                      QLatin1StringView(kKindNames[static_cast<int>(kind)]))
                                 .arg(*contacts);
        // Renaming refuses a name in use, so no backup replaces another.
        for (int i = 1; i < 1000 && id.isEmpty(); ++i) {
            const QString name = i == 1 ? stem : stem + QStringLiteral("_%1").arg(i);
            if (folder.rename(partial, name + ".sqlite")) {
                id = name;
            } else if (!folder.exists(name + ".sqlite")) {
                break;
            }
        }
    }
    if (id.isEmpty()) {
        folder.remove(partial);
        // The log may be what is wrong.
        if (!store.checkForDamage()) { return store.upgradeNotice(); }
        return notMade(QString::fromLatin1(kNotMade));
    }
    removeOld({id, keep}, now);
    say({});
    return {};
}

// Only after a new backup was made and checked.
void LogbookBackups::removeOld(const QStringList& keep, const QDateTime& now)
{
    QDir folder(m_folder);
    const QVector<File> all = files();
    const auto keepOnly = [&](int count, std::initializer_list<Kind> kinds) {
        for (const File& file : all) {
            // One from a clock that was ahead takes no other's place, and stays
            // until its day has come.
            if (file.entry.at > now) { continue; }
            if (std::find(kinds.begin(), kinds.end(), file.kind) == kinds.end() || count-- > 0
                || keep.contains(file.entry.id)) {
                continue;
            }
            if (!folder.remove(file.entry.id + ".sqlite")) {
                qCWarning(lcLogbook) << "an old backup could not be removed:" << file.entry.id;
            }
        }
    };
    keepOnly(kNightlyKept, {Kind::Nightly});
    keepOnly(kWeeklyKept, {Kind::Weekly});
    keepOnly(kAskedForKept, {Kind::Asked});
    keepOnly(kBeforeChangeKept, {Kind::Import, Kind::Restore, Kind::Change});
}

void LogbookBackups::say(const QString& problem)
{
    QMetaObject::invokeMethod(this, [this, entries = allEntries(), problem] {
        m_entries = entries;
        m_problem = problem;
        emit changed();
    }, Qt::QueuedConnection);
}

} // namespace NereusSDR
