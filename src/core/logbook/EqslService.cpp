// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original eQSL client. No code is taken from another program.
//
// What eQSL is asked and what it says was learned from how these programs use
// it. It was not tried with eQSL itself.
//   QLog      service/eqsl/Eqsl.cpp and tests/EQSLUploaderTest: the form with a
//             file, "Result:", the kinds of "Warning:" and "Error:", and that a
//             whole inbox file has a header and ends with a record.
//   Wavelog   models/Eqslmethods_model.php and libraries/EqslImporter.php: the
//             refused password and nickname, "You have no log entries", and the
//             inbox asked with a form post.
//   CQRLOG    fImportProgress.pas: the refused password of the inbox.
#include "EqslService.h"
#include "AnswerFile.h"
#include "Confirmations.h"
#include "LogbookService.h"
#include "LogbookWorker.h"
#include "core/LogbookStore.h"

#include <QJsonArray>
#include <QLocale>
#include <QRegularExpression>
#include <QTimeZone>
#include <QUrlQuery>
#include <QUuid>

#include <algorithm>
#include <utility>

namespace NereusSDR {
namespace {

constexpr int kBetweenMs = 500;               // From one request to the next.
constexpr int kLogRetryMs = 30 * 1000;        // When the log could not be used.
constexpr int kMostSleepMs = 10 * 60 * 1000;  // The clock may be set meanwhile.
constexpr int kReadRetrySec = 15 * 60;        // When confirmations could not be saved.
constexpr int kTooLargeSec = 24 * 60 * 60;    // It will be as large in an hour.
constexpr qsizetype kLongestPage = 1024 * 1024; // A page is read here, and none is as long.
constexpr int kLongestReason = 200;
constexpr int kLongestSignIn = 200;
constexpr int kLongestNickname = 100;
constexpr int kNightHour = 3;                 // Local. The inbox is due then.
// eQSL does not say in which time zone it takes "RcvdSince".
constexpr qint64 kOverlapSec = 24 * 60 * 60;

QJsonObject refusal(const QString& reason) { return {{"ok", false}, {"reason", reason}}; }

QString plain(const QByteArray& page)
{
    static const QRegularExpression breaks(QStringLiteral("<br\\s*/?>|</p>"), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression tags(QStringLiteral("<[^>]*>"));
    return QString::fromUtf8(page).replace(breaks, QStringLiteral("\n")).remove(tags);
}

bool has(const QString& text, const char* words) { return text.contains(QLatin1StringView(words), Qt::CaseInsensitive); }

// None when there is a page to read.
ServiceProblem problemWith(const ServiceReply& reply)
{
    if (reply.failure == ServiceReply::Failure::NoAnswer || reply.status == 408 || reply.status == 429
        || reply.status >= 500) { return ServiceProblem::NoAnswer; }
    if (reply.failure == ServiceReply::Failure::TooLarge) { return ServiceProblem::AnswerTooLarge; }
    if (reply.failure == ServiceReply::Failure::NoRoom) { return ServiceProblem::StorageFull; }
    return reply.status == 200 && reply.body.size() <= kLongestPage ? ServiceProblem::None : ServiceProblem::BadAnswer;
}

bool isWhole(const ServiceReply& file)
{
    const QByteArray end = file.tail.trimmed().toUpper();
    return file.head.toUpper().contains("<EOH>") && (end.endsWith("<EOH>") || end.endsWith("<EOR>"));
}

QString countOf(int count)
{
    return count == 1 ? QStringLiteral("1 contact is waiting.")
                      : QStringLiteral("%1 contacts are waiting.").arg(QLocale(QLocale::English, QLocale::UnitedStates).toString(count));
}

QString timeIn(const QDateTime& at) { return at.isValid() ? at.toUTC().toString(Qt::ISODate) : QString(); }

QDateTime lastNight(const QDateTime& now)
{
    const QDateTime tonight(now.date(), QTime(kNightHour, 0), now.timeZone());
    return tonight <= now ? tonight : tonight.addDays(-1);
}

// eQSL's usernames are callsigns, so they are the same in any letters.
QString accountOf(const SignIn& signIn) { return signIn.user.trimmed().toUpper(); }

bool isPlainText(const QString& value)
{
    return std::none_of(value.cbegin(), value.cend(), [](QChar c) { return c.category() == QChar::Other_Control; });
}

} // namespace

// What the log says there is to do.
struct EqslService::Look {
    struct Inbox {
        QString nickname, since;
        ServiceQueue::Status status;
    };
    bool on{false};
    bool more{false}; // Contacts to put in the queue.
    ServiceQueue::Status status;
    bool due{false};  // Contacts may be sent now.
    QVector<EqslLog::Place> places;
    QVector<Inbox> inboxes; // One for each nickname, or one without.
};

struct EqslService::Trial {
    SignIn signIn;
    bool keep{false};
    bool inUse{false};
    LogDevice device;
    std::function<void(QJsonObject)> answer;
};

EqslService::EqslService(LogbookService* logbook, std::unique_ptr<SignInStore> signIns, QObject* parent)
    : QObject(parent), m_logbook(logbook), m_signIns(std::move(signIns)), m_now([] { return QDateTime::currentDateTime(); }),
      m_endpoint(QStringLiteral("https://www.eqsl.cc/qslcard/"))
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &EqslService::step);
    if (logbook) {
        logbook->addService(this);
        connect(logbook->worker(), &LogbookWorker::changed, this, [this] { work(); });
        connect(logbook->worker(), &LogbookWorker::opened, this, [this] { work(); });
    }
    if (!m_signIns) {
        m_loaded = true;
        return;
    }
    m_signInWork = std::make_unique<SignInWorker>(m_signIns);
    const auto kept = std::make_shared<std::optional<SignIn>>();
    m_signInWork->change(id(), [kept](const std::optional<SignIn>& found) {
        *kept = found;
        return std::optional<SignIn>(); // It is only read.
    }, [this, kept](bool) {
        m_loaded = true;
        use(*kept, false);
    });
}

EqslService::~EqslService()
{
    m_signInWork.reset(); // What it was told to do is done.
    m_http.cancel();
    if (m_logbook) { m_logbook->removeService(this); }
}

void EqslService::cancel()
{
    ++m_turn;
    m_http.cancel();
    m_timer.stop();
    m_busy = false;
    if (const std::unique_ptr<Trial> trial = std::move(m_trial)) {
        trial->answer(refusal(tr("The eQSL sign-in changed meanwhile. Try again.")));
    }
}

void EqslService::use(const std::optional<SignIn>& signIn, bool replaced)
{
    cancel();
    m_signIn = signIn;
    m_replaced = m_replaced || replaced;
    m_refused = false;
    m_unknown.clear();
    m_notRead.clear();
    m_readAfter = {};
    m_one = 0;
    m_checkNow = false;
    work();
}

// The user is a part of the secret, so another user with the same password is
// tried.
ServiceQueue::Key EqslService::key() const
{
    return {QString::fromLatin1(EqslLog::kDestination),
            m_signIn ? QString(m_signIn->user + u'\n' + m_signIn->secret) : QString(), m_refused};
}

void EqslService::work()
{
    if (m_busy) {
        m_again = true;
    } else if (m_loaded && m_signIn) {
        m_timer.start(0);
    }
}

std::optional<EqslService::Look> EqslService::lookIn(LogbookStore& store, const ServiceQueue::Key& key, const QDateTime& now)
{
    EqslLog log(store);
    const QString service = QString::fromLatin1(EqslLog::kService);
    Look out;
    const std::optional<bool> on = log.isOn();
    if (!on) { return std::nullopt; }
    out.on = *on;
    const auto look = ServiceQueue(store, service, QString::fromLatin1(EqslLog::kDestination), key).look(now);
    const auto places = log.places();
    if (!look || !places) { return std::nullopt; }
    out.status = look->status;
    out.due = look->next.has_value();
    out.places = *places;
    QStringList nicknames;
    for (const EqslLog::Place& place : *places) {
        if (!place.nickname.isEmpty() && !nicknames.contains(place.nickname)) { nicknames << place.nickname; }
    }
    if (nicknames.isEmpty()) { nicknames << QString(); }
    for (const QString& nickname : std::as_const(nicknames)) {
        const auto inbox = ServiceQueue(store, service, EqslLog::inbox(nickname), key).look(now);
        const auto since = log.since(nickname);
        if (!inbox || !since) { return std::nullopt; }
        out.inboxes.append({nickname, *since, inbox->status});
    }
    return out;
}

void EqslService::step()
{
    if (m_busy || !m_loaded || !m_signIn || !m_logbook) { return; }
    m_busy = true;
    m_again = false;
    if (m_outcome) {
        writeOutcome();
        return;
    }
    using Found = std::optional<Look>;
    const bool replaced = std::exchange(m_replaced, false);
    m_logbook->worker()->ask<Found>(this, [key = key(), account = accountOf(*m_signIn), now = m_now(), replaced](LogbookStore& store) -> Found {
        if (replaced && !ServiceQueue(store, QString::fromLatin1(EqslLog::kService), key.account, key).signInReplaced()) {
            return std::nullopt;
        }
        EqslLog log(store);
        if (!log.useAccount(account)) { return std::nullopt; } // Before anything goes to it.
        const std::optional<bool> more = log.takeNew();
        if (!more) { return std::nullopt; }
        Found look = lookIn(store, key, now);
        if (look) { look->more = *more; }
        return look;
    }, [this, replaced, turn = m_turn](const Found& look) {
        if (replaced && !look) { m_replaced = true; }
        if (turn != m_turn) { return; }
        m_busy = false;
        if (!look) {
            m_timer.start(kLogRetryMs);
            return;
        }
        looked(*look);
    });
}

void EqslService::looked(const Look& look)
{
    m_refused = isSignInRefused(look.status.problem);
    if (m_refused) { return; } // Until there is another sign-in.
    if (look.more) {
        m_timer.start(0);
        return;
    }
    const bool canSend = look.on && look.due
        && std::any_of(look.places.cbegin(), look.places.cend(), [this](const EqslLog::Place& place) {
               return place.waiting > 0 && !place.nickname.isEmpty() && !m_unknown.contains(place.nickname);
           });
    if (canSend) {
        m_busy = true;
        using Found = std::optional<EqslLog::Batch>;
        m_logbook->worker()->ask<Found>(this, [unknown = m_unknown, most = m_one > 0 ? 1 : kMostInOne](LogbookStore& store) {
            return EqslLog(store).nextBatch(unknown, most);
        }, [this, look, turn = m_turn](const Found& batch) {
            if (turn != m_turn) { return; }
            m_busy = false;
            if (!batch) {
                m_timer.start(kLogRetryMs);
            } else if (batch->contacts.isEmpty()) {
                sleep(look); // What waits there was refused.
            } else {
                send(*batch);
            }
        });
        return;
    }
    sleep(look);
}

// Nothing to send: the inbox, when it is due, or nothing for a while.
void EqslService::sleep(const Look& look)
{
    const QDateTime now = m_now();
    const QDateTime night = lastNight(now);
    qint64 next = kMostSleepMs;
    const auto until = [&next, &now](const QDateTime& at) {
        if (at.isValid() && at > now) { next = std::min(next, now.msecsTo(at)); }
    };
    if (look.on) { until(look.status.nextAttempt); }
    for (const Look::Inbox& inbox : look.inboxes) {
        if (m_unknown.contains(inbox.nickname)) { continue; }
        const bool asked = m_checkNow && !m_checked.contains(inbox.nickname);
        const bool wait = inbox.status.nextAttempt.isValid() && inbox.status.nextAttempt > now;
        const bool stale = !inbox.status.lastSuccess.isValid() || inbox.status.lastSuccess < night
            || inbox.status.problem != ServiceProblem::None;
        const bool held = m_readAfter.isValid() && m_readAfter > now;
        if (asked || (stale && !wait && !held)) {
            checkInbox(inbox.nickname, asked && m_checkAll ? QString() : inbox.since);
            return;
        }
        until(inbox.status.nextAttempt);
    }
    until(m_readAfter);
    m_checkNow = false;
    until(night.addDays(1));
    m_timer.start(m_again ? 0 : int(next));
}

void EqslService::note(Outcome outcome)
{
    m_outcome = std::move(outcome);
    m_busy = true;
    writeOutcome();
}

void EqslService::writeOutcome()
{
    if (!m_logbook) { return; }
    m_logbook->worker()->ask<bool>(this, *m_outcome,
                                   [this, turn = m_turn](bool saved) {
        if (!saved) {
            // Whatever is in use by now: what eQSL has must not be sent again.
            m_notSaved = tr("The logbook could not note what eQSL answered. Nothing more is sent until it can.");
            if (turn == m_turn) { m_busy = false; }
            m_timer.start(kLogRetryMs);
            return;
        }
        m_notSaved.clear();
        m_outcome.reset();
        if (turn != m_turn) {
            work();
            return;
        }
        m_busy = false;
        m_timer.start(kBetweenMs);
    });
}

void EqslService::passwordRefused()
{
    m_refused = true;
    const ServiceQueue::Key mine = key();
    note([mine, now = m_now()](LogbookStore& store) {
        return ServiceQueue(store, QString::fromLatin1(EqslLog::kService), mine.account, mine)
            .failed({}, ServiceProblem::PasswordRefused, now);
    });
}

QNetworkRequest EqslService::requestFor(const QUrl& url) const
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("NereusSDR"));
    return request;
}

QByteArray EqslService::fileOf(const QVector<QByteArray>& contacts, const QString& nickname)
{
    // Only what eQSL uses. A comment is the operator's own.
    static const QStringList kSent{QStringLiteral("CALL"), QStringLiteral("QSO_DATE"), QStringLiteral("TIME_ON"),
                                   QStringLiteral("BAND"), QStringLiteral("FREQ"), QStringLiteral("MODE"),
                                   QStringLiteral("SUBMODE"), QStringLiteral("RST_SENT"), QStringLiteral("PROP_MODE"),
                                   QStringLiteral("SAT_NAME"), QStringLiteral("SAT_MODE"), QStringLiteral("MY_CNTY"),
                                   QStringLiteral("MY_GRIDSQUARE")};
    const auto field = [](const QString& name, const QString& value) {
        const QByteArray bytes = value.toUtf8();
        return '<' + name.toLatin1() + ':' + QByteArray::number(bytes.size()) + '>' + bytes + ' ';
    };
    QByteArray out = "NereusSDR " + field(QStringLiteral("PROGRAMID"), QStringLiteral("NereusSDR")) + "<EOH>\r\n";
    for (const QByteArray& contact : contacts) {
        const QMap<QString, QString> fields = LogbookStore::fieldsIn(contact);
        for (const QString& name : kSent) {
            if (const QString value = fields.value(name).simplified(); !value.isEmpty()) { out += field(name, value); }
        }
        out += field(QStringLiteral("APP_EQSL_QTH_NICKNAME"), nickname) + "<EOR>\r\n";
    }
    return out;
}

EqslService::Answer EqslService::readAnswer(const QByteArray& page, const QVector<QByteArray>& contacts)
{
    using Kind = Answer::Kind;
    static const QRegularExpression result(QStringLiteral("\\bResult:\\s*(\\d{1,9}) out of (\\d{1,9}) records? added\\b"),
                                           QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression rejected(QStringLiteral("\\bBad [A-Za-z]|\\bDate/Time in Future\\b"),
                                             QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression duplicate(QStringLiteral("\\bBad record:\\s*Duplicate\\s*$"),
                                              QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression day(QStringLiteral("\\bY=(\\d{4}) M=(\\d{1,2}) D=(\\d{1,2})\\b"));
    const QString text = plain(page);
    if (has(text, "No match on APP_EQSL_QTH_NICKNAME")) { return {Kind::UnknownNickname, {}}; }
    int duplicates = 0;
    QStringList bad;
    for (const QString& line : text.split(u'\n')) {
        const QString words = line.simplified();
        if (has(words, "Error:")) {
            // With a date it is about the account on that day, so about one
            // contact, and not about the password.
            const bool dated = has(words, "match on eQSL_User/eQSL_Pswd for date") || has(words, "match eQSL_User/eQSL_Pswd for date");
            if (!dated) { return {has(words, "No match on eQSL_User/eQSL_Pswd") ? Kind::PasswordRefused : Kind::Bad, {}}; }
            bad << words.mid(words.indexOf(QStringLiteral("Error:"), 0, Qt::CaseInsensitive));
        } else if (duplicate.match(words).hasMatch()) {
            ++duplicates;
        } else if (has(words, "Warning:") && rejected.match(words).hasMatch()) {
            bad << words.mid(words.indexOf(QStringLiteral("Warning:"), 0, Qt::CaseInsensitive));
        }
    }
    const int asked = int(contacts.size());
    auto results = result.globalMatch(text);
    if (!results.hasNext()) { return {}; }
    const QRegularExpressionMatch counts = results.next();
    const int added = counts.captured(1).toInt();
    if (results.hasNext() || counts.captured(2).toInt() != asked || added > asked) { return {}; }
    Answer out{Kind::Read, QStringList(asked, QString())};
    if (added + duplicates == asked && bad.isEmpty()) { return out; }
    if (asked == 1) {
        if (added == 1) { return {}; } // It says both.
        out.refusals[0] = bad.isEmpty() ? QStringLiteral("eQSL did not add it and gave no reason.") : bad.first();
        return out;
    }
    if (added + duplicates + bad.size() != asked) { return {Kind::Unsure, {}}; }
    // A warning has the date and what is wrong, and seldom the callsign.
    for (const QString& words : std::as_const(bad)) {
        const QRegularExpressionMatch date = day.match(words);
        QVector<int> named, dated;
        for (int at = 0; at < asked; ++at) {
            const QMap<QString, QString> fields = LogbookStore::fieldsIn(contacts.at(at));
            const QString call = fields.value(QStringLiteral("CALL")).trimmed();
            const QRegularExpression inWords("(?<![A-Z0-9/])" + QRegularExpression::escape(call) + "(?![A-Z0-9/])",
                                             QRegularExpression::CaseInsensitiveOption);
            const bool sameDay = date.hasMatch() && fields.value(QStringLiteral("QSO_DATE"))
                == date.captured(1) + date.captured(2).rightJustified(2, u'0') + date.captured(3).rightJustified(2, u'0');
            if (sameDay) { dated << at; }
            if (!call.isEmpty() && inWords.match(words).hasMatch() && (sameDay || !date.hasMatch())) { named << at; }
        }
        const QVector<int>& like = named.isEmpty() ? dated : named;
        const qsizetype alike = like.size();
        const int found = like.value(0);
        if (alike != 1 || !out.refusals.at(found).isEmpty()) { return {Kind::Unsure, {}}; }
        out.refusals[found] = words;
    }
    return out;
}

void EqslService::send(const EqslLog::Batch& batch)
{
    QVector<QByteArray> contacts;
    for (const ServiceQueue::Contact& contact : batch.contacts) { contacts << contact.adif; }
    const QByteArray boundary = "nereus-" + QUuid::createUuid().toByteArray(QUuid::WithoutBraces);
    QByteArray form;
    const auto part = [&form, &boundary](const QByteArray& head, const QByteArray& value) {
        form += "--" + boundary + "\r\nContent-Disposition: form-data; " + head + "\r\n\r\n" + value + "\r\n";
    };
    part("name=\"eqsl_user\"", m_signIn->user.toUtf8());
    part("name=\"eqsl_pswd\"", m_signIn->secret.toUtf8());
    part("name=\"Filename\"; filename=\"nereussdr.adi\"\r\nContent-Type: application/octet-stream", fileOf(contacts, batch.nickname));
    form += "--" + boundary + "--\r\n";
    QNetworkRequest request = requestFor(m_endpoint.resolved(QUrl(QStringLiteral("ImportADIF.cfm"))));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "multipart/form-data; boundary=" + boundary);
    m_busy = true;
    m_http.send(request, "POST", form, this, [this, batch, contacts, key = key()](const ServiceReply& reply) {
        using Kind = Answer::Kind;
        const QDateTime now = m_now();
        ServiceProblem problem = problemWith(reply);
        const Answer answer = problem == ServiceProblem::None ? readAnswer(reply.body, contacts) : Answer();
        const int count = int(contacts.size());
        if (problem == ServiceProblem::None && answer.kind == Kind::PasswordRefused) {
            passwordRefused();
            return;
        }
        if (answer.kind == Kind::UnknownNickname) {
            m_unknown.insert(batch.nickname);
            m_busy = false;
            m_timer.start(kBetweenMs);
            return;
        }
        if (answer.kind == Kind::Unsure) {
            // eQSL answers "Duplicate" for those that it took just now.
            m_one = count;
            m_busy = false;
            m_timer.start(kBetweenMs);
            return;
        }
        const QString service = id();
        const QString target = QString::fromLatin1(EqslLog::kDestination);
        if (answer.kind != Kind::Read) {
            if (problem == ServiceProblem::None) { problem = ServiceProblem::BadAnswer; }
            // One contact may be to blame. By itself it does not hold up the rest.
            if (problem == ServiceProblem::BadAnswer && count > 1) { m_one = count; }
            const ServiceQueue::Contact one = count == 1 ? batch.contacts.first() : ServiceQueue::Contact();
            note([=, after = reply.retryAfterSec](LogbookStore& store) {
                return ServiceQueue(store, service, target, key).failed(one, problem, now, after);
            });
            return;
        }
        m_one = std::max(0, m_one - count);
        QStringList refusals = answer.refusals;
        for (QString& words : refusals) {
            words = words.replace(m_signIn->secret, QStringLiteral("(password)")).left(kLongestReason);
        }
        note([=](LogbookStore& store) {
            QVector<ServiceQueue::Contact> taken;
            for (qsizetype at = 0; at < batch.contacts.size(); ++at) {
                if (refusals.at(at).isEmpty()) { taken << batch.contacts.at(at); }
            }
            if (!EqslLog(store).sent(taken, now)) { return false; }
            ServiceQueue queue(store, service, target, key);
            for (qsizetype at = 0; at < batch.contacts.size(); ++at) {
                const ServiceQueue::Contact& contact = batch.contacts.at(at);
                if (!(refusals.at(at).isEmpty() ? queue.sent(contact, now) : queue.refused(contact, refusals.at(at)))) {
                    return false;
                }
            }
            return true;
        });
    });
}

void EqslService::askInbox(const SignIn& signIn, const QString& nickname, const QString& since,
                           std::function<void(const ServiceReply&)> done)
{
    // A form has "+" for a space, so every value is written out in full.
    QByteArray form;
    const auto add = [&form](const char* name, const QString& value) {
        if (value.isEmpty()) { return; }
        form += (form.isEmpty() ? QByteArray() : QByteArray("&")) + name + '=' + QUrl::toPercentEncoding(value);
    };
    add("UserName", signIn.user);
    add("Password", signIn.secret);
    add("QTHNickname", nickname);
    add("RcvdSince", since);
    QNetworkRequest request = requestFor(m_endpoint.resolved(QUrl(QStringLiteral("DownloadInBox.cfm"))));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    m_http.send(request, "POST", form, this, std::move(done));
}

QUrl EqslService::fileIn(const QByteArray& page, const QUrl& from)
{
    static const QRegularExpression link(QStringLiteral("href\\s*=\\s*[\"']?([^\"'\\s>]+\\.adi)[\"'\\s>]"),
                                         QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = link.match(QString::fromUtf8(page));
    if (!match.hasMatch()) { return {}; }
    const QUrl file = from.resolved(QUrl(match.captured(1).replace(QStringLiteral("&amp;"), QStringLiteral("&"))));
    const bool same = file.scheme() == from.scheme() && file.host() == from.host() && file.port() == from.port();
    return same && ServiceHttp::isAllowed(file) ? file : QUrl();
}

void EqslService::checkInbox(const QString& nickname, const QString& since)
{
    m_busy = true;
    m_checked.insert(nickname);
    m_since = since;
    askInbox(*m_signIn, nickname, since, [this, nickname, began = m_now()](const ServiceReply& reply) {
        const ServiceProblem problem = problemWith(reply);
        if (problem != ServiceProblem::None) {
            inboxFailed(nickname, problem, reply.retryAfterSec);
            return;
        }
        const QString text = plain(reply.body);
        if (has(text, "No such Username/Password found")) {
            passwordRefused();
            return;
        }
        if (has(text, "No such Callsign found") && !nickname.isEmpty()) {
            m_unknown.insert(nickname);
            m_busy = false;
            m_timer.start(kBetweenMs);
            return;
        }
        if (has(text, "You have no log entries")) {
            inboxDone(nickname, began, {});
            return;
        }
        const QUrl file = fileIn(reply.body, m_endpoint.resolved(QUrl(QStringLiteral("DownloadInBox.cfm"))));
        if (file.isEmpty() || file.toString(QUrl::FullyDecoded).contains(m_signIn->secret)) {
            inboxFailed(nickname, ServiceProblem::BadAnswer);
            return;
        }
        if (!m_logbook) { return; }
        m_http.fetch(requestFor(file), "GET", {}, m_logbook->places().stateFolder, this, [this, nickname, began](const ServiceReply& reply) {
            const ServiceProblem problem = problemWith(reply);
            if (problem != ServiceProblem::None || !isWhole(reply)) {
                inboxFailed(nickname, problem == ServiceProblem::None ? ServiceProblem::BadAnswer : problem,
                            problem == ServiceProblem::AnswerTooLarge ? kTooLargeSec : reply.retryAfterSec);
                return;
            }
            readFile(nickname, began, reply);
        });
    });
}

void EqslService::readFile(const QString& nickname, const QDateTime& began, const ServiceReply& file)
{
    if (!m_logbook) { return; }
    // On the log's thread and in parts: the first file can hold years of them.
    applyConfirmations(m_logbook, LogSource::Eqsl, recordsIn(AnswerFile(file.file)), this,
                       [this, nickname, began, turn = m_turn](const ConfirmationReport& report) {
        if (turn != m_turn) { return; }
        if (report.problem.isEmpty()) {
            inboxDone(nickname, began, report);
            return;
        }
        // The same file is asked for again, and what is marked stays so.
        m_notRead = tr("The confirmations from eQSL could not be saved. They are asked for again later. %1").arg(report.problem);
        m_readAfter = m_now().addSecs(kReadRetrySec);
        note([nickname, since = m_since](LogbookStore& store) { return EqslLog(store).setSince(nickname, since); });
    });
}

void EqslService::inboxFailed(const QString& nickname, ServiceProblem problem, int retryAfterSec)
{
    // The next try is from the same time, also when that was the beginning.
    note([nickname, problem, retryAfterSec, since = m_since, key = key(), now = m_now()](LogbookStore& store) {
        return EqslLog(store).setSince(nickname, since) && ServiceQueue(store, QString::fromLatin1(EqslLog::kService), EqslLog::inbox(nickname), key)
            .failed({}, problem, now, retryAfterSec);
    });
}

void EqslService::inboxDone(const QString& nickname, const QDateTime& began, const ConfirmationReport& report)
{
    m_notRead.clear();
    m_readAfter = {};
    m_confirmed = report.confirmed;
    m_notInLog = report.unmatched;
    const QString since = began.toUTC().addSecs(-kOverlapSec).toString(QStringLiteral("yyyyMMddHHmm"));
    note([nickname, since, key = key(), now = m_now()](LogbookStore& store) {
        return EqslLog(store).setSince(nickname, since)
            && ServiceQueue(store, QString::fromLatin1(EqslLog::kService), EqslLog::inbox(nickname), key).sent({}, now);
    });
}

void EqslService::request(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString what = request.value("do").toString();
    if (what == "state") {
        tellState(std::move(answer));
    } else if (what == "test" || what == "signIn") {
        trySignIn(request, what == "signIn", device, std::move(answer));
    } else if (what == "signOut") {
        signOut(device, std::move(answer));
    } else if (what == "set") {
        changeSettings(request, device, std::move(answer));
    } else if (what == "retry" || what == "checkInbox") {
        if (!m_signIn) {
            answer(refusal(tr("Sign in to eQSL first.")));
        } else if (m_refused) {
            answer(refusal(tr("eQSL refused the password. Enter it again.")));
        } else if (what == "retry") {
            retry(std::move(answer));
        } else {
            m_checkNow = true;
            m_checkAll = request.value("all").toBool();
            m_checked.clear();
            work();
            answer({{"ok", true}});
        }
    } else {
        answer(refusal(tr("eQSL does not know that request.")));
    }
}

void EqslService::retry(std::function<void(QJsonObject)> answer)
{
    m_unknown.clear();
    m_checkNow = true;
    m_checkAll = false;
    m_checked.clear();
    m_logbook->worker()->ask<bool>(this, [key = key()](LogbookStore& store) {
        return ServiceQueue(store, QString::fromLatin1(EqslLog::kService), QString::fromLatin1(EqslLog::kDestination), key).retry();
    }, [this, answer = std::move(answer)](bool saved) {
        work();
        answer(saved ? QJsonObject{{"ok", true}} : refusal(tr("The logbook could not be changed. Try again in a moment.")));
    });
}

QString EqslService::problemIn(const Look& look) const
{
    const int waiting = look.status.waiting;
    if (m_refused || isSignInRefused(look.status.problem)) { return problemText(id(), ServiceProblem::PasswordRefused, waiting); }
    if (!m_notSaved.isEmpty()) { return m_notSaved; }
    if (!m_notRead.isEmpty()) { return m_notRead; }
    if (look.on && look.status.problem != ServiceProblem::None) { return problemText(id(), look.status.problem, waiting); }
    for (const Look::Inbox& inbox : look.inboxes) {
        if (inbox.status.problem != ServiceProblem::None) { return problemText(id(), inbox.status.problem, waiting); }
    }
    for (const EqslLog::Place& place : look.places) {
        if (!m_unknown.contains(place.nickname)) { continue; }
        const QString words = tr("eQSL has no location with the nickname %1. Check it in Setup.").arg(place.nickname);
        return place.waiting > 0 ? words + u' ' + countOf(place.waiting) + tr(" Nothing is lost.") : words;
    }
    for (const EqslLog::Place& place : look.places) {
        if (!look.on || !place.nickname.isEmpty() || place.waiting == 0) { continue; }
        return (place.name.isEmpty()
            ? tr("Contacts without a location have no eQSL nickname, so they are not sent. Enter one in Setup.")
            : tr("The location %1 has no eQSL nickname, so its contacts are not sent. Enter one in Setup.").arg(place.name))
            + u' ' + countOf(place.waiting) + tr(" Nothing is lost.");
    }
    if (look.on && look.status.refused > 0) {
        return look.status.refused == 1 ? tr("eQSL did not take 1 contact. Correct it in the log and try again.")
                                        : tr("eQSL did not take %1 contacts. Correct them in the log and try again.").arg(look.status.refused);
    }
    return {};
}

void EqslService::tellState(std::function<void(QJsonObject)> answer)
{
    if (!m_logbook) {
        answer(refusal(tr("The logbook is not open. Try again in a moment.")));
        return;
    }
    struct Read {
        std::optional<Look> look;
        std::optional<QVector<ServiceQueue::Refusal>> refusals;
        std::optional<int> older;
        std::optional<ServiceLog::Before> before;
    };
    const QDateTime now = m_now();
    m_logbook->worker()->ask<Read>(this, [key = key(), now](LogbookStore& store) {
        Read read;
        read.look = lookIn(store, key, now);
        read.refusals = ServiceQueue(store, QString::fromLatin1(EqslLog::kService), QString::fromLatin1(EqslLog::kDestination),
                                     key).refusals();
        EqslLog log(store);
        read.older = log.older(ServiceLog::dayOf(now));
        read.before = log.before();
        return read;
    }, [this, answer = std::move(answer)](const Read& read) {
        if (!read.look) {
            answer(refusal(tr("The logbook could not be read. Try again in a moment.")));
            return;
        }
        const Look& look = *read.look;
        const QString problem = m_signIn ? problemIn(look) : QString();
        const bool stopped = m_refused || isSignInRefused(look.status.problem) || !m_notSaved.isEmpty();
        bool trouble = !m_notRead.isEmpty() || (look.on && look.status.problem != ServiceProblem::None);
        QDateTime inboxAt;
        for (const Look::Inbox& inbox : look.inboxes) {
            trouble = trouble || inbox.status.problem != ServiceProblem::None;
            if (inbox.status.lastSuccess.isValid() && (!inboxAt.isValid() || inbox.status.lastSuccess < inboxAt)) {
                inboxAt = inbox.status.lastSuccess;
            }
        }
        QJsonArray places;
        for (const EqslLog::Place& place : look.places) {
            places.append(QJsonObject{{"location", place.name}, {"nickname", place.nickname}, {"waiting", place.waiting},
                                      {"unknown", m_unknown.contains(place.nickname)}});
        }
        QJsonArray refused;
        for (const ServiceQueue::Refusal& one : read.refusals.value_or(QVector<ServiceQueue::Refusal>())) {
            refused.append(QJsonObject{{"uid", one.uid.toString(QUuid::WithoutBraces)}, {"call", one.call},
                                       {"attempts", one.attempts}, {"reason", one.reason}});
        }
        // Without anything to wait for, only the operator can put it right.
        const QString state = !m_signIn            ? QStringLiteral("off")
            : stopped                              ? QStringLiteral("broken")
            : trouble                              ? QStringLiteral("waiting")
            : !problem.isEmpty()                   ? QStringLiteral("broken")
            : !look.on                             ? QStringLiteral("off")
            : look.status.waiting > 0              ? QStringLiteral("waiting")
                                                   : QStringLiteral("ok");
        QJsonObject out{{"ok", true}, {"service", id()}, {"signedIn", m_signIn.has_value()},
                        {"canSignIn", m_signIns && m_signIns->canWrite()}, {"enabled", look.on}, {"state", state},
                        {"problem", problem}, {"waiting", look.status.waiting}, {"refused", refused}, {"locations", places},
                        {"lastOk", timeIn(look.status.lastSuccess)}, {"nextTry", timeIn(look.status.nextAttempt)},
                        {"inboxAt", timeIn(inboxAt)}, {"confirmed", m_confirmed}, {"notInLog", m_notInLog}};
        if (read.older) { out.insert("older", *read.older); }
        if (read.before) {
            out.insert("before", read.before->contacts);
            out.insert("beforeDay", read.before->day.isValid() ? read.before->day.date().toString(Qt::ISODate) : QString());
        }
        answer(out);
    });
}

void EqslService::changeSettings(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString no = tr("The Core could not change this. Nothing was changed.");
    const QString gone = tr("This device is no longer paired with the Core.");
    if (!m_logbook) {
        answer(refusal(no));
        return;
    }
    if (request.value("location").isString() && request.value("nickname").isString()) {
        const QString place = request.value("location").toString().trimmed();
        const QString nickname = request.value("nickname").toString().trimmed();
        if (nickname.size() > kLongestNickname || !isPlainText(nickname)) {
            answer(refusal(tr("That is not an eQSL nickname.")));
            return;
        }
        m_logbook->worker()->ask<QString>(this, [place, nickname, device, no, gone](LogbookStore& store) {
            if (device.isRemoved()) { return gone; }
            return EqslLog(store).setNickname(place, nickname) ? QString() : no;
        }, [this, nickname, answer](const QString& problem) {
            if (problem.isEmpty()) {
                m_unknown.remove(nickname);
                work();
            }
            answer(problem.isEmpty() ? QJsonObject{{"ok", true}} : refusal(problem));
        });
        return;
    }
    if (!request.value("enabled").isBool()) {
        answer(refusal(no));
        return;
    }
    const bool on = request.value("enabled").toBool();
    if (on && !m_signIn) {
        answer(refusal(tr("Sign in to eQSL first.")));
        return;
    }
    const std::optional<bool> older = request.value("older").isBool() ? std::optional(request.value("older").toBool()) : std::nullopt;
    m_logbook->worker()->ask<QJsonObject>(this, [on, older, device, no, gone, today = ServiceLog::dayOf(m_now())](LogbookStore& store) {
        EqslLog log(store);
        if (device.isRemoved()) { return refusal(gone); }
        if (on && !older) {
            const std::optional<int> count = log.older(today);
            if (!count) { return refusal(no); }
            QJsonObject ask = refusal(QStringLiteral("Choose whether to start from today or to send the older contacts too."));
            ask.insert("needsStart", true);
            ask.insert("older", *count);
            return ask;
        }
        return (on ? log.turnOn(today, *older) : log.turnOff()) ? QJsonObject{{"ok", true}} : refusal(no);
    }, [this, answer](const QJsonObject& out) {
        work();
        answer(out);
    });
}

void EqslService::trySignIn(const QJsonObject& request, bool keep, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    auto trial = std::make_unique<Trial>();
    trial->keep = keep;
    trial->inUse = !keep && !request.contains("user") && !request.contains("password");
    trial->signIn = trial->inUse ? m_signIn.value_or(SignIn())
                                 : SignIn{request.value("user").toString().trimmed(), request.value("password").toString(), {}};
    trial->device = device;
    trial->answer = answer;
    const SignIn& signIn = trial->signIn;
    if (signIn.user.isEmpty() || signIn.secret.isEmpty() || signIn.user.size() > kLongestSignIn
        || signIn.secret.size() > kLongestSignIn || !isPlainText(signIn.user + signIn.secret)) {
        answer(refusal(tr("Enter your eQSL username and password.")));
        return;
    }
    if (trial->inUse && m_refused) {
        answer(refusal(tr("eQSL refused the password. Enter it again.")));
        return;
    }
    if (keep && (!m_signIns || !m_signIns->canWrite())) {
        answer(refusal(tr("This Core has no safe place to keep a sign-in.")));
        return;
    }
    if (m_busy) {
        // "busy" tells a page to ask again by itself.
        answer({{"ok", false}, {"busy", true}, {"reason", tr("Something else is being done with eQSL. Try again in a moment.")}});
        return;
    }
    m_timer.stop();
    m_busy = true;
    m_trial = std::move(trial);
    // Nothing can have come since now, and asking adds no contact anywhere.
    askInbox(m_trial->signIn, {}, m_now().toUTC().toString(QStringLiteral("yyyyMMddHHmm")),
             [this](const ServiceReply& reply) { tried(reply); });
}

void EqslService::tried(const ServiceReply& reply)
{
    const std::shared_ptr<Trial> trial = std::move(m_trial);
    ServiceProblem problem = problemWith(reply);
    if (problem == ServiceProblem::None) {
        const QString text = plain(reply.body);
        const bool in = has(text, "You have no log entries")
            || !fileIn(reply.body, m_endpoint.resolved(QUrl(QStringLiteral("DownloadInBox.cfm")))).isEmpty();
        problem = has(text, "No such Username/Password found") || has(text, "No such Callsign found")
            ? ServiceProblem::PasswordRefused : in ? ServiceProblem::None : ServiceProblem::BadAnswer;
    }
    if (problem != ServiceProblem::None || !trial->keep) {
        m_busy = false;
        if (problem == ServiceProblem::PasswordRefused && m_signIn && !m_refused && m_signIn->user == trial->signIn.user
            && m_signIn->secret == trial->signIn.secret) {
            passwordRefused();
        } else {
            work();
        }
        if (problem == ServiceProblem::None) {
            trial->answer({{"ok", true}});
            return;
        }
        m_logbook->worker()->ask<int>(this, [key = key(), now = m_now()](LogbookStore& store) {
            const auto look = lookIn(store, key, now);
            return look ? look->status.waiting : -1;
        }, [this, trial, problem](int waiting) { trial->answer(refusal(problemText(id(), problem, waiting))); });
        return;
    }
    m_signInWork->write(id(), trial->signIn, [trial] { return !trial->device.isRemoved(); },
                        [this, trial, turn = m_turn](bool saved) {
        if (!saved) {
            if (turn == m_turn) { m_busy = false; }
            work();
            trial->answer(refusal(m_signIn
                ? tr("The Core could not keep this sign-in. The one from before is still in use.")
                : tr("The Core could not keep this sign-in.")));
            return;
        }
        // Before use(), which begins to send.
        m_logbook->worker()->ask<bool>(this, [account = accountOf(trial->signIn)](LogbookStore& store) {
            return EqslLog(store).useAccount(account).value_or(false);
        }, [trial](bool isNew) { trial->answer({{"ok", true}, {"newAccount", isNew}}); });
        use(trial->signIn, true);
        // It may be another account, so its whole inbox is read once.
        m_checkNow = true;
        m_checkAll = true;
        m_checked.clear();
    });
}

void EqslService::signOut(const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString no = tr("The Core could not remove the sign-in.");
    if (!m_signInWork) {
        answer(refusal(no));
        return;
    }
    // One that is being tried must not be kept after this.
    if (m_trial) { cancel(); }
    m_signInWork->forget(id(), [device] { return !device.isRemoved(); }, [this, no, answer](bool ok) {
        if (!ok) {
            work();
            answer(refusal(no));
            return;
        }
        use(std::nullopt, false);
        // Another sign-in later must not start sending by itself.
        m_logbook->worker()->ask<bool>(this, [](LogbookStore& store) { return EqslLog(store).turnOff(); },
                                       [answer](bool) { answer({{"ok", true}}); });
    });
}

} // namespace NereusSDR
