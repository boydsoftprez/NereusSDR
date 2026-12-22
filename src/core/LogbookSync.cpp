// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original paired desktop logbook synchronization.
#include "LogbookSync.h"
#include "AdifLog.h"
#include "LogbookStore.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/session/LogbookFacade.h"
#include "core/session/StationClient.h"
#include "core/session/SessionMessages.h"
#include "core/wavelog/WavelogUploads.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QTimer>

#include <utility>

namespace NereusSDR {
namespace {
constexpr auto kVerb = "logbook.exchange.v1";
constexpr auto kConfigure = "wavelog.configure.v1";
constexpr int kRetryMs = 10000;
}

LogbookSync::LogbookSync(StationClient* client, QByteArray identity, QObject* parent)
    : QObject(parent), m_client(client), m_identity(std::move(identity))
{
    if (!client) { return; } // A hosted desktop observes the master directly.
    // A loopback transport can reply inside invokeCommand, before it returns its ID.
    connect(client, &StationClient::commandResponse, this, &LogbookSync::receive, Qt::QueuedConnection);
    connect(client, &StationClient::stateSnapshotApplied, this, &LogbookSync::linkChanged, Qt::QueuedConnection);
    connect(client, &StationClient::mediaSessionEnded, this, &LogbookSync::linkChanged, Qt::QueuedConnection);
    connect(client, &StationClient::sessionEnded, this, &LogbookSync::linkChanged, Qt::QueuedConnection);
    connect(client->stationLogbook(), &LogbookFacade::changed, this, &LogbookSync::stateArrived, Qt::QueuedConnection);
    QMetaObject::invokeMethod(this, &LogbookSync::linkChanged, Qt::QueuedConnection);
}

bool LogbookSync::isLinked() const
{
    return m_client && m_client->stationLinkReady() && m_identity.size() == 32
        && m_client->stationIdentityFingerprint() == m_identity;
}

void LogbookSync::linkChanged()
{
    if (!isLinked()) {
        m_requestId = 0;
        m_epoch = 0;
        m_seenState.clear();
        setUploadStatus({});
        return;
    }
    if (m_epoch == m_client->sessionEpoch()) { return; }
    m_epoch = m_client->sessionEpoch();
    askForUploads();
}

// A version 2 Core says when its uploads start, stop or meet a problem, but not
// for which station. That is only in a version 1 answer.
void LogbookSync::stateArrived()
{
    if (!isLinked()) { return; }
    const QJsonArray services = QJsonDocument::fromJson(m_client->stationLogbook()->json().toUtf8()).object()
                                    .value("services").toArray();
    for (const QJsonValue& service : services) {
        if (service["id"].toString() != "wavelog") { continue; }
        const QString state = service["state"].toString() + u'|' + service["problem"].toString();
        if (state == std::exchange(m_seenState, state) || m_epoch != m_client->sessionEpoch()) { return; }
        askForUploads();
        return;
    }
}

void LogbookSync::askForUploads()
{
    m_requestId = m_client->invokeCommand(kVerb, {{0, "batch", MirrorWireKind::Utf8,
                                                    QStringLiteral("{\"book\":\"\",\"after\":\"0\",\"rows\":[]}")}});
}

void LogbookSync::setUploadStatus(const QString& status)
{
    if (status.isEmpty()) {
        m_savedStation = 0;
        m_serviceManaged = false;
        m_uploadsEnabled = false;
    }
    if (m_uploadStatus != status) {
        m_uploadStatus = status;
        emit uploadStatusChanged(status);
    }
}

bool LogbookSync::canConfigureUploads() const
{
    return m_serviceManaged && !m_configurationId && m_client && m_client->stationLinkReady()
        && m_epoch == m_client->sessionEpoch() && m_identity.size() == 32
        && m_client->stationIdentityFingerprint() == m_identity;
}

bool LogbookSync::configureUploads(const QJsonObject& request)
{
    if (!canConfigureUploads()) { return false; }
    const QString data = QString::fromUtf8(QJsonDocument(request).toJson(QJsonDocument::Compact));
    m_configurationEpoch = m_client->sessionEpoch();
    m_configurationId = m_client->invokeCommand(kConfigure, {{0, "batch", MirrorWireKind::Utf8, data}});
    if (!m_configurationId) { return false; }
    QTimer::singleShot(kRetryMs, this, [this, id = m_configurationId, epoch = m_configurationEpoch] {
        if (id == m_configurationId && epoch == m_configurationEpoch) {
            m_configurationId = 0;
            emit configurationFinished(false);
            if (isLinked()) { askForUploads(); }
        }
    });
    return true;
}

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

void LogbookSync::receive(const SessionMessage& answer)
{
    if (m_configurationId && m_client && m_configurationEpoch == m_client->sessionEpoch()
        && answer.commandId == m_configurationId && answer.commandVerb == kConfigure) {
        m_configurationId = 0;
        emit configurationFinished(answer.accepted);
        if (isLinked()) { askForUploads(); }
        return;
    }
    if (!m_requestId || !m_client || m_epoch != m_client->sessionEpoch()
        || answer.commandId != m_requestId || answer.commandVerb != kVerb) { return; }
    m_requestId = 0;
    if (!answer.accepted || answer.updates.size() != 1 || answer.updates.first().name != "batch"
        || answer.updates.first().kind != MirrorWireKind::Utf8) {
        setUploadStatus({});
        return;
    }
    takeUploads(QJsonDocument::fromJson(answer.updates.first().value.toString().toUtf8()).object());
}

void LogbookSync::takeUploads(const QJsonObject& response)
{
    const int station = response.value("uploadStation").toInt(-1);
    m_serviceManaged = response.value("uploadManaged").toBool();
    m_savedStation = response.value("savedStation").toInt();
    m_uploadsEnabled = station > 0;
    if (station > 0) {
        setUploadStatus(tr("The Core uploads new contacts to Wavelog station #%1. %2")
                            .arg(station).arg(response.value("uploadStatus").toString()));
    } else if (station == 0 && m_savedStation > 0) {
        setUploadStatus(tr("Core uploads off · Saved Wavelog station #%1").arg(m_savedStation));
    } else if (station == 0) {
        setUploadStatus(tr("Automatic Wavelog uploads are off on the Core."));
    } else {
        setUploadStatus(tr("This Core does not report Wavelog upload status."));
    }
}
} // namespace NereusSDR
