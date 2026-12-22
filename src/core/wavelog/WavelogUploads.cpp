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
//   2026-12-22 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   Keep attempts, times and refusals in the log's own queue for all services,
//   and answer a paired device's requests.

#include "WavelogUploads.h"
#include "WavelogSync.h"
#include "core/AdifLog.h"
#include "core/AppSettings.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QUrl>
#include <optional>
#include <utility>

namespace NereusSDR {
namespace {

constexpr int kBetweenMs = 500;       // From one contact to the next.
constexpr int kLogRetryMs = 30 * 1000; // When the log could not be used.
constexpr int kMostSleepMs = 60 * 1000; // The clock may be set meanwhile.
constexpr int kLongestReason = 200;

QNetworkRequest requestFor(const QUrl& url)
{
    QNetworkRequest request(url);
    request.setRawHeader("Accept", "application/json");
    return request;
}

QJsonObject refusal(const QString& reason) { return {{"ok", false}, {"reason", reason}}; }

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

// Wavelog's own words about one contact, as plain text and never with the key.
QString reasonIn(const QJsonObject& body, const QString& key)
{
    static const QRegularExpression tag(QStringLiteral("<[^>]*>"));
    QStringList words;
    for (const QJsonValue& value : body.value("messages").toArray()) {
        const QString text = value.toString().replace(tag, QStringLiteral(" ")).simplified();
        if (!text.isEmpty()) { words << text; }
    }
    return words.join(QStringLiteral(". ")).replace(key, QStringLiteral("(key)")).left(kLongestReason);
}

} // namespace

WavelogUploads::WavelogUploads(WavelogSync* sync, QString path)
    : QObject(sync), m_sync(sync), m_path(std::move(path)), m_now(&QDateTime::currentDateTimeUtc),
      m_status(tr("Uploads off"))
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &WavelogUploads::sendNext);
}

WavelogUploads::~WavelogUploads()
{
    m_http.cancel();
    if (m_logbook) { m_logbook->removeService(this); }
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
    ++m_turn;
    m_reading = false;
    m_wakeAgain = false;
    m_http.cancel();
    m_sending = false;
    m_missing.clear();
    if (const auto givenUp = std::exchange(m_givenUp, {})) { givenUp(); }
}

void WavelogUploads::reset()
{
    cancel();
    m_lastSuccess = {};
    m_stations.clear();
    m_station = 0;
    m_enabled = false;
    m_waiting = 0;
    report(tr("Uploads off"));
}

void WavelogUploads::setSignIns(std::unique_ptr<SignInStore> store, bool managed)
{
    m_signIns = std::move(store);
    m_managed = managed;
}

void WavelogUploads::signInReplaced()
{
    m_sync->allowKey();
    m_replaced = true;
}

QUrl WavelogUploads::apiOf(QUrl radio, const QString& method)
{
    if (radio.isEmpty()) { return {}; }
    radio.setPath(radio.path().chopped(QStringLiteral("radio").size()) + method);
    return radio;
}

QUrl WavelogUploads::api(const QString& method) const { return apiOf(m_sync->endpoint(), method); }

QString WavelogUploads::destination() const
{
    if (!m_enabled) { return {}; }
    return api("qso").toString(QUrl::FullyEncoded) + "#" + QString::number(m_station);
}

QString WavelogUploads::state(int waiting) const
{
    if (!m_enabled) { return QStringLiteral("off"); }
    if (m_trouble == Trouble::Stopped) { return QStringLiteral("broken"); }
    return waiting > 0 || m_trouble != Trouble::None ? QStringLiteral("waiting") : QStringLiteral("ok");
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
    m_waiting = 0;
    report(m_enabled ? tr("Checking queue…") : tr("Uploads off"));
    wake();
}

void WavelogUploads::wake()
{
    if (m_reading) { m_wakeAgain = true; }
    if (!m_enabled || busy()) { return; }
    // While something is wrong a look only counts what waits.
    if (m_trouble != Trouble::None || !m_timer.isActive()) { m_timer.start(0); }
}

void WavelogUploads::retry()
{
    if (!m_enabled || busy()) { return; }
    cancel();
    note(destination(), [](ServiceQueue& queue) { return queue.retry(); });
}

void WavelogUploads::askStations(const QString& server, const QString& key,
                                 std::function<void(ServiceProblem, Stations)> done)
{
    // Wavelog v1 station_info takes its key as a path segment. Never show
    // this request URL or the network error string in a message or log.
    const QByteArray url = apiOf(WavelogSync::endpointOf(server), "station_info/").toEncoded()
        + QUrl::toPercentEncoding(key);
    m_sending = true;
    m_http.send(requestFor(QUrl::fromEncoded(url)), "GET", {}, this, [this, done = std::move(done)](const ServiceReply& reply) {
        m_sending = false;
        const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
        if (reply.failure == ServiceReply::Failure::NoAnswer || reply.status == 429 || reply.status >= 500) {
            done(ServiceProblem::NoAnswer, {});
        } else if (reply.status == 401 || reply.status == 403) {
            done(ServiceProblem::KeyRefused, {});
        } else if (reply.status != 200 || !doc.isArray()) {
            done(ServiceProblem::BadAnswer, {});
        } else {
            Stations found;
            for (const auto& value : doc.array()) {
                const auto item = value.toObject();
                const int id = item.value("station_id").toVariant().toInt();
                if (id <= 0) { continue; }
                found.insert(id, tr("%1 · %2 (#%3)").arg(item.value("station_profile_name").toString(),
                    item.value("station_callsign").toString()).arg(id));
            }
            done(ServiceProblem::None, found);
        }
    });
}

void WavelogUploads::loadStations()
{
    if (busy() || enabled()) { return; }
    if (!m_sync->validServer() || m_sync->key().isEmpty()) {
        report(tr("Enter the server URL and v1 API key first."));
        return;
    }
    if (m_sync->keyIsRefused()) {
        report(words(ServiceProblem::KeyRefused));
        return;
    }
    askStations(m_sync->server(), m_sync->key(), [this](ServiceProblem problem, const Stations& found) {
        if (problem == ServiceProblem::KeyRefused) { m_sync->refuseKey(); }
        if (problem != ServiceProblem::None) {
            report(words(problem));
            return;
        }
        m_stations = found;
        if (!m_stations.contains(m_station)) { m_station = 0; }
        report(m_stations.isEmpty() ? tr("No station profiles available.") : tr("Choose a station to enable uploads."));
    });
    report(tr("Loading stations…"));
}

void WavelogUploads::setLogbook(LogbookService* logbook)
{
    if (logbook == m_logbook) { return; }
    if (m_logbook) { m_logbook->removeService(this); }
    m_logbook = logbook;
    if (!logbook) { return; }
    m_ownFile = false;
    logbook->addService(this);
    wake();
}

template <class R> void WavelogUploads::inLog(std::function<R(LogbookStore&)> work, std::function<void(R)> done)
{
    if (m_logbook) {
        m_logbook->worker()->ask<R>(this, std::move(work), std::move(done));
        return;
    }
    if (!m_ownFile) {
        cancel(); // It was closed. Another one starts this again.
        return;
    }
    LogbookStore store;
    store.open(m_path); // One that does not open answers everything with false.
    done(work(store));
}

void WavelogUploads::lookAgain(int ms, const QString& status)
{
    report(status, Trouble::Waiting);
    m_timer.start(ms);
}

void WavelogUploads::sendNext()
{
    if (busy() || !enabled()) { return; }
    const QString target = destination();
    using Look = std::optional<ServiceQueue::Look>;
    m_reading = true;
    m_wakeAgain = false;
    const bool replaced = std::exchange(m_replaced, false);
    inLog<Look>([target, replaced, service = id(), now = m_now()](LogbookStore& store) -> Look {
        ServiceQueue queue(store, service, target);
        if (replaced && !queue.signInReplaced()) { return std::nullopt; }
        return queue.look(now);
    }, [this, target, replaced, turn = m_turn](const Look& look) {
        if (replaced && !look) { m_replaced = true; }
        if (turn != m_turn) {
            // It was asked about another station, maybe. Saying it twice is harmless.
            m_replaced = m_replaced || replaced;
            return;
        }
        m_reading = false;
        show(target, look);
    });
}

void WavelogUploads::show(const QString& target, const std::optional<ServiceQueue::Look>& look)
{
    if (!look) {
        lookAgain(kLogRetryMs, tr("Could not read the upload queue. Retrying in 30 s."));
        return;
    }
    const ServiceQueue::Status& status = look->status;
    m_waiting = status.waiting;
    m_lastSuccess = status.lastSuccess;
    if (m_replaced) {
        m_timer.start(0); // Entered while this look was made.
        return;
    }
    if (isSignInRefused(status.problem)) {
        m_sync->refuseKey();
        report(words(status.problem), Trouble::Stopped);
        return;
    }
    if (m_sync->keyIsRefused()) {
        // The radio updates found out.
        note(target, [now = m_now()](ServiceQueue& queue) { return queue.failed({}, ServiceProblem::KeyRefused, now); });
        return;
    }
    if (look->next) {
        send(target, *look->next);
        return;
    }
    if (status.problem != ServiceProblem::None && status.nextAttempt.isValid()) {
        const qint64 ms = m_now().msecsTo(status.nextAttempt);
        if (ms > 0) {
            lookAgain(int(qMin<qint64>(ms, kMostSleepMs)), words(status.problem));
            return;
        }
    }
    if (m_wakeAgain) {
        m_timer.start(0);
        return;
    }
    report(status.refused
        ? tr("%1 rejected by Wavelog · Saved locally. Check station details and retry.").arg(status.refused)
        : tr("Up to date · No contacts waiting for this station"),
        status.refused ? Trouble::Stopped : Trouble::None);
}

void WavelogUploads::note(const QString& target, std::function<bool(ServiceQueue&)> outcome, std::function<void()> after)
{
    m_reading = true;
    inLog<bool>([target, service = id(), outcome = std::move(outcome)](LogbookStore& store) {
        ServiceQueue queue(store, service, target);
        return outcome(queue);
    }, [this, after = std::move(after), turn = m_turn](bool saved) {
        if (saved && after) { after(); }
        if (turn != m_turn) { return; }
        m_reading = false;
        if (saved) {
            m_timer.start(after ? kBetweenMs : 0);
        } else {
            lookAgain(kLogRetryMs, tr("The logbook could not be changed. Retrying in 30 s."));
        }
    });
}

void WavelogUploads::send(const QString& target, const ServiceQueue::Contact& contact)
{
    const QString adif = QString::fromUtf8(contact.adif);
    const QJsonObject body{{"key", m_sync->key()}, {"station_profile_id", QString::number(m_station)},
                           {"type", "adif"}, {"string", adif}};
    QNetworkRequest request = requestFor(api("qso"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    m_sending = true;
    m_http.send(request, "POST", QJsonDocument(body).toJson(QJsonDocument::Compact), this,
                [this, target, contact](const ServiceReply& reply) {
        m_sending = false;
        m_missing.clear();
        const auto body = QJsonDocument::fromJson(reply.body).object();
        const QDateTime now = m_now();
        if (accepted(reply.status, body)) {
            note(target, [contact, now](ServiceQueue& queue) { return queue.sent(contact, now); }, [this, contact] {
                const auto contacts = AdifLog::parse(contact.adif);
                if (!contacts.isEmpty()) { emit confirmed(contact.id, contacts.first().call); }
            });
            return;
        }
        // A bad ADIF record must not keep later contacts from reaching the
        // same station. Retry now visits all retained records again.
        if (reply.status == 400 && body.value("status").toString() == "abort") {
            note(target, [contact, reason = reasonIn(body, m_sync->key())](ServiceQueue& queue) {
                return queue.refused(contact, reason);
            }, [] {});
            return;
        }
        ServiceProblem problem = ServiceProblem::BadAnswer;
        if (reply.failure == ServiceReply::Failure::NoAnswer || reply.status == 408 || reply.status == 429
            || reply.status >= 500) {
            problem = ServiceProblem::NoAnswer;
        } else if (reply.status == 401 || reply.status == 403) {
            // The same number says that the station belongs to somebody else,
            // where the key itself is good.
            const bool station = body.value("reason").toString().contains("station", Qt::CaseInsensitive);
            problem = station ? ServiceProblem::KeyLacksPermission : ServiceProblem::KeyRefused;
            if (!station) { m_sync->refuseKey(); }
            if (station) { m_missing = tr("use this station location"); }
        }
        note(target, [contact, problem, now, after = reply.retryAfterSec](ServiceQueue& queue) {
            return queue.failed(contact, problem, now, after);
        });
    });
    report(tr("%1 waiting · Uploading…").arg(m_waiting));
}

void WavelogUploads::request(const QJsonObject& request, std::function<void(QJsonObject)> answer)
{
    const QString what = request.value("do").toString();
    if (what == "state") {
        tellState(std::move(answer));
    } else if (what == "test" || what == "signIn") {
        tryKey(request, what == "signIn", std::move(answer));
    } else if (what == "retry") {
        if (!m_enabled) {
            answer(refusal(tr("Uploads to Wavelog are off.")));
        } else if (m_sync->keyIsRefused()) {
            answer(refusal(words(ServiceProblem::KeyRefused)));
        } else {
            // While it is sending there is nothing to wait for.
            retry();
            answer({{"ok", true}});
        }
    } else if (what == "set") {
        answer(changeSettings(request) ? QJsonObject{{"ok", true}}
                                       : refusal(tr("The Core could not change this. Nothing was changed.")));
    } else if (what == "signOut") {
        if (!m_signIns || !m_signIns->forget(id())) {
            answer(refusal(tr("The Core could not remove the sign-in.")));
            return;
        }
        m_sync->configure({}, m_sync->name(), {}, false);
        reset();
        answer({{"ok", true}});
    } else {
        answer(refusal(tr("Wavelog does not know that request.")));
    }
}

bool WavelogUploads::changeSettings(const QJsonObject& request)
{
    const QJsonValue enabled = request.value("enabled");
    const QJsonValue station = request.value("station");
    const int next = station.isUndefined() ? m_station : station.toInt();
    if ((!enabled.isUndefined() && !enabled.isBool()) || (enabled.isUndefined() && station.isUndefined()) || next <= 0
        || m_sync->key().isEmpty() || !m_signIns) { return false; }
    std::optional<SignIn> kept = m_signIns->read(id());
    if (!kept || kept->secret != m_sync->key()) { return false; }
    const bool on = enabled.toBool(m_enabled);
    const QString label = m_stations.value(next);
    kept->options.insert("server", m_sync->server());
    kept->options.insert("station", next);
    kept->options.insert("label", label);
    kept->options.insert("enabled", on);
    if (!m_signIns->write(id(), *kept)) { return false; }
    m_stations.insert(next, label);
    select(next, on);
    return true;
}

void WavelogUploads::tryKey(const QJsonObject& request, bool keep, std::function<void(QJsonObject)> answer)
{
    const bool inUse = !keep && !request.contains("server") && !request.contains("key");
    const QString server = inUse ? m_sync->server() : request.value("server").toString().trimmed();
    const QString key = inUse ? m_sync->key() : request.value("key").toString().trimmed();
    const int station = request.value("station").toInt();
    const bool on = request.value("enabled").toBool(true);
    if (key.isEmpty()) {
        answer(refusal(tr("Enter the address and the key of your Wavelog.")));
        return;
    }
    if (WavelogSync::endpointOf(server).isEmpty()) {
        answer(refusal(tr("The address has to start with https:// and hold no name, password or question mark.")));
        return;
    }
    if (keep && station <= 0) {
        answer(refusal(tr("Choose a Wavelog station location.")));
        return;
    }
    if (keep && (!m_signIns || !m_signIns->canWrite())) {
        answer(refusal(tr("This Core has no safe place to keep a sign-in.")));
        return;
    }
    if (inUse && m_sync->keyIsRefused()) {
        answer(refusal(words(ServiceProblem::KeyRefused)));
        return;
    }
    if (busy()) {
        answer(refusal(tr("Contacts are being sent to Wavelog. Try again in a moment.")));
        return;
    }
    m_timer.stop();
    m_givenUp = [answer] { answer(refusal(tr("The Wavelog settings changed meanwhile. Try again."))); };
    askStations(server, key, [this, server, key, station, on, inUse, keep, answer](ServiceProblem problem,
                                                                                   const Stations& found) {
        m_givenUp = {};
        // What waited for this goes on, unless there is a new sign-in below.
        const auto goOn = qScopeGuard([this] { wake(); });
        if (problem != ServiceProblem::None) {
            if (inUse && problem == ServiceProblem::KeyRefused) { m_sync->refuseKey(); }
            answer(refusal(problemText(id(), problem, m_waiting)));
            return;
        }
        QJsonArray stations;
        for (auto it = found.cbegin(); it != found.cend(); ++it) {
            stations.append(QJsonObject{{"id", it.key()}, {"name", it.value()}});
        }
        if (keep) {
            if (!found.contains(station)) {
                answer(refusal(tr("That station location is not in this Wavelog. Choose another one.")));
                return;
            }
            const SignIn next{{}, key, {{"server", server}, {"station", station}, {"label", found.value(station)},
                                        {"enabled", on}}};
            if (!m_signIns->write(id(), next)) {
                answer(refusal(tr("The Core could not keep this sign-in. The one from before is still in use.")));
                return;
            }
            m_sync->configure(server, m_sync->name(), key, m_sync->enabled());
            signInReplaced();
            m_stations = found;
            select(station, on);
        }
        answer({{"ok", true}, {"stations", stations}});
    });
}

void WavelogUploads::tellState(std::function<void(QJsonObject)> answer)
{
    // Only the name of the computer: the rest of an address can be private.
    const QJsonObject known{{"ok", true}, {"service", id()}, {"signedIn", !m_sync->key().isEmpty()},
                            {"address", QUrl(m_sync->server()).host()}, {"station", m_station},
                            {"enabled", m_enabled}, {"canSignIn", m_signIns && m_signIns->canWrite()}};
    struct Read {
        std::optional<ServiceQueue::Look> look;
        std::optional<QVector<ServiceQueue::Refusal>> refusals;
    };
    const auto tell = [this, known, answer](const Read& read) {
        QJsonObject out = known;
        const ServiceQueue::Status status = read.look ? read.look->status : ServiceQueue::Status{};
        QJsonArray refused;
        for (const ServiceQueue::Refusal& one : read.refusals.value_or(QVector<ServiceQueue::Refusal>())) {
            refused.append(QJsonObject{{"uid", one.uid.toString(QUuid::WithoutBraces)}, {"call", one.call},
                                       {"attempts", one.attempts}, {"reason", one.reason}});
        }
        const auto time = [](const QDateTime& at) { return at.isValid() ? at.toUTC().toString(Qt::ISODate) : QString(); };
        out.insert("state", state(status.waiting));
        out.insert("problem", problem());
        out.insert("waiting", status.waiting);
        out.insert("refused", refused);
        out.insert("lastOk", time(status.lastSuccess));
        out.insert("nextTry", time(status.nextAttempt));
        answer(out);
    };
    if (!m_enabled || (!m_logbook && !m_ownFile)) {
        tell({});
        return;
    }
    inLog<Read>([target = destination(), service = id(), now = m_now()](LogbookStore& store) {
        ServiceQueue queue(store, service, target);
        Read read;
        read.look = queue.look(now);
        read.refusals = queue.refusals();
        return read;
    }, tell);
}

} // namespace NereusSDR
