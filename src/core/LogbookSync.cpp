// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook synchronization.
#include "LogbookSync.h"
#include "AdifLog.h"
#include "LogbookStore.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/wavelog/WavelogUploads.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QPointer>

#include <utility>

namespace NereusSDR {
namespace {
// The contacts in a version 1 message that this log does not have yet, as a set
// that says how large the change is. Version 1 saves them in its own way.
ChangeSet newContactsIn(LogbookStore& store, const QJsonArray& rows, const QUuid& session)
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = session;
    set.source = LogSource::OldDevice;
    if (rows.size() < LogbookBackups::kLargeChange || rows.size() > LogbookStore::kBatch) { return set; }
    for (const QJsonValue& row : rows) {
        const QVector<LogEntry> contact = AdifLog::parse(QByteArray::fromBase64(
            row.toObject().value("adif").toString().toLatin1()));
        if (contact.size() != 1) { continue; }
        const QUuid uid = LogbookSchema::identityFor(contact.first().toAdifRecord().toUtf8());
        if (store.readAndAddOnly() || !store.contact(uid)) { set.changes.append({uid, LogAction::Add, 0, {}}); }
    }
    return set;
}
} // namespace

void LogbookSync::serve(LogbookService& logbook, const QString& input, WavelogUploads* uploader, const QUuid& session,
                        const LogDevice& device, QObject* context, std::function<void(Served)> done)
{
    struct Exchanged {
        Served served;
        QJsonObject reply;
    };
    logbook.worker()->ask<Exchanged>(context, [input, session, device, destination = uploader ? uploader->destination() : QString(),
                                               backups = logbook.backups(), now = QDateTime::currentDateTime()](LogbookStore& store) {
        Exchanged out;
        if (input.size() > 256 * 1024 || device.isRemoved()) { return out; }
        const QJsonObject request = QJsonDocument::fromJson(input.toUtf8()).object();
        const QJsonArray rows = request.value("rows").toArray();
        backups->beforeChange(store, newContactsIn(store, rows, session), now);
        out.served.accepted = store.exchange(request, out.reply, destination, device);
        out.served.added = out.reply.value("added").toInt();
        out.served.nothingCarried = rows.isEmpty() && out.reply.value("rows").toArray().isEmpty();
        return out;
    }, [uploader = QPointer<WavelogUploads>(uploader), done = std::move(done)](Exchanged out) {
        if (out.served.accepted) {
            if (uploader && out.served.added > 0) { uploader->wake(); }
            // Optional, read-only metadata. No connection URL, key or contact details.
            const bool enabled = uploader && uploader->enabled();
            out.reply.insert("uploadManaged", uploader && uploader->serviceManaged());
            out.reply.insert("savedStation", uploader ? uploader->station() : 0);
            out.reply.insert("uploadStation", enabled ? uploader->station() : 0);
            if (enabled) { out.reply.insert("uploadStatus", uploader->status()); }
            out.served.reply = QString::fromUtf8(QJsonDocument(out.reply).toJson(QJsonDocument::Compact));
        }
        done(out.served);
    });
}

} // namespace NereusSDR
