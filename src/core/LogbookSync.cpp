// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original paired desktop logbook synchronization.
#include "LogbookSync.h"
#include "LogbookStore.h"
#include "core/session/StationClient.h"
#include "core/session/SessionMessages.h"
#include "core/wavelog/WavelogUploads.h"
#include <QJsonArray>
#include <QJsonDocument>

namespace NereusSDR {
namespace {
constexpr auto kVerb = "logbook.exchange.v1";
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

void LogbookSync::wake()
{
    if (m_client && (!m_requestId || m_epoch != m_client->sessionEpoch())) {
        m_timer.start(0);
    }
}

bool LogbookSync::serve(const QString& path, const QString& input, QString& output,
                        WavelogUploads* uploader)
{
    if (input.size() > 256 * 1024) { return false; }
    const QJsonObject request = QJsonDocument::fromJson(input.toUtf8()).object();
    LogbookStore db;
    QJsonObject response;
    if (!db.open(path) || !db.exchange(request, response, uploader ? uploader->destination() : QString())) {
        return false;
    }
    if (uploader && !request.value("rows").toArray().isEmpty()) { uploader->wake(); }
    output = QString::fromUtf8(QJsonDocument(response).toJson(QJsonDocument::Compact));
    return true;
}

void LogbookSync::poll()
{
    m_requestId = 0;
    if (!m_client || !m_client->stationLinkReady()) {
        schedule(tr("Offline · Using local copy"), kPollMs);
        return;
    }
    if (m_identity.size() != 32 || m_client->stationIdentityFingerprint() != m_identity) {
        schedule(tr("Pair with this Core to sync the logbook."), kRetryMs);
        return;
    }
    LogbookStore db;
    QJsonObject request;
    if (!db.open(m_path) || !db.request(request)) {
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
    if (!m_requestId || !m_client || m_epoch != m_client->sessionEpoch()
        || answer.commandId != m_requestId || answer.commandVerb != kVerb) { return; }
    m_requestId = 0;
    if (!answer.accepted || answer.updates.size() != 1 || answer.updates.first().name != "batch"
        || answer.updates.first().kind != MirrorWireKind::Utf8) {
        schedule(tr("Core sync unavailable · Contacts kept locally"), kRetryMs);
        return;
    }
    const auto response = QJsonDocument::fromJson(answer.updates.first().value.toString().toUtf8()).object();
    const auto request = QJsonDocument::fromJson(m_packet.toUtf8()).object();
    LogbookStore db;
    int added = 0;
    if (!db.open(m_path) || !db.acknowledge(request, response, added)) {
        schedule(tr("Sync paused · %1").arg(db.error()), kRetryMs);
        return;
    }
    const bool more = request.value("book").toString().isEmpty() || !request.value("rows").toArray().isEmpty() || !response.value("rows").toArray().isEmpty();
    schedule(more ? tr("Syncing with Core…") : tr("Synced with Core"), more ? 30 : kPollMs);
    if (added) { emit refreshed(); }
}
} // namespace NereusSDR
