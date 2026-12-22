// =================================================================
// src/core/QsoUploadQueue.h  (Longpath)
// =================================================================
//
// Longpath-original. No Thetis or AetherSDR equivalent — Thetis hands
// QSOs to an external logger, and AetherSDR's QRZ code is lookup-only.
//
// Every logged contact goes to every logging service that is set up —
// QRZ, Wavelog/Cloudlog, a local logger — at the same time and
// independently of one another, and what did not get through waits
// here until it does.
//
// Why this is its own class and not three more lines in the panel:
//
//   1. Until 2026-11-17 live logging went to QRZ alone
//      (RotorLogbookPanel held ONE QrzLogbookUploader). The other
//      services existed, but only behind the logbook window's Upload
//      menu. Operator, 2026-11-17: "alle qso die im digi modus erledigt
//      werden sollen sofort auf qrz und wavelog".
//
//   2. A failed upload was reported once in the status line and then
//      forgotten. With one FT8 contact a minute nobody reads that line,
//      so "the network was away for ten minutes" silently became ten
//      contacts missing at the far end.
//
//   3. QsoUploader::uploadFinished names the contact by CALLSIGN only.
//      Two uploads in flight on one service cannot be told apart by
//      that — and FT8 produces exactly that. So each service gets a
//      lane that sends ONE contact at a time; the answer then belongs
//      to the contact that is in flight, whatever its callsign.
//
// The waiting list is a small JSON file beside the logbook
// (qso-upload-queue.json), one list of ADIF records per service. It is
// NOT the logbook and never touches it: the contact is in logbook.adi
// before it ever comes here ("log nie verlieren"), and a contact that
// waits here is a contact that is safely logged and merely not yet
// sent.
//
// A contact is written to the list BEFORE it is sent and taken off
// only when the service said yes (a duplicate counts as yes — the
// service has it). Quitting mid-upload therefore sends it again at the
// next start, which the services answer with "duplicate".
//
// =================================================================
// Modification history (Longpath):
//   2026-11-17 — Created in C++20/Qt6, AI-assisted via Anthropic
//                 Claude Code, operator Martin Fischer.
// =================================================================

// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Longpath source: src/core/QsoUploadQueue.h [@f1d5df64]
// Modification history (NereusSDR):
//   2026-12-20 - J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   Adopt single-flight delivery with SQLite storage, scoped by Wavelog station.
//   NereusSDR client for https://docs.wavelog.org/developer/api/

#include "WavelogUploads.h"
#include "WavelogSync.h"
#include "core/AdifLog.h"
#include "core/AppSettings.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkReply>
#include <optional>
#include <utility>

namespace NereusSDR {

WavelogUploads::WavelogUploads(WavelogSync* sync, QString path)
    : QObject(sync), m_sync(sync), m_path(std::move(path)), m_status(tr("Uploads off"))
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &WavelogUploads::sendNext);
}

void WavelogUploads::report(const QString& status, Trouble trouble)
{
    m_status = status;
    m_trouble = trouble;
    emit changed();
}

void WavelogUploads::cancel()
{
    m_timer.stop();
    m_delay = 5;
    m_paused = false;
    m_lastRejected = 0;
    m_rejectedCount = 0;
    ++m_turn;
    m_reading = false;
    m_wakeAgain = false;
    if (m_reply) {
        m_reply->disconnect(this);
        m_reply->abort();
        m_reply->deleteLater();
        m_reply = nullptr;
    }
}

void WavelogUploads::reset()
{
    cancel();
    m_lastSuccess = {};
    m_stations.clear();
    m_station = 0;
    m_enabled = false;
    report(tr("Uploads off"));
}

QUrl WavelogUploads::api(const QString& method) const
{
    QUrl url = m_sync->endpoint();
    if (url.isEmpty()) { return {}; }
    url.setPath(url.path().chopped(QStringLiteral("radio").size()) + method);
    return url;
}

QString WavelogUploads::destination() const
{
    if (!m_enabled) { return {}; }
    return api("qso").toString(QUrl::FullyEncoded) + "#" + QString::number(m_station);
}

void WavelogUploads::restore()
{
    const auto& settings = AppSettings::instance();
    if (m_sync->key().isEmpty() || !m_sync->validServer()
        || settings.value("Wavelog/UploadServer").toString() != m_sync->server()) { return; }
    const int id = settings.value("Wavelog/StationId").toInt();
    if (id <= 0) { return; }
    m_stations.insert(id, settings.value("Wavelog/StationLabel").toString());
    select(id, settings.value("Wavelog/Uploads").toString() == "True");
}

void WavelogUploads::enableServiceStation(int stationId, bool enabled)
{
    reset();
    if (stationId > 0) {
        m_stations.insert(stationId, QString());
        select(stationId, enabled);
    }
}

void WavelogUploads::select(int id, bool enabled)
{
    cancel();
    m_station = m_stations.contains(id) ? id : 0;
    m_enabled = enabled && m_station > 0 && m_sync->validServer() && !m_sync->key().isEmpty();
    report(m_enabled ? tr("Checking queue…") : tr("Uploads off"));
    wake();
}

void WavelogUploads::wake()
{
    if (m_reading) { m_wakeAgain = true; }
    if (m_enabled && !busy() && !m_paused && !m_timer.isActive()) { m_timer.start(0); }
}

void WavelogUploads::retry()
{
    if (!m_enabled || busy()) { return; }
    cancel();
    wake();
}

namespace {
QNetworkRequest requestFor(const QUrl& url)
{
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(15000);
    return request;
}

bool accepted(int code, const QJsonObject& body)
{
    const QString status = body.value("status").toString();
    if (code == 201 && status == "created"
        && (!body.contains("adif_errors") || body.value("adif_errors").toInt(-1) == 0)) {
        return true;
    }
    if (code != 400 || status != "abort") { return false; }
    bool duplicate = false;
    for (const QJsonValue& value : body.value("messages").toArray()) {
        if (!value.isString()) { return false; }
        const QString text = value.toString().trimmed();
        if (text.isEmpty()) { continue; }
        if (!text.contains("Duplicate for ", Qt::CaseInsensitive)
            && text.compare("duplicate", Qt::CaseInsensitive) != 0) { return false; }
        duplicate = true;
    }
    return duplicate;
}
} // namespace

void WavelogUploads::loadStations()
{
    if (busy() || enabled()) { return; }
    if (!m_sync->validServer() || m_sync->key().isEmpty()) {
        report(tr("Enter the server URL and v1 API key first."));
        return;
    }
    // Wavelog v1 station_info takes its key as a path segment. Never show
    // this request URL or the network error string in a message or log.
    const QByteArray url = api("station_info/").toEncoded() + QUrl::toPercentEncoding(m_sync->key());
    m_reply = m_network.get(requestFor(QUrl::fromEncoded(url)));
    report(tr("Loading stations…"));
    connect(m_reply, &QNetworkReply::finished, this, [this] {
        QNetworkReply* reply = std::exchange(m_reply, nullptr);
        reply->deleteLater();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (code != 200 || reply->error() != QNetworkReply::NoError || !doc.isArray()) {
            report(tr("Could not load stations. Check the server and v1 key."));
            return;
        }
        m_stations.clear();
        for (const auto& value : doc.array()) {
            const auto item = value.toObject();
            const int id = item.value("station_id").toVariant().toInt();
            if (id <= 0) { continue; }
            m_stations.insert(id, tr("%1 · %2 (#%3)").arg(item.value("station_profile_name").toString(),
                item.value("station_callsign").toString()).arg(id));
        }
        if (!m_stations.contains(m_station)) { m_station = 0; }
        report(m_stations.isEmpty() ? tr("No station profiles available.") : tr("Choose a station to enable uploads."));
    });
}

void WavelogUploads::setLogbook(LogbookService* logbook) { m_logbook = logbook; }

template <class R> void WavelogUploads::inLog(std::function<R(LogbookStore&)> work, std::function<void(R)> done)
{
    if (m_logbook) {
        m_logbook->worker()->ask<R>(this, std::move(work), std::move(done));
        return;
    }
    LogbookStore store;
    store.open(m_path); // One that does not open answers everything with false.
    done(work(store));
}

void WavelogUploads::sendNext()
{
    if (busy() || !enabled()) { return; }
    const QString target = destination();
    using Next = std::optional<LogbookStore::PendingUpload>;
    m_reading = true;
    m_wakeAgain = false;
    inLog<Next>([target, after = m_lastRejected](LogbookStore& store) -> Next {
        LogbookStore::PendingUpload pending;
        return store.nextUpload(target, pending, after) ? Next(pending) : std::nullopt;
    }, [this, target, turn = m_turn](const Next& pending) {
        if (turn != m_turn) { return; }
        m_reading = false;
        if (pending) {
            send(target, *pending);
            return;
        }
        report(tr("Could not read the upload queue. Retrying in 30 s."), Trouble::Waiting);
        m_timer.start(30000);
    });
}

void WavelogUploads::delivered(bool saved)
{
    if (!saved) {
        m_paused = true;
        report(tr("Wavelog accepted the contact but the queue could not be updated. Retry now."), Trouble::Stopped);
        return;
    }
    m_delay = 5;
    m_lastSuccess = QDateTime::currentDateTimeUtc();
    m_timer.start(500);
}

void WavelogUploads::send(const QString& target, const LogbookStore::PendingUpload& pending)
{
    if (!pending.count) {
        if (m_wakeAgain) {
            m_timer.start(0);
            return;
        }
        report(m_rejectedCount
            ? tr("%1 rejected by Wavelog · Saved locally. Check station details and retry.").arg(m_rejectedCount)
            : tr("Up to date · No contacts waiting for this station"),
            m_rejectedCount ? Trouble::Stopped : Trouble::None);
        return;
    }
    const QJsonObject body{{"key", m_sync->key()}, {"station_profile_id", QString::number(m_station)},
                           {"type", "adif"}, {"string", pending.adif}};
    QNetworkRequest request = requestFor(api("qso"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    m_reply = m_network.post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    report(tr("%1 waiting · Uploading…").arg(pending.count));
    connect(m_reply, &QNetworkReply::finished, this, [this, target, pending] {
        QNetworkReply* reply = std::exchange(m_reply, nullptr);
        reply->deleteLater();
        const int code = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto body = QJsonDocument::fromJson(reply->readAll()).object();
        if (accepted(code, body)) {
            m_reading = true;
            inLog<bool>([target, id = pending.id](LogbookStore& store) { return store.completeUpload(target, id); },
                        [this, pending, turn = m_turn](bool saved) {
                if (saved) {
                    const auto contacts = AdifLog::parse(pending.adif.toUtf8());
                    if (!contacts.isEmpty()) { emit confirmed(pending.id, contacts.first().call); }
                }
                if (turn != m_turn) { return; }
                m_reading = false;
                delivered(saved);
            });
            return;
        }
        // A bad ADIF record must not keep later contacts from reaching the
        // same station. Retry now and startup revisit all retained records.
        if (code == 400 && body.value("status").toString() == "abort") {
            m_lastRejected = pending.id;
            ++m_rejectedCount;
            m_timer.start(500);
            return;
        }
        if (code == 0 || code == 408 || code == 429 || code >= 500) {
            const int seconds = qMax(m_delay, qBound(0, reply->rawHeader("Retry-After").toInt(), 86400));
            m_delay = qMin(300, 2 * m_delay);
            m_timer.start(seconds * 1000);
            report(tr("%1 waiting · Wavelog unavailable. Retrying in %2 s.").arg(pending.count).arg(seconds), Trouble::Waiting);
            return;
        }
        m_paused = true;
        report(code == 401 || code == 403
            ? tr("%1 waiting · Check the key, write permission and station.").arg(pending.count)
            : tr("%1 waiting · Upload unconfirmed (HTTP %2). Check the station and retry.").arg(pending.count).arg(code),
            Trouble::Stopped);
    });
}

} // namespace NereusSDR
