// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook access.
#include "RemoteLogbookAccess.h"

#include "core/logbook/LogbookWire.h"
#include "core/logbook/LogbookWorker.h"
#include "core/session/LogbookFacade.h"
#include "core/session/SessionMessages.h"
#include "core/session/StationClient.h"

#include <QJsonArray>
#include <QJsonDocument>

#include <algorithm>
#include <chrono>
#include <utility>

namespace NereusSDR {
namespace {

constexpr auto kOldVerb = "logbook.exchange.v1";
constexpr auto kVerb = "logbook.exchange.v2";
constexpr qint64 kAnswerMs = 60 * 1000;
// For what goes through all of a large log, and a copy of it or Wavelog's.
constexpr qint64 kLongAnswerMs = 15 * 60 * 1000;
constexpr qint64 kFirstPauseMs = 2 * 1000;
constexpr qint64 kLongestPauseMs = 5 * 60 * 1000;
// The Core has room for four from one device, and one is for the exchange.
constexpr int kMostAsked = 3;

bool takesLong(const QJsonObject& request)
{
    const QString type = request.value("type").toString();
    const QString action = request.value(type == u"backup" ? "action" : "do").toString();
    const auto isOne = [&action](std::initializer_list<const char*> names) {
        return std::any_of(names.begin(), names.end(), [&action](const char* name) { return action == QLatin1StringView(name); });
    };
    return type == u"answer" || (type == u"backup" && isOne({"make", "preview", "restore", "useInstead", "startNew"}))
        || (type == u"service" && request.value("service").toString() == u"wavelog" && isOne({"firstLook", "match", "checkNow"}));
}

QString textOf(const QJsonObject& json) { return QString::fromUtf8(QJsonDocument(json).toJson(QJsonDocument::Compact)); }
QJsonObject refused(const QString& reason) { return {{"ok", false}, {"reason", reason}}; }
// It went to the Core, which may have done it.
QJsonObject unanswered(const QString& reason) { return {{"ok", false}, {"reason", reason}, {"unanswered", true}}; }

} // namespace

struct RemoteLogbookAccess::Prepared {
    bool ok{false};
    Sent sent{Sent::Nothing};
    QJsonObject request;
    int waiting{0};
    QString error;
};

struct RemoteLogbookAccess::Taken {
    bool ok{false};
    bool more{false};
    bool failed{false};
    bool needsCopy{false};
    int waiting{0};
    QString error;
    QStringList notices;
};

RemoteLogbookAccess::RemoteLogbookAccess(const QString& path, const QByteArray& identity, QObject* parent,
                                         std::function<qint64()> clock)
    : LogbookAccess(parent), m_identity(identity), m_clock(std::move(clock)),
      m_log(std::make_unique<LogbookWorker>(path)), m_most(LogbookWire::kMaxContacts)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &RemoteLogbookAccess::checkTime);
    connect(m_log.get(), &LogbookWorker::changed, this, &LogbookAccess::changed);
    connect(m_log.get(), &LogbookWorker::changed, this, &RemoteLogbookAccess::countOnlyHere);
    connect(m_log.get(), &LogbookWorker::questionsChanged, this, &LogbookAccess::documentChanged);
    connect(m_log.get(), &LogbookWorker::opened, this, [this](bool ok, bool, const QString& reason) {
        if (m_problem != reason) {
            m_problem = reason;
            emit documentChanged();
        }
        if (ok) { want(); }
        look();
    });
    linkChanged();
}

RemoteLogbookAccess::~RemoteLogbookAccess() = default;

qint64 RemoteLogbookAccess::now() const
{
    using namespace std::chrono;
    return m_clock ? m_clock() : duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void RemoteLogbookAccess::setClient(StationClient* client)
{
    if (client == m_client) { return; }
    if (m_client) {
        disconnect(m_client, nullptr, this, nullptr);
        disconnect(m_client->stationLogbook(), nullptr, this, nullptr);
    }
    m_client = client;
    if (client) {
        // A transport can answer inside the call that sends, before it returns
        // the number of the request.
        connect(client, &StationClient::commandResponse, this, &RemoteLogbookAccess::received, Qt::QueuedConnection);
        connect(client, &StationClient::stateSnapshotApplied, this, &RemoteLogbookAccess::linkChanged, Qt::QueuedConnection);
        connect(client, &StationClient::mediaSessionEnded, this, &RemoteLogbookAccess::linkChanged, Qt::QueuedConnection);
        connect(client, &StationClient::sessionEnded, this, &RemoteLogbookAccess::linkChanged, Qt::QueuedConnection);
        connect(client->stationLogbook(), &LogbookFacade::changed, this, &RemoteLogbookAccess::documentArrived,
                Qt::QueuedConnection);
    }
    linkChanged();
}

bool RemoteLogbookAccess::isLinked() const
{
    return m_client && m_client->stationLinkReady() && m_identity.size() == 32
        && m_client->stationIdentityFingerprint() == m_identity;
}

LogbookAccess::State RemoteLogbookAccess::state() const
{
    if (!isLinked()) { return State::NotConnected; }
    return m_client->logbookVersion() >= LogbookWire::kVersion ? State::Ready : State::NeedsNewerCore;
}

QString RemoteLogbookAccess::unavailableReason() const
{
    switch (state()) {
    case State::Ready: return {};
    case State::NeedsNewerCore: return QStringLiteral("This Core needs an update to receive corrections.");
    case State::NotConnected: break;
    }
    return QStringLiteral("Connect to the Core to do this.");
}

QJsonObject RemoteLogbookAccess::document() const
{
    QJsonObject json;
    if (m_client) { json = QJsonDocument::fromJson(m_client->stationLogbook()->json().toUtf8()).object(); }
    json.insert("waiting", m_waiting);
    json.insert("problem", m_problem);
    json.insert("notices", QJsonArray::fromStringList(m_notices));
    if (m_onlyHere > 0) { json.insert("onlyHere", m_onlyHere); }
    return json;
}

void RemoteLogbookAccess::linkChanged()
{
    const bool linked = isLinked();
    if (!linked || m_epoch != m_client->sessionEpoch()) {
        sessionOver();
        m_epoch = linked ? m_client->sessionEpoch() : 0;
        if (linked) { m_wanted = true; }
    }
    if (const State now = state(); now != m_state) {
        m_state = now;
        emit stateChanged();
    }
    if (!linked) {
        setStatus(m_client && m_client->stationLinkReady() ? tr("Pair with this Core to sync the logbook.")
                                                           : tr("Offline · Using local copy"));
    }
    documentArrived();
}

void RemoteLogbookAccess::sessionOver()
{
    m_firstOfSession = true;
    m_wanted = false;
    m_answerBy.reset();
    m_askAgainAt.reset();
    m_pause = 0;
    m_heldSeq = -1;
    m_heldBook.clear();
    if (m_requestId) {
        m_requestId = 0;
        m_busy = false;
    }
    // Pages of a copy only fit together when the log was asked for them in one go.
    if (std::exchange(m_copying, false)) {
        m_copyAgain = true;
        m_log->ask<bool>(this, [](LogbookStore& store) { store.dropCopy(); return true; }, {});
    }
    const QList<Question> asked = m_asked.values();
    const QList<Question> unsent = std::exchange(m_toAsk, {});
    m_asked.clear();
    const QString lost = QStringLiteral("The connection to the Core was lost before it answered.");
    for (const Question& question : asked) {
        finish(question, unanswered(takesLong(question.request) ? lost + QStringLiteral(" It may still be working on it.") : lost));
    }
    for (const Question& question : unsent) { finish(question, refused(lost)); }
}

void RemoteLogbookAccess::documentArrived()
{
    if (isLinked() && m_client->logbookVersion() >= LogbookWire::kVersion) {
        const QJsonObject json = QJsonDocument::fromJson(m_client->stationLogbook()->json().toUtf8()).object();
        const int questions = json.value("questions").toInt();
        if (json.value("book").toString() != m_heldBook || json.value("head").toInteger() > m_heldSeq
            || questions != std::exchange(m_seenQuestions, questions)) { m_wanted = true; }
    }
    emit documentChanged();
    step();
}

void RemoteLogbookAccess::want()
{
    m_wanted = true;
    step();
}

void RemoteLogbookAccess::wake()
{
    countOnlyHere();
    m_log->ask<int>(this, [](LogbookStore& store) { return store.waitingForCore(); }, [this](int waiting) {
        setWaiting(waiting);
        // With nothing waiting there is nothing to say to a Core.
        if (waiting > 0) { want(); }
    });
}

void RemoteLogbookAccess::look()
{
    m_log->ask<int>(this, [](LogbookStore& store) { return store.waitingForCore(); }, [this](int waiting) { setWaiting(waiting); });
}

void RemoteLogbookAccess::countOnlyHere()
{
    if (m_counting) {
        m_countAgain = true;
        return;
    }
    m_counting = true;
    m_log->ask<int>(this, [](LogbookStore& store) { return store.onlyHereCount(); }, [this](int count) {
        m_counting = false;
        if (count != std::exchange(m_onlyHere, count)) { emit documentChanged(); }
        if (std::exchange(m_countAgain, false)) { countOnlyHere(); }
    });
}

void RemoteLogbookAccess::setWaiting(int waiting)
{
    if (waiting == m_waiting) { return; }
    m_waiting = waiting;
    emit documentChanged();
}

void RemoteLogbookAccess::apply(ChangeSet set, std::function<void(ApplyResult)> done)
{
    if (set.opId.isNull()) { set.opId = QUuid::createUuid(); }
    set.deviceId.clear(); // The Core knows which device this is.
    m_log->ask<ApplyResult>(this, [set](LogbookStore& store) { return store.apply(set); },
                            [this, done = std::move(done)](const ApplyResult& result) {
                                wake();
                                if (done) { done(result); }
                            });
}

void RemoteLogbookAccess::undo(const QUuid& groupId, std::function<void(ApplyResult)> done)
{
    m_log->ask<ApplyResult>(this, [groupId, opId = QUuid::createUuid()](LogbookStore& store) {
        return store.undo(groupId, opId, {});
    }, [this, done = std::move(done)](const ApplyResult& result) {
        wake();
        if (done) { done(result); }
    });
}

// Sends the next message, if there is a reason to and nothing is on its way.
void RemoteLogbookAccess::step()
{
    if (m_busy || !m_wanted || !isLinked()) {
        setTimer();
        return;
    }
    const bool old = m_client->logbookVersion() < LogbookWire::kVersion;
    if (!old && QJsonDocument::fromJson(m_client->stationLogbook()->json().toUtf8()).object().value("book").toString().isEmpty()) {
        // The Core cannot read its log. It says so when it can again.
        setTimer();
        return;
    }
    m_wanted = false;
    m_busy = true;
    m_askAgainAt.reset();
    const bool first = std::exchange(m_firstOfSession, false);
    const bool copyAgain = std::exchange(m_copyAgain, false);
    m_log->ask<Prepared>(this, [old, first, copyAgain, copying = m_copying, page = m_nextPage, most = m_most](LogbookStore& store) {
        Prepared out;
        // What is waiting when a session starts was changed without one.
        const bool marked = !first || store.markOffline();
        if (old || store.readAndAddOnly()) {
            out.sent = Sent::Contacts;
            out.ok = marked && store.request(out.request);
            // Bind a new copy to the station book before forwarding any offline contacts.
            if (out.request.value("book").toString().isEmpty()) { out.request.insert("rows", QJsonArray{}); }
        } else if (copying || copyAgain || store.needsCopy()) {
            out.sent = Sent::Page;
            out.ok = marked && (copying || store.startCopy());
            out.request = {{"v", LogbookWire::kVersion}, {"type", "snapshot"}, {"after", copying ? page : 0}};
        } else {
            out.sent = Sent::Changes;
            out.ok = marked && store.exchangeRequest(out.request, most);
        }
        out.error = store.error();
        out.waiting = store.waitingForCore();
        return out;
    }, [this, epoch = m_epoch, copyAgain](const Prepared& prepared) {
        setWaiting(prepared.waiting);
        if (!isLinked() || epoch != m_epoch || epoch != m_client->sessionEpoch()) {
            // For a session that is gone. The next one asks for itself.
            m_busy = false;
            m_copyAgain = m_copyAgain || copyAgain || prepared.sent == Sent::Page;
            m_firstOfSession = true;
            linkChanged();
            return;
        }
        send(prepared);
    });
}

void RemoteLogbookAccess::send(const Prepared& prepared)
{
    if (!prepared.ok) {
        m_busy = false;
        setStatus(tr("Cannot read local copy. %1").arg(prepared.error));
        notDone({});
        return;
    }
    m_sent = prepared.sent;
    m_request = prepared.request;
    m_copying = m_sent == Sent::Page;
    m_requestId = m_sent == Sent::Contacts
        ? m_client->invokeCommand(kOldVerb, {{0, "batch", MirrorWireKind::Utf8, textOf(m_request)}})
        : m_client->requestLogbook(textOf(m_request));
    if (!m_requestId) {
        m_busy = false;
        notDone(tr("Core sync unavailable · Contacts kept locally"));
        return;
    }
    m_answerBy = now() + kAnswerMs;
    if (m_sent == Sent::Page || !m_request.value("changes").toArray().isEmpty() || !m_request.value("rows").toArray().isEmpty()) {
        setStatus(tr("Syncing with Core…"));
    }
    setTimer();
}

void RemoteLogbookAccess::received(const SessionMessage& message)
{
    if (!m_client || m_epoch != m_client->sessionEpoch()) { return; }
    const bool whole = message.accepted && message.updates.size() == 1 && message.updates.first().name == "batch"
        && message.updates.first().kind == MirrorWireKind::Utf8;
    const QString text = whole ? message.updates.first().value.toString() : QString();
    if (message.commandVerb == kVerb && m_asked.contains(message.commandId)) {
        const Question question = m_asked.take(message.commandId);
        finish(question, whole ? LogbookWire::readReply(text)
                               : refused(message.reason.isEmpty() ? QStringLiteral("The Core did not answer.") : message.reason));
        sendQuestions();
        return;
    }
    if (!m_requestId || message.commandId != m_requestId
        || message.commandVerb != (m_sent == Sent::Contacts ? kOldVerb : kVerb)) { return; }
    m_requestId = 0;
    m_answerBy.reset();
    const QJsonObject reply = QJsonDocument::fromJson(text.toUtf8()).object();
    if (!whole || reply.isEmpty()) {
        m_busy = false;
        notDone(tr("Core sync unavailable · Contacts kept locally"));
    } else if (m_sent == Sent::Contacts) {
        takeContacts(message);
    } else if (reply.contains("error")) {
        const QJsonArray sent = m_request.value("changes").toArray();
        if (reply.value("resync").toBool()) {
            m_busy = false;
            m_copyAgain = true;
            want();
        } else if (reply.value("tooLarge").toBool() && sent.size() > 1) {
            m_busy = false;
            m_most = int(sent.size() / 2);
            want();
        } else if (reply.value("tooLarge").toBool() && sent.size() == 1) {
            // It would never be taken, and would hold up all that follow.
            m_log->ask<Taken>(this, [op = sent.first()["op"].toString(), reason = reply.value("error").toString()](LogbookStore& store) {
                const LogbookStore::Received result = store.refuse(op, reason);
                return Taken{result.ok, true, false, false, store.waitingForCore(), store.error(), result.notices};
            }, [this](const Taken& result) { taken(result); });
        } else {
            m_busy = false;
            if (std::exchange(m_copying, false)) {
                m_copyAgain = true;
                m_log->ask<bool>(this, [](LogbookStore& store) { store.dropCopy(); return true; }, {});
            }
            notDone(tr("Sync paused · %1").arg(reply.value("error").toString()));
        }
    } else if (m_sent == Sent::Page) {
        takePage(reply);
    } else {
        takeChanges(reply);
    }
}

void RemoteLogbookAccess::takeContacts(const SessionMessage& message)
{
    const QJsonObject reply = QJsonDocument::fromJson(message.updates.first().value.toString().toUtf8()).object();
    const bool more = m_request.value("book").toString().isEmpty() || !m_request.value("rows").toArray().isEmpty()
        || !reply.value("rows").toArray().isEmpty();
    m_log->ask<Taken>(this, [request = m_request, reply, more](LogbookStore& store) {
        int added = 0;
        const bool ok = store.acknowledge(request, reply, added);
        return Taken{ok, more, false, false, store.waitingForCore(), store.error(), {}};
    }, [this](const Taken& result) { taken(result); });
}

void RemoteLogbookAccess::takeChanges(const QJsonObject& reply)
{
    m_log->ask<Taken>(this, [request = m_request, reply, before = m_waiting](LogbookStore& store) {
        const LogbookStore::Received result = store.receive(request, reply);
        const int waiting = store.waitingForCore();
        const bool sentSome = !request.value("changes").toArray().isEmpty() && waiting > 0 && waiting != before;
        return Taken{result.ok, reply.value("more").toBool() || sentSome, result.failed, result.needsCopy, waiting, store.error(), result.notices};
    }, [this, reply](const Taken& result) {
        if (result.ok && !result.needsCopy) {
            m_heldBook = reply.value("book").toString();
            m_heldSeq = m_request.value("after").toInteger() + reply.value("changes").toArray().size();
            m_most = LogbookWire::kMaxContacts;
        }
        taken(result);
    });
}

void RemoteLogbookAccess::takePage(const QJsonObject& reply)
{
    m_log->ask<Taken>(this, [reply](LogbookStore& store) {
        Taken out;
        out.more = true;
        out.ok = store.addToCopy(reply) && (reply.value("next").toInteger() > 0 || store.useCopy(out.notices));
        out.error = store.error();
        if (!out.ok) { store.dropCopy(); }
        out.waiting = store.waitingForCore();
        return out;
    }, [this, next = reply.value("next").toInteger(), epoch = m_epoch](const Taken& result) {
        m_copying = m_copying && epoch == m_epoch && result.ok && next > 0;
        m_nextPage = next;
        if (!result.ok) { m_copyAgain = true; }
        taken(result);
    });
}

// After the copy took in an answer.
void RemoteLogbookAccess::taken(const Taken& result)
{
    m_busy = false;
    setWaiting(result.waiting);
    tell(result.notices);
    if (!isLinked()) {
        linkChanged();
        return;
    }
    if (!result.ok) {
        notDone(tr("Sync paused · %1").arg(result.error));
        return;
    }
    if (result.needsCopy) { m_copyAgain = true; }
    if (result.failed) {
        notDone(tr("Sync paused · The Core could not save a change. It is kept here and sent again."));
        return;
    }
    m_pause = 0;
    if (result.more || result.needsCopy) { m_wanted = true; }
    if (!m_wanted) {
        const bool old = state() == State::NeedsNewerCore;
        setStatus(old && result.waiting > 0 ? unavailableReason() : tr("Synced with Core"));
        if (old) { m_askAgainAt = now() + kOldCoreMs; }
    }
    // The Core may have moved on meanwhile.
    documentArrived();
}

// Tries again after a while, a longer one each time.
void RemoteLogbookAccess::notDone(const QString& words)
{
    if (!words.isEmpty()) { setStatus(words); }
    m_pause = std::clamp(m_pause * 2, kFirstPauseMs, kLongestPauseMs);
    m_askAgainAt = now() + (state() == State::NeedsNewerCore ? std::max(m_pause, kOldCoreMs) : m_pause);
    setTimer();
}

void RemoteLogbookAccess::checkTime()
{
    const qint64 time = now();
    for (auto it = m_asked.begin(); it != m_asked.end();) {
        if (time < it->answerBy) {
            ++it;
            continue;
        }
        const Question question = *it;
        it = m_asked.erase(it);
        finish(question, unanswered(takesLong(question.request)
                                        ? QStringLiteral("The Core has not answered so far. It may still be working on it.")
                                        : QStringLiteral("The Core did not answer.")));
    }
    sendQuestions();
    if (m_answerBy && time >= *m_answerBy) {
        m_answerBy.reset();
        m_requestId = 0;
        m_busy = false;
        notDone(tr("Core sync unavailable · Contacts kept locally"));
    }
    if (m_askAgainAt && time >= *m_askAgainAt) {
        m_askAgainAt.reset();
        m_wanted = true;
    }
    step();
}

void RemoteLogbookAccess::setTimer()
{
    if (m_clock) { return; }
    std::optional<qint64> next = m_answerBy;
    const auto sooner = [&next](qint64 at) { next = next ? std::min(*next, at) : at; };
    if (m_askAgainAt) { sooner(*m_askAgainAt); }
    for (const Question& question : std::as_const(m_asked)) { sooner(question.answerBy); }
    if (next) {
        m_timer.start(std::chrono::milliseconds(std::max<qint64>(0, *next - now())));
    } else {
        m_timer.stop();
    }
}

void RemoteLogbookAccess::ask(const QJsonObject& request, std::function<void(QJsonObject)> done)
{
    if (state() != State::Ready) {
        if (done) { done(refused(unavailableReason())); }
        return;
    }
    Question question{request, std::move(done), 0};
    question.request.insert("v", LogbookWire::kVersion);
    m_toAsk.append(question);
    sendQuestions();
}

void RemoteLogbookAccess::sendQuestions()
{
    while (!m_toAsk.isEmpty() && m_asked.size() < kMostAsked) {
        Question question = m_toAsk.takeFirst();
        const quint32 id = m_client ? m_client->requestLogbook(textOf(question.request)) : 0;
        if (!id) {
            finish(question, refused(QStringLiteral("Connect to the Core to do this.")));
            continue;
        }
        question.answerBy = now() + (takesLong(question.request) ? kLongAnswerMs : kAnswerMs);
        m_asked.insert(id, question);
    }
    setTimer();
}

void RemoteLogbookAccess::finish(const Question& question, const QJsonObject& answer)
{
    if (question.done) { question.done(answer); }
}

void RemoteLogbookAccess::setStatus(const QString& status)
{
    if (status == m_status) { return; }
    m_status = status;
    emit statusChanged(status);
}

void RemoteLogbookAccess::tell(const QStringList& notices)
{
    if (notices.isEmpty()) { return; }
    m_notices += notices;
    m_notices = m_notices.mid(std::max<qsizetype>(0, m_notices.size() - kMostNotices));
    for (const QString& words : notices) { emit notice(words); }
    emit documentChanged();
}

} // namespace NereusSDR
