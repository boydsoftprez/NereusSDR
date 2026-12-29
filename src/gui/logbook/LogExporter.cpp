// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original export of logged contacts.
#include "LogExporter.h"

#include "LogChanger.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogFiles.h"
#include "core/logbook/LogbookWorker.h"
#include "models/logbook/LogbookAccess.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonObject>
#include <QPointer>
#include <QSaveFile>

#include <algorithm>
#include <memory>
#include <optional>

namespace NereusSDR::LogExporter {
namespace {

QString tr(const char* words) { return QCoreApplication::translate("LogExporter", words); }

struct Run {
    Job job;
    std::unique_ptr<QSaveFile> file; // Made, used and closed on the log's thread.
    std::optional<QVector<QUuid>> contacts;
    qsizetype next{0};
    qint64 written{0};
    bool damaged{false};
    CabrilloNotes notes;
    QString problem;

    bool put(const LogContact& contact)
    {
        const QByteArray line = job.cabrillo ? Cabrillo::line(*job.cabrillo, contact, notes) : job.csvColumns.isEmpty() ? LogFiles::adifRecord(contact)
                                                         : LogFiles::csvRow(contact, job.csvColumns);
        if (file->write(line) != line.size()) {
            problem = file->errorString();
            return false;
        }
        ++written;
        return true;
    }

    bool begin(LogbookStore& store)
    {
        file = std::make_unique<QSaveFile>(job.path);
        const QByteArray header = job.cabrillo ? Cabrillo::start(*job.cabrillo, notes)
            : job.csvColumns.isEmpty() ? LogFiles::adifHeader() : LogFiles::csvHeader(job.csvColumns);
        // Cabrillo has the line ends that this system's own text files have.
        const QIODevice::OpenMode how = job.cabrillo ? QIODevice::WriteOnly | QIODevice::Text : QIODevice::WriteOnly;
        if (!file->open(how) || file->write(header) != header.size()) {
            problem = file->errorString();
            return false;
        }
        damaged = store.damaged();
        if (damaged || store.readAndAddOnly()) {
            // Such a log is read as a whole each time, so once has to do.
            const LogPage all = store.page(job.picked ? LogFilter() : job.filter, job.sort, 0, -1);
            if (!store.error().isEmpty()) {
                problem = store.error();
                return false;
            }
            for (const LogContact& contact : all.rows) {
                if ((!job.picked || job.contacts.contains(contact.uid)) && !put(contact)) { return false; }
            }
            return end();
        }
        // Who they are is settled now. What is logged meanwhile is not in it.
        contacts = job.picked ? job.contacts : store.identities(job.filter, job.sort, 0, -1);
        problem = job.picked ? QString() : store.error();
        return problem.isEmpty();
    }

    bool end()
    {
        if (written == 0) {
            problem = damaged ? tr("No contact could be read. The logbook file is damaged.") : tr("There is nothing to export.");
        } else if (job.cabrillo && file->write(Cabrillo::end()) < 0) {
            problem = file->errorString();
        } else if (!file->commit()) {
            problem = file->errorString();
        }
        return false;
    }

    // False when there is no more to do.
    bool step(LogbookStore& store)
    {
        if (!file) { return begin(store); }
        const qsizetype to = std::min<qsizetype>(contacts->size(), next + LogbookStore::kBatch);
        for (; next < to; ++next) {
            const std::optional<LogContact> contact = store.contact(contacts->at(next));
            if (!store.error().isEmpty()) {
                problem = store.error();
                return false;
            }
            if (contact && (job.picked || contact->deletedAt.isValid() == job.filter.deleted) && !put(*contact)) { return false; }
        }
        return next < contacts->size() || end();
    }
};

// A log or a backup of one, wherever it is.
bool isLogbook(const QString& path)
{
    QFile file(path);
    return LogbookStore::isKeptElsewhere(path) || (file.open(QIODevice::ReadOnly) && file.read(15) == "SQLite format 3");
}

struct BackupRun : std::enable_shared_from_this<BackupRun> {
    QPointer<LogbookAccess> logbook;
    QPointer<QObject> context;
    QString id;
    std::function<QString()> choose;
    std::function<void(Saved, QString)> done;
    std::unique_ptr<QSaveFile> file;
    qint64 written{0};
    qint64 unreadable{0};

    void ask(qint64 after)
    {
        if (!context || !logbook) { return; }
        logbook->ask({{"type", "backup"}, {"action", "contacts"}, {"id", id}, {"after", after}},
                     [self = shared_from_this(), after](const QJsonObject& answer) {
            if (!self->context) { return; }
            // Later, as choosing a file waits for the operator.
            QMetaObject::invokeMethod(self->context, [self, answer, after] { self->take(answer, after); }, Qt::QueuedConnection);
        });
    }

    void fail(const QString& why)
    {
        file.reset(); // Drops what was not committed.
        done(Saved::No, tr("Nothing was saved. %1").arg(why));
    }

    bool open()
    {
        const QString path = choose();
        if (!context) { return false; }
        if (path.isEmpty()) {
            done(Saved::NotChosen, {});
            return false;
        }
        if (isLogbook(path)) {
            fail(tr("That is a logbook or a backup of one. Choose another file."));
            return false;
        }
        file = std::make_unique<QSaveFile>(path);
        const QByteArray header = LogFiles::adifHeader();
        if (file->open(QIODevice::WriteOnly) && file->write(header) == header.size()) { return true; }
        fail(file->errorString());
        return false;
    }

    void take(const QJsonObject& answer, qint64 after)
    {
        if (!answer.value("ok").toBool()) {
            if (answer.value("unknown").toBool()) {
                done(Saved::CoreTooOld, tr("This Core needs an update to save a backup as ADIF."));
            } else {
                fail(answer.value("reason").toString());
            }
            return;
        }
        const QJsonArray records = answer.value("records").toArray();
        const qint64 next = answer.value("next").toInteger();
        unreadable += answer.value("unreadable").toInteger();
        if (next != 0 && next <= after) {
            fail(tr("The Core sent an answer that cannot be used."));
            return;
        }
        if (records.isEmpty() && next == 0 && written == 0) {
            fail(tr("There is no contact in this backup."));
            return;
        }
        if (!file && !open()) { return; }
        for (const QJsonValue& record : records) {
            const QByteArray line = record.toString().toUtf8();
            if (file->write(line) != line.size()) {
                fail(file->errorString());
                return;
            }
            ++written;
        }
        if (next != 0) {
            ask(next);
            return;
        }
        const QString path = QDir::toNativeSeparators(file->fileName());
        if (!file->commit()) {
            fail(file->errorString());
            return;
        }
        const QString words = tr("Saved %1 to %2.").arg(contactsInWords(written), path);
        done(Saved::Yes, unreadable == 0 ? words
                                         : words + u' ' + tr("%1 could not be read and are not in the file.").arg(contactsInWords(unreadable)));
    }
};

} // namespace

void saveBackup(LogbookAccess* logbook, QObject* context, const QString& id, std::function<QString()> choose,
                std::function<void(Saved, QString)> done)
{
    const auto running = std::make_shared<BackupRun>();
    running->logbook = logbook;
    running->context = context;
    running->id = id;
    running->choose = std::move(choose);
    running->done = std::move(done);
    running->ask(0);
}

void run(LogbookAccess* logbook, QObject* context, const Job& job, std::function<void(bool, QString)> done)
{
    LogbookWorker* const log = logbook ? logbook->log() : nullptr;
    if (!log) {
        done(false, tr("There is no logbook in this window."));
        return;
    }
    if (LogbookStore::isKeptElsewhere(job.path)) {
        done(false, tr("That is the logbook itself. Choose another file."));
        return;
    }
    if (isLogbook(job.path)) {
        done(false, tr("That is a logbook or a backup of one. Choose another file."));
        return;
    }
    const auto running = std::make_shared<Run>();
    running->job = job;
    log->inBatches(context, [running](LogbookStore& store) {
        const bool more = running->step(store);
        if (!more) { running->file.reset(); } // Drops what was not committed.
        return more;
    }, [running, done = std::move(done)] {
        if (!running->problem.isEmpty()) {
            done(false, tr("Nothing was exported. %1").arg(running->problem));
            return;
        }
        const QString file = QDir::toNativeSeparators(running->job.path);
        if (running->job.cabrillo && !running->damaged) {
            const QString said = running->notes.inWords();
            done(true, tr("Exported %1 to %2.").arg(contactsInWords(running->written), file) + (said.isEmpty() ? QString() : u' ' + said));
            return;
        }
        done(true, running->damaged
                       ? tr("Exported the %1 that could be read to %2. The logbook file is damaged, so others may be missing.")
                             .arg(contactsInWords(running->written), file)
                       : tr("Exported %1 to %2.").arg(contactsInWords(running->written), file));
    });
}

} // namespace NereusSDR::LogExporter
