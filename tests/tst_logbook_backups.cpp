// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of station logbook backups.
#include "core/LogbookStore.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

using namespace NereusSDR;
using Status = ApplyResult::Status;

namespace {

constexpr int kWaitMs = 60000;
const QTimeZone kZone("America/New_York"); // The clocks change in it.

ContactChange add(int number)
{
    const QDateTime at = QDateTime(QDate(2020, 1, 1), QTime(0, 0), QTimeZone::utc()).addSecs(number * 3600LL);
    return {QUuid::createUuid(), LogAction::Add, 0,
            {{"CALL", QStringLiteral("K%1ABC").arg(number)}, {"QSO_DATE", at.toString("yyyyMMdd")},
             {"TIME_ON", at.toString("HHmmss")}, {"BAND", "20m"}, {"MODE", "SSB"}, {"NAME", "Alma"}}};
}
QVector<ContactChange> adds(int count, int from = 0)
{
    QVector<ContactChange> out;
    for (int i = 0; i < count; ++i) { out.append(add(from + i)); }
    return out;
}
ChangeSet setOf(const QVector<ContactChange>& changes, LogSource source = LogSource::Operator, const QUuid& group = {})
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = group;
    set.device = "Shack";
    set.source = source;
    set.changes = changes;
    return set;
}

// A Core's logbook in a folder of its own, with a clock the test turns.
class Core {
public:
    explicit Core(const QString& folder, const QDateTime& start = QDateTime(QDate(2026, 10, 10), QTime(20, 0), kZone))
        : now(start), places(LogbookPlaces::beside(QDir(folder).filePath("station.settings"))),
          service(std::make_unique<LogbookService>(places, [this] { return now; }))
    {
    }
    // The answer, once everything asked before is done and shown.
    template <class R> R ask(std::function<R(LogbookStore&)> work)
    {
        std::optional<R> out;
        service->worker()->ask<R>(service.get(), std::move(work), [&](const R& result) { out = result; });
        if (!QTest::qWaitFor([&] { return out.has_value(); }, kWaitMs)) { qFatal("The logbook did not answer."); }
        return *out;
    }
    void settle() { ask<bool>([](LogbookStore&) { return true; }); }
    ApplyResult apply(const ChangeSet& set)
    {
        std::optional<ApplyResult> out;
        service->apply(set, {}, service.get(), [&](const ApplyResult& result) { out = result; });
        settle();
        return out.value_or(ApplyResult{});
    }
    ApplyResult undo(const QUuid& group)
    {
        std::optional<ApplyResult> out;
        service->undo(group, QUuid::createUuid(), "Shack", service.get(), [&](const ApplyResult& result) { out = result; });
        settle();
        return out.value_or(ApplyResult{});
    }
    QJsonObject request(const QJsonObject& request)
    {
        std::optional<QJsonObject> out;
        service->request(request, "Phone", service.get(), [&](const QJsonObject& answer) { out = answer; });
        settle();
        return out.value_or(QJsonObject{});
    }
    int made(const QString& why)
    {
        settle();
        int count = 0;
        for (const BackupEntry& entry : service->backups()->entries()) { count += entry.why == why; }
        return count;
    }
    // Every contact outside Deleted, as text.
    QMap<QUuid, QString> contacts()
    {
        return ask<QMap<QUuid, QString>>([](LogbookStore& store) {
            QMap<QUuid, QString> out;
            for (const LogContact& row : store.page({}, {}, 0, -1).rows) { out.insert(row.uid, row.entry.toAdifRecord()); }
            return out;
        });
    }
    QString problem() const { return service->document().value("backup").toObject().value("problem").toString(); }

    QDateTime now;
    LogbookPlaces places;
    std::unique_ptr<LogbookService> service;
};

QByteArray bytesOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool damage(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadWrite) && file.seek(file.size() - 4096)
        && file.write(QByteArray(4096, '\x5a')) == 4096;
}

} // namespace

class TestLogbookBackups : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
    }

    void sixtyNights()
    {
        Core core(m_dir->path());
        QCOMPARE(core.apply(setOf(adds(5))).status, Status::Applied);
        for (int night = 1; night <= 60; ++night) {
            core.now = QDateTime(QDate(2026, 10, 10).addDays(night), QTime(2, 59), kZone);
            const QVector<BackupEntry> before = core.service->backups()->entries();
            core.service->backups()->checkTime();
            core.settle();
            QCOMPARE(core.service->backups()->entries().size(), before.size());
            core.now = QDateTime(core.now.date(), QTime(3, 0), kZone);
            core.service->backups()->checkTime();
            core.service->backups()->checkTime(); // Once a night.
            core.settle();
            const BackupEntry made = core.service->backups()->entries().first();
            QCOMPARE(made.at, core.now);
            QCOMPARE(made.contacts, 5);
            QVERIFY(made.bytes > 0);
        }
        QCOMPARE(core.made("Nightly"), 14);
        QCOMPARE(core.made("Weekly"), 8);
        const QDir folder(core.places.backupFolder);
        QCOMPARE(folder.entryList(QDir::Files).size(), 22);
        QDate monday(2026, 12, 7);
        for (const BackupEntry& entry : core.service->backups()->entries()) {
            QCOMPARE(LogbookSchema::soundCopy(folder.filePath(entry.id + ".sqlite")), std::optional<qint64>(5));
            if (entry.why == "Weekly") {
                QCOMPARE(entry.at.toTimeZone(kZone).date(), monday);
                monday = monday.addDays(-7);
            }
        }
    }

    void atStartOnlyWhenTheLastIsOld()
    {
        const QDateTime start(QDate(2026, 10, 10), QTime(20, 0), kZone);
        const auto countAfterStart = [&](qint64 seconds) {
            Core core(m_dir->path(), start.addSecs(seconds));
            core.settle();
            return core.service->backups()->entries().size();
        };
        constexpr qint64 kDay = 24 * 60 * 60;
        QCOMPARE(countAfterStart(0), 1);
        QCOMPARE(countAfterStart(kDay), 1);
        QCOMPARE(countAfterStart(kDay + 1), 2);
    }

    // Made while the clock was a month ahead. They neither stand for the last
    // backup nor push out the ones made since.
    void backupsFromAClockThatWasAheadDoNotCount()
    {
        const QDateTime today(QDate(2026, 10, 10), QTime(20, 0), kZone);
        {
            Core ahead(m_dir->path(), today.addDays(30));
            for (int night = 31; night <= 50; ++night) {
                ahead.settle();
                ahead.now = QDateTime(today.date().addDays(night), QTime(3, 0), kZone);
                ahead.service->backups()->checkTime();
            }
            ahead.settle();
        }
        Core core(m_dir->path(), today);
        core.settle();
        const QDir folder(core.places.backupFolder);
        const auto before = [&] {
            int count = 0;
            for (const BackupEntry& entry : core.service->backups()->entries()) { count += entry.at <= core.now ? 1 : 0; }
            return count;
        };
        QCOMPARE(before(), 1);
        const qsizetype later = folder.entryList(QDir::Files).size() - 1;
        QVERIFY(later > 14);
        for (int night = 1; night <= 10; ++night) {
            core.now = QDateTime(today.date().addDays(night), QTime(3, 0), kZone);
            core.service->backups()->checkTime();
            core.settle();
        }
        QCOMPARE(before(), 11);
        QCOMPARE(folder.entryList(QDir::Files).size(), later + 11);
    }

    void beforeAnImportAndTwentyContacts()
    {
        Core core(m_dir->path());
        const QString large = "Before a large change";
        QCOMPARE(core.apply(setOf(adds(19))).status, Status::Applied);
        QCOMPARE(core.made(large), 0);
        const ChangeSet twenty = setOf(adds(20, 100));
        core.now = core.now.addSecs(60);
        QCOMPARE(core.apply(twenty).status, Status::Applied);
        QCOMPARE(core.made(large), 1);
        QCOMPARE(core.service->backups()->entries().first().contacts, 19); // As it was before.
        QCOMPARE(core.apply(twenty).status, Status::AlreadyApplied);
        QCOMPARE(core.made(large), 1);
        QCOMPARE(core.undo(twenty.opId).status, Status::Applied);
        QCOMPARE(core.made(large), 2);

        // One action in several sets is still one action.
        const QUuid group = QUuid::createUuid();
        const QVector<ContactChange> first = adds(19, 200);
        QCOMPARE(core.apply(setOf(first, LogSource::Operator, group)).status, Status::Applied);
        QVector<ContactChange> again;
        for (const ContactChange& change : first) { again.append({change.uid, LogAction::Edit, 1, {{"NAME", "Bo"}}}); }
        QCOMPARE(core.apply(setOf(again, LogSource::Operator, group)).status, Status::Applied);
        QCOMPARE(core.made(large), 2);
        QCOMPARE(core.apply(setOf(adds(1, 300), LogSource::Operator, group)).status, Status::Applied);
        QCOMPARE(core.made(large), 3);
        QCOMPARE(core.apply(setOf(adds(30, 400), LogSource::Operator, group)).status, Status::Applied);
        QCOMPARE(core.made(large), 3);

        const QUuid file = QUuid::createUuid();
        QCOMPARE(core.apply(setOf(adds(2, 500), LogSource::Import, file)).status, Status::Applied);
        QCOMPARE(core.apply(setOf(adds(2, 600), LogSource::Import, file)).status, Status::Applied);
        QCOMPARE(core.made("Before an import"), 1);
        for (int i = 0; i < 12; ++i) {
            core.now = core.now.addSecs(60);
            QCOMPARE(core.apply(setOf(adds(1, 700 + i), LogSource::Import)).status, Status::Applied);
        }
        QCOMPARE(core.made("Before an import"), 10); // The older ones of both kinds are gone.
        QCOMPARE(core.made(large), 0);
        QCOMPARE(core.made("Weekly"), 1);
    }

    void shortOfSpace()
    {
        Core core(m_dir->path());
        core.settle();
        for (int i = 0; i < 12; ++i) {
            core.now = core.now.addSecs(60);
            QCOMPARE(core.apply(setOf(adds(1, i), LogSource::Import)).status, Status::Applied);
        }
        core.settle();
        const QStringList before = QDir(core.places.backupFolder).entryList(QDir::Files);
        QCOMPARE(before.size(), 11);
        QCOMPARE(core.problem(), QString());
        for (int i = 0; i < 3; ++i) {
            QTest::ignoreMessage(QtWarningMsg, QRegularExpression("not enough free space for new backups"));
        }
        core.service->backups()->setFreeBytesForTest(LogbookBackups::kSpareBytes - 1);
        core.now = QDateTime(QDate(2026, 10, 11), QTime(3, 0), kZone);
        core.service->backups()->checkTime();
        QCOMPARE(core.apply(setOf(adds(25, 100))).status, Status::Applied); // The change itself goes ahead.
        QCOMPARE(core.request({{"request", "backup"}, {"action", "make"}}).value("reason").toString(),
                 "There is not enough free space for new backups.");
        QCOMPARE(core.problem(), "There is not enough free space for new backups.");
        QCOMPARE(QDir(core.places.backupFolder).entryList(QDir::Files), before);
        // The night's backup is made once there is room.
        core.service->backups()->setFreeBytesForTest(LogbookBackups::kSpareBytes);
        core.now = core.now.addSecs(61 * 60);
        core.service->backups()->checkTime();
        core.settle();
        QCOMPARE(core.problem(), QString());
        QCOMPARE(core.made("Nightly"), 1);
    }

    void lookRestoreAndUndo()
    {
        Core core(m_dir->path());
        const QVector<ContactChange> first = adds(10);
        QCOMPARE(core.apply(setOf(first)).status, Status::Applied);
        const QMap<QUuid, QString> atBackup = core.contacts();
        QVERIFY(core.request({{"request", "backup"}, {"action", "make"}}).value("ok").toBool());
        const QJsonArray list = core.request({{"request", "backup"}, {"action", "list"}}).value("backups").toArray();
        QCOMPARE(list.size(), 2);
        const QJsonObject made = list.first().toObject().value("why") == "You asked" ? list.first().toObject()
                                                                                     : list.last().toObject();
        QCOMPARE(made.value("contacts").toInt(), 10);
        const QString id = made.value("id").toString();
        const auto ask = [&](const QString& action, const QString& which, const QString& opId = {}) {
            return core.request({{"request", "backup"}, {"action", action}, {"id", which}, {"opId", opId}});
        };
        QCOMPARE(ask("restore", id).value("reason").toString(),
                 "This backup is the same as your log now. There is nothing to restore.");

        QCOMPARE(core.apply(setOf(adds(3, 50))).status, Status::Applied);
        QCOMPARE(core.apply(setOf({{first.at(0).uid, LogAction::Edit, 1, {{"NAME", "Bo"}, {"COMMENT", "Loud"}}},
                                   {first.at(1).uid, LogAction::Edit, 1, {{"BAND", "40m"}, {"NAME", ""}}}})).status,
                 Status::Applied);
        // Changed and then deleted: it comes back as it was.
        QCOMPARE(core.apply(setOf({{first.at(2).uid, LogAction::Edit, 1, {{"NAME", "Cy"}}}})).status, Status::Applied);
        QCOMPARE(core.apply(setOf({{first.at(2).uid, LogAction::Delete, 2, {}}})).status, Status::Applied);
        const QMap<QUuid, QString> beforeRestore = core.contacts();
        const QJsonObject preview = ask("preview", id);
        QCOMPARE(preview.value("bringsBack").toInt(), 1);
        QCOMPARE(preview.value("movesToDeleted").toInt(), 3);
        QCOMPARE(preview.value("changes").toInt(), 2);
        QCOMPARE(preview.value("samples").toArray().size(), 6);
        QCOMPARE(preview.value("samples").toArray().first().toString(), first.at(2).uid.toString(QUuid::WithoutBraces));
        QCOMPARE(core.contacts(), beforeRestore);

        const QString opId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        const QJsonObject restored = ask("restore", id, opId);
        QVERIFY2(restored.value("ok").toBool(), qPrintable(restored.value("reason").toString()));
        QCOMPARE(core.contacts(), atBackup);
        QCOMPARE(core.made("Before restoring"), 1);
        const LogGroup group = core.ask<LogGroup>([](LogbookStore& store) { return store.groups(0, 1).first(); });
        QCOMPARE(group.groupId, QUuid(opId));
        QCOMPARE(group.contacts, 6);
        QCOMPARE(group.source, LogSource::Backup);
        QCOMPARE(group.device, "Phone");
        QCOMPARE(group.title, "Restored the backup of 2026-10-10 20:00");
        // The answer was lost and the request comes again.
        QVERIFY(ask("restore", id, opId).value("ok").toBool());
        QCOMPARE(core.made("Before restoring"), 1);

        QCOMPARE(core.undo(QUuid(opId)).status, Status::Applied);
        QCOMPARE(core.contacts(), beforeRestore);
        // Even now it is answered as it was the first time, and does nothing.
        QCOMPARE(ask("restore", id, opId), restored);
        QCOMPARE(core.contacts(), beforeRestore);
        QVERIFY(!ask("restore", id, "not an identity").value("ok").toBool());
        QCOMPARE(core.contacts(), beforeRestore);
        QCOMPARE(ask("preview", "../station-logbook").value("reason").toString(), "This backup is no longer there.");
        QVERIFY(!ask("restore", "").value("ok").toBool());
        QVERIFY(!core.request({{"request", "nothing"}}).value("ok").toBool());
    }

    void restoresOnAnotherCore()
    {
        QTemporaryDir otherDir;
        Core one(m_dir->path());
        QCOMPARE(one.apply(setOf(adds(30))).status, Status::Applied);
        QVERIFY(one.request({{"request", "backup"}, {"action", "make"}}).value("ok").toBool());
        QString id;
        for (const BackupEntry& entry : one.service->backups()->entries()) {
            if (entry.why == "You asked") { id = entry.id; }
        }
        Core other(otherDir.path());
        QCOMPARE(other.apply(setOf(adds(2, 900))).status, Status::Applied);
        QVERIFY(QFile::copy(QDir(one.places.backupFolder).filePath(id + ".sqlite"),
                            QDir(other.places.backupFolder).filePath(id + ".sqlite")));
        const QJsonObject restored = other.request({{"request", "backup"}, {"action", "restore"}, {"id", id}});
        QVERIFY2(restored.value("ok").toBool(), qPrintable(restored.value("reason").toString()));
        QCOMPARE(other.contacts(), one.contacts());
        QCOMPARE(other.contacts().size(), 30);
    }

    void aDamagedLogNamesTheNewestGoodBackup()
    {
        QString log;
        QString folder;
        QString good;
        QString bad;
        {
            Core core(m_dir->path());
            log = core.places.logPath;
            folder = core.places.backupFolder;
            QCOMPARE(core.apply(setOf(adds(19))).status, Status::Applied);
            for (QString* id : {&good, &bad}) {
                core.now = core.now.addSecs(3600);
                QVERIFY(core.request({{"request", "backup"}, {"action", "make"}}).value("ok").toBool());
                core.settle();
                *id = core.service->backups()->entries().first().id;
            }
        }
        QVERIFY(good != bad);
        QVERIFY(damage(QDir(folder).filePath(bad + ".sqlite")));
        QVERIFY(damage(log));
        const QByteArray before = bytesOf(log);
        const QStringList backups = QDir(folder).entryList(QDir::Files);

        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("The logbook file is damaged"));
        // Days later, so that a backup is due.
        Core core(m_dir->path(), QDateTime(QDate(2026, 10, 20), QTime(20, 0), kZone));
        const QString expected = LogbookSchema::damagedReason()
            + " The newest good backup is from 10 Oct 2026 21:00 and has 19 contacts.";
        QTRY_COMPARE_WITH_TIMEOUT(core.service->document().value("problem").toString(), expected, kWaitMs);
        QCOMPARE(core.service->document().value("usable").toBool(), false);
        QCOMPARE(core.service->document().value("readable").toBool(), true);
        QCOMPARE(core.apply(setOf(adds(1, 50))).status, Status::Refused);
        QVERIFY(!core.request({{"request", "backup"}, {"action", "restore"}, {"id", good}}).value("ok").toBool());
        QCOMPARE(core.request({{"request", "backup"}, {"action", "preview"}, {"id", bad}}).value("ok").toBool(), false);
        core.settle();
        QCOMPARE(bytesOf(log), before);
        QCOMPARE(QDir(folder).entryList(QDir::Files), backups);
    }

    void aDamagedLogIsReplacedWhenAsked()
    {
        QString good;
        QString log;
        {
            Core core(m_dir->path());
            log = core.places.logPath;
            QCOMPARE(core.apply(setOf(adds(19))).status, Status::Applied);
            core.now = core.now.addSecs(3600); // Later than the one at the start.
            QVERIFY(core.request({{"request", "backup"}, {"action", "make"}}).value("ok").toBool());
            core.settle();
            good = core.service->backups()->entries().first().id;
            // Not while the log works.
            QVERIFY(!core.request({{"request", "backup"}, {"action", "useInstead"}, {"id", good}}).value("ok").toBool());
            QVERIFY(!core.request({{"request", "backup"}, {"action", "startNew"}}).value("ok").toBool());
            QVERIFY(!core.request({{"request", "backup"}, {"action", "list"}}).contains("replace"));
            QCOMPARE(core.contacts().size(), 19);
        }
        QVERIFY(damage(log));
        const QByteArray before = bytesOf(log);
        QTest::ignoreMessage(QtWarningMsg, QRegularExpression("The logbook file is damaged"));
        Core core(m_dir->path());
        core.settle();
        const QJsonObject list = core.request({{"request", "backup"}, {"action", "list"}});
        QVERIFY(list.value("replace").toBool());
        QVERIFY(!list.contains("missing"));
        QVERIFY(!core.request({{"request", "backup"}, {"action", "startNew"}}).value("ok").toBool());
        const QJsonObject used = core.request({{"request", "backup"}, {"action", "useInstead"}, {"id", good}});
        QVERIFY2(used.value("ok").toBool(), qPrintable(used.value("reason").toString()));
        QTRY_VERIFY(core.service->document().value("usable").toBool());
        QCOMPARE(core.service->document().value("problem").toString(), QString());
        QCOMPARE(core.contacts().size(), 19);
        QCOMPARE(core.apply(setOf(adds(1, 50))).status, Status::Applied);
        const QStringList aside = QDir(m_dir->path()).entryList({"*.damaged-*"}, QDir::Files);
        QVERIFY(!aside.isEmpty());
        QCOMPARE(bytesOf(m_dir->filePath(aside.first())), before);
    }

    void aLogThatIsGoneIsNotMadeAgain_data()
    {
        QTest::addColumn<bool>("empty");
        QTest::addColumn<bool>("startNew");
        QTest::newRow("missing, use the backup") << false << false;
        QTest::newRow("empty, use the backup") << true << false;
        QTest::newRow("missing, start a new one") << false << true;
    }
    void aLogThatIsGoneIsNotMadeAgain()
    {
        QFETCH(bool, empty);
        QFETCH(bool, startNew);
        QString log;
        QString book;
        {
            Core core(m_dir->path());
            log = core.places.logPath;
            QCOMPARE(core.apply(setOf(adds(19))).status, Status::Applied);
            core.now = core.now.addSecs(3600); // Later than the one at the start.
            QVERIFY(core.request({{"request", "backup"}, {"action", "make"}}).value("ok").toBool());
            QCOMPARE(core.apply(setOf(adds(1, 40))).status, Status::Applied);
            book = core.ask<QString>([](LogbookStore& store) { return store.book(); });
        }
        for (const char* const part : {"", "-wal", "-shm"}) { QFile::remove(log + part); }
        if (empty) {
            QFile file(log);
            QVERIFY(file.open(QIODevice::WriteOnly));
        }
        Core core(m_dir->path());
        core.settle();
        QTRY_VERIFY(core.service->document().value("problem").toString().startsWith("The log file is missing or empty."));
        QVERIFY(core.service->document().value("problem").toString().contains("and has 19 contacts"));
        QVERIFY(QFileInfo(log).size() == 0);
        QVERIFY(core.apply(setOf(adds(1, 50))).status != Status::Applied);
        QVERIFY(QFileInfo(log).size() == 0);
        const QJsonObject list = core.request({{"request", "backup"}, {"action", "list"}});
        QVERIFY(list.value("replace").toBool() && list.value("missing").toBool());
        QString id;
        for (const QJsonValue& one : list.value("backups").toArray()) {
            if (one.toObject().value("why").toString() == "You asked") { id = one.toObject().value("id").toString(); }
        }
        QVERIFY(!id.isEmpty());
        const QJsonObject done = core.request(startNew ? QJsonObject{{"request", "backup"}, {"action", "startNew"}}
                                                       : QJsonObject{{"request", "backup"}, {"action", "useInstead"}, {"id", id}});
        QVERIFY2(done.value("ok").toBool(), qPrintable(done.value("reason").toString()));
        QTRY_VERIFY(core.service->document().value("usable").toBool());
        QCOMPARE(core.contacts().size(), startNew ? 0 : 19);
        // The devices have 20 of them, so this has to be another log to them.
        QVERIFY(core.ask<QString>([](LogbookStore& store) { return store.book(); }) != book);
        QVERIFY(!core.request({{"request", "backup"}, {"action", "list"}}).contains("replace"));
    }

    // Copied over the log while the Core was off.
    void anOlderFileIsAnotherLogToTheDevices()
    {
        const QString older = m_dir->filePath("older.sqlite");
        const auto book = [](Core& core) { return core.ask<QString>([](LogbookStore& store) { return store.book(); }); };
        QString first;
        QString log;
        {
            Core core(m_dir->path());
            log = core.places.logPath;
            QCOMPARE(core.apply(setOf(adds(5))).status, Status::Applied);
            QVERIFY(core.ask<bool>([older](LogbookStore& store) { return store.copyTo(older).has_value(); }));
            QCOMPARE(core.apply(setOf(adds(5, 20))).status, Status::Applied);
            first = book(core);
        }
        {
            Core core(m_dir->path()); // As it was left.
            QCOMPARE(book(core), first);
        }
        for (const char* const part : {"", "-wal", "-shm"}) { QFile::remove(log + part); }
        QVERIFY(QFile::copy(older, log));
        QString second;
        {
            Core core(m_dir->path());
            second = book(core);
            QVERIFY(!second.isEmpty() && second != first);
            QCOMPARE(core.contacts().size(), 5);
        }
        Core core(m_dir->path()); // Once.
        QCOMPARE(book(core), second);
    }

    void keepsTheStationLocations()
    {
        Core core(m_dir->path());
        const auto ask = [&](const QString& action, const QJsonObject& more = {}) {
            QJsonObject request{{"request", "locations"}, {"action", action}};
            for (auto it = more.begin(); it != more.end(); ++it) { request.insert(it.key(), it.value()); }
            return core.request(request);
        };
        QCOMPARE(ask("list").value("locations").toArray().size(), 0);
        const QJsonObject home{{"id", "home"}, {"name", "Home"}, {"callsign", "W1ABC"}, {"grid", "FN42AA"}, {"watts", 100}};
        QJsonObject wrong = home;
        wrong.insert("grid", "Boston");
        QCOMPARE(ask("save", {{"location", wrong}}).value("reason").toString(), "Enter a grid like EM85 or EM85RV.");
        QVERIFY(ask("save", {{"location", home}}).value("ok").toBool());
        ContactChange one = add(1);
        one.fields.insert("APP_NEREUS_LOCATION", "home");
        QCOMPARE(core.apply(setOf({one})).status, Status::Applied);
        const QJsonObject row = ask("list").value("locations").toArray().first().toObject();
        QCOMPARE(row.value("name").toString(), "Home");
        QCOMPARE(row.value("contacts").toInt(), 1);
        QCOMPARE(ask("remove", {{"id", "home"}}).value("reason").toString(), "It has contacts, so it stays.");
        QCOMPARE(core.apply(setOf({{one.uid, LogAction::Delete, 1, {}}})).status, Status::Applied);
        QCOMPARE(ask("remove", {{"id", "home"}}).value("locations").toArray().size(), 0);
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
};

QTEST_GUILESS_MAIN(TestLogbookBackups)
#include "tst_logbook_backups.moc"
