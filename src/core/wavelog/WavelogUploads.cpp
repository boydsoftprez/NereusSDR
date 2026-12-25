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
//   2026-12-22 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   Hand the sending to WavelogMirror when the key is one of version 2.

#include "WavelogUploads.h"
#include "WavelogMirror.h"
#include "WavelogSync.h"
#include "WavelogV2Client.h"
#include "core/AdifLog.h"
#include "core/AppSettings.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QUrl>
#include <optional>
#include <utility>

namespace NereusSDR {
namespace {

constexpr int kBetweenMs = 500;       // From one contact to the next.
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
    if (code == 201 && status == "created" && body.value("adif_count").toInt() >= 1
        && body.value("adif_errors").toInt() == 0) {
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
    QStringList words;
    for (const QJsonValue& value : body.value("messages").toArray()) {
        const QString text = wavelogWords(value.toString());
        if (!text.isEmpty()) { words << text; }
    }
    return words.join(QStringLiteral(". ")).replace(key, QStringLiteral("(key)")).left(kLongestReason);
}

QJsonArray jsonOf(const QMap<int, QString>& stations)
{
    QJsonArray out;
    for (auto it = stations.cbegin(); it != stations.cend(); ++it) {
        out.append(QJsonObject{{"id", it.key()}, {"name", it.value()}});
    }
    return out;
}

} // namespace

WavelogUploads::WavelogUploads(WavelogSync* sync, QString path)
    : QObject(sync), m_sync(sync), m_path(std::move(path)), m_mirror(std::make_unique<WavelogMirror>(this)),
      m_now(&QDateTime::currentDateTimeUtc),
      m_status(tr("Uploads off"))
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &WavelogUploads::sendNext);
}

WavelogUploads::~WavelogUploads()
{
    m_signInWork.reset(); // What it was told to do is done.
    m_http.cancel();
    if (m_logbook) { m_logbook->removeService(m_mirror.get()); }
}

void WavelogUploads::report(const QString& status, Trouble trouble)
{
    m_status = status;
    m_trouble = trouble;
    if (trouble != Trouble::None) { m_mirror->refuseJobs(status); }
    emit changed();
}

void WavelogUploads::cancel()
{
    m_timer.stop();
    ++m_turn;
    m_reading = false;
    m_wakeAgain = false;
    m_http.cancel();
    m_mirror->cancel();
    m_sending = false;
    m_stationRefused = false;
    if (const auto givenUp = std::exchange(m_givenUp, {})) { givenUp(); }
}

void WavelogUploads::reset()
{
    cancel();
    m_mirror->refuseJobs(tr("The Wavelog settings changed meanwhile. Try again."));
    m_mirror->forgetKey();
    m_lastSuccess = {};
    m_stations.clear();
    m_station = 0;
    m_enabled = false;
    m_waiting = 0;
    m_retryAsked = false;
    report(tr("Uploads off"));
}

void WavelogUploads::setSignIns(std::unique_ptr<SignInStore> store, bool managed)
{
    m_signInWork.reset();
    m_storing = 0;
    m_signIns = std::move(store);
    if (m_signIns) { m_signInWork = std::make_unique<SignInWorker>(m_signIns); }
    m_managed = managed;
}

void WavelogUploads::readSignIn(std::function<void(const std::optional<SignIn>&)> done)
{
    if (!m_signInWork) {
        done(std::nullopt);
        return;
    }
    m_restoring = true;
    m_signInWork->read(id(), [this, done = std::move(done)](const std::optional<SignIn>& found) {
        done(found);
        m_restoring = false;
        for (const auto& then : std::exchange(m_afterRestore, {})) { then(); }
    });
}

void WavelogUploads::writeSignIn(const SignIn& signIn, std::function<void(bool)> done)
{
    if (!m_signInWork) {
        done(false);
        return;
    }
    m_signInWork->write(id(), signIn, [] { return true; }, std::move(done));
}

void WavelogUploads::forgetSignIn(std::function<void(bool)> done)
{
    if (!m_signInWork) {
        done(false);
        return;
    }
    m_signInWork->forget(id(), [] { return true; }, std::move(done));
}

void WavelogUploads::signInReplaced()
{
    m_replaced = true;
    m_stationRefused = false;
    m_sync->setKeyState(WavelogSync::KeyState::NotAsked);
}

ServiceQueue::Key WavelogUploads::keyInUse() const
{
    return {api("qso").toString(QUrl::FullyEncoded), m_sync->key(), m_sync->keyIsRefused() || m_stationRefused};
}

void WavelogUploads::knowKey(std::function<void(bool)> then)
{
    using KeyState = WavelogSync::KeyState;
    if (m_sync->keyState() != KeyState::NotAsked) {
        then(true);
        return;
    }
    m_askedKey.append(std::move(then));
    if (m_askedKey.size() > 1) { return; }
    const auto tellAll = [this](bool known) {
        for (const auto& one : std::exchange(m_askedKey, {})) { one(known); }
    };
    const bool replaced = std::exchange(m_replaced, false);
    const bool asked = inLog<std::optional<bool>>([service = id(), key = keyInUse(), replaced](LogbookStore& store) {
        ServiceQueue queue(store, service, key.account, key);
        if (replaced) { queue.signInReplaced(); }
        return queue.isKeyRefused();
    }, [this, tellAll, replaced, turn = m_sync->keyTurn()](std::optional<bool> refused) {
        if (turn != m_sync->keyTurn()) {
            const auto again = std::exchange(m_askedKey, {}); // About another key by now.
            for (const auto& one : again) { knowKey(one); }
            return;
        }
        if (replaced && !refused) { m_replaced = true; }
        // A log that cannot say must not stop the live updates for good.
        m_sync->setKeyState(refused.value_or(false) ? KeyState::Refused : KeyState::Usable);
        tellAll(true);
    });
    if (!asked) {
        m_replaced = m_replaced || replaced;
        tellAll(false);
    }
}

void WavelogUploads::keyRefused()
{
    if (m_sync->keyIsRefused()) { return; }
    const ServiceQueue::Key key = keyInUse();
    m_sync->setKeyState(WavelogSync::KeyState::Refused);
    inLog<bool>([service = id(), key, now = m_now()](LogbookStore& store) {
        return ServiceQueue(store, service, key.account, key).failed({}, ServiceProblem::KeyRefused, now);
    }, [this](bool) { wake(); });
}

ServiceProblem WavelogUploads::problemIn(const ServiceReply& reply)
{
    if (reply.failure == ServiceReply::Failure::NoAnswer || reply.status == 408 || reply.status == 429
        || reply.status >= 500) {
        return ServiceProblem::NoAnswer;
    }
    const QJsonObject body = QJsonDocument::fromJson(reply.body).object();
    const QString reason = body.value("reason").toString().trimmed();
    if ((reply.status != 401 && reply.status != 403) || body.value("status").toString() != "failed" || reason.isEmpty()) {
        return ServiceProblem::BadAnswer;
    }
    // Wavelog 3.2.6, Api.php: "station id does not belong to the API key owner."
    // Every other reason with these numbers is about the key.
    static const QRegularExpression aboutStation(QStringLiteral("^station\\s+id"), QRegularExpression::CaseInsensitiveOption);
    return aboutStation.match(reason).hasMatch() ? ServiceProblem::StationRefused
                                                                : ServiceProblem::KeyRefused;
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
    m_mirror->refuseJobs(tr("The Wavelog settings changed meanwhile. Try again."));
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
    if (m_outcome) {
        m_retryAsked = true;
        m_timer.start(0);
        return;
    }
    retryNow({});
}

void WavelogUploads::retryNow(std::function<void(bool)> done)
{
    cancel();
    m_mirror->forget(); // It may be able to do more by now.
    m_reading = true;
    const bool asked = inLog<bool>([target = destination(), service = id(), key = keyInUse()](LogbookStore& store) {
        return ServiceQueue(store, service, target, key).retry();
    }, [this, done, turn = m_turn](bool saved) {
        if (turn == m_turn) {
            m_reading = false;
            if (saved) {
                m_timer.start(0);
            } else {
                lookAgain(kLogRetryMs, tr("The logbook could not be changed. Retrying in 30 s."));
            }
        }
        if (done) { done(saved); }
    });
    if (!asked && done) { done(false); }
}

void WavelogUploads::askStations(const QString& server, const QString& key,
                                 std::function<void(ServiceProblem, QString, Stations)> done)
{
    if (WavelogV2Client::isVersion2Key(key)) {
        askStations2(server, key, std::move(done));
        return;
    }
    // Wavelog v1 station_info takes its key as a path segment. Never show
    // this request URL or the network error string in a message or log.
    const QByteArray url = apiOf(WavelogSync::endpointOf(server), "station_info/").toEncoded()
        + QUrl::toPercentEncoding(key);
    m_sending = true;
    m_http.send(requestFor(QUrl::fromEncoded(url)), "GET", {}, this, [this, done = std::move(done)](const ServiceReply& reply) {
        m_sending = false;
        const QJsonDocument doc = QJsonDocument::fromJson(reply.body);
        if (reply.status != 200 || !doc.isArray()) {
            done(problemIn(reply), {}, {});
        } else {
            Stations found;
            for (const auto& value : doc.array()) {
                const auto item = value.toObject();
                const int id = item.value("station_id").toVariant().toInt();
                if (id <= 0) { continue; }
                found.insert(id, tr("%1 · %2 (#%3)").arg(WavelogFields::plainLine(item.value("station_profile_name").toString()),
                    WavelogFields::plainLine(item.value("station_callsign").toString())).arg(id));
            }
            done(ServiceProblem::None, {}, found);
        }
    });
}

void WavelogUploads::askStations2(const QString& server, const QString& key,
                                  std::function<void(ServiceProblem, QString, Stations)> done)
{
    m_sending = true;
    m_mirror->m_client.use(WavelogSync::endpointOf(server), key);
    m_mirror->m_client.stations([this, done = std::move(done)](const WavelogV2Client::Answer& answer) {
        m_sending = false;
        if (!answer.ok || !answer.data.isArray()) {
            const ServiceProblem problem = answer.problem == ServiceProblem::None ? ServiceProblem::BadAnswer : answer.problem;
            done(problem, problem == ServiceProblem::TooOld ? QStringLiteral("version 2")
                                                            : WavelogV2Client::permissionName(answer.missing), {});
            return;
        }
        Stations found;
        for (const QJsonValue& value : answer.data.toArray()) {
            // Wavelog 3.2.6, Station_resource.php.
            const QJsonObject item = value.toObject();
            const int id = item.value("id").toInt();
            if (id <= 0) { continue; }
            found.insert(id, tr("%1 · %2 (#%3)").arg(WavelogFields::plainLine(item.value("name").toString()),
                                                       WavelogFields::plainLine(item.value("callsign").toString())).arg(id));
        }
        done(ServiceProblem::None, {}, found);
    });
}

void WavelogUploads::loadStations()
{
    if (busy() || enabled()) { return; }
    if (!m_sync->validServer() || m_sync->key().isEmpty()) {
        report(tr("Enter the server URL and v1 API key first."));
        return;
    }
    const auto fail = [this](ServiceProblem problem, const QString& missing = {}) {
        tell(problem, missing, [this, turn = m_turn](const QString& text) {
            if (turn == m_turn) { report(text); }
        });
    };
    m_sending = true;
    report(tr("Loading your Wavelog locations…"));
    knowKey([this, fail, turn = m_turn](bool known) {
        if (turn != m_turn) { return; }
        m_sending = false;
        if (!known) {
            report(tr("The logbook is not open. Try again in a moment."));
            return;
        }
        if (m_sync->keyIsRefused()) {
            fail(ServiceProblem::KeyRefused);
            return;
        }
        askStations(m_sync->server(), m_sync->key(), [this, fail](ServiceProblem problem, const QString& missing, const Stations& found) {
            if (problem == ServiceProblem::KeyRefused) { keyRefused(); }
            if (problem != ServiceProblem::None) {
                fail(problem, missing);
                return;
            }
            m_stations = found;
            if (!m_stations.contains(m_station)) { m_station = 0; }
            report(m_stations.isEmpty() ? tr("This Wavelog has no locations.")
                                        : tr("Choose a Wavelog location to enable uploads."));
        });
    });
}

void WavelogUploads::setLogbook(LogbookService* logbook)
{
    if (logbook == m_logbook) { return; }
    if (m_logbook) { m_logbook->removeService(m_mirror.get()); }
    m_logbook = logbook;
    if (!logbook) { return; }
    logbook->addService(m_mirror.get());
    setLog(logbook->worker());
}

void WavelogUploads::setLog(LogbookWorker* log)
{
    if (!log) { return; }
    m_log = log;
    m_logGiven = true;
    m_ownLog.reset();
    for (const auto& one : std::exchange(m_askedKey, {})) { knowKey(one); } // The other one may not answer.
    wake();
}

LogbookWorker* WavelogUploads::openLog()
{
    if (!m_log && m_logGiven) {
        cancel(); // It was closed. Another one starts this again.
        return nullptr;
    }
    if (!m_log) {
        m_ownLog = std::make_unique<LogbookWorker>(m_path);
        m_log = m_ownLog.get();
    }
    return m_log;
}

struct WavelogUploads::Read {
    std::optional<WavelogMirror::View> view;
};

void WavelogUploads::lookAgain(int ms, const QString& status, Trouble trouble)
{
    report(status, trouble);
    m_timer.start(ms);
}

void WavelogUploads::sendNext()
{
    if (busy() || !enabled()) { return; }
    if (m_outcome) {
        writeOutcome();
        return;
    }
    if (std::exchange(m_retryAsked, false)) {
        retryNow({});
        return;
    }
    const QString target = destination();
    m_reading = true;
    m_wakeAgain = false;
    const bool replaced = std::exchange(m_replaced, false);
    inLog<Read>([target, replaced, service = id(), key = keyInUse(), now = m_now(), takes = m_mirror->takes(),
                 place = m_mirror->inUse() ? m_mirror->place() : QString()](LogbookStore& store) -> Read {
        ServiceQueue queue(store, service, target, key);
        if (replaced && !queue.signInReplaced()) { return {}; }
        return {WavelogMirror::view(queue, place, takes, now)};
    }, [this, target, replaced, turn = m_turn](const Read& read) {
        if (replaced && !read.view) { m_replaced = true; }
        if (turn != m_turn) {
            // It was asked about another station, maybe. Saying it twice is harmless.
            m_replaced = m_replaced || replaced;
            return;
        }
        m_reading = false;
        show(target, read);
    });
}

void WavelogUploads::show(const QString& target, const Read& read)
{
    if (!read.view) {
        lookAgain(kLogRetryMs, tr("Could not read the upload queue. Retrying in 30 s."));
        return;
    }
    const ServiceQueue::Look& look = read.view->look;
    const ServiceQueue::Status& status = look.status;
    m_waiting = status.waiting;
    m_lastSuccess = status.lastSuccess;
    if (m_replaced) {
        m_timer.start(0); // Entered while this look was made.
        return;
    }
    if (isSignInRefused(status.problem)) {
        m_sync->setKeyState(WavelogSync::KeyState::Refused);
        report(words(status.problem), Trouble::Stopped);
        return;
    }
    if (m_sync->keyIsRefused()) {
        // Found out by another request, and the log does not have it.
        note({target, keyInUse(), [now = m_now()](ServiceQueue& queue) {
            return queue.failed({}, ServiceProblem::KeyRefused, now);
        }, {}, {}});
        return;
    }
    m_sync->setKeyState(WavelogSync::KeyState::Usable);
    m_stationRefused = status.problem == ServiceProblem::StationRefused;
    if (m_stationRefused) {
        report(words(status.problem), Trouble::Stopped);
        return;
    }
    if (m_mirror->inUse()) {
        m_mirror->step(target, *read.view);
        return;
    }
    if (!m_mirror->m_jobs.isEmpty()) {
        m_mirror->startOlderJob(target);
        return;
    }
    if (look.next) {
        const ServiceQueue::Contact& contact = *look.next;
        const WavelogReceive::Station& station = read.view->station;
        // As WavelogMirror::step(): the table of locations holds for every key.
        if (!station.id) {
            const QString from = station.name.isEmpty() ? tr("this location") : station.name;
            note({target, keyInUse(), [contact, from](ServiceQueue& queue) {
                return queue.refused(contact, tr("Choose in Setup where contacts from %1 go in Wavelog. "
                                                 "This one waits until then.").arg(from), true);
            }, [] {}, {}});
        } else if (*station.id < 0) {
            note({target, keyInUse(), [contact](ServiceQueue& queue) { return WavelogLinks(queue, {}).drop(contact); }, [] {}, {}});
        } else {
            send(target, contact, *station.id > 0 ? *station.id : m_station);
        }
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
    if (status.waiting > status.refused) {
        // Left by a key of version 2 that was in use before.
        report(tr("This key can only add contacts. Corrections and deletions wait for a newer key."), Trouble::Stopped);
        return;
    }
    nothingToSend(status);
}

void WavelogUploads::nothingToSend(const ServiceQueue::Status& status)
{
    report(status.refused
        ? tr("%1 rejected by Wavelog · Saved locally. Sync and history in the logbook says why.").arg(status.refused)
        : tr("Up to date · No contacts waiting"),
        status.refused ? Trouble::Stopped : Trouble::None);
}

void WavelogUploads::note(Outcome outcome)
{
    m_outcome = std::move(outcome);
    ++m_outcomes;
    writeOutcome();
}

void WavelogUploads::writeOutcome()
{
    m_reading = true;
    inLog<bool>([outcome = *m_outcome, service = id()](LogbookStore& store) {
        ServiceQueue queue(store, service, outcome.target, outcome.key);
        return outcome.write(queue);
    }, [this, turn = m_turn, number = m_outcomes](bool saved) {
        const bool last = m_outcome && number == m_outcomes;
        const std::function<void()> after = last ? m_outcome->after : nullptr;
        const QString taken = last ? m_outcome->taken : QString();
        if (saved && last) {
            m_outcome.reset();
            if (after) { after(); }
        }
        if (turn != m_turn) { return; }
        m_reading = false;
        if (saved) {
            m_timer.start(after ? kBetweenMs : 0);
        } else {
            lookAgain(kLogRetryMs, taken.isEmpty()
                ? tr("The logbook could not note what Wavelog answered. Nothing more is sent until it can.")
                : tr("Wavelog has the contact with %1, but the logbook could not note that. "
                     "Nothing more is sent until it can.").arg(taken), Trouble::Stopped);
        }
    });
}

void WavelogUploads::send(const QString& target, const ServiceQueue::Contact& contact, int station)
{
    const QString adif = QString::fromUtf8(WavelogFields::fitted(contact.adif));
    const QJsonObject body{{"key", m_sync->key()}, {"station_profile_id", QString::number(station)},
                           {"type", "adif"}, {"string", adif}};
    QNetworkRequest request = requestFor(api("qso"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    m_sending = true;
    m_http.send(request, "POST", QJsonDocument(body).toJson(QJsonDocument::Compact), this,
                [this, target, contact, station, key = keyInUse()](const ServiceReply& reply) {
        m_sending = false;
        const auto body = QJsonDocument::fromJson(reply.body).object();
        const QDateTime now = m_now();
        if (accepted(reply.status, body)) {
            const auto contacts = AdifLog::parse(contact.adif);
            const QString call = contacts.isEmpty() ? tr("an unknown callsign") : contacts.first().call;
            note({target, key, [contact, now](ServiceQueue& queue) { return queue.sent(contact, now); },
                  [this, contact, call] { emit confirmed(contact.id, call); }, call});
            return;
        }
        // A bad ADIF record must not keep later contacts from reaching the
        // same station. Retry now visits all retained records again.
        const bool foundNone = reply.status == 201 && body.value("status").toString() == "created"
            && body.value("adif_count").isDouble() && body.value("adif_count").toInt() == 0;
        if (foundNone || (reply.status == 400 && body.value("status").toString() == "abort")) {
            const QString reason = foundNone ? tr("Wavelog found no contact in what was sent.")
                                             : reasonIn(body, m_sync->key());
            note({target, key, [contact, reason](ServiceQueue& queue) { return queue.refused(contact, reason); },
                  [] {}, {}});
            return;
        }
        const ServiceProblem problem = problemIn(reply);
        if (problem == ServiceProblem::KeyRefused) { m_sync->setKeyState(WavelogSync::KeyState::Refused); }
        if (problem == ServiceProblem::StationRefused && station != m_station) {
            const QString reason = tr("The Wavelog key may not use the Wavelog location that this contact goes to. "
                                      "Enter a key of the account that owns it in Setup.");
            note({target, key, [contact, reason](ServiceQueue& queue) { return queue.refused(contact, reason, true); }, [] {}, {}});
            return;
        }
        note({target, key, [contact, problem, now, after = reply.retryAfterSec](ServiceQueue& queue) {
            return queue.failed(contact, problem, now, after);
        }, {}, {}});
    });
    report(tr("%1 waiting · Uploading…").arg(m_waiting));
}

void WavelogUploads::countElsewhere(const QString& target, std::function<void(std::optional<int>)> then)
{
    const bool asked = inLog<std::optional<int>>([service = id(), target](LogbookStore& store) {
        return ServiceQueue(store, service, target).waitingElsewhere();
    }, then);
    if (!asked) { then(std::nullopt); }
}

void WavelogUploads::tell(ServiceProblem problem, const QString& missing, std::function<void(QString)> then)
{
    countElsewhere({}, [service = id(), problem, missing, then = std::move(then)](std::optional<int> waiting) {
        then(problemText(service, problem, waiting.value_or(-1), missing));
    });
}

void WavelogUploads::request(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    if (m_restoring) {
        m_afterRestore.append([this, request, device, answer = std::move(answer)] { this->request(request, device, answer); });
        return;
    }
    const QString what = request.value("do").toString();
    if (what == "state") {
        tellState(std::move(answer));
    } else if (what == "test" || what == "signIn") {
        tryKey(request, what == "signIn", device, std::move(answer));
    } else if (what == "retry") {
        if (!m_enabled) {
            answer(refusal(tr("Uploads to Wavelog are off.")));
        } else if (m_sync->keyIsRefused()) {
            answer(refusal(words(ServiceProblem::KeyRefused)));
        } else if (busy() || m_outcome) {
            m_retryAsked = true;
            answer({{"ok", true}, {"note", tr("Something is being done now. Everything is tried again after that.")}});
        } else {
            retryNow([answer](bool saved) {
                answer(saved ? QJsonObject{{"ok", true}} : refusal(tr("The logbook could not be changed. Try again in a moment.")));
            });
        }
    } else if (what == "set") {
        changeSettings(request, device, std::move(answer));
    } else if (what == "signOut") {
        signOut(device, std::move(answer));
    } else {
        answer(refusal(tr("Wavelog does not know that request.")));
    }
}

void WavelogUploads::signOut(const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    if (!m_signInWork) {
        answer(refusal(tr("The Core could not remove the sign-in.")));
        return;
    }
    // One that is being tried must not be kept after this.
    if (m_givenUp) { cancel(); }
    ++m_storing;
    m_signInWork->forget(id(), [device] { return !device.isRemoved(); }, [this, answer](bool ok) {
        --m_storing;
        if (!ok) {
            wake();
            answer(refusal(tr("The Core could not remove the sign-in.")));
            return;
        }
        if (!m_managed) {
            // Another key later must not start either by itself.
            AppSettings::instance().remove("Wavelog/Enabled");
            AppSettings::instance().remove("Wavelog/Uploads");
        }
        m_sync->configure({}, m_sync->name(), {}, false);
        reset();
        answer({{"ok", true}});
    });
}

void WavelogUploads::changeSettings(const QJsonObject& request, const LogDevice& device,
                                    std::function<void(QJsonObject)> answer)
{
    const QJsonObject no = refusal(tr("The Core could not change this. Nothing was changed."));
    const QJsonValue enabled = request.value("enabled");
    const QJsonValue station = request.value("station");
    const int next = station.isUndefined() ? m_station : station.toInt();
    if ((!enabled.isUndefined() && !enabled.isBool()) || (enabled.isUndefined() && station.isUndefined()) || next <= 0
        || m_sync->key().isEmpty() || !m_signInWork) {
        answer(no);
        return;
    }
    const bool on = enabled.toBool(m_enabled);
    const QString label = m_stations.value(next);
    ++m_storing;
    m_signInWork->change(id(), [this, device, next, on, label](const std::optional<SignIn>& kept) -> std::optional<SignIn> {
        if (device.isRemoved() || !kept || kept->secret != m_sync->key()) { return std::nullopt; }
        SignIn changed = *kept;
        changed.options.insert("server", m_sync->server());
        changed.options.insert("station", next);
        changed.options.insert("label", label);
        changed.options.insert("enabled", on);
        return changed;
    }, [this, no, next, on, label, answer, turn = m_sync->keyTurn()](bool ok) {
        --m_storing;
        if (ok && turn == m_sync->keyTurn()) {
            m_stations.insert(next, label);
            select(next, on);
        } else {
            wake();
        }
        answer(ok ? QJsonObject{{"ok", true}} : no);
    });
}

struct WavelogUploads::Trial {
    QString server;
    QString key;
    int station{0};
    bool on{true};
    bool weaker{false}; // The operator wants it although it can do less.
    bool inUse{false}; // It is the sign-in in use.
    bool keep{false};
    LogDevice device;
    std::function<void(QJsonObject)> answer;
};

void WavelogUploads::tryKey(const QJsonObject& request, bool keep, const LogDevice& device,
                            std::function<void(QJsonObject)> answer)
{
    Trial trial;
    trial.keep = keep;
    trial.inUse = !keep && !request.contains("server") && !request.contains("key");
    trial.server = trial.inUse ? m_sync->server() : request.value("server").toString().trimmed();
    trial.key = trial.inUse ? m_sync->key() : request.value("key").toString().trimmed();
    trial.station = request.value("station").toInt();
    trial.on = request.value("enabled").toBool(true);
    trial.weaker = request.value("weaker").toBool();
    trial.device = device;
    trial.answer = answer;
    if (trial.key.isEmpty()) {
        answer(refusal(tr("Enter the address and the key of your Wavelog.")));
        return;
    }
    if (WavelogSync::endpointOf(trial.server).isEmpty()) {
        answer(refusal(tr("The address has to start with https:// and hold no name, password or question mark.")));
        return;
    }
    if (keep && trial.station <= 0) {
        answer(refusal(tr("Choose a Wavelog location.")));
        return;
    }
    if (keep && (!m_signIns || !m_signIns->canWrite())) {
        answer(refusal(tr("This Core has no safe place to keep a sign-in.")));
        return;
    }
    if (busy()) {
        QJsonObject later = refusal(tr("Something else is being done with Wavelog. Try again in a moment."));
        later.insert("busy", true);
        answer(later);
        return;
    }
    m_timer.stop();
    m_sending = true;
    m_givenUp = [answer] { answer(refusal(tr("The Wavelog settings changed meanwhile. Try again."))); };
    if (!trial.inUse) {
        tryNow(trial);
        return;
    }
    knowKey([this, trial, turn = m_turn](bool known) {
        if (turn != m_turn) { return; } // It was answered.
        if (known && !m_sync->keyIsRefused()) {
            tryNow(trial);
            return;
        }
        m_sending = false;
        m_givenUp = {};
        wake();
        if (!known) {
            trial.answer(refusal(tr("The logbook is not open. Try again in a moment.")));
        } else {
            tell(ServiceProblem::KeyRefused, {}, [trial](const QString& text) { trial.answer(refusal(text)); });
        }
    });
}

void WavelogUploads::tryNow(const Trial& trial)
{
    askStations(trial.server, trial.key, [this, trial](ServiceProblem problem, const QString& missing, const Stations& found) {
        const bool answered = problem == ServiceProblem::None || problem == ServiceProblem::KeyLacksPermission;
        if (!answered || !WavelogV2Client::isVersion2Key(trial.key)) {
            answerTrial(trial, problem, missing, found, std::nullopt);
            return;
        }
        // What the key may do. When that cannot be read, the rest still counts.
        m_sending = true;
        m_mirror->m_client.token([this, trial, problem, missing, found](const WavelogV2Client::Answer& answer) {
            m_sending = false;
            const QJsonValue scopes = answer.data.toObject().value("scopes");
            answerTrial(trial, problem, missing, found, answer.ok && scopes.isArray() ? std::optional(scopes.toArray()) : std::nullopt);
        });
    });
}

void WavelogUploads::answerTrial(const Trial& trial, ServiceProblem problem, const QString& missing, const Stations& found,
                                 const std::optional<QJsonArray>& permissions)
{
    m_givenUp = {};
    QJsonObject more;
    if (permissions) { more.insert("permissions", *permissions); }
    if (problem != ServiceProblem::None) {
        if (problem == ServiceProblem::KeyRefused && trial.key == m_sync->key() && trial.server == m_sync->server()) {
            keyRefused();
        }
        wake();
        tell(problem, missing, [trial, more](const QString& text) {
            QJsonObject out = more;
            out.insert("ok", false);
            out.insert("reason", text);
            trial.answer(out);
        });
        return;
    }
    if (trial.keep) {
        compareKeys(trial, found, more, permissions);
        return;
    }
    wake();
    more.insert("ok", true);
    more.insert("stations", jsonOf(found));
    trial.answer(more);
}

void WavelogUploads::compareKeys(const Trial& trial, const Stations& found, const QJsonObject& more,
                                 const std::optional<QJsonArray>& permissions)
{
    const auto abilitiesOf = [](const QString& key, const QStringList& scopes) {
        // One of version 1 adds contacts, and tells the radio's frequency.
        return WavelogV2Client::isVersion2Key(key) ? scopes
            : QStringList{QString::fromLatin1(WavelogV2Client::kWriteContacts), QString::fromLatin1(WavelogV2Client::kReadStations),
                          QString::fromLatin1(WavelogV2Client::kWriteRadio)};
    };
    const QString before = m_sync->key();
    QStringList scopes;
    for (const QJsonValue& scope : permissions.value_or(QJsonArray())) { scopes.append(scope.toString()); }
    QStringList lacks = WavelogV2Client::neededPermissions();
    lacks.removeIf([can = abilitiesOf(trial.key, scopes)](const QString& scope) { return can.contains(scope); });
    if (before.isEmpty() || before == trial.key || trial.weaker || m_sync->keyIsRefused() || lacks.isEmpty()) {
        keepSignIn(trial, found, more);
        return;
    }
    if (WavelogV2Client::isVersion2Key(trial.key) && !permissions) {
        wake();
        trial.answer(refusal(tr("Wavelog did not say what this key may do. Try again in a moment. The one from before is still in use.")));
        return;
    }
    const auto compare = [this, trial, found, more, lacks, abilitiesOf, before](const QStringList& had) {
        QStringList names;
        const QStringList could = abilitiesOf(before, had);
        for (const QString& scope : lacks) {
            if (could.contains(scope)) { names.append(WavelogV2Client::permissionName(scope)); }
        }
        if (names.isEmpty()) {
            keepSignIn(trial, found, more);
            return;
        }
        wake();
        QJsonObject out = more;
        out.insert("ok", false);
        out.insert("weaker", true);
        out.insert("missing", QJsonArray::fromStringList(names));
        out.insert("reason", tr("This key can do less than the one in use. It lacks: %1. The one from before is still in use.")
                                 .arg(names.join(QStringLiteral(", "))));
        trial.answer(out);
    };
    if (!WavelogV2Client::isVersion2Key(before) || !m_mirror->m_place.isEmpty()) {
        compare(m_mirror->m_scopes);
        return;
    }
    // Nobody has asked about the one in use yet.
    m_givenUp = [answer = trial.answer] { answer(refusal(tr("The Wavelog settings changed meanwhile. Try again."))); };
    m_mirror->ready();
    m_mirror->m_client.token([this, trial, found, more, compare](const WavelogV2Client::Answer& answer) {
        m_sending = false;
        m_givenUp = {};
        if (answer.problem == ServiceProblem::KeyRefused) { // It is of no use any more.
            keepSignIn(trial, found, more);
            return;
        }
        QStringList had;
        for (const QJsonValue& scope : answer.data.toObject().value("scopes").toArray()) { had.append(scope.toString()); }
        compare(answer.ok ? had : WavelogV2Client::neededPermissions());
    });
}

void WavelogUploads::keepSignIn(const Trial& trial, const Stations& found, const QJsonObject& more)
{
    if (!found.contains(trial.station)) {
        wake();
        trial.answer(refusal(tr("That location is not in this Wavelog. Choose another one.")));
        return;
    }
    // Another key does not turn on again what the operator turned off.
    const bool on = m_sync->key().isEmpty() || m_station <= 0 ? trial.on : m_enabled;
    const SignIn next{{}, trial.key, {{"server", trial.server}, {"station", trial.station},
                                      {"label", found.value(trial.station)}, {"enabled", on}}};
    ++m_storing;
    m_signInWork->write(id(), next, [trial] { return !trial.device.isRemoved(); }, [this, trial, found, more, on](bool ok) {
        --m_storing;
        if (!ok) {
            wake();
            trial.answer(refusal(tr("The Core could not keep this sign-in. The one from before is still in use.")));
            return;
        }
        // Before the live updates ask about the key.
        signInReplaced();
        m_sync->configure(trial.server, m_sync->name(), trial.key, m_sync->wanted());
        m_stations = found;
        select(trial.station, on);
        const QString target = apiOf(WavelogSync::endpointOf(trial.server), "qso").toString(QUrl::FullyEncoded)
            + "#" + QString::number(trial.station);
        countElsewhere(target, [trial, found, more, on](std::optional<int> waiting) {
            QJsonObject out = more;
            out.insert("ok", true);
            out.insert("enabled", on);
            out.insert("stations", jsonOf(found));
            if (waiting) { out.insert("waitingElsewhere", *waiting); }
            const QString note = !waiting
                ? tr("The logbook cannot say how many contacts still wait for another address or location.")
                : *waiting == 1 ? tr("1 contact still waits for another address or location.")
                : *waiting > 1  ? tr("%1 contacts still wait for another address or location.").arg(*waiting)
                                : QString();
            if (!note.isEmpty()) { out.insert("note", note); }
            trial.answer(out);
        });
    });
}

void WavelogUploads::tellState(std::function<void(QJsonObject)> answer)
{
    // Only the name of the computer: the rest of an address can be private.
    const QJsonObject known{{"ok", true}, {"service", id()}, {"signedIn", !m_sync->key().isEmpty()},
                            {"address", QUrl(m_sync->server()).host()}, {"station", m_station},
                            {"enabled", m_enabled}, {"canSignIn", m_signIns && m_signIns->canWrite()}};
    struct Found {
        std::optional<ServiceQueue::Look> look;
        std::optional<QVector<ServiceQueue::Refusal>> refusals;
        std::optional<int> elsewhere;
        QJsonObject known; // As WavelogLinks::state().
    };
    const auto tell = [this, known, answer](const Found& read) {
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
        if (const QString note = m_mirror->version1Note(); !note.isEmpty()) { out.insert("note", note); }
        out.insert("waiting", status.waiting);
        out.insert("refused", refused);
        if (read.elsewhere) { out.insert("waitingElsewhere", *read.elsewhere); }
        if (m_mirror->inUse()) { out.insert("check", m_mirror->checkState(read.known)); }
        out.insert("lastOk", time(status.lastSuccess));
        out.insert("nextTry", time(status.nextAttempt));
        answer(out);
    };
    const bool asked = inLog<Found>([target = destination(), service = id(), key = keyInUse(), now = m_now(),
                                    place = m_mirror->inUse() ? m_mirror->place() : QString()](LogbookStore& store) {
        ServiceQueue queue(store, service, target, key);
        Found read;
        read.elsewhere = queue.waitingElsewhere();
        if (target.isEmpty()) { return read; }
        read.look = queue.look(now);
        read.refusals = queue.refusals();
        if (!place.isEmpty()) { read.known = WavelogLinks(queue, place).state().value_or(QJsonObject()); }
        return read;
    }, tell);
    if (!asked) { tell({}); }
}

} // namespace NereusSDR
