// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. Wavelog POST api/radio, independent of QSO uploads.
#include "WavelogSync.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "core/session/StationClient.h"
#include "core/session/TransmitStateFacade.h"
#include "WavelogUploads.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <utility>

namespace NereusSDR {

WavelogSync::WavelogSync(Reader read, QObject* parent)
    : QObject(parent), m_uploads(new WavelogUploads(this)), m_read(std::move(read)), m_status(tr("Live updates off"))
{
    // Sample only while enabled. One coherent snapshot covers handoffs, receiver
    // focus changes and tuning bursts. Idle snapshots never go over the network.
    m_timer.setInterval(500);
    connect(&m_timer, &QTimer::timeout, this, &WavelogSync::poll);
}

QUrl WavelogSync::endpointOf(const QString& server)
{
    QUrl url(server, QUrl::StrictMode);
    if (!ServiceHttp::isAllowed(url) || url.hasQuery() || url.hasFragment()) { return {}; }
    QString path = url.path();
    while (path.endsWith('/')) { path.chop(1); }
    if (!path.endsWith("/api/radio")) {
        if (!path.endsWith("/index.php")) { path += "/index.php"; }
        path += "/api/radio";
    }
    url.setPath(path);
    return url;
}

void WavelogSync::report(const QString& status)
{
    if (m_status != status) {
        m_status = status;
        emit statusChanged();
    }
}

void WavelogSync::cancel()
{
    m_http.cancel();
    m_client.cancel();
    m_pending = false;
    m_sent.reset();
    m_retry = QDeadlineTimer();
    m_backoff = 1;
}

void WavelogSync::configure(QString server, QString name, QString key, bool enabled)
{
    m_timer.stop();
    cancel();
    m_testAsked = false;
    if (m_server != server.trimmed() || m_key != key.trimmed()) {
        setKeyState(KeyState::NotAsked);
        m_uploads->reset();
    }
    m_server = server.trimmed();
    m_name = name.trimmed();
    m_key = key.trimmed();
    m_lastUpdate.clear();
    m_wanted = enabled;
    if (!enabled) {
        report(tr("Live updates off"));
        return;
    }
    m_timer.start();
    poll();
}

void WavelogSync::setKeyState(KeyState state)
{
    m_keyState = state;
    if (state == KeyState::NotAsked) { ++m_keyTurn; }
}

void WavelogSync::stop(const QString& status)
{
    m_timer.stop();
    m_wanted = m_wanted && keyIsRefused();
    report(status);
}

const SliceModel* WavelogSync::logTxSlice(const RadioModel& model, const StationClient* client)
{
    if (model.role() == RadioModel::Role::Local) {
        return model.txBoundSlice();
    }
    if (!client || !client->stationLinkReady()) { return nullptr; }
    // A paired desktop's own arbiter has no binding. The Core sends its
    // binding in txState. The slices' txSlice flags are a different thing:
    // SliceModel::txSliceMarked(), set only while the slice's owner holds
    // transmit, so all are clear on an idle radio nobody has taken.
    // Never substitute the focused RX for a missing binding.
    if (client->capabilities().txStateVersion >= 1) {
        const int id = client->transmitState()->txSliceId();
        return id >= 0 ? model.sliceById(id) : nullptr;
    }
    // An older Core sends no txState; its marks are all there is.
    const SliceModel* tx = nullptr;
    for (const SliceModel* slice : model.slices()) {
        if (slice && slice->isTxSlice()) {
            if (tx) { return nullptr; }
            tx = slice;
        }
    }
    return tx;
}

void WavelogSync::sendTest()
{
    if (!m_pending) {
        cancel();
        m_testAsked = true;
        poll();
    }
}

void WavelogSync::poll()
{
    const QUrl url = endpoint();
    if (url.isEmpty() || m_key.isEmpty() || m_name.isEmpty()) {
        stop(tr("Enter an HTTPS server URL, write-enabled API key and radio name."));
        return;
    }
    if (m_keyState == KeyState::NotAsked) {
        report(tr("Checking the key…"));
        m_uploads->knowKey([this](bool) {
            if (m_keyState != KeyState::NotAsked && (m_timer.isActive() || m_testAsked)) { poll(); }
        });
        return;
    }
    if (keyIsRefused()) {
        m_testAsked = false;
        stop(tr("Check the API key and write permission."));
        return;
    }
    std::optional<WavelogRadio> radio = m_read();
    const bool version2 = WavelogV2Client::isVersion2Key(m_key);
    if (radio && version2) { radio->rx.reset(); } // Only where the station transmits.
    if (!radio || radio->tx.hz <= 0 || radio->tx.mode.isEmpty()) {
        cancel();
        report(tr("Waiting for a connected radio with a TX slice"));
        return;
    }
    if (m_pending || !m_retry.hasExpired() || radio == m_sent) { return; }
    m_testAsked = false;
    if (version2) {
        send2(*radio);
    } else {
        send(*radio);
    }
}

void WavelogSync::send2(const WavelogRadio& radio)
{
    m_client.use(endpoint(), m_key, m_name);
    m_pending = true;
    m_client.sendRadio(radio.tx.hz, radio.tx.mode, [this, radio](const WavelogV2Client::Answer& answer) {
        m_pending = false;
        if (answer.ok) {
            sent(radio);
            return;
        }
        if (answer.problem == ServiceProblem::KeyLacksPermission) {
            m_sent.reset();
            stop(tr("The Wavelog key lacks a permission: %1.")
                     .arg(WavelogV2Client::permissionName(QString::fromLatin1(WavelogV2Client::kWriteRadio))));
        } else if (answer.problem == ServiceProblem::TooOld) {
            m_sent.reset();
            stop(tr("This Wavelog is older than 3.1.0 and cannot use this kind of key."));
        } else if (answer.refused) {
            m_sent.reset();
            stop(tr("Wavelog refused the update: %1").arg(answer.words));
        } else {
            failed(answer.problem, 0, answer.retryAfterSec);
        }
    });
    report(tr("Sending radio update…"));
}

void WavelogSync::sent(const WavelogRadio& radio)
{
    m_sent = radio;
    m_backoff = 1;
    const auto describe = [](const WavelogSlice& slice) {
        return tr("Slice %1    %2 MHz    %3").arg(slice.letter)
            .arg(slice.hz / 1e6, 0, 'f', 6).arg(slice.mode);
    };
    m_lastUpdate = QDateTime::currentDateTimeUtc().toString("HH:mm:ss 'UTC'")
        + "\nTX    " + describe(radio.tx);
    if (radio.rx) { m_lastUpdate += "\nRX    " + describe(*radio.rx); }
    report(tr("Accepted by Wavelog"));
}

void WavelogSync::failed(ServiceProblem problem, int status, int retryAfterSec)
{
    // A lost response may still have changed the server. Re-send the latest
    // state even if the operator has tuned back to the previous frequency.
    m_sent.reset();
    const bool inBetween = status == 401 || status == 403; // By something that is not Wavelog.
    if (problem == ServiceProblem::NoAnswer || (problem == ServiceProblem::BadAnswer && inBetween)) {
        const int seconds = std::max(retryAfterSec, m_backoff);
        m_retry = QDeadlineTimer(qint64(seconds) * 1000);
        m_backoff = qMin(60, m_backoff * 2);
        report(enabled() ? tr("Update failed. Retrying in %1 s.").arg(seconds)
                         : tr("Update failed. Check the server connection."));
        return;
    }
    if (problem == ServiceProblem::KeyRefused) {
        m_uploads->keyRefused();
        stop(tr("Check the API key and write permission."));
    } else if (status > 0) {
        stop(tr("Unexpected Wavelog response (HTTP %1). Check the server URL.").arg(status));
    } else {
        stop(tr("Unexpected Wavelog response. Check the server URL."));
    }
}

void WavelogSync::send(const WavelogRadio& radio)
{
    QJsonObject body{{"key", m_key}, {"radio", m_name},
                     {"frequency", radio.tx.hz}, {"mode", radio.tx.mode}};
    if (radio.rx) {
        body.insert("frequency_rx", radio.rx->hz);
        body.insert("mode_rx", radio.rx->mode);
    }
    QNetworkRequest request(endpoint());
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");
    m_pending = true;
    m_http.send(request, "POST", QJsonDocument(body).toJson(QJsonDocument::Compact), this,
                [this, radio](const ServiceReply& reply) {
        m_pending = false;
        if (reply.status == 200
            && QJsonDocument::fromJson(reply.body).object().value("status") == "success") {
            sent(radio);
            return;
        }
        failed(WavelogUploads::problemIn(reply), reply.status, reply.retryAfterSec);
    });
    report(tr("Sending radio update…"));
}

} // namespace NereusSDR
