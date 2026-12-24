// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of a Core that lost its log.
//
// A Core whose log is missing, empty, damaged or older than it was, and two
// devices with a copy of it, one of them further on than the newest backup.
#include "LogbookDevices.h"

#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookWire.h"

#include <QJsonArray>

using namespace NereusSDR;
using namespace NereusSDR::Test;
using Status = ApplyResult::Status;

namespace {

ContactChange added(const QString& call, int second = 0, const QUuid& uid = QUuid::createUuid())
{
    return {uid, LogAction::Add, 0, logbookFields(call, second)};
}
QVector<ContactChange> many(int count, const QString& prefix)
{
    QVector<ContactChange> out;
    for (int i = 0; i < count; ++i) { out.append(added(prefix + QString::number(i) + "QRA", i * 3600)); }
    return out;
}
QStringList liveIn(const QString& path)
{
    RawLog raw(path);
    QStringList out;
    QSqlQuery query(raw.db);
    query.exec("SELECT callsign FROM contacts WHERE deleted_at IS NULL ORDER BY callsign");
    while (query.next()) { out << query.value(0).toString(); }
    return out;
}
QByteArray bytesOf(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}
bool put(const QString& path, const QByteArray& bytes)
{
    QFile file(path);
    return file.open(QIODevice::WriteOnly | QIODevice::Truncate) && file.write(bytes) == bytes.size();
}

struct Station {
    explicit Station(const QString& folder) : places(LogbookPlaces::beside(QDir(folder).filePath("station.settings"))) { start(); }
    void start()
    {
        service = std::make_unique<LogbookService>(places, [this] { return now; });
        settle();
    }
    void stop() { service.reset(); }
    template <class R> R in(std::function<R(LogbookStore&)> work) { return inLog<R>(*service->worker(), std::move(work)); }
    void settle() { in<bool>([](LogbookStore&) { return true; }); }
    Status apply(const QVector<ContactChange>& changes)
    {
        return in<ApplyResult>([set = logbookSet(changes, "Logged")](LogbookStore& store) { return store.apply(set); }).status;
    }
    QJsonObject backup(const QString& action, const QString& id = {})
    {
        std::optional<QJsonObject> out;
        service->request({{"request", "backup"}, {"action", action}, {"id", id}}, "Shack", service.get(),
                         [&out](const QJsonObject& answer) { out = answer; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, kLogbookWaitMs)) { qFatal("The Core did not answer."); }
        return *out;
    }
    // The one the operator asked for.
    QString made()
    {
        now = now.addSecs(3600);
        if (!backup("make").value("ok").toBool()) { return {}; }
        for (const QJsonValue& one : backup("list").value("backups").toArray()) {
            if (one["why"].toString() == "You asked") { return one["id"].toString(); }
        }
        return {};
    }
    QJsonObject exchange(const QJsonObject& request)
    {
        std::optional<QString> out;
        service->exchange(QString::fromUtf8(QJsonDocument(request).toJson(QJsonDocument::Compact)), LogDevice("Laptop", "laptop"), {},
                          service.get(), [&out](const QString& text, bool) { out = text; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, kLogbookWaitMs)) { qFatal("The Core did not answer."); }
        return QJsonDocument::fromJson(out->toUtf8()).object();
    }
    QString book() { return in<QString>([](LogbookStore& store) { return store.book(); }); }
    QStringList live() { return liveIn(places.logPath); }

    QDateTime now{QDate(2026, 12, 20), QTime(20, 0), QTimeZone::utc()};
    LogbookPlaces places;
    std::unique_ptr<LogbookService> service;
};

// A device's copy, and what a device does to be in step with the Core.
struct Copy {
    Copy() : path(dir.filePath("logbook-replicas/copy.sqlite"))
    {
        if (!store.open(path)) { qWarning() << store.error(); }
    }
    bool whole(Station& core)
    {
        if (!store.startCopy()) { return false; }
        for (qint64 next = -1; next != 0;) {
            const QJsonObject page = core.exchange({{"v", 2}, {"type", "snapshot"}, {"after", std::max<qint64>(next, 0)}});
            if (page.contains("error") || !store.addToCopy(page)) { store.dropCopy(); return false; }
            next = page.value("next").toInteger();
        }
        return store.useCopy(notices);
    }
    bool step(Station& core)
    {
        if (store.needsCopy() && !whole(core)) { return false; }
        for (int i = 0; i < 20; ++i) {
            QJsonObject request;
            if (!store.exchangeRequest(request, 64)) { return false; }
            const QJsonObject reply = core.exchange(request);
            if (reply.contains("error") && !reply.value("resync").toBool()) { return false; }
            const LogbookStore::Received got = reply.contains("error") ? LogbookStore::Received{true, true, false, {}}
                                                                       : store.receive(request, reply);
            if (!got.ok) { return false; }
            notices += got.notices;
            if (got.needsCopy) {
                if (!whole(core)) { return false; }
            } else if (!reply.value("more").toBool() && store.waitingForCore() == 0) {
                return true;
            }
        }
        return false;
    }
    QStringList live() const { return liveIn(path); }
    // Every file here that holds these contacts outside Deleted.
    QStringList filesWith(const QString& call) const
    {
        QStringList out;
        const QDir folder(QFileInfo(path).path());
        for (const QString& name : folder.entryList(QDir::Files)) {
            if (name.contains("-journal")) { continue; }
            if (liveIn(folder.filePath(name)).contains(call)) { out << name; }
        }
        return out;
    }

    QTemporaryDir dir;
    QString path;
    LogbookStore store;
    QStringList notices;
};

enum Last { Good, Missing, Empty, Torn, Unreadable };

bool leave(const QString& path, Last how)
{
    if (how == Good) { return true; }
    if (!QFile::remove(path)) { return false; }
    switch (how) {
    case Empty: return put(path, {});
    case Torn: return put(path, "0123456789abc");
    case Unreadable: return QDir().mkpath(path); // Not to be read or written over.
    default: return true;
    }
}
const char* const kLastNames[] = {"noted", "not noted", "an empty note", "half a note", "a note that cannot be read"};

} // namespace

class TestLogbookLostLog : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        AppSettings::instance().clear();
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
    }

    void noDeviceLosesAContact_data()
    {
        QTest::addColumn<QString>("log");
        QTest::addColumn<int>("last");
        QTest::addColumn<bool>("goesOn");
        for (const char* const log : {"missing", "empty", "damaged", "older"}) {
            for (int last = Good; last <= Unreadable; ++last) {
                for (const bool goesOn : {false, true}) {
                    QTest::addRow("%s, %s%s", log, kLastNames[last], goesOn ? ", and the Core logs on" : "") << QString(log) << last << goesOn;
                }
            }
        }
        // The whole disk is put back as it was.
        QTest::newRow("older with its note") << QString("disk") << int(Good) << false;
        QTest::newRow("older with its note, and the Core logs on") << QString("disk") << int(Good) << true;
    }
    void noDeviceLosesAContact()
    {
        QFETCH(QString, log);
        QFETCH(int, last);
        QFETCH(bool, goesOn);
        Station core(m_dir->path());
        const QString path = core.places.logPath;
        Copy ahead;
        Copy behind;
        QCOMPARE(core.apply(many(10, "W1")), Status::Applied);
        QVERIFY(ahead.step(core) && behind.step(core));
        const QString id = core.made();
        QVERIFY(!id.isEmpty());
        core.stop();
        const QByteArray older = bytesOf(path);
        const QByteArray note = bytesOf(path + ".last");
        core.start();
        QCOMPARE(core.apply({added("K1ONE", 1), added("K1TWO", 2), added("K1TRE", 3)}), Status::Applied);
        QVERIFY(ahead.step(core));
        QCOMPARE(ahead.live().size(), 13);
        core.stop();

        if (log == "missing") {
            QVERIFY(QFile::remove(path));
        } else if (log == "empty") {
            QVERIFY(put(path, {}));
        } else if (log == "damaged") {
            QByteArray bytes = bytesOf(path);
            bytes.replace(bytes.size() - 4096, 4096, QByteArray(4096, '\x5a'));
            QVERIFY(put(path, bytes));
        } else {
            QVERIFY(put(path, older));
            if (log == "disk") { QVERIFY(put(path + ".last", note)); }
        }
        QVERIFY(leave(path + ".last", Last(last)));
        core.start();
        if (log != "older" && log != "disk") {
            const QJsonObject used = core.backup("useInstead", id);
            QVERIFY2(used.value("ok").toBool(), qPrintable(used.value("reason").toString()));
        }
        QCOMPARE(core.live().size(), 10);
        if (goesOn) { QCOMPARE(core.apply(many(8, "N5")), Status::Applied); }
        QVERIFY(behind.step(core) && ahead.step(core));
        QCOMPARE(behind.live(), core.live());
        for (const char* const call : {"K1ONE", "K1TWO", "K1TRE"}) { QVERIFY2(!ahead.filesWith(call).isEmpty(), call); }
        QCOMPARE(ahead.live(), core.live());
        QCOMPARE(ahead.store.onlyHereCount(), 3);
        QCOMPARE(behind.store.onlyHereCount(), 0);
    }

    // Nothing of the file can be read, not even that it is a log.
    void aLogWithoutItsFirstPage()
    {
        Station core(m_dir->path());
        QCOMPARE(core.apply(many(10, "W1")), Status::Applied);
        const QString id = core.made();
        core.stop();
        QByteArray bytes = bytesOf(core.places.logPath);
        bytes.replace(0, 4096, QByteArray(4096, '\0'));
        QVERIFY(put(core.places.logPath, bytes));
        core.start();
        const QJsonObject list = core.backup("list");
        QVERIFY(list.value("replace").toBool());
        QVERIFY(!list.contains("missing"));
        QVERIFY(core.backup("useInstead", id).value("ok").toBool());
        QCOMPARE(core.live().size(), 10);
        QTRY_VERIFY(core.service->document().value("usable").toBool());
    }

    // What SQLite left beside a log that is gone is not for the backup.
    void aJournalOfTheLogThatIsGone()
    {
        Station core(m_dir->path());
        const QString path = core.places.logPath;
        QCOMPARE(core.apply(many(200, "W1")), Status::Applied);
        const QString id = core.made();
        QCOMPARE(core.apply(many(200, "K1")), Status::Applied);
        core.stop();
        const QString journal = m_dir->filePath("journal");
        {
            RawLog raw(path);
            // So that it counts from the start, as after a sync.
            QVERIFY(raw.run("PRAGMA synchronous=OFF") && raw.run("BEGIN IMMEDIATE"));
            QVERIFY(raw.run("UPDATE contacts SET search_text=hex(randomblob(900))"));
            QVERIFY(QFile::copy(path + "-journal", journal));
            QVERIFY(raw.run("ROLLBACK"));
        }
        QVERIFY(bytesOf(journal).mid(8, 4) != QByteArray(4, '\0'));
        QVERIFY(QFile::remove(path) && QFile::copy(journal, path + "-journal"));
        core.start();
        QVERIFY(core.backup("useInstead", id).value("ok").toBool());
        QCOMPARE(core.live().size(), 200);
        QCOMPARE(RawLog(path).one("PRAGMA integrity_check").toString(), "ok");
        QVERIFY(core.live().first().startsWith("W1"));
    }

    // The disk is full, or the file cannot be moved, at any step.
    void aBackupThatCannotBePutInPlace_data()
    {
        QTest::addColumn<int>("step");
        QTest::newRow("copied") << int(LogbookBackups::Copied);
        QTest::newRow("made its own") << int(LogbookBackups::MadeOwn);
        QTest::newRow("moved aside") << int(LogbookBackups::MovedAside);
    }
    void aBackupThatCannotBePutInPlace()
    {
        QFETCH(int, step);
        Station core(m_dir->path());
        const QString path = core.places.logPath;
        Copy ahead;
        QCOMPARE(core.apply(many(10, "W1")), Status::Applied);
        const QString id = core.made();
        QCOMPARE(core.apply({added("K1ONE", 1)}), Status::Applied);
        QVERIFY(ahead.step(core));
        core.stop();
        QByteArray bytes = bytesOf(path);
        bytes.replace(0, 4096, QByteArray(4096, '\0'));
        QVERIFY(put(path, bytes));
        core.start();
        const QStringList before = QDir(m_dir->path()).entryList(QDir::Files);
        core.service->backups()->setUseFaultForTest([step](int at) { return at == step; });
        const QJsonObject said = core.backup("useInstead", id);
        QVERIFY(!said.value("ok").toBool());
        QCOMPARE(said.value("reason").toString(), "The backup could not be put in place. Nothing was changed.");
        QCOMPARE(bytesOf(path), bytes);
        QCOMPARE(QDir(m_dir->path()).entryList(QDir::Files), before);
        QVERIFY(!ahead.step(core)); // It gets nothing from such a log.
        QVERIFY(ahead.live().contains("K1ONE"));
        core.service->backups()->setUseFaultForTest({});
        QVERIFY(core.backup("useInstead", id).value("ok").toBool());
        QVERIFY(ahead.step(core));
        QCOMPARE(ahead.live().size(), 10);
        QVERIFY(!ahead.filesWith("K1ONE").isEmpty());
        QCOMPARE(ahead.store.onlyHereCount(), 1);
    }

    // The older file cannot be written, so it cannot say that it is another
    // log. No device takes it for the one it knew.
    void anOlderFileThatCannotBeMarked()
    {
        Station core(m_dir->path());
        const QString path = core.places.logPath;
        Copy ahead;
        QCOMPARE(core.apply(many(10, "W1")), Status::Applied);
        QVERIFY(ahead.step(core));
        core.stop();
        const QByteArray older = bytesOf(path);
        core.start();
        QCOMPARE(core.apply({added("K1ONE", 1)}), Status::Applied);
        QVERIFY(ahead.step(core));
        core.stop();
        QVERIFY(put(path, older) && QFile::remove(path + ".last"));
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner));
        core.start();
        QVERIFY(!ahead.step(core));
        QCOMPARE(ahead.live().size(), 11);
        core.stop();
        QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner));
        core.start();
        QVERIFY(ahead.step(core));
        QCOMPARE(ahead.live().size(), 10);
        QVERIFY(!ahead.filesWith("K1ONE").isEmpty());
    }

    // A log of the first version has no note beside it, and the program that
    // the devices have then does not take another log.
    void anUpgradedLogKeepsItsIdentity()
    {
        const QString path = LogbookPlaces::beside(m_dir->filePath("station.settings")).logPath;
        {
            RawLog raw(path);
            QVERIFY(raw.run("CREATE TABLE contacts(id INTEGER PRIMARY KEY,callsign TEXT NOT NULL,utc INTEGER NOT NULL,"
                            "band TEXT NOT NULL,mode TEXT NOT NULL,adif BLOB NOT NULL UNIQUE)"));
            QVERIFY(raw.run("CREATE TABLE book_identity(singleton INTEGER PRIMARY KEY,book TEXT)"));
            QVERIFY(raw.run("INSERT INTO book_identity VALUES(1,'firstbook')"));
            QVERIFY(raw.run("PRAGMA user_version=1"));
        }
        Station core(m_dir->path());
        QCOMPARE(core.book(), "firstbook");
        core.stop();
        core.start();
        QCOMPARE(core.book(), "firstbook");
    }

    // The Core's disk died, and a computer beside it has the second copy.
    void aSecondCopyOfADeviceIsTheCoresLog()
    {
        const QUuid edited = QUuid::createUuid();
        Copy laptop;
        Copy desktop;
        QString file;
        {
            Station core(m_dir->path());
            QCOMPARE(core.apply(many(10, "W1") + QVector{added("K1EDT", 1, edited)}), Status::Applied);
            QVERIFY(laptop.step(core) && desktop.step(core));
            QCOMPARE(core.apply({{edited, LogAction::Edit, 1, {{"NAME", "Alma"}}}}), Status::Applied);
            QVERIFY(laptop.step(core) && desktop.step(core));
        }
        // Not sent yet, so only here.
        QCOMPARE(laptop.store.apply(logbookSet({added("K1NEW", 2)}, "Logged K1NEW")).status, Status::Applied);
        QCOMPARE(laptop.store.apply(logbookSet({{edited, LogAction::Edit, 2, {{"COMMENT", "Loud"}}}}, "Edited K1EDT")).status, Status::Applied);
        QTemporaryDir other;
        Station core(other.path());
        core.stop();
        QVERIFY(QFile::remove(core.places.logPath));
        QVERIFY(QDir().mkpath(core.places.backupFolder));
        const QString id = "logbook-20261221-080000-asked-12";
        QCOMPARE(laptop.store.copyTo(QDir(core.places.backupFolder).filePath(id + ".sqlite")), std::optional<qint64>(12));
        core.start();
        QVERIFY(core.backup("useInstead", id).value("ok").toBool());
        QCOMPARE(core.live().size(), 12);
        const qint64 head = core.in<qint64>([](LogbookStore& store) { return store.headSeq(); });
        QVERIFY2(head > 0 && head < 1000, qPrintable(QString::number(head)));
        {
            RawLog raw(core.places.logPath);
            QCOMPARE(raw.one("SELECT count(*) FROM outbox").toInt(), 0);
            QCOMPARE(raw.one("SELECT max(seq) FROM changes").toLongLong(), head);
            QCOMPARE(raw.one("SELECT count(*) FROM changes").toLongLong(), head);
        }
        QVERIFY(laptop.step(core) && desktop.step(core));
        // The Core works on, and what the laptop had sent is not done twice.
        QCOMPARE(core.apply({added("N0CALL", 7)}), Status::Applied);
        QVERIFY(laptop.step(core) && desktop.step(core));
        for (Copy* const device : {&laptop, &desktop}) {
            QCOMPARE(contactsIn(device->path), contactsIn(core.places.logPath));
            QCOMPARE(device->live().size(), 13);
        }
        const QVector<LogChange> history = core.in<QVector<LogChange>>([edited](LogbookStore& store) { return store.historyOf(edited); });
        QCOMPARE(history.last().fields.value("COMMENT").second, "Loud");
        QCOMPARE(core.in<int>([edited](LogbookStore& store) { return int(store.contact(edited)->rev); }), 3);
        // Another change by a device, and its undo.
        const ChangeSet more = logbookSet({added("N1CALL", 8)}, "Logged N1CALL");
        QCOMPARE(desktop.store.apply(more).status, Status::Applied);
        QVERIFY(desktop.step(core));
        QCOMPARE(core.live().size(), 14);
        QCOMPARE(desktop.store.undo(more.opId, QUuid::createUuid(), {}).status, Status::Applied);
        QVERIFY(desktop.step(core));
        QCOMPARE(core.live().size(), 13);
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
};

QTEST_GUILESS_MAIN(TestLogbookLostLog)
#include "tst_logbook_lost_log.moc"
