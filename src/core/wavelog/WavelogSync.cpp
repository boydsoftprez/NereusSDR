// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original. Wavelog POST api/radio, independent of QSO uploads.
#include "WavelogSync.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "core/logbook/ServiceHttp.h"
#include "core/session/StationClient.h"
#include "core/session/TransmitStateFacade.h"
#include "WavelogUploads.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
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
    if (m_pending) {
        m_pending->disconnect(this);
        m_pending->abort();
        m_pending->deleteLater();
        m_pending = nullptr;
    }
    m_sent.reset();
    m_retry = QDeadlineTimer();
    m_backoff = 1;
}

void WavelogSync::configure(QString server, QString name, QString key, bool enabled)
{
    m_timer.stop();
    cancel();
    const QString next = key.trimmed();
    if (m_server != server.trimmed() || m_key != next) {
        m_uploads->reset();
    }
    if (!next.isEmpty() && next != m_key && (!m_key.isEmpty() || !m_refusedKey.isEmpty()) && next != m_refusedKey) {
        m_uploads->signInReplaced();
    }
    m_server = server.trimmed();
    m_name = name.trimmed();
    m_key = key.trimmed();
    m_lastUpdate.clear();
    if (!enabled) {
        report(tr("Live updates off"));
        return;
    }
    m_timer.start();
    poll();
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
        poll();
    }
}

void WavelogSync::poll()
{
    const QUrl url = endpoint();
    if (url.isEmpty() || m_key.isEmpty() || m_name.isEmpty()) {
        m_timer.stop();
        report(tr("Enter an HTTPS server URL, write-enabled API key and radio name."));
        return;
    }
    if (keyIsRefused()) {
        m_timer.stop();
        report(tr("Check the API key and write permission."));
        return;
    }
    const std::optional<WavelogRadio> radio = m_read();
    if (!radio || radio->tx.hz <= 0 || radio->tx.mode.isEmpty()) {
        cancel();
        report(tr("Waiting for a connected radio with a TX slice"));
        return;
    }
    if (m_pending || !m_retry.hasExpired() || radio == m_sent) { return; }

    QJsonObject body{{"key", m_key}, {"radio", m_name},
                     {"frequency", radio->tx.hz}, {"mode", radio->tx.mode}};
    if (radio->rx) {
        body.insert("frequency_rx", radio->rx->hz);
        body.insert("mode_rx", radio->rx->mode);
    }
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(10000);
    m_pending = m_network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    report(tr("Sending radio update…"));
    connect(m_pending, &QNetworkReply::finished, this, [this, radio] {
        QNetworkReply* reply = std::exchange(m_pending, nullptr);
        reply->deleteLater();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (reply->error() == QNetworkReply::NoError && code == 200
            && QJsonDocument::fromJson(reply->readAll()).object().value("status") == "success") {
            m_sent = radio;
            m_backoff = 1;
            const auto describe = [](const WavelogSlice& slice) {
                return tr("Slice %1    %2 MHz    %3").arg(slice.letter)
                    .arg(slice.hz / 1e6, 0, 'f', 6).arg(slice.mode);
            };
            m_lastUpdate = QDateTime::currentDateTimeUtc().toString("HH:mm:ss 'UTC'")
                + "\nTX    " + describe(radio->tx);
            if (radio->rx) { m_lastUpdate += "\nRX    " + describe(*radio->rx); }
            report(tr("Accepted by Wavelog"));
            return;
        }
        // A lost response may still have changed the server. Re-send the latest
        // state even if the operator has tuned back to the previous frequency.
        m_sent.reset();
        if (code == 429 || code >= 500 || code == 0) {
            bool ok = false;
            const int delay = reply->rawHeader("Retry-After").toInt(&ok);
            const int seconds = ok ? qMax(delay, m_backoff) : m_backoff;
            m_retry = QDeadlineTimer(qint64(seconds) * 1000);
            m_backoff = qMin(60, m_backoff * 2);
            report(enabled() ? tr("Update failed. Retrying in %1 s.").arg(seconds)
                             : tr("Update failed. Check the server connection."));
            return;
        }
        m_timer.stop();
        if (code == 401 || code == 403) { refuseKey(); }
        report(code == 401 || code == 403 ? tr("Check the API key and write permission.")
            : tr("Unexpected Wavelog response (HTTP %1). Check the server URL.").arg(code));
    });
}

} // namespace NereusSDR
