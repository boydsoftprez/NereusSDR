// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original tests of the station logbook's thread.
#include "core/AppSettings.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/station/StationHost.h"
#include "models/RadioModel.h"

#include <QElapsedTimer>
#include <QFile>
#include <QSemaphore>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

using namespace NereusSDR;
using Status = ApplyResult::Status;

namespace {

constexpr int kWaitMs = 60000;

ContactChange add(int number)
{
    const QDateTime at = QDateTime(QDate(2020, 1, 1), QTime(0, 0), QTimeZone::utc()).addSecs(number * 3600LL);
    return {QUuid::createUuid(), LogAction::Add, 0,
            {{"CALL", QStringLiteral("K%1ABC").arg(number)}, {"QSO_DATE", at.toString("yyyyMMdd")},
             {"TIME_ON", at.toString("HHmmss")}, {"BAND", "20m"}, {"MODE", "SSB"}}};
}
ChangeSet setOf(const QVector<ContactChange>& changes, LogSource source = LogSource::Operator)
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.source = source;
    set.changes = changes;
    return set;
}

// A log as schema 1 left it, with one contact.
bool makeVersion1(const QString& path)
{
    const QString name = QUuid::createUuid().toString();
    bool ok = false;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", name);
        db.setDatabaseName(path);
        QSqlQuery query(db.open() ? db : QSqlDatabase());
        ok = query.exec("CREATE TABLE contacts (id INTEGER PRIMARY KEY, callsign TEXT NOT NULL,"
                        "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL UNIQUE)")
            && query.exec("CREATE INDEX contacts_time ON contacts(utc DESC,id DESC)")
            && query.exec("CREATE INDEX contacts_call ON contacts(callsign,utc)")
            && query.exec("INSERT INTO contacts VALUES(1,'K1ABC',1577836800,'20m','SSB',CAST('<CALL:5>K1ABC "
                          "<QSO_DATE:8>20200101 <TIME_ON:6>000000 <BAND:3>20m <MODE:3>SSB <EOR>' AS BLOB))")
            && query.exec("PRAGMA user_version=1");
    }
    QSqlDatabase::removeDatabase(name);
    return ok;
}

} // namespace

class TestLogbookWorker : public QObject {
    Q_OBJECT
private slots:
    void init()
    {
        m_dir = std::make_unique<QTemporaryDir>();
        QVERIFY(m_dir->isValid());
        m_path = m_dir->filePath("station-logbook.sqlite");
    }
    void cleanup() { LogbookStore::setUpgradeFaultForTest({}); }

    void keepsTheLogOnItsOwnThread()
    {
        {
            LogbookWorker worker(m_path);
            QSignalSpy opened(&worker, &LogbookWorker::opened);
            QSignalSpy changed(&worker, &LogbookWorker::changed);
            QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, kWaitMs);
            QCOMPARE(opened.first(), QVariantList({true, false, QString()}));
            QCOMPARE(worker.logThread()->priority(), QThread::LowPriority);
            QVERIFY(LogbookStore::isKeptElsewhere(m_path));

            struct Seen {
                bool onItsThread;
                bool elsewhere;
                ApplyResult applied;
                qint64 total;
            };
            std::optional<Seen> seen;
            QThread* answeredOn = nullptr;
            worker.ask<Seen>(this, [&worker, path = m_path](LogbookStore& store) {
                const ApplyResult applied = store.apply(setOf({add(1)}));
                return Seen{QThread::currentThread() == worker.logThread(), LogbookStore::isKeptElsewhere(path),
                            applied, store.page({}, {}, 0, 10).total};
            }, [&](const Seen& result) {
                seen = result;
                answeredOn = QThread::currentThread();
            });
            QTRY_VERIFY_WITH_TIMEOUT(seen.has_value(), kWaitMs);
            QVERIFY(seen->onItsThread);
            QVERIFY(!seen->elsewhere);
            QCOMPARE(seen->applied.status, Status::Applied);
            QCOMPARE(seen->total, 1);
            QCOMPARE(answeredOn, QThread::currentThread());
            QTRY_COMPARE_WITH_TIMEOUT(changed.last().first().toLongLong(), seen->applied.headSeq, kWaitMs);
        }
        QVERIFY(!LogbookStore::isKeptElsewhere(m_path));
    }

    void aPageAnswersInTheMiddleOfAnImport()
    {
        constexpr int kContacts = 10000;
        LogbookWorker worker(m_path);
        QVector<ContactChange> contacts;
        for (int i = 0; i < kContacts; ++i) { contacts.append(add(i)); }
        const QUuid group = QUuid::createUuid();
        int next = 0;
        bool failed = false;
        bool finished = false;
        qint64 inTheMiddle = -1;
        bool finishedFirst = false;
        QSemaphore started;
        worker.inBatches(this, [&](LogbookStore& store) {
            ChangeSet set = setOf(contacts.mid(next, LogbookStore::kBatch), LogSource::Import);
            set.groupId = group;
            failed = failed || store.apply(set).status != Status::Applied;
            next += LogbookStore::kBatch;
            started.release();
            return next < kContacts;
        }, [&] { finished = true; });
        QVERIFY(started.tryAcquire(3, kWaitMs));
        worker.ask<qint64>(this, [](LogbookStore& store) { return store.page({}, {}, 0, 50).total; }, [&](qint64 total) {
            inTheMiddle = total;
            finishedFirst = finished;
        });
        QTRY_VERIFY_WITH_TIMEOUT(finished, kWaitMs);
        QVERIFY(!failed);
        QVERIFY(!finishedFirst);
        QVERIFY2(inTheMiddle >= 3 * LogbookStore::kBatch && inTheMiddle < kContacts, qPrintable(QString::number(inTheMiddle)));
        qint64 total = -1;
        worker.ask<qint64>(this, [](LogbookStore& store) { return store.totals().contacts; }, [&](qint64 all) { total = all; });
        QTRY_COMPARE_WITH_TIMEOUT(total, kContacts, kWaitMs);
    }

    void whatWasAskedIsDoneBeforeItCloses()
    {
        bool answered = false;
        {
            LogbookWorker worker(m_path);
            auto context = std::make_unique<QObject>();
            worker.ask<int>(context.get(), [](LogbookStore& store) {
                return static_cast<int>(store.apply(setOf({add(1)})).status);
            }, [&](int) { answered = true; });
            context.reset();
        }
        QCoreApplication::processEvents();
        QVERIFY(!answered);
        LogbookStore store;
        QVERIFY(store.open(m_path));
        QCOMPARE(store.headSeq(), 1);
    }

    // An upgrade of a large log takes a while, and only the worker waits.
    void nothingElseWaitsForAnUpgrade()
    {
        QVERIFY(makeVersion1(m_path));
        QSemaphore upgrading;
        QSemaphore goOn;
        LogbookStore::setUpgradeFaultForTest([&](int step) {
            if (step == LogbookSchema::BeforeCommit) {
                upgrading.release();
                goOn.tryAcquire(1, kWaitMs);
            }
            return false;
        });
        LogbookWorker worker(m_path);
        QSignalSpy opened(&worker, &LogbookWorker::opened);
        const bool reached = upgrading.tryAcquire(1, kWaitMs);
        QElapsedTimer timer;
        timer.start();
        LogbookStore early;
        const bool openedEarly = early.open(m_path);
        const qint64 waited = timer.elapsed();
        goOn.release();
        QVERIFY(reached);
        QVERIFY(!openedEarly);
        QCOMPARE(early.error(), "The logbook is being opened. Try again in a moment.");
        QVERIFY2(waited < 1000, qPrintable(QString::number(waited)));
        QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, kWaitMs);
        QCOMPARE(opened.first(), QVariantList({true, false, QString()}));
        LogbookStore later;
        QVERIFY(later.open(m_path));
        QVERIFY(!later.readAndAddOnly());
    }

    void damageIsFoundAsTheLogOpens()
    {
        {
            LogbookStore store;
            QVERIFY(store.open(m_path));
            ContactChange kept = add(1);
            const ContactChange deleted = add(2);
            QCOMPARE(store.apply(setOf({kept, deleted})).status, Status::Applied);
            QCOMPARE(store.apply(setOf({{deleted.uid, LogAction::Delete, 1, {}}})).status, Status::Applied);
        }
        QFile file(m_path);
        QVERIFY(file.open(QIODevice::ReadWrite));
        QVERIFY(file.seek(file.size() - 4096));
        QCOMPARE(file.write(QByteArray(4096, '\x5a')), 4096);
        QVERIFY(file.seek(0));
        const QByteArray before = file.readAll();
        file.close();

        LogbookWorker worker(m_path);
        QSignalSpy opened(&worker, &LogbookWorker::opened);
        QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, kWaitMs);
        const QString reason = LogbookSchema::damagedReason();
        QCOMPARE(opened.first(), QVariantList({false, true, reason}));
        std::optional<ApplyResult> refused;
        qint64 readable = -1;
        worker.ask<ApplyResult>(this, [&](LogbookStore& store) {
            readable = store.page({}, {}, 0, 10).total;
            return store.apply(setOf({add(3)}));
        }, [&](const ApplyResult& result) { refused = result; });
        QTRY_VERIFY_WITH_TIMEOUT(refused.has_value(), kWaitMs);
        QCOMPARE(refused->status, Status::Refused);
        QCOMPARE(refused->reason, reason);
        QCOMPARE(readable, 1); // Not the one in Deleted.
        // A window that opens the log for itself may not write to it either.
        LogbookStore other;
        QVERIFY(other.open(m_path));
        QVERIFY(other.damaged());
        LogEntry entry;
        entry.call = "K9XYZ";
        entry.timeOn = QDateTime::currentDateTimeUtc();
        QCOMPARE(other.saveContact(entry), LogbookStore::SaveResult::Error);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), before);
    }

    void aLogThatCannotOpenSaysWhy()
    {
        QVERIFY(QDir(m_dir->path()).mkdir("station-logbook.sqlite"));
        LogbookWorker worker(m_path);
        QSignalSpy opened(&worker, &LogbookWorker::opened);
        QTRY_COMPARE_WITH_TIMEOUT(opened.size(), 1, kWaitMs);
        QCOMPARE(opened.first().at(0).toBool(), false);
        const QString reason = opened.first().at(2).toString();
        QVERIFY(!reason.isEmpty());
        std::optional<ApplyResult> failed;
        worker.ask<ApplyResult>(this, [](LogbookStore& store) { return store.apply(setOf({add(1)})); },
                                [&](const ApplyResult& result) { failed = result; });
        QTRY_VERIFY_WITH_TIMEOUT(failed.has_value(), kWaitMs);
        QVERIFY(failed->status != Status::Applied);
        QCOMPARE(failed->reason, reason);
    }

    // One log for a Core, whichever of its radios asks, and the window's own
    // when a window hosts the Core.
    void aHostGivesItsRadiosOneLog()
    {
        AppSettings settings(m_dir->filePath("station.settings"));
        StationHostOptions options;
        options.settings = &settings;
        {
            RadioModel model;
            RadioModel second;
            StationHost host(&model, options);
            QVERIFY(host.start());
            QVERIFY(host.logbook());
            QCOMPARE(model.logbookService(), host.logbook());
            second.setLogbookService(host.logbook());
            QCOMPARE(host.logbook()->places().logPath, QFileInfo(m_path).absoluteFilePath());
            QTRY_VERIFY_WITH_TIMEOUT(host.logbook()->document().value("usable").toBool(), kWaitMs);
            QTRY_COMPARE_WITH_TIMEOUT(host.logbook()->backups()->entries().size(), 1, kWaitMs);
            host.stop();
            QVERIFY(!model.logbookService());
            QVERIFY(!second.logbookService());
        }
        RadioModel model;
        LogbookService window(LogbookPlaces::beside(settings.filePath()), [] { return QDateTime::currentDateTime(); });
        model.setLogbookService(&window);
        StationHost host(&model, options);
        QVERIFY(host.start());
        QCOMPARE(host.logbook(), &window);
        host.stop();
        QCOMPARE(model.logbookService(), &window);
    }

private:
    std::unique_ptr<QTemporaryDir> m_dir;
    QString m_path;
};

QTEST_MAIN(TestLogbookWorker)
#include "tst_logbook_worker.moc"
