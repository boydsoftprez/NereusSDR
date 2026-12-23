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

} // namespace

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
