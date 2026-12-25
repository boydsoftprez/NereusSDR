// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Wavelog service of the station log.
#include "WavelogMirror.h"
#include "WavelogSync.h"
#include "WavelogUploads.h"

#include "core/logbook/LogbookService.h"

#include <algorithm>
#include <memory>
#include <utility>

namespace NereusSDR {
namespace {

using Values = WavelogFields::Values;

constexpr int kKeyKnownMs = 60 * 60 * 1000;
constexpr int kMostSleepMs = 60 * 1000; // The clock may be set meanwhile.
constexpr int kTickMs = 30 * 1000;
constexpr int kFaults = 2; // Of Wavelog with one contact, before that one is set aside.

// Whether Wavelog has all that was sent, and not only the same station in the
// same minute.
bool isWhatWasSent(const Values& sent, const Values& there)
{
    return std::all_of(sent.keyValueBegin(), sent.keyValueEnd(), [&there](const auto& one) {
        return WavelogFields::same(one.first, one.second, there.value(one.first));
    });
}

} // namespace

WavelogMirror::WavelogMirror(WavelogUploads* uploads)
    : m_uploads(*uploads), m_client(this), m_age(this)
{
    connect(&m_tick, &QTimer::timeout, this, &WavelogMirror::checkTime);
    m_tick.start(kTickMs);
}

void WavelogMirror::work() { m_uploads.wake(); }

void WavelogMirror::request(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString what = request.value(QStringLiteral("do")).toString();
    if (what == u"state") { learnAge(); }
    static const QStringList own{QStringLiteral("checkNow"), QStringLiteral("firstLook"), QStringLiteral("match"),
                                 QStringLiteral("locations"), QStringLiteral("mapLocations"), QStringLiteral("answer")};
    if (!own.contains(what)) {
        m_uploads.request(request, device, std::move(answer));
        return;
    }
    const auto refused = [&answer](const QString& reason) {
        answer({{QStringLiteral("ok"), false}, {QStringLiteral("reason"), reason}});
    };
    if (m_uploads.m_sync->key().isEmpty()) {
        refused(tr("Wavelog is not set up on this Core."));
    } else if (!inUse() && what != u"locations" && what != u"mapLocations") {
        refused(tr("This key can only add contacts. Make a newer key in Wavelog and enter it in Setup."));
    } else if (!m_uploads.m_enabled || !m_uploads.m_logbook) {
        refused(tr("Wavelog is turned off on this Core."));
    } else if (m_uploads.m_sync->keyIsRefused()) {
        refused(m_uploads.words(ServiceProblem::KeyRefused));
    } else {
        m_jobs.append({request, device, std::move(answer)});
        if (!m_uploads.busy()) { m_uploads.m_timer.start(0); }
    }
}

bool WavelogMirror::inUse() const { return WavelogV2Client::isVersion2Key(m_uploads.m_sync->key()); }

QString WavelogMirror::version1Note() const
{
    if (inUse() || m_uploads.m_sync->key().isEmpty()) { return {}; }
    return m_hasNoVersion2 ? tr("This Wavelog is older than 3.1.0. Update it to send corrections and deletions. "
                                "New contacts still go.")
                           : tr("This key can only add contacts");
}

// Once for each address, and only when somebody looks. No key is sent.
void WavelogMirror::learnAge()
{
    if (m_ageAsked || inUse() || m_uploads.m_sync->key().isEmpty() || !m_uploads.m_sync->validServer()) { return; }
    m_ageAsked = true;
    m_age.use(m_uploads.m_sync->endpoint(), {});
    m_age.isTooOld([this](std::optional<bool> tooOld) {
        m_hasNoVersion2 = tooOld.value_or(false);
        m_ageAsked = tooOld.has_value();
        if (m_hasNoVersion2) { emit m_uploads.changed(); }
    });
}

void WavelogMirror::forget() { m_known = QDeadlineTimer(); }

void WavelogMirror::forgetKey()
{
    forget();
    m_place.clear();
    m_scopes.clear();
    m_tooOld = false;
    m_age.cancel();
    m_ageAsked = false;
    m_hasNoVersion2 = false;
    m_nextLook = {};
    m_lookAgainAt = {};
    m_failedLooks = 0;
    m_lookProblem.clear();
    m_readNow = false;
    m_shown.clear();
}

void WavelogMirror::cancel()
{
    m_client.cancel();
    if (const auto stop = std::exchange(m_stopWork, {})) { stop(); }
}

std::optional<WavelogMirror::View> WavelogMirror::view(ServiceQueue& queue, const QString& place,
                                                       const ServiceQueue::Takes& takes, const QDateTime& now)
{
    View out;
    WavelogLinks links(queue, place);
    if (!place.isEmpty()) {
        const std::optional<bool> compared = links.logsCompared();
        if (!compared || !links.begin()) { return std::nullopt; }
        out.compared = *compared;
        const auto known = links.state();
        if (!known) { return std::nullopt; }
        out.known = *known;
    }
    const std::optional<ServiceQueue::Look> look = queue.look(now, takes);
    if (!look) { return std::nullopt; }
    out.look = *look;
    if (look->next && !place.isEmpty()) {
        const auto link = links.linkOf(look->next->uid);
        if (!link) { return std::nullopt; }
        out.link = *link;
        if (look->next->action == u"add" && (!*link || (*link)->gone)) {
            const auto station = WavelogReceive(queue, {place, now, nullptr, {}, {}}).stationFor(look->next->adif);
            if (!station) { return std::nullopt; }
            out.station = *station;
        }
    } else if (look->next && look->next->action == u"add") {
        const auto station = WavelogReceive::stationFor(queue, look->next->adif);
        if (!station) { return std::nullopt; }
        out.station = *station;
    }
    return out;
}

bool WavelogMirror::can(const char* permission) const { return m_scopes.contains(QLatin1StringView(permission)); }

QStringList WavelogMirror::lacking() const
{
    QStringList out;
    for (const QString& scope : WavelogV2Client::neededPermissions()) {
        if (!m_scopes.contains(scope)) { out.append(WavelogV2Client::permissionName(scope)); }
    }
    return out;
}

ServiceQueue::Takes WavelogMirror::takes() const
{
    if (!inUse()) { return {{QStringLiteral("add")}, false}; }
    ServiceQueue::Takes out{{}, can(WavelogV2Client::kReadContacts)};
    if (can(WavelogV2Client::kWriteContacts)) { out.actions.append(QStringLiteral("add")); }
    // Neither is done without reading the contact first.
    if (m_tooOld || !out.tried) { return out; }
    if (can(WavelogV2Client::kWriteContacts)) { out.actions.append(QStringLiteral("change")); }
    if (can(WavelogV2Client::kDeleteContacts)) { out.actions.append(QStringLiteral("remove")); }
    return out;
}

void WavelogMirror::ready()
{
    m_uploads.m_sending = true;
    m_client.use(m_uploads.m_sync->endpoint(), m_uploads.m_sync->key());
}

void WavelogMirror::step(const QString& target, const View& view)
{
    using Trouble = WavelogUploads::Trouble;
    const ServiceQueue::Status& status = view.look.status;
    if (status.problem != ServiceProblem::None && status.nextAttempt.isValid()) {
        const qint64 ms = m_uploads.m_now().msecsTo(status.nextAttempt);
        if (ms > 0) {
            // Stored as too old only when the key could not be used at all.
            const QString missing = status.problem == ServiceProblem::TooOld ? QStringLiteral("version 2") : QString();
            m_uploads.lookAgain(int(std::min<qint64>(ms, kMostSleepMs)), m_uploads.words(status.problem, missing),
                                status.problem == ServiceProblem::TooOld ? Trouble::Stopped : Trouble::Waiting);
            return;
        }
    }
    if (m_place.isEmpty() || m_known.hasExpired()) {
        askToken(target);
        return;
    }
    if (!m_jobs.isEmpty()) {
        startJob(target, view);
        return;
    }
    const QStringList missing = lacking();
    if (!view.compared && !can(WavelogV2Client::kReadContacts)) {
        m_uploads.lookAgain(kKeyKnownMs, cannotCompare(), Trouble::Stopped);
        return;
    }
    if (!view.compared) {
        m_uploads.lookAgain(kKeyKnownMs, m_uploads.words(ServiceProblem::LogsNotCompared), Trouble::Stopped);
        return;
    }
    if (lookIfDue(target, view)) { return; }
    if (view.known.value(QStringLiteral("refilled")).toBool()) {
        m_uploads.lookAgain(kKeyKnownMs, tr("Wavelog may have been replaced, restored or filled again. Answer the question about it. "
                                            "Nothing is sent until then."), Trouble::Stopped);
        return;
    }
    if (view.compared && view.look.next) {
        const Contact& contact = *view.look.next;
        m_uploads.report(tr("%1 waiting · Uploading…").arg(status.waiting));
        if (view.link && !view.link->gone && view.link->number <= 0) {
            noLongerThere(target, contact); // Its number belongs to another contact now.
        } else if (view.link && !view.link->gone) {
            compare(target, contact, *view.link);
        } else if (!contact.tried.isEmpty()) {
            find(target, contact, WavelogLinks::triedIn(contact), std::nullopt);
        } else if (contact.action == u"add" && !contact.deleted && !view.station.id) {
            refuse(target, contact, view.station.name.isEmpty()
                ? tr("Choose in Setup where contacts from this location go in Wavelog. This one waits until then.")
                : tr("Choose in Setup where contacts from %1 go in Wavelog. This one waits until then.").arg(view.station.name), true);
        } else if (contact.action == u"add" && !contact.deleted && *view.station.id < 0) {
            note(target, [contact](WavelogLinks& links, ServiceQueue&) { return links.drop(contact); }); // Do not send.
        } else if (contact.action == u"add" && !contact.deleted) {
            add(target, contact, *view.station.id > 0 ? *view.station.id : m_uploads.m_station);
        } else {
            note(target, [contact](WavelogLinks& links, ServiceQueue&) { return links.untried(contact); });
        }
        return;
    }
    if (m_uploads.m_wakeAgain) {
        m_uploads.m_timer.start(0);
        return;
    }
    if (!missing.isEmpty()) {
        m_uploads.lookAgain(kKeyKnownMs, m_uploads.words(ServiceProblem::KeyLacksPermission, missing.join(QStringLiteral(", "))),
                            Trouble::Stopped);
    } else if (m_tooOld) {
        m_uploads.lookAgain(kKeyKnownMs, m_uploads.words(ServiceProblem::TooOld), Trouble::Stopped);
    } else {
        m_uploads.nothingToSend(status);
    }
}

// Nothing goes before both logs were compared, and that needs reading.
QString WavelogMirror::cannotCompare() const
{
    return m_uploads.words(ServiceProblem::LogsNotCompared,
                           WavelogV2Client::permissionName(QString::fromLatin1(WavelogV2Client::kReadContacts)));
}

void WavelogMirror::askToken(const QString& target)
{
    ready();
    m_uploads.report(tr("Checking the key…"));
    m_client.token([this, target](const Answer& answer) {
        m_uploads.m_sending = false;
        const QJsonObject data = answer.data.toObject();
        const qint64 user = data.value(QStringLiteral("user_id")).toVariant().toLongLong();
        if (!answer.ok || user <= 0) {
            Answer why = answer;
            if (answer.ok || answer.problem == ServiceProblem::None) { why.problem = ServiceProblem::BadAnswer; }
            fail(target, {}, why, false);
            return;
        }
        m_place = m_uploads.api(QStringLiteral("v2")).toString(QUrl::FullyEncoded) + u'#' + QString::number(user);
        m_scopes.clear();
        for (const QJsonValue& scope : data.value(QStringLiteral("scopes")).toArray()) { m_scopes.append(scope.toString()); }
        m_tooOld = false;
        m_known = QDeadlineTimer(kKeyKnownMs);
        m_uploads.m_timer.start(0);
    });
}

void WavelogMirror::note(const QString& target, Write write, std::function<void()> after, const QString& taken)
{
    m_uploads.note({target, m_uploads.keyInUse(), [write = std::move(write), place = m_place](ServiceQueue& queue) {
        WavelogLinks links(queue, place);
        return write(links, queue);
    }, after ? std::move(after) : std::function<void()>([] {}), taken});
}

void WavelogMirror::refuse(const QString& target, const Contact& contact, const QString& reason, bool notThere)
{
    note(target, [contact, reason, notThere](WavelogLinks&, ServiceQueue& queue) {
        return queue.refused(contact, reason, notThere);
    });
}

void WavelogMirror::fail(const QString& target, const Contact& contact, const Answer& answer, bool sent)
{
    // What was sent and refused was not done. Anything else may have been.
    const bool untouched = sent && answer.untouched;
    const auto clear = [contact, untouched](WavelogLinks& links) { return !untouched || links.untried(contact); };
    if (contact.row > 0 && (!answer.missing.isEmpty() || answer.problem == ServiceProblem::TooOld)) {
        // This contact waits, and what the key and this Wavelog can do goes on.
        if (answer.missing.isEmpty()) {
            m_tooOld = true;
        } else {
            m_scopes.removeAll(answer.missing);
        }
        note(target, [clear](WavelogLinks& links, ServiceQueue&) { return clear(links); });
        return;
    }
    if (contact.row > 0 && (answer.refused || answer.problem == ServiceProblem::KeyLacksPermission)) {
        refuse(target, contact, answer.words, untouched); // Something about this contact alone.
        return;
    }
    if (contact.row > 0 && answer.fault && contact.attempts >= kFaults) {
        // It answers everybody else. This one is listed, and not tried for ever.
        refuse(target, contact, tr("Wavelog has a fault each time with this contact. Its own error log may say why."), false);
        return;
    }
    const ServiceProblem problem = answer.problem == ServiceProblem::None ? ServiceProblem::BadAnswer : answer.problem;
    if (problem == ServiceProblem::KeyRefused) { m_uploads.m_sync->setKeyState(WavelogSync::KeyState::Refused); }
    m_uploads.note({target, m_uploads.keyInUse(), [clear, contact, problem, place = m_place, now = m_uploads.m_now(),
                                                   after = answer.retryAfterSec](ServiceQueue& queue) {
        WavelogLinks links(queue, place);
        return clear(links) && queue.failed(contact, problem, now, after);
    }, {}, {}});
}

void WavelogMirror::trying(const QString& target, const Contact& contact, int station, std::function<void()> send)
{
    m_uploads.m_reading = true;
    m_uploads.inLog<bool>([service = id(), target, place = m_place, contact, station](LogbookStore& store) {
        ServiceQueue queue(store, service, target);
        return WavelogLinks(queue, place).trying(contact, station);
    }, [this, send = std::move(send), turn = m_uploads.m_turn](bool saved) {
        if (turn != m_uploads.m_turn) { return; }
        m_uploads.m_reading = false;
        if (saved) {
            ready();
            send();
        } else {
            m_uploads.lookAgain(WavelogUploads::kLogRetryMs, tr("The logbook could not be changed. Retrying in 30 s."));
        }
    });
}

void WavelogMirror::add(const QString& target, const Contact& contact, int station)
{
    trying(target, contact, station, [this, target, contact, station] {
        m_client.add(contact.adif, station, [this, target, contact, station](const Answer& answer) {
            m_uploads.m_sending = false;
            added(target, contact, station, answer);
        });
    });
}

void WavelogMirror::added(const QString& target, const Contact& contact, int station, const Answer& answer)
{
    const Values sent = WavelogFields::ofRecord(contact.adif);
    const QJsonObject reported = answer.data.toObject();
    if (answer.ok && reported.contains(QStringLiteral("call")) && reported.value(QStringLiteral("id")).toInteger() > 0) {
        const QString call = sent.value(QStringLiteral("call"));
        note(target, [contact, sent, reported, with = setup()](WavelogLinks& links, ServiceQueue& queue) {
            return links.linked(contact, sent, reported, with.now)
                && WavelogReceive(queue, with).noteNotKept(contact.uid, sent, reported);
        }, [this, contact, call] { emit m_uploads.confirmed(contact.id, call); }, call);
        return;
    }
    if (answer.ok) {
        Answer unclear; // It has the contact, but did not say how. It is looked for next time.
        unclear.problem = ServiceProblem::NoAnswer;
        fail(target, contact, unclear, true);
        return;
    }
    if (answer.duplicate && can(WavelogV2Client::kReadContacts)) {
        ready();
        find(target, contact, {station, sent}, answer.words);
        return;
    }
    if (answer.duplicate) {
        // It cannot be looked for with this key. It waits, as one that may be there.
        note(target, [](WavelogLinks&, ServiceQueue&) { return true; });
        return;
    }
    if (answer.problem == ServiceProblem::StationRefused && station != m_uploads.m_station) {
        refuse(target, contact, tr("The Wavelog key may not use the Wavelog location that this contact goes to. "
                                   "Choose another one in Setup."), true);
        return;
    }
    fail(target, contact, answer, true);
}

// `refusedAs` is what Wavelog said when it refused the contact as a duplicate.
// Without it, this is after a request that nobody answered.
void WavelogMirror::find(const QString& target, const Contact& contact, const WavelogLinks::Tried& tried,
                         const std::optional<QString>& refusedAs)
{
    const QString call = tried.sent.value(QStringLiteral("call"));
    const QDate day = QDate::fromString(tried.sent.value(QStringLiteral("time_on")).left(10), Qt::ISODate);
    if (tried.station <= 0 || call.isEmpty() || !day.isValid()) {
        // Nothing to look for it with. Wavelog cannot have taken such a contact.
        refuse(target, contact, refusedAs.value_or(tr("The contact has no callsign or no date.")), true);
        return;
    }
    ready();
    m_client.find(tried.station, call, day, [this, target, contact, tried, refusedAs, call](const Answer& answer) {
        m_uploads.m_sending = false;
        const bool whole = answer.ok && answer.data.isArray()
            && !answer.meta.value(QStringLiteral("has_more")).toBool()
            && answer.meta.value(QStringLiteral("total")).toInteger(-1) == answer.data.toArray().size();
        if (!whole) {
            Answer why = answer;
            if (answer.ok) { why.problem = ServiceProblem::BadAnswer; }
            fail(target, contact, why, false);
            return;
        }
        const auto linked = std::make_shared<bool>(false);
        note(target, [contact, tried, refusedAs, linked, found = answer.data.toArray(), with = setup()]
                     (WavelogLinks& links, ServiceQueue& queue) {
            using Match = WavelogLinks::Match;
            const auto match = links.match(contact, tried.sent, found);
            if (!match) { return false; }
            if (match->match == Match::Linked) {
                if (!refusedAs && isWhatWasSent(tried.sent, WavelogFields::ofWavelog(match->contact))) {
                    *linked = links.linked(contact, tried.sent, match->contact, with.now);
                    return *linked;
                }
                // It was there before, or somebody else sent it, so what is
                // different is settled like anywhere else.
                const auto settled = WavelogReceive(queue, with).settle(contact, match->contact);
                if (settled && !settled->refused.isEmpty()) { return queue.refused(contact, settled->refused, true); }
                *linked = settled && !settled->isLeftOut;
                return settled.has_value();
            }
            if (!refusedAs) { return links.untried(contact); } // It never arrived.
            return queue.refused(contact, match->match == Match::Taken
                ? tr("Wavelog already has this callsign in the same minute and will not take another.") : *refusedAs, true);
        }, [this, contact, call, linked] {
            if (*linked) { emit m_uploads.confirmed(contact.id, call); }
        });
    });
}

void WavelogMirror::noLongerThere(const QString& target, const Contact& contact)
{
    if (contact.deleted) {
        note(target, [contact, now = m_uploads.m_now()](WavelogLinks& links, ServiceQueue&) {
            return links.removed(contact, now);
        });
    } else {
        // The whole log is read next, which asks the operator about it.
        m_readNow = true;
        refuse(target, contact, tr("This contact is no longer in Wavelog, so the correction was not sent."), false);
    }
}

// Nothing is changed or deleted in Wavelog before it is known to be as it was.
void WavelogMirror::compare(const QString& target, const Contact& contact, const WavelogLinks::Link& link)
{
    ready();
    m_client.one(link.number, [this, target, contact, link](const Answer& answer) {
        m_uploads.m_sending = false;
        if (answer.notThere) {
            noLongerThere(target, contact);
            return;
        }
        const QJsonObject reported = answer.data.toObject();
        if (!answer.ok || reported.value(QStringLiteral("id")).toInteger() != link.number) {
            Answer why = answer;
            if (answer.ok) { why.problem = ServiceProblem::BadAnswer; }
            fail(target, contact, why, false);
            return;
        }
        using Settled = std::optional<WavelogReceive::Settled>;
        onLog<Settled>(target, setup(), [contact, reported](WavelogReceive& receive) { return receive.settle(contact, reported); },
                       [this, target, contact, number = link.number](const Settled& settled) {
            if (!settled) {
                logFailed();
            } else if (settled->isAnother) {
                noLongerThere(target, contact);
            } else if (!settled->refused.isEmpty()) {
                refuse(target, contact, settled->refused, false);
            } else if (settled->isLeftOut) {
                m_uploads.m_timer.start(0);
            } else if (settled->contact.deleted) {
                remove(target, settled->contact, number);
            } else if (settled->toSend.isEmpty()) {
                m_uploads.m_timer.start(0);
            } else {
                change(target, number, *settled);
            }
        });
    });
}

void WavelogMirror::change(const QString& target, qint64 number, const WavelogReceive::Settled& settled)
{
    const Contact& contact = settled.contact;
    Values fields = settled.toSend;
    const auto isTime = [](const QString& field) { return field == u"time_on" || field == u"time_off"; };
    const bool holdsTimes = !WavelogFields::takesTimes(settled.whole)
        && std::any_of(fields.keyBegin(), fields.keyEnd(), isTime);
    if (holdsTimes) { fields.removeIf([&isTime](const std::pair<const QString&, QString&>& one) { return isTime(one.first); }); }
    const QJsonObject body = WavelogFields::toChange(fields, settled.whole);
    if (body.isEmpty()) {
        refuse(target, contact, holdsTimes
            ? tr("Wavelog cannot take a correction of the times when a contact ends on the next day after 1 o'clock. "
                 "Correct the times in Wavelog.")
            : tr("Wavelog cannot take this change: %1.").arg(QStringList(fields.keys()).join(QStringLiteral(", ")).toUpper()), false);
        return;
    }
    trying(target, contact, m_uploads.m_station, [this, target, contact, number, fields, body, callBefore = settled.callBefore] {
        m_client.change(number, body, [this, target, contact, number, fields, callBefore](const Answer& answer) {
            m_uploads.m_sending = false;
            const QJsonObject reported = answer.data.toObject();
            if (answer.notThere) {
                noLongerThere(target, contact);
            } else if (answer.ok && reported.value(QStringLiteral("id")).toInteger() == number) {
                note(target, [contact, fields, callBefore, reported, with = setup()](WavelogLinks& links, ServiceQueue& queue) {
                    const QString call = fields.value(QStringLiteral("call"));
                    WavelogReceive receive(queue, with);
                    return links.changed(contact, fields, reported, with.now)
                        && (call.isEmpty() || receive.noteCountry(contact.uid, callBefore, call))
                        && receive.noteNotKept(contact.uid, fields, reported);
                });
            } else {
                Answer why = answer;
                if (answer.ok) { why.problem = ServiceProblem::BadAnswer; }
                fail(target, contact, why, true);
            }
        });
    });
}

void WavelogMirror::remove(const QString& target, const Contact& contact, qint64 number)
{
    ready();
    // When no answer comes, the next look finds it gone.
    m_client.remove(number, [this, target, contact](const Answer& answer) {
        m_uploads.m_sending = false;
        if (answer.ok || answer.notThere) {
            noLongerThere(target, contact);
        } else {
            fail(target, contact, answer, true);
        }
    });
}

} // namespace NereusSDR
