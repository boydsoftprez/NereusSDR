// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original paired desktop logbook synchronization.
#include "LogbookSync.h"
#include "AdifLog.h"
#include "LogbookStore.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookSchema.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/session/StationClient.h"
#include "core/session/SessionMessages.h"
#include "core/wavelog/WavelogUploads.h"
#include <QJsonArray>
#include <QJsonDocument>

namespace NereusSDR {
namespace {
constexpr auto kVerb = "logbook.exchange.v1";
constexpr auto kConfigure = "wavelog.configure.v1";
constexpr int kPollMs = 3000;
constexpr int kRetryMs = 10000;
}

LogbookSync::LogbookSync(StationClient* client, QByteArray identity, QObject* parent)
    : QObject(parent), m_client(client), m_identity(std::move(identity)),
      m_path(LogbookStore::replicaPath(m_identity))
{
    if (!client) { return; } // A hosted desktop observes the master directly.
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &LogbookSync::poll);
    // A loopback transport can reply inside invokeCommand, before it returns its ID.
    connect(client, &StationClient::commandResponse, this, &LogbookSync::receive, Qt::QueuedConnection);
    connect(client, &StationClient::stateSnapshotApplied, this, &LogbookSync::wake);
    wake();
}

void LogbookSync::schedule(const QString& status, int ms)
{
    m_timer.start(ms);
    if (status != m_status) {
        m_status = status;
        emit statusChanged(status);
    }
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
            wake();
        }
    });
    return true;
}

void LogbookSync::wake()
{
    if (m_client && (!m_requestId || m_epoch != m_client->sessionEpoch())) {
        m_timer.start(0);
    }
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

void LogbookSync::poll()
{
    if (m_requestId) { setUploadStatus({}); }
    m_requestId = 0;
    if (!m_client || !m_client->stationLinkReady()) {
        setUploadStatus({});
        schedule(tr("Offline · Using local copy"), kPollMs);
        return;
    }
    if (m_identity.size() != 32 || m_client->stationIdentityFingerprint() != m_identity) {
        setUploadStatus({});
        schedule(tr("Pair with this Core to sync the logbook."), kRetryMs);
        return;
    }
    LogbookStore db;
    QJsonObject request;
    if (!db.open(m_path) || !db.request(request)) {
        setUploadStatus({});
        schedule(tr("Cannot read local copy. %1").arg(db.error()), kRetryMs);
        return;
    }
    // Bind a new copy to the station book before forwarding any offline contacts.
    if (request.value("book").toString().isEmpty()) { request.insert("rows", QJsonArray{}); }
    m_packet = QString::fromUtf8(QJsonDocument(request).toJson(QJsonDocument::Compact));
    m_epoch = m_client->sessionEpoch();
    m_requestId = m_client->invokeCommand(kVerb, {{0, "batch", MirrorWireKind::Utf8, m_packet}});
    m_timer.start(kRetryMs);
}

void LogbookSync::receive(const SessionMessage& answer)
{
    if (m_configurationId && m_client && m_configurationEpoch == m_client->sessionEpoch()
        && answer.commandId == m_configurationId && answer.commandVerb == kConfigure) {
        m_configurationId = 0;
        emit configurationFinished(answer.accepted);
        wake();
        return;
    }
    if (!m_requestId || !m_client || m_epoch != m_client->sessionEpoch()
        || answer.commandId != m_requestId || answer.commandVerb != kVerb) { return; }
    m_requestId = 0;
    if (!answer.accepted || answer.updates.size() != 1 || answer.updates.first().name != "batch"
        || answer.updates.first().kind != MirrorWireKind::Utf8) {
        setUploadStatus({});
        schedule(tr("Core sync unavailable · Contacts kept locally"), kRetryMs);
        return;
    }
    const auto response = QJsonDocument::fromJson(answer.updates.first().value.toString().toUtf8()).object();
    const auto request = QJsonDocument::fromJson(m_packet.toUtf8()).object();
    LogbookStore db;
    int added = 0;
    if (!db.open(m_path) || !db.acknowledge(request, response, added)) {
        setUploadStatus({});
        schedule(tr("Sync paused · %1").arg(db.error()), kRetryMs);
        return;
    }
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
    const bool more = request.value("book").toString().isEmpty() || !request.value("rows").toArray().isEmpty() || !response.value("rows").toArray().isEmpty();
    schedule(more ? tr("Syncing with Core…") : tr("Synced with Core"), more ? 30 : kPollMs);
    if (added) { emit refreshed(); }
}
} // namespace NereusSDR
