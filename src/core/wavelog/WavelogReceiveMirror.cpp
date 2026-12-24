// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Wavelog service of the station log.
// What WavelogMirror does to learn what Wavelog has: when it looks, the first
// look at both logs, and the operator's answers.
#include "WavelogMirror.h"
#include "WavelogSync.h"
#include "WavelogUploads.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogbookBackups.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"

#include <QTimeZone>

#include <algorithm>
#include <atomic>
#include <memory>
#include <utility>

namespace NereusSDR {
namespace {

constexpr int kFailedLookSec = 60; // At least, so that sending goes on in between.
constexpr qsizetype kBatch = 64;

QJsonObject refusal(const QString& reason) { return {{QStringLiteral("ok"), false}, {QStringLiteral("reason"), reason}}; }

constexpr qsizetype kNamed = 20;

// Contacts that the log would not take are named, not passed over.
QJsonObject withNotTaken(QJsonObject answer, const QVector<WavelogNotTaken>& notTaken)
{
    if (notTaken.isEmpty()) { return answer; }
    QJsonArray list;
    for (const WavelogNotTaken& one : notTaken.mid(0, kNamed)) {
        list.append(QJsonObject{{"call", one.call}, {"at", one.at}, {"reason", one.reason}});
    }
    answer.insert(QStringLiteral("notTaken"), list);
    answer.insert(QStringLiteral("notTakenCount"), notTaken.size());
    const WavelogNotTaken& first = notTaken.first();
    answer.insert(QStringLiteral("note"), notTaken.size() == 1
        ? WavelogMirror::tr("The contact with %1 in Wavelog was not taken in. %2").arg(first.call, first.reason)
        : WavelogMirror::tr("%1 contacts in Wavelog were not taken in. The first is with %2. %3")
              .arg(notTaken.size()).arg(first.call, first.reason));
    return answer;
}

QDateTime timeOf(const QJsonObject& known, const char* name)
{
    const qint64 at = known.value(QLatin1StringView(name)).toInteger();
    return at > 0 ? QDateTime::fromSecsSinceEpoch(at, QTimeZone::utc()) : QDateTime();
}

} // namespace

void WavelogMirror::checkTime()
{
    const QDateTime now = m_uploads.m_now();
    // A clock that was set back must not stop it for long.
    if (inUse() && m_nextLook.isValid() && (now >= m_nextLook || now.secsTo(m_nextLook) > kReadSec)) { m_uploads.wake(); }
}

bool WavelogMirror::lookIfDue(const QString& target, const View& view)
{
    if (!view.compared || !can(WavelogV2Client::kReadContacts) || !m_uploads.m_logbook) { return false; }
    const QDateTime now = m_uploads.m_now();
    const auto isOver = [&now](const QDateTime& last, int sec) {
        return !last.isValid() || last > now || last.secsTo(now) >= sec;
    };
    const QDateTime read = timeOf(view.known, "readAt");
    const QDateTime looked = timeOf(view.known, "lookedAt");
    const bool isWhole = m_readNow || isOver(read, kReadSec);
    if (m_lookAgainAt.isValid() && m_lookAgainAt > now && now.secsTo(m_lookAgainAt) <= kReadSec) {
        m_nextLook = m_lookAgainAt;
        return false;
    }
    // Only a whole reading can show that a Wavelog which was filled again is as
    // it was.
    const bool isRefilled = view.known.value(QStringLiteral("refilled")).toBool();
    if (!isWhole && (isRefilled || !isOver(looked, kLookSec))) {
        m_nextLook = isRefilled ? read.addSecs(kReadSec) : std::min(read.addSecs(kReadSec), looked.addSecs(kLookSec));
        return false;
    }
    const auto run = std::make_shared<WavelogRun>();
    run->whole = isWhole;
    const qint64 since = isWhole ? 0 : view.known.value(QStringLiteral("seen")).toInteger();
    readAll(target, std::make_shared<WavelogReading>(since), since, [this, target, run](const QMap<qint64, QJsonObject>& contacts) {
        run->contacts = contacts;
        takeIn(target, run);
    });
    return true;
}

QJsonObject WavelogMirror::checkState(const QJsonObject& known) const
{
    const auto text = [&known](const char* name) {
        const QDateTime at = timeOf(known, name);
        return at.isValid() ? at.toString(Qt::ISODate) : QString();
    };
    return {{QStringLiteral("compared"), known.value(QStringLiteral("compared")).toBool()},
            {QStringLiteral("lastLook"), text("lookedAt")},
            {QStringLiteral("lastReading"), text("readAt")},
            {QStringLiteral("unsure"), known.value(QStringLiteral("left")).toInt()},
            {QStringLiteral("problem"), m_lookProblem}};
}

// ---- What is asked for

void WavelogMirror::refuseJobs(const QString& reason)
{
    for (const Job& job : std::exchange(m_jobs, {})) { job.answer(refusal(reason)); }
}

void WavelogMirror::answerJob(const QJsonObject& answer)
{
    m_uploads.m_givenUp = {};
    if (const std::optional<Job> job = std::exchange(m_job, std::nullopt)) { job->answer(answer); }
}

void WavelogMirror::endJob(const QJsonObject& answer)
{
    m_uploads.m_sending = false;
    answerJob(answer);
    m_uploads.m_timer.start(0);
}

// With `headSeq`, which tells a device that the log is different now.
void WavelogMirror::endJobWithHead(const QString& target, QJsonObject answer)
{
    Q_UNUSED(target)
    m_uploads.m_sending = false;
    m_uploads.m_reading = true;
    m_uploads.inLog<qint64>([](LogbookStore& store) { return store.headSeq(); },
                            [this, answer, turn = m_uploads.m_turn](qint64 head) mutable {
        if (turn != m_uploads.m_turn) { return; }
        m_uploads.m_reading = false;
        answer.insert(QStringLiteral("headSeq"), head);
        endJob(answer);
    });
}

// Wavelog did not do what a job or a look needed.
void WavelogMirror::failJob(const QString& target, const Answer& answer)
{
    Answer why = answer;
    if (why.problem == ServiceProblem::None) { why.problem = ServiceProblem::BadAnswer; }
    m_uploads.m_sending = false;
    answerJob(refusal(m_uploads.words(why.problem, why.missing.isEmpty() ? QString() : WavelogV2Client::permissionName(why.missing))));
    if (!why.missing.isEmpty()) {
        m_scopes.removeAll(why.missing);
        m_uploads.m_timer.start(0);
        return;
    }
    fail(target, {}, why, false);
}

// Without an answer, Wavelog's pages did not make up one whole log. Either way
// nothing that was read is used.
void WavelogMirror::failLook(const QString& target, const std::optional<Answer>& answer)
{
    lookLater();
    if (answer) {
        m_lookProblem = m_uploads.words(answer->problem == ServiceProblem::None ? ServiceProblem::BadAnswer : answer->problem,
                                        answer->missing.isEmpty() ? QString() : WavelogV2Client::permissionName(answer->missing));
        failJob(target, *answer);
        return;
    }
    m_lookProblem = tr("Wavelog did not give its whole log, or it changed while it was read. Nothing was changed because "
                       "of it. It is read again in a moment.");
    endJob(refusal(m_lookProblem));
}

void WavelogMirror::lookLater()
{
    ++m_failedLooks;
    m_lookAgainAt = m_uploads.m_now().addSecs(std::max(kFailedLookSec, ServiceQueue::waitSec(m_failedLooks)));
}

void WavelogMirror::logFailed()
{
    m_uploads.m_sending = false;
    const QString words = tr("The logbook could not be changed. Retrying in 30 s.");
    answerJob(refusal(tr("The logbook could not be changed. Try again in a moment.")));
    m_uploads.lookAgain(WavelogUploads::kLogRetryMs, words);
}

void WavelogMirror::startOlderJob(const QString& target)
{
    m_job = m_jobs.takeFirst();
    m_uploads.m_givenUp = [this] { answerJob(refusal(tr("The Wavelog settings changed meanwhile. Try again."))); };
    if (m_job->device.isRemoved()) {
        endJob(refusal(tr("This device is no longer paired with the Core.")));
        return;
    }
    const auto known = [this, target](ServiceProblem problem, const QString&, const QMap<int, QString>& found) {
        // Without Wavelog's list, what is known from before does.
        const bool listed = problem == ServiceProblem::None;
        QMap<int, QString> names = listed ? found : m_uploads.m_stations;
        const QList<int> ids = names.keys();
        const bool maps = m_job->request.value(QStringLiteral("do")).toString() == u"mapLocations";
        const QJsonObject map = m_job->request.value(QStringLiteral("map")).toObject();
        onLog<QJsonObject>(target, setup(), [maps, map, ids, listed, station = m_uploads.m_station, device = m_job->device](WavelogReceive& receive) {
            if (!maps) { return QJsonObject{{QStringLiteral("ok"), true}, {QStringLiteral("locations"), receive.locationsForOlderKey(station)}}; }
            const QString reason = device.isRemoved() ? tr("This device is no longer paired with the Core.")
                : receive.mapLocationsForOlderKey(map, QSet<int>(ids.cbegin(), ids.cend()), listed, station);
            return reason.isEmpty() ? QJsonObject{{QStringLiteral("ok"), true}} : refusal(reason);
        }, [this, maps, listed, names](const QJsonObject& done) mutable {
            QJsonObject answer = done;
            if (!maps) {
                const auto name = [&names](int id) {
                    if (id > 0 && names.value(id).isEmpty()) { names.insert(id, tr("Wavelog location %1").arg(id)); }
                };
                name(m_uploads.m_station);
                for (const QJsonValue& one : answer.value(QStringLiteral("locations")).toArray()) { name(one[u"wavelog"].toInt()); }
                QJsonArray theirs;
                for (auto it = names.cbegin(); it != names.cend(); ++it) {
                    theirs.append(QJsonObject{{"id", it.key()}, {"name", it.value()}});
                }
                answer.insert(QStringLiteral("stations"), theirs);
                answer.insert(QStringLiteral("listed"), listed);
            }
            endJob(answer);
        });
    };
    m_uploads.askStations(m_uploads.m_sync->server(), m_uploads.m_sync->key(), known);
}

void WavelogMirror::startJob(const QString& target, const View& view)
{
    m_job = m_jobs.takeFirst();
    m_uploads.m_givenUp = [this] { answerJob(refusal(tr("The Wavelog settings changed meanwhile. Try again."))); };
    const QString what = m_job->request.value(QStringLiteral("do")).toString();
    const bool isAboutLocations = what == u"locations" || what == u"mapLocations";
    const char* const needed = isAboutLocations ? WavelogV2Client::kReadStations : WavelogV2Client::kReadContacts;
    if (m_job->device.isRemoved()) {
        endJob(refusal(tr("This device is no longer paired with the Core.")));
    } else if (!isAboutLocations && !view.compared && !can(needed)) {
        endJob(refusal(cannotCompare()));
    } else if (!can(needed)) {
        endJob(refusal(m_uploads.words(ServiceProblem::KeyLacksPermission,
                                       WavelogV2Client::permissionName(QString::fromLatin1(needed)))));
    } else if (isAboutLocations) {
        const bool maps = what == u"mapLocations";
        askStations(target, [this, target, maps](const QMap<int, QJsonObject>& stations) {
            const QJsonObject map = m_job->request.value(QStringLiteral("map")).toObject();
            const QList<int> ids = stations.keys();
            onLog<QJsonObject>(target, setup(), [maps, map, ids, device = m_job->device](WavelogReceive& receive) -> QJsonObject {
                if (!maps) { return {{QStringLiteral("ok"), true}, {QStringLiteral("locations"), receive.locations()}}; }
                const QString reason = device.isRemoved() ? tr("This device is no longer paired with the Core.")
                                                          : receive.mapLocations(map, QSet<int>(ids.cbegin(), ids.cend()));
                return reason.isEmpty() ? QJsonObject{{QStringLiteral("ok"), true}} : refusal(reason);
            }, [this, maps, stations](const QJsonObject& found) {
                QJsonObject answer = found;
                if (!maps) {
                    QJsonArray theirs;
                    for (const QJsonObject& one : stations) {
                        // Wavelog 3.2.6, Station_resource.php, format_station().
                        const auto word = [&one](const char* name) {
                            return WavelogFields::plainLine(one.value(QLatin1StringView(name)).toString());
                        };
                        theirs.append(QJsonObject{{"id", one.value(QStringLiteral("id"))}, {"name", word("name")},
                                                  {"callsign", word("callsign")}, {"grid", word("gridsquare")},
                                                  {"park", word("pota")}, {"summit", word("sota")}});
                    }
                    answer.insert(QStringLiteral("stations"), theirs);
                }
                endJob(answer);
            });
        });
    } else if (what == u"checkNow" && !view.compared) {
        endJob(refusal(m_uploads.words(ServiceProblem::LogsNotCompared)));
    } else if (what == u"checkNow") {
        const auto run = std::make_shared<WavelogRun>();
        run->whole = true;
        readAll(target, std::make_shared<WavelogReading>(), 0, [this, target, run](const QMap<qint64, QJsonObject>& contacts) {
            run->contacts = contacts;
            takeIn(target, run);
        });
    } else if (what == u"firstLook") {
        lookAtBoth(target, [this](const std::shared_ptr<WavelogLook>& look) {
            m_shown = look->signature;
            endJob(look->said);
        });
    } else if (what == u"match") {
        if (m_shown.isEmpty()) {
            endJob(refusal(tr("Look at both logs first.")));
            return;
        }
        lookAtBoth(target, [this, target](const std::shared_ptr<WavelogLook>& look) {
            if (look->signature == std::exchange(m_shown, look->signature)) {
                match(target, look);
                return;
            }
            QJsonObject answer = refusal(tr("The logs changed since you looked at them. Nothing was done. Look at them again."));
            answer.insert(QStringLiteral("look"), look->said);
            endJob(answer);
        });
    } else {
        answerQuestion(target);
    }
}

// ---- Reading Wavelog

WavelogReceive::Setup WavelogMirror::setup() const
{
    return {m_place, m_uploads.m_now(), m_uploads.m_logbook ? m_uploads.m_logbook->backups() : nullptr, QUuid::createUuid(),
            m_job ? m_job->device : LogDevice()};
}

void WavelogMirror::batches(const QString& target, const WavelogReceive::Setup& with,
                            std::function<bool(WavelogReceive&)> next, Then then)
{
    m_uploads.m_sending = false;
    m_uploads.m_reading = true;
    LogbookWorker* const log = m_uploads.openLog();
    if (!log) { return; } // Everything was given up.
    log->inBatches(this, [next = std::move(next), with, target, service = id(), key = m_uploads.keyInUse()](LogbookStore& store) {
        ServiceQueue queue(store, service, target, key);
        WavelogReceive receive(queue, with);
        return next(receive);
    }, [this, then = std::move(then), turn = m_uploads.m_turn] {
        if (turn != m_uploads.m_turn) { return; }
        m_uploads.m_reading = false;
        then();
    });
}

void WavelogMirror::readAll(const QString& target, std::shared_ptr<WavelogReading> reading, qint64 sinceId,
                            std::function<void(const QMap<qint64, QJsonObject>&)> then)
{
    ready();
    m_uploads.report(tr("Looking at Wavelog…"));
    m_client.list(sinceId, reading->nextPage(), [this, target, reading, sinceId, then](const Answer& answer) {
        if (!answer.ok) {
            failLook(target, answer);
            return;
        }
        switch (reading->take(answer.data, answer.meta)) {
        case WavelogReading::State::More: readAll(target, reading, sinceId, then); break;
        case WavelogReading::State::Complete: then(reading->contacts()); break;
        case WavelogReading::State::Broken: failLook(target, std::nullopt); break;
        }
    });
}

void WavelogMirror::askStations(const QString& target, std::function<void(const QMap<int, QJsonObject>&)> then)
{
    ready();
    m_client.stations([this, target, then = std::move(then)](const Answer& answer) {
        if (!answer.ok || !answer.data.isArray()) {
            failJob(target, answer);
            return;
        }
        QMap<int, QJsonObject> found;
        for (const QJsonValue& one : answer.data.toArray()) {
            if (const int id = one.toObject().value(QStringLiteral("id")).toInt(); id > 0) { found.insert(id, one.toObject()); }
        }
        then(found);
    });
}

void WavelogMirror::takeIn(const QString& target, const std::shared_ptr<WavelogRun>& run)
{
    m_stopWork = [run] { run->stopped = true; };
    const WavelogReceive::Setup with = setup();
    batches(target, with, [run](WavelogReceive& receive) { return receive.plan(*run); }, [this, target, run, with] {
        if (run->failed) {
            logFailed();
        } else if (!run->unknownStations.isEmpty() && can(WavelogV2Client::kReadStations)) {
            askStations(target, [this, target, run, with](const QMap<int, QJsonObject>& stations) {
                run->stations = stations;
                confirmMissing(target, run, with, 0);
            });
        } else {
            confirmMissing(target, run, with, 0);
        }
    });
}

// Pages are cut by place, so a contact can fall between two of them when one is
// added and another removed meanwhile. The total does not show that.
void WavelogMirror::confirmMissing(const QString& target, const std::shared_ptr<WavelogRun>& run,
                                   const WavelogReceive::Setup& with, qsizetype next)
{
    QVector<qint64> numbers;
    if (run->missing.size() < WavelogReceive::kManyMissing) {
        for (const WavelogRun::Missing& one : std::as_const(run->missing)) {
            if (!one.isAnother) { numbers.append(one.number); }
        }
    }
    // The old numbers of those that came back under another one.
    if (run->moved.size() < WavelogReceive::kManyMissing) { numbers += run->moved; }
    if (next >= numbers.size()) {
        finishTakingIn(target, run, with);
        return;
    }
    ready();
    m_client.one(numbers.at(next), [this, target, run, with, next](const Answer& answer) {
        if (answer.notThere) {
            confirmMissing(target, run, with, next + 1);
        } else {
            failLook(target, answer.ok ? std::nullopt : std::optional<Answer>(answer));
        }
    });
}

void WavelogMirror::finishTakingIn(const QString& target, const std::shared_ptr<WavelogRun>& run,
                                   const WavelogReceive::Setup& with)
{
    if (m_job && m_job->device.isRemoved()) {
        endJob(refusal(tr("This device is no longer paired with the Core.")));
        return;
    }
    batches(target, with, [run](WavelogReceive& receive) { return receive.apply(*run); }, [this, target, run] {
        if (run->failed) {
            logFailed();
            return;
        }
        if (!run->refused.isEmpty()) {
            lookLater();
            m_lookProblem = run->refused;
            endJob(refusal(run->refused));
            return;
        }
        m_failedLooks = 0;
        m_lookAgainAt = {};
        m_lookProblem.clear();
        m_readNow = m_readNow && !run->whole;
        if (!run->answers.isNull() && (run->manyCorrected || run->refilled)) {
            endJob(refusal(tr("Wavelog was changed meanwhile. Nothing was changed here. Look at the question again.")));
            return;
        }
        if (!run->answers.isNull()) {
            endJobWithHead(target, withNotTaken({{"ok", true}, {"added", run->added}, {"corrected", run->corrected},
                                                 {"broughtBack", run->broughtBack}, {"questions", run->questions}}, run->notTaken));
            return;
        }
        endJob(withNotTaken({{"ok", true}, {"added", run->added}, {"corrected", run->corrected}, {"broughtBack", run->broughtBack},
                             {"questions", run->questions}, {"unsure", run->unsure}}, run->notTaken));
    });
}

// ---- The first look

void WavelogMirror::lookAtBoth(const QString& target, std::function<void(std::shared_ptr<WavelogLook>)> then)
{
    readAll(target, std::make_shared<WavelogReading>(), 0, [this, target, then](const QMap<qint64, QJsonObject>& contacts) {
        const auto look = std::make_shared<WavelogLook>();
        look->contacts = contacts;
        m_stopWork = [look] { look->stopped = true; };
        batches(target, setup(), [look](WavelogReceive& receive) { return receive.look(*look); }, [this, look, then] {
            if (look->failed) {
                logFailed();
            } else {
                then(look);
            }
        });
    });
}

void WavelogMirror::match(const QString& target, const std::shared_ptr<WavelogLook>& look)
{
    look->bringIn = m_job->request.value(QStringLiteral("bringIn")).toBool();
    look->send = m_job->request.value(QStringLiteral("send")).toBool();
    if (look->bringIn && look->stations.isEmpty() && !look->unknownStations.isEmpty() && can(WavelogV2Client::kReadStations)) {
        askStations(target, [this, target, look](const QMap<int, QJsonObject>& stations) {
            look->stations = stations;
            if (stations.isEmpty()) { look->unknownStations.clear(); }
            match(target, look);
        });
        return;
    }
    // One undo takes back what this does here, and the backup is from before it.
    WavelogReceive::Setup with = setup();
    with.backups = nullptr;
    m_uploads.m_sending = false;
    m_uploads.m_reading = true;
    m_uploads.m_logbook->backups()->make(this, [this, target, look, with, turn = m_uploads.m_turn](const QString& reason) {
        if (turn != m_uploads.m_turn) { return; }
        m_uploads.m_reading = false;
        if (with.device.isRemoved()) {
            endJob(refusal(tr("This device is no longer paired with the Core.")));
            return;
        }
        if (!reason.isEmpty()) {
            endJob(refusal(tr("No backup could be made, so nothing was matched. %1").arg(reason)));
            return;
        }
        batches(target, with, [look](WavelogReceive& receive) { return receive.match(*look); }, [this, target, look] {
            if (look->failed) {
                logFailed(); // The logs still count as not matched, and it can be done again.
                return;
            }
            m_shown.clear();
            if (!look->refused.isEmpty()) {
                endJob(refusal(look->refused));
                return;
            }
            endJobWithHead(target, withNotTaken({{"ok", true}, {"linked", look->linked}, {"broughtIn", look->broughtIn},
                                                 {"queued", look->queued}, {"questions", look->questions},
                                                 {"unsure", look->said.value(QStringLiteral("unsure"))}}, look->notTaken));
        });
    }, with.device);
}

// ---- Answers

void WavelogMirror::answerQuestion(const QString& target)
{
    const QUuid question(m_job->request.value(QStringLiteral("question")).toString());
    const QString choice = m_job->request.value(QStringLiteral("choice")).toString();
    const auto asked = std::make_shared<WavelogReceive::Asked>();
    batches(target, setup(), [asked, question, choice](WavelogReceive& receive) { return receive.findAsked(*asked, question, choice); },
            [this, target, choice, asked] {
        if (asked->failed) {
            logFailed();
        } else if (asked->answered) {
            endJobWithHead(target, {{"ok", true}});
        } else if (!asked->reason.isEmpty()) {
            endJob(refusal(asked->reason));
        } else if (asked->usesWavelog) {
            useWavelogs(target, *asked);
        } else if (asked->isRefilled) {
            lookAgainAsFirst(target, *asked);
        } else if (asked->contacts.isEmpty()) {
            settleGone(target, *asked, {});
        } else if (choice == u"merge") {
            mergeAnswer(target, *asked);
        } else {
            goneAnswer(target, *asked);
        }
    });
}

// The operator says that the many corrections are right. That is about those,
// so all of Wavelog is read again and has to say the same.
void WavelogMirror::useWavelogs(const QString& target, const WavelogReceive::Asked& asked)
{
    const auto run = std::make_shared<WavelogRun>();
    run->whole = true;
    run->answers = asked.question.id;
    run->allowed = asked.question.details.value(QStringLiteral("state")).toString();
    readAll(target, std::make_shared<WavelogReading>(), 0, [this, target, run](const QMap<qint64, QJsonObject>& contacts) {
        run->contacts = contacts;
        takeIn(target, run);
    });
}

// Wavelog was filled again. Everything stays, and the next thing is a first look.
void WavelogMirror::lookAgainAsFirst(const QString& target, const WavelogReceive::Asked& asked)
{
    using Outcome = WavelogReceive::Outcome;
    const QString choice = m_job->request.value(QStringLiteral("choice")).toString();
    onLog<Outcome>(target, setup(), [asked, choice, device = m_job->device](WavelogReceive& receive) {
        if (device.isRemoved()) { return Outcome{false, tr("This device is no longer paired with the Core.")}; }
        return Outcome{receive.startAgain(asked.question, choice), {}};
    }, [this, target](const Outcome& outcome) {
        if (outcome.ok) {
            m_shown.clear();
            endJobWithHead(target, {{"ok", true}, {"note", tr("Every contact stays. Look at both logs again to match them.")}});
        } else if (outcome.reason.isEmpty()) {
            logFailed();
        } else {
            endJob(refusal(outcome.reason));
        }
    });
}

void WavelogMirror::mergeAnswer(const QString& target, const WavelogReceive::Asked& asked)
{
    const QJsonObject picks = m_job->request.value(QStringLiteral("fields")).toObject();
    const bool sends = std::any_of(picks.begin(), picks.end(), [](const QJsonValue& pick) { return pick.toString() == u"ours"; });
    if (sends && m_tooOld) {
        endJob(refusal(m_uploads.words(ServiceProblem::TooOld)));
        return;
    }
    if (sends && !can(WavelogV2Client::kWriteContacts)) {
        endJob(refusal(m_uploads.words(ServiceProblem::KeyLacksPermission,
                                       WavelogV2Client::permissionName(QString::fromLatin1(WavelogV2Client::kWriteContacts)))));
        return;
    }
    const auto gone = [this] {
        m_readNow = true;
        endJob(refusal(tr("This contact is no longer in Wavelog. Nothing was changed.")));
    };
    if (asked.contacts.first().number <= 0) {
        gone(); // Its number belongs to another contact now.
        return;
    }
    ready();
    m_client.one(asked.contacts.first().number, [gone, this, target, asked, picks](const Answer& answer) {
        if (answer.notThere) {
            gone();
            return;
        }
        const QJsonObject reported = answer.data.toObject();
        if (!answer.ok || reported.value(QStringLiteral("id")).toInteger() != asked.contacts.first().number) {
            failJob(target, answer);
            return;
        }
        const QString shown = m_job->request.value(QStringLiteral("state")).toString();
        using Outcome = WavelogReceive::Outcome;
        onLog<Outcome>(target, setup(), [asked, reported, picks, shown, device = m_job->device](WavelogReceive& receive) {
            if (device.isRemoved()) { return Outcome{false, tr("This device is no longer paired with the Core.")}; }
            return receive.merge(asked, reported, picks, shown);
        }, [this, target](const Outcome& outcome) {
            if (outcome.ok) {
                endJobWithHead(target, {{"ok", true}});
            } else if (outcome.reason.isEmpty()) {
                logFailed();
            } else {
                endJob(refusal(outcome.reason));
            }
        });
    });
}

// Nothing is deleted or put back before Wavelog said again that it is gone.
void WavelogMirror::goneAnswer(const QString& target, const WavelogReceive::Asked& asked)
{
    if (m_job->request.value(QStringLiteral("choice")).toString() == u"putBack" && !can(WavelogV2Client::kWriteContacts)) {
        endJob(refusal(m_uploads.words(ServiceProblem::KeyLacksPermission,
                                       WavelogV2Client::permissionName(QString::fromLatin1(WavelogV2Client::kWriteContacts)))));
        return;
    }
    const auto isThere = [](const WavelogRun::Missing& one, const QJsonObject& reported) {
        return !reported.isEmpty() && !WavelogCompare::isAnother(one.last, WavelogFields::ofWavelog(reported));
    };
    // One that came back under another number is not gone, and only the whole
    // log shows that.
    const bool deletes = m_job->request.value(QStringLiteral("choice")).toString() == u"deleteHere";
    if (deletes || asked.contacts.size() >= WavelogReceive::kManyMissing) {
        readAll(target, std::make_shared<WavelogReading>(), 0, [this, target, asked, isThere, deletes](const QMap<qint64, QJsonObject>& contacts) {
            const auto callOf = [](const QString& call) { return call.trimmed().toUpper(); };
            QHash<QString, QVector<qint64>> byCall;
            for (auto it = contacts.cbegin(); it != contacts.cend() && deletes; ++it) {
                byCall[callOf(it.value().value(QStringLiteral("call")).toString())].append(it.key());
            }
            QVector<QUuid> still;
            QHash<QUuid, QVector<qint64>> alike;
            for (const WavelogRun::Missing& one : asked.contacts) {
                if (isThere(one, contacts.value(one.number))) { continue; }
                still.append(one.uid);
                for (const qint64 number : byCall.value(callOf(one.last.value(QStringLiteral("call"))))) {
                    const auto found = WavelogCompare::compareLogs({one.last}, {WavelogFields::ofWavelog(contacts.value(number))});
                    if (number != one.number && !(found.same.isEmpty() && found.different.isEmpty())) { alike[one.uid].append(number); }
                }
            }
            settleGone(target, asked, still, alike);
        });
        return;
    }
    const auto still = std::make_shared<QVector<QUuid>>();
    const auto ask = std::make_shared<std::function<void(qsizetype)>>();
    *ask = [this, target, asked, isThere, still, again = std::weak_ptr(ask)](qsizetype next) {
        if (next >= asked.contacts.size()) {
            settleGone(target, asked, *still);
            return;
        }
        const WavelogRun::Missing one = asked.contacts.at(next);
        if (one.number <= 0) {
            still->append(one.uid); // Its number belongs to another contact now.
            (*again.lock())(next + 1);
            return;
        }
        ready();
        m_client.one(one.number, [this, target, still, isThere, one, next, more = again.lock()](const Answer& answer) {
            const QJsonObject reported = answer.data.toObject();
            if (!answer.notThere && (!answer.ok || reported.value(QStringLiteral("id")).toInteger() != one.number)) {
                failJob(target, answer);
                return;
            }
            if (answer.notThere || !isThere(one, reported)) { still->append(one.uid); }
            (*more)(next + 1);
        });
    };
    (*ask)(0);
}

void WavelogMirror::settleGone(const QString& target, const WavelogReceive::Asked& asked, const QVector<QUuid>& still,
                               const QHash<QUuid, QVector<qint64>>& alike)
{
    struct Doing {
        qsizetype at{0};
        int back{0}; // Under another number, so neither gone nor deleted.
        bool failed{false};
        QString refused;
        std::atomic<bool> stopped{false};
    };
    const auto doing = std::make_shared<Doing>();
    m_stopWork = [doing] { doing->stopped = true; };
    const QString choice = m_job->request.value(QStringLiteral("choice")).toString();
    batches(target, setup(), [doing, asked, still, alike, choice, device = m_job->device](WavelogReceive& receive) {
        if (doing->stopped) { return false; }
        if (device.isRemoved()) {
            doing->refused = tr("This device is no longer paired with the Core.");
            return false;
        }
        if (doing->at >= still.size()) {
            doing->failed = !receive.close(asked.question, still.isEmpty() ? QStringLiteral("settled") : choice);
            return false;
        }
        QVector<QUuid> some = still.mid(doing->at, kBatch);
        const int all = int(still.size());
        doing->at += some.size();
        for (auto it = some.begin(); it != some.end();) {
            const std::optional<bool> isBack = alike.contains(*it) ? receive.isFree(alike.value(*it), *it) : std::optional(false);
            if (!isBack) {
                doing->failed = true;
                return false;
            }
            doing->back += *isBack ? 1 : 0;
            it = *isBack ? some.erase(it) : it + 1;
        }
        if (some.isEmpty()) { return true; }
        const WavelogReceive::Outcome outcome = choice == u"deleteHere" ? receive.deleteHere(some, all) : receive.putBack(some, all);
        doing->refused = outcome.reason;
        doing->failed = !outcome.ok && outcome.reason.isEmpty();
        return outcome.ok;
    }, [this, target, doing, asked, still] {
        if (doing->failed) {
            logFailed(); // The question is still open.
            return;
        }
        if (!doing->refused.isEmpty()) {
            endJob(refusal(doing->refused)); // The question is still open.
            return;
        }
        const qsizetype done = still.size() - doing->back;
        QJsonObject answer{{"ok", true}, {"contacts", done}};
        const qsizetype back = asked.question.contacts.size() - done;
        m_readNow = m_readNow || doing->back > 0; // That one gets its new number.
        if (done == 0) {
            answer.insert(QStringLiteral("note"), tr("There is nothing left to answer. Nothing was changed."));
        } else if (back > 0) {
            answer.insert(QStringLiteral("note"), tr("%1 of these contacts were left as they are, because Wavelog has them again "
                                                     "or they were settled already.").arg(back));
        }
        endJobWithHead(target, answer);
    });
}

} // namespace NereusSDR
