// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original LoTW client. No code is taken from another program.
//
// What LoTW is asked and what it says was learned from how these programs use
// it. It was not tried with LoTW itself.
//   QLog      service/lotw/Lotw.cpp: the address, "login" and "password", that
//             a first report has to name an early "qso_qslsince", "Username/
//             password incorrect" in a short page, that a whole report has
//             <EOH> and <APP_LoTW_EOF>, and 503 with Retry-After.
//   Wavelog   application/controllers/Lotw.php: the same words for a refused
//             password, and "Page Request Limit!".
//   CQRLOG    src/fImportLoTWWeb.pas: the same address, with a date alone.
// APP_LoTW_LASTQSL is named by the station logbook design, from LoTW's page for
// developers.
#include "LotwService.h"
#include "AnswerFile.h"
#include "LogbookService.h"
#include "LogbookWorker.h"
#include "core/LogbookStore.h"

#include <QJsonArray>
#include <QLocale>
#include <QRegularExpression>
#include <QTimeZone>

#include <algorithm>
#include <utility>

namespace NereusSDR {
namespace {

// LoTW makes the report while it is waited for, which can take minutes.
constexpr int kMostLeftOut = 100; // Those that are named.
constexpr int kQuietMs = 3 * 60 * 1000;
constexpr int kWholeMs = 10 * 60 * 1000;
constexpr int kBetweenMs = 500;               // From one request to the next.
constexpr int kLogRetryMs = 30 * 1000;        // When the log could not be used.
constexpr int kMostSleepMs = 10 * 60 * 1000;  // The clock may be set meanwhile.
constexpr int kReadRetrySec = 15 * 60;        // When confirmations could not be saved.
constexpr int kTooLargeSec = 24 * 60 * 60;   // It will be as large in an hour.
constexpr int kNightHour = 3;                 // Local. A day begins then.
constexpr int kLongestSignIn = 200;
constexpr int kLongestLocation = 200;
constexpr int kMostLocations = 500;
constexpr qsizetype kShortPage = 10000;       // From QLog: a longer one is a report.
constexpr qsizetype kHeadBytes = ServiceHttp::kHeadBytes; // The header of a report is in here,
constexpr qsizetype kTailBytes = ServiceHttp::kTailBytes; // and its last mark in the end.
constexpr int kAskAgainSec = 60 * 60;         // A computer with TQSL asks at least this often.
constexpr int kOfferedSec = kAskAgainSec + 15 * 60;
constexpr auto kBeginning = "1900-01-01";     // From QLog.

QJsonObject refusal(const QString& reason) { return {{"ok", false}, {"reason", reason}}; }

QString endingFor(int waiting)
{
    if (waiting <= 0) { return QStringLiteral(" No contacts are waiting."); }
    const QString count = QLocale(QLocale::English, QLocale::UnitedStates).toString(waiting);
    return (waiting == 1 ? QStringLiteral(" 1 contact is waiting.") : QStringLiteral(" %1 contacts are waiting.").arg(count))
        + QStringLiteral(" Nothing is lost.");
}

QString timeIn(const QDateTime& at) { return at.isValid() ? at.toUTC().toString(Qt::ISODate) : QString(); }

QString countOf(int contacts)
{
    return contacts == 1 ? QStringLiteral("1 contact")
                         : QStringLiteral("%1 contacts").arg(QLocale(QLocale::English, QLocale::UnitedStates).toString(contacts));
}

// As far as TQSL tells.
QString wordsFor(const LotwLog::LeftOut& left)
{
    QStringList out;
    if (left.all > 0) { out << QStringLiteral("TQSL left out %1.").arg(countOf(left.all)); }
    if (left.some > 0) { out << QStringLiteral("TQSL left out some of %1 and does not say which.").arg(countOf(left.some)); }
    if (out.isEmpty()) { return {}; }
    return out.join(u' ') + (left.all + left.some == 1 ? QStringLiteral(" LoTW had it already, or it is outside the dates of your certificate.")
                                                       : QStringLiteral(" LoTW had them already, or they are outside the dates of your certificate."));
}

QDateTime lastNight(const QDateTime& now)
{
    const QDateTime tonight(now.date(), QTime(kNightHour, 0), now.timeZone());
    return tonight <= now ? tonight : tonight.addDays(-1);
}

// What only one of them says is no difference. A grid can be longer than another.
bool isSameStation(const LotwLog::Station& a, const LotwLog::Station& b)
{
    const auto fits = [](const QString& one, const QString& other) {
        const qsizetype size = std::min(one.size(), other.size());
        return size == 0 || one.left(size).compare(other.left(size), Qt::CaseInsensitive) == 0;
    };
    return (a.callsign.isEmpty() || b.callsign.isEmpty() || a.callsign.compare(b.callsign, Qt::CaseInsensitive) == 0)
        && fits(a.grid, b.grid);
}

bool isPlainText(const QString& value)
{
    return std::none_of(value.cbegin(), value.cend(), [](QChar c) { return c.category() == QChar::Other_Control; });
}

bool hasTag(const QByteArray& report, const char* name)
{
    const QRegularExpression tag(QStringLiteral("<\\s*%1\\s*[:>]").arg(QLatin1StringView(name)),
                                 QRegularExpression::CaseInsensitiveOption);
    return tag.match(QString::fromLatin1(report)).hasMatch();
}

} // namespace

// What the log says.
struct LotwService::Look {
    bool on{false};
    QVector<LotwLog::Place> places;
    QVector<LotwLog::Course> courses;
    QVector<ServiceQueue::Refusal> refusals;
    QString since;
    ServiceQueue::Status reading; // The confirmations.
    int waiting{0};               // Without those that are never to be sent.
};

struct LotwService::Trial {
    SignIn signIn;
    bool keep{false};
    LogDevice device;
    Answer answer;
};

LotwService::LotwService(LogbookService* logbook, std::unique_ptr<SignInStore> signIns, QObject* parent)
    : QObject(parent), m_logbook(logbook), m_signIns(std::move(signIns)), m_now([] { return QDateTime::currentDateTime(); }),
      m_endpoint(QStringLiteral("https://lotw.arrl.org/lotwuser/lotwreport.adi")),
      m_http(kQuietMs, ServiceHttp::kMaxBytes, kWholeMs)
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &LotwService::step);
    if (logbook) {
        logbook->addService(this);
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

LotwService::~LotwService()
{
    m_signInWork.reset(); // What it was told to do is done.
    m_http.cancel();
    if (m_logbook) { m_logbook->removeService(this); }
}

void LotwService::cancel()
{
    ++m_turn;
    m_http.cancel();
    m_timer.stop();
    m_busy = false;
    if (const std::unique_ptr<Trial> trial = std::move(m_trial)) {
        trial->answer(refusal(tr("The LoTW sign-in changed meanwhile. Try again.")));
    }
}

void LotwService::use(const std::optional<SignIn>& signIn, bool replaced)
{
    cancel();
    m_signIn = signIn;
    m_replaced = m_replaced || replaced;
    m_refused = false;
    m_notRead.clear();
    m_readAfter = {};
    m_checkNow = false;
    work();
}

// The user is a part of the secret, so another user with the same password is
// tried. The account is not the place where contacts go: those need no password.
ServiceQueue::Key LotwService::key() const
{
    return {QStringLiteral("https://lotw.arrl.org/lotwuser"),
            m_signIn ? QString(m_signIn->user + u'\n' + m_signIn->secret) : QString(), m_refused};
}

void LotwService::work()
{
    if (m_busy) {
        m_again = true;
    } else if (m_loaded && (m_signIn || m_outcome)) {
        m_timer.start(0);
    }
}

std::optional<LotwService::Look> LotwService::lookIn(LogbookStore& store, const ServiceQueue::Key& key, const QDateTime& now)
{
    LotwLog log(store);
    const auto on = log.isOn();
    const auto places = log.places();
    const auto courses = log.courses(now, lastNight(now));
    const auto since = log.since();
    const auto refusals = ServiceQueue(store, QString::fromLatin1(LotwLog::kService),
                                       QString::fromLatin1(LotwLog::kDestination)).refusals();
    const auto reading = ServiceQueue(store, QString::fromLatin1(LotwLog::kService),
                                      QString::fromLatin1(LotwLog::kConfirmations), key).look(now);
    if (!on || !places || !courses || !since || !refusals || !reading) { return std::nullopt; }
    Look out{*on, *places, *courses, *refusals, *since, reading->status, 0};
    for (const LotwLog::Place& place : *places) {
        const bool never = place.tqsl && place.tqsl->isEmpty();
        if (!never) { out.waiting += place.waiting; }
    }
    return out;
}

void LotwService::step()
{
    if (m_busy || !m_loaded || !m_logbook || (!m_signIn && !m_outcome)) { return; }
    m_busy = true;
    m_again = false;
    if (m_outcome) {
        writeOutcome();
        return;
    }
    using Found = std::optional<Look>;
    const bool replaced = std::exchange(m_replaced, false);
    m_logbook->worker()->ask<Found>(this, [key = key(), now = m_now(), replaced](LogbookStore& store) -> Found {
        if (replaced && !ServiceQueue(store, QString::fromLatin1(LotwLog::kService),
                                      QString::fromLatin1(LotwLog::kConfirmations), key).signInReplaced()) {
            return std::nullopt;
        }
        return lookIn(store, key, now);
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

void LotwService::looked(const Look& look)
{
    m_refused = isSignInRefused(look.reading.problem);
    if (m_refused) { return; } // Until there is another sign-in.
    const QDateTime now = m_now();
    const QDateTime night = lastNight(now);
    const QDateTime next = look.reading.nextAttempt;
    const bool wait = (next.isValid() && next > now) || (m_readAfter.isValid() && m_readAfter > now);
    const bool stale = !look.reading.lastSuccess.isValid() || look.reading.lastSuccess < night
        || look.reading.problem != ServiceProblem::None || !m_notRead.isEmpty();
    if (m_checkNow || (stale && !wait)) {
        m_checkNow = false;
        check(look.since);
        return;
    }
    qint64 sleep = kMostSleepMs;
    for (const QDateTime& at : {next, m_readAfter, night.addDays(1)}) {
        if (at.isValid() && at > now) { sleep = std::min(sleep, now.msecsTo(at)); }
    }
    m_timer.start(m_again ? 0 : int(sleep));
}

void LotwService::note(Outcome outcome)
{
    m_outcome = std::move(outcome);
    m_busy = true;
    writeOutcome();
}

void LotwService::writeOutcome()
{
    if (!m_logbook) { return; }
    m_logbook->worker()->ask<bool>(this, *m_outcome, [this, turn = m_turn](bool saved) {
        if (!saved) {
            m_notSaved = tr("The logbook could not note what LoTW answered. It tries again.");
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

void LotwService::passwordRefused()
{
    m_refused = true;
    note([key = key(), now = m_now()](LogbookStore& store) {
        return ServiceQueue(store, QString::fromLatin1(LotwLog::kService), QString::fromLatin1(LotwLog::kConfirmations), key)
            .failed({}, ServiceProblem::PasswordRefused, now);
    });
}

QString LotwService::lastDateIn(const QByteArray& report)
{
    static const QRegularExpression tag(QStringLiteral("<APP_LoTW_LASTQSL:\\d{1,3}(?::[^>]*)?>\\s*(\\d{4}-\\d{2}-\\d{2}(?: \\d{2}:\\d{2}:\\d{2})?)"),
                                        QRegularExpression::CaseInsensitiveOption);
    const QByteArray head = report.left(kHeadBytes);
    const QString date = tag.match(QString::fromLatin1(head.left(std::max<qsizetype>(0, head.toUpper().indexOf("<EOH>"))))).captured(1);
    return QDate::fromString(date.left(10), Qt::ISODate).isValid() ? date : QString();
}

// None when there is a report to read.
ServiceProblem LotwService::problemIn(const ServiceReply& reply)
{
    if (reply.failure == ServiceReply::Failure::NoAnswer || reply.status == 408 || reply.status == 429
        || reply.status >= 500) { return ServiceProblem::NoAnswer; }
    if (reply.failure == ServiceReply::Failure::TooLarge) { return ServiceProblem::AnswerTooLarge; }
    if (reply.failure == ServiceReply::Failure::NoRoom) { return ServiceProblem::StorageFull; }
    if (reply.status != 200) { return ServiceProblem::BadAnswer; }
    // One in a file has only its two ends here, which say all of this.
    const qint64 size = reply.file ? reply.size : reply.body.size();
    const QByteArray head = reply.file ? reply.head : reply.body.left(kHeadBytes);
    const QByteArray tail = reply.file ? reply.tail : reply.body.right(kTailBytes);
    // A page to sign in has status 200 as well. A comment in a report can hold
    // any words, so only a page that is none is looked at for them.
    if (hasTag(head, "EOH")) { return hasTag(tail, "APP_LoTW_EOF") ? ServiceProblem::None : ServiceProblem::BadAnswer; }
    if (head.contains("Page Request Limit")) { return ServiceProblem::NoAnswer; }
    return size < kShortPage && head.toLower().contains("username/password incorrect")
        ? ServiceProblem::PasswordRefused : ServiceProblem::BadAnswer;
}

void LotwService::askReport(const SignIn& signIn, const QString& since, bool toFile, std::function<void(const ServiceReply&)> done)
{
    QByteArray query;
    const auto add = [&query](const char* name, const QString& value) {
        query += (query.isEmpty() ? QByteArray() : QByteArray("&")) + name + '=' + QUrl::toPercentEncoding(value);
    };
    add("login", signIn.user);
    add("password", signIn.secret);
    add("qso_query", QStringLiteral("1"));
    add("qso_qsl", QStringLiteral("yes"));
    // The day alone, as the other programs send it. What came earlier that day
    // is marked already.
    add("qso_qslsince", since.isEmpty() ? QString::fromLatin1(kBeginning) : since.left(10));
    QUrl url = m_endpoint;
    url.setQuery(QString::fromLatin1(query), QUrl::StrictMode);
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("NereusSDR"));
    if (toFile && m_logbook) {
        m_http.fetch(request, "GET", {}, m_logbook->places().stateFolder, this, std::move(done));
    } else {
        m_http.send(request, "GET", {}, this, std::move(done));
    }
}

void LotwService::check(const QString& since)
{
    m_busy = true;
    askReport(*m_signIn, since, true, [this](const ServiceReply& reply) {
        const ServiceProblem problem = problemIn(reply);
        if (problem == ServiceProblem::PasswordRefused) {
            passwordRefused();
        } else if (problem != ServiceProblem::None) {
            checkFailed(problem, problem == ServiceProblem::AnswerTooLarge ? kTooLargeSec : reply.retryAfterSec);
        } else {
            readReport(reply);
        }
    });
}

// The one place where confirmations go into the log. This form of
// applyConfirmations is the Core's own, which also keeps those that fit no
// contact or several.
void LotwService::takeIn(const NextConfirmations& next, std::function<void(ConfirmationReport)> done)
{
    applyConfirmations(m_logbook, LogSource::Lotw, next, this, std::move(done));
}

void LotwService::readReport(const ServiceReply& report)
{
    if (!m_logbook) { return; }
    // On the log's thread and in parts: the first report can hold years of them.
    takeIn(recordsIn(AnswerFile(report.file)), [this, last = lastDateIn(report.head), turn = m_turn](const ConfirmationReport& result) {
        if (turn != m_turn) { return; }
        if (result.problem.isEmpty()) {
            checkDone(last, result);
            return;
        }
        // The date stays, so the same ones are asked for again.
        m_notRead = tr("The confirmations from LoTW could not be saved. They are asked for again later. %1").arg(result.problem);
        m_readAfter = m_now().addSecs(kReadRetrySec);
        m_busy = false;
        m_timer.start(kBetweenMs);
    });
}

void LotwService::checkFailed(ServiceProblem problem, int retryAfterSec)
{
    note([problem, retryAfterSec, key = key(), now = m_now()](LogbookStore& store) {
        return ServiceQueue(store, QString::fromLatin1(LotwLog::kService), QString::fromLatin1(LotwLog::kConfirmations), key)
            .failed({}, problem, now, retryAfterSec);
    });
}

void LotwService::checkDone(const QString& last, const ConfirmationReport& report)
{
    m_notRead.clear();
    m_readAfter = {};
    m_confirmed = report.confirmed;
    m_notInLog = report.unmatched;
    note([last, key = key(), now = m_now()](LogbookStore& store) {
        // A report with nothing in it may name no date. Then the one from
        // before is still right.
        return (last.isEmpty() || LotwLog(store).setSince(last))
            && ServiceQueue(store, QString::fromLatin1(LotwLog::kService), QString::fromLatin1(LotwLog::kConfirmations), key)
                   .sent({}, now);
    });
}

void LotwService::request(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString what = request.value("do").toString();
    if (!m_logbook) {
        answer(refusal(tr("The logbook is not open. Try again in a moment.")));
    } else if (what == "state") {
        tellState(std::move(answer));
    } else if (what == "take") {
        lend(request, device, std::move(answer));
    } else if (what == "report") {
        settle(request, device, std::move(answer));
    } else if (what == "since") {
        readSince(request, device, std::move(answer));
    } else if (what == "test" || what == "signIn") {
        trySignIn(request, what == "signIn", device, std::move(answer));
    } else if (what == "signOut") {
        signOut(device, std::move(answer));
    } else if (what == "set") {
        changeSettings(request, device, std::move(answer));
    } else if (what == "retry") {
        retry(request.value("leftOut").toBool(), device, std::move(answer));
    } else {
        answer(refusal(tr("LoTW does not know that request.")));
    }
}

void LotwService::fill(std::function<void()> then)
{
    m_logbook->worker()->inBatches(this, [](LogbookStore& store) { return LotwLog(store).takeNew().value_or(false); },
                                   std::move(then));
}

void LotwService::lend(const QJsonObject& request, const LogDevice& device, Answer answer)
{
    const QDateTime now = m_now();
    if (!request.value("tqsl").toBool(true)) {
        m_missing = now;
        answer({{"ok", true}, {"lease", ""}, {"waitSec", kAskAgainSec}});
        return;
    }
    std::optional<QStringList> locations;
    if (request.contains("locations")) {
        const QJsonArray named = request.value("locations").toArray();
        if (named.size() > kMostLocations) {
            answer(refusal(tr("These are too many TQSL locations.")));
            return;
        }
        locations.emplace();
        for (const QJsonValue& name : named) { locations->append(name.toString()); }
    } else {
        m_offered.insert(QString(), now);
    }
    m_offered.removeIf([&now](const auto& one) { return one.value().secsTo(now) > kOfferedSec; });
    // Whose station each of them is on that computer, when it says so.
    QHash<QString, LotwLog::Station> stations;
    for (const QJsonValue& one : request.value("stations").toArray()) {
        stations.insert(one["name"].toString(), {one["callsign"].toString().trimmed(), one["grid"].toString().trimmed()});
    }
    fill([this, locations, stations, device, answer] {
        if (!m_logbook) { return; }
        struct Offer {
            std::optional<LotwLog::Lot> lot;
            QString problem;
            std::optional<QVector<LotwLog::Course>> courses;
            std::optional<QStringList> locations; // Without another station's of the same name.
        };
        const QDateTime now = m_now();
        const QDateTime night = lastNight(now);
        m_logbook->worker()->ask<Offer>(this, [locations, stations, device, now, night](LogbookStore& store) {
            Offer out;
            out.locations = locations;
            if (device.isRemoved()) {
                out.problem = QStringLiteral("This device is no longer paired with the Core.");
                return out;
            }
            LotwLog log(store);
            if (out.locations && !stations.isEmpty()) {
                const std::optional<QVector<LotwLog::Place>> places = log.places();
                for (const LotwLog::Place& place : places.value_or(QVector<LotwLog::Place>())) {
                    if (!place.tqsl || !stations.contains(*place.tqsl)) { continue; }
                    const std::optional<LotwLog::Station> chosen = log.stationOf(place.name);
                    if (!chosen || !isSameStation(*chosen, stations.value(*place.tqsl))) { out.locations->removeAll(*place.tqsl); }
                }
                if (!store.error().isEmpty()) {
                    out.problem = store.error();
                    return out;
                }
            }
            out.lot = log.lend(now, night, out.locations);
            if (!out.lot && !store.error().isEmpty()) { out.problem = store.error(); }
            if (!out.lot) { out.courses = log.courses(now, night); }
            return out;
        }, [this, now, night, answer](const Offer& offer) {
            const std::optional<QStringList>& locations = offer.locations;
            if (locations) {
                for (const QString& name : *locations) { m_offered.insert(name, now); }
            }
            if (!offer.problem.isEmpty()) {
                answer(refusal(offer.problem));
            } else if (offer.lot) {
                const LotwLog::Lot& lot = *offer.lot;
                answer({{"ok", true}, {"lease", lot.lease.toString(QUuid::WithoutBraces)}, {"location", lot.tqsl},
                        {"contacts", lot.contacts}, {"adif", QString::fromUtf8(lot.adif)}, {"until", timeIn(lot.until)},
                        {"waitSec", 0}});
            } else {
                qint64 wait = std::min<qint64>(kAskAgainSec, now.secsTo(night.addDays(1)));
                for (const LotwLog::Course& course : offer.courses.value_or(QVector<LotwLog::Course>())) {
                    if (locations && !locations->contains(course.tqsl)) { continue; }
                    for (const QDateTime& at : {course.nextTry, course.lentUntil}) {
                        if (at.isValid() && at > now) { wait = std::min(wait, now.secsTo(at)); }
                    }
                }
                answer({{"ok", true}, {"lease", ""}, {"waitSec", std::max<qint64>(1, wait)}});
            }
        });
    });
}

void LotwService::settle(const QJsonObject& request, const LogDevice& device, Answer answer)
{
    const QUuid lease(request.value("lease").toString());
    const std::optional<TqslOutcome::Kind> kind = TqslOutcome::named(request.value("outcome").toString());
    if (lease.isNull() || !kind) {
        answer(refusal(tr("The Core could not read this report.")));
        return;
    }
    const QDateTime now = m_now();
    using Settled = std::optional<LotwLog::Settled>;
    m_logbook->worker()->ask<QJsonObject>(this, [lease, kind, device, now, night = lastNight(now)](LogbookStore& store) {
        if (device.isRemoved()) { return refusal(QStringLiteral("This device is no longer paired with the Core.")); }
        const Settled settled = LotwLog(store).settle(lease, *kind, now, night);
        if (!settled) { return refusal(QStringLiteral("The Core could not save this report. Try again in a moment.")); }
        return QJsonObject{{"ok", true}, {"counted", *settled == LotwLog::Settled::Done || *settled == LotwLog::Settled::Before}};
    }, std::move(answer));
}

void LotwService::readSince(const QJsonObject& request, const LogDevice& device, Answer answer)
{
    const QString date = request.value("date").toString().trimmed();
    if (!m_signIn) {
        answer(refusal(tr("Sign in to LoTW first.")));
        return;
    }
    if (m_refused) {
        answer(refusal(tr("LoTW refused the password. Enter it again.")));
        return;
    }
    if (!date.isEmpty() && !QDate::fromString(date, Qt::ISODate).isValid()) {
        answer(refusal(tr("That is not a date.")));
        return;
    }
    const bool named = request.value("date").isString();
    m_logbook->worker()->ask<bool>(this, [named, date, device](LogbookStore& store) {
        return !device.isRemoved() && (!named || LotwLog(store).setSince(date));
    }, [this, answer = std::move(answer)](bool ok) {
        if (!ok) {
            answer(refusal(tr("The Core could not change this. Nothing was changed.")));
            return;
        }
        m_checkNow = true;
        work();
        answer({{"ok", true}});
    });
}

void LotwService::retry(bool leftOut, const LogDevice& device, Answer answer)
{
    m_logbook->worker()->ask<bool>(this, [leftOut, device](LogbookStore& store) {
        return !device.isRemoved() && (leftOut ? LotwLog(store).sendLeftOut() : LotwLog(store).sendNow());
    }, [this, answer = std::move(answer)](bool ok) {
        if (!ok) {
            answer(refusal(tr("The logbook could not be changed. Try again in a moment.")));
            return;
        }
        m_checkNow = m_signIn.has_value() && !m_refused;
        work();
        answer({{"ok", true}});
    });
}

bool LotwService::isOffered(const QString& tqsl) const
{
    const QDateTime now = m_now();
    for (const QString& name : {tqsl, QString()}) {
        const QDateTime at = m_offered.value(name);
        if (at.isValid() && at.secsTo(now) <= kOfferedSec) { return true; }
    }
    return false;
}

QString LotwService::sendingProblem(const Look& look, bool& stopped) const
{
    using Kind = TqslOutcome::Kind;
    if (!look.on) { return {}; }
    for (const LotwLog::Course& course : look.courses) {
        if (!course.last || TqslOutcome::isSent(*course.last)) { continue; }
        stopped = *course.last != Kind::NoConnection && *course.last != Kind::UnexpectedAnswer && *course.last != Kind::TooLong;
        if (*course.last == Kind::CertificateExpired) {
            return problemText(id(), ServiceProblem::CertificateExpired, look.waiting);
        }
        if (*course.last == Kind::ProgramMissing) { return problemText(id(), ServiceProblem::ProgramMissing, look.waiting); }
        return TqslOutcome::words(*course.last) + endingFor(look.waiting);
    }
    for (const LotwLog::Place& place : look.places) {
        if (place.tqsl || place.waiting == 0) { continue; }
        stopped = true;
        return (place.name.isEmpty()
            ? tr("Contacts without a location have no TQSL location, so they are not sent. Choose one in Setup.")
            : tr("The location %1 has no TQSL location, so its contacts are not sent. Choose one in Setup.").arg(place.name))
            + endingFor(place.waiting);
    }
    for (const LotwLog::Course& course : look.courses) {
        if (course.ready == 0 || isOffered(course.tqsl)) { continue; }
        if (m_offered.isEmpty() && m_missing.isValid() && m_missing.secsTo(m_now()) <= kOfferedSec) {
            stopped = true;
            return problemText(id(), ServiceProblem::ProgramMissing, look.waiting);
        }
        return tr("Contacts for LoTW wait for a computer that runs NereusSDR and has TQSL with the location %1.").arg(course.tqsl)
            + endingFor(look.waiting);
    }
    if (const qsizetype refused = look.refusals.size(); refused > 0) {
        stopped = true;
        return refused == 1 ? tr("1 contact cannot go to LoTW. Correct it in the log and try again.")
                            : tr("%1 contacts cannot go to LoTW. Correct them in the log and try again.").arg(refused);
    }
    return {};
}

QString LotwService::readingProblem(const Look& look, bool& stopped) const
{
    if (!m_notSaved.isEmpty()) { return m_notSaved; }
    if (!m_signIn) { return {}; }
    if (m_refused || isSignInRefused(look.reading.problem)) {
        stopped = true;
        return problemText(id(), ServiceProblem::PasswordRefused, look.waiting);
    }
    if (!m_notRead.isEmpty()) { return m_notRead; }
    return problemText(id(), look.reading.problem, look.waiting);
}

void LotwService::tellState(Answer answer)
{
    fill([this, answer = std::move(answer)] {
        if (!m_logbook) { return; }
        struct Read {
            std::optional<Look> look;
            std::optional<int> older;
            std::optional<LotwLog::Before> before;
            std::optional<LotwLog::LeftOut> left;
        };
        const QDateTime now = m_now();
        m_logbook->worker()->ask<Read>(this, [key = key(), now](LogbookStore& store) {
            LotwLog log(store);
            return Read{lookIn(store, key, now), log.older(LotwLog::dayOf(now)), log.before(), log.leftOut(kMostLeftOut)};
        }, [this, answer](const Read& read) {
            if (!read.look) {
                answer(refusal(tr("The logbook could not be read. Try again in a moment.")));
                return;
            }
            const Look& look = *read.look;
            bool stopped = false;
            QString problem = readingProblem(look, stopped);
            if (problem.isEmpty() || !stopped) {
                // What only the operator can put right comes first.
                bool stops = false;
                const QString sending = sendingProblem(look, stops);
                if (!sending.isEmpty() && (problem.isEmpty() || stops)) {
                    problem = sending;
                    stopped = stops;
                }
            }
            QJsonArray places;
            for (const LotwLog::Place& place : look.places) {
                QJsonObject one{{"location", place.name}, {"tqsl", place.tqsl.value_or(QString())},
                                {"chosen", place.tqsl.has_value()}, {"send", place.tqsl && !place.tqsl->isEmpty()},
                                {"waiting", place.waiting}};
                for (const LotwLog::Course& course : look.courses) {
                    if (!place.tqsl || course.tqsl != *place.tqsl || !course.last) { continue; }
                    one.insert("result", TqslOutcome::words(*course.last));
                    one.insert("lastOk", timeIn(course.lastSuccess));
                    one.insert("nextTry", timeIn(course.nextTry));
                }
                places.append(one);
            }
            QJsonArray refused;
            for (const ServiceQueue::Refusal& one : look.refusals) {
                refused.append(QJsonObject{{"uid", one.uid.toString(QUuid::WithoutBraces)}, {"call", one.call},
                                           {"attempts", one.attempts}, {"reason", one.reason}});
            }
            QDateTime lastOk, nextTry;
            for (const LotwLog::Course& course : look.courses) {
                if (course.lastSuccess.isValid() && (!lastOk.isValid() || course.lastSuccess > lastOk)) { lastOk = course.lastSuccess; }
                if (course.nextTry.isValid() && (!nextTry.isValid() || course.nextTry < nextTry)) { nextTry = course.nextTry; }
            }
            const QString state = !look.on && !m_signIn ? QStringLiteral("off")
                : stopped                               ? QStringLiteral("broken")
                : !problem.isEmpty() || look.waiting > 0 ? QStringLiteral("waiting")
                : QStringLiteral("ok");
            QJsonObject out{{"ok", true}, {"service", id()}, {"signedIn", m_signIn.has_value()},
                            {"canSignIn", m_signIns && m_signIns->canWrite()}, {"enabled", look.on}, {"state", state},
                            {"problem", problem}, {"waiting", look.waiting}, {"refused", refused}, {"locations", places},
                            {"lastOk", timeIn(lastOk)}, {"nextTry", timeIn(nextTry)}, {"since", look.since.left(10)},
                            {"confirmationsAt", timeIn(look.reading.lastSuccess)}, {"confirmed", m_confirmed},
                            {"notInLog", m_notInLog}};
            if (read.older) { out.insert("older", *read.older); }
            if (read.before) {
                out.insert("before", read.before->contacts);
                out.insert("beforeDay", read.before->day.isValid() ? read.before->day.date().toString(Qt::ISODate) : QString());
            }
            if (read.left) {
                QJsonArray left;
                for (const LotwLog::LeftOut::Contact& one : read.left->contacts) {
                    left.append(QJsonObject{{"uid", one.uid.toString(QUuid::WithoutBraces)}, {"call", one.call}, {"at", timeIn(one.at)}});
                }
                out.insert("leftOut", read.left->all + read.left->some);
                out.insert("leftOutWords", wordsFor(*read.left));
                out.insert("leftOutContacts", left);
            }
            answer(out);
        });
    });
}

void LotwService::changeSettings(const QJsonObject& request, const LogDevice& device, Answer answer)
{
    const QString no = tr("The Core could not change this. Nothing was changed.");
    const QString gone = tr("This device is no longer paired with the Core.");
    if (request.value("location").isString()) {
        const QString place = request.value("location").toString().trimmed();
        const QString name = request.value("tqsl").toString();
        std::optional<QString> tqsl;
        if (!name.isEmpty()) {
            tqsl = name;
        } else if (!request.value("send").toBool(true)) {
            tqsl = QString();
        }
        if (name.size() > kLongestLocation || !isPlainText(name)) {
            answer(refusal(tr("That is not a location in TQSL.")));
            return;
        }
        const LotwLog::Station station{name.isEmpty() ? QString() : request.value("callsign").toString().trimmed().left(kLongestLocation),
                                       name.isEmpty() ? QString() : request.value("grid").toString().trimmed().left(kLongestLocation)};
        m_logbook->worker()->ask<QString>(this, [place, tqsl, station, device, no, gone](LogbookStore& store) {
            if (device.isRemoved()) { return gone; }
            LotwLog log(store);
            return log.setStation(place, station) && log.setPlace(place, tqsl) ? QString() : no;
        }, [this, name, answer](const QString& problem) {
            m_offered.remove(name); // It may be another station's from now on.
            answer(problem.isEmpty() ? QJsonObject{{"ok", true}} : refusal(problem));
        });
        return;
    }
    if (!request.value("enabled").isBool()) {
        answer(refusal(no));
        return;
    }
    const bool on = request.value("enabled").toBool();
    const std::optional<bool> older = request.value("older").isBool() ? std::optional(request.value("older").toBool()) : std::nullopt;
    m_logbook->worker()->ask<QJsonObject>(this, [on, older, device, no, gone, today = LotwLog::dayOf(m_now())](LogbookStore& store) {
        LotwLog log(store);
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
    }, std::move(answer));
}

void LotwService::trySignIn(const QJsonObject& request, bool keep, const LogDevice& device, Answer answer)
{
    auto trial = std::make_unique<Trial>();
    const bool inUse = !keep && !request.contains("user") && !request.contains("password");
    trial->keep = keep;
    trial->signIn = inUse ? m_signIn.value_or(SignIn())
                          : SignIn{request.value("user").toString().trimmed(), request.value("password").toString(), {}};
    trial->device = device;
    trial->answer = answer;
    const SignIn& signIn = trial->signIn;
    if (signIn.user.isEmpty() || signIn.secret.isEmpty() || signIn.user.size() > kLongestSignIn
        || signIn.secret.size() > kLongestSignIn || !isPlainText(signIn.user + signIn.secret)) {
        answer(refusal(tr("Enter your LoTW username and password.")));
        return;
    }
    if (inUse && m_refused) {
        answer(refusal(tr("LoTW refused the password. Enter it again.")));
        return;
    }
    if (keep && (!m_signIns || !m_signIns->canWrite())) {
        answer(refusal(tr("This Core has no safe place to keep a sign-in.")));
        return;
    }
    if (m_busy) {
        // "busy" tells a page to ask again by itself.
        answer({{"ok", false}, {"busy", true}, {"reason", tr("Something else is being done with LoTW. Try again in a moment.")}});
        return;
    }
    m_timer.stop();
    m_busy = true;
    m_trial = std::move(trial);
    // Only what came today, which is little.
    askReport(m_trial->signIn, m_now().toUTC().date().toString(Qt::ISODate), false, [this](const ServiceReply& reply) { tried(reply); });
}

void LotwService::tried(const ServiceReply& reply)
{
    const std::shared_ptr<Trial> trial = std::move(m_trial);
    const ServiceProblem problem = problemIn(reply);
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
            return look ? look->waiting : -1;
        }, [this, trial, problem](int waiting) { trial->answer(refusal(problemText(id(), problem, waiting))); });
        return;
    }
    // Another account has other confirmations, so all of them are read once.
    const bool other = !m_signIn || m_signIn->user.compare(trial->signIn.user, Qt::CaseInsensitive) != 0;
    m_signInWork->write(id(), trial->signIn, [trial] { return !trial->device.isRemoved(); },
                        [this, trial, other, turn = m_turn](bool saved) {
        if (!saved) {
            if (turn == m_turn) { m_busy = false; }
            work();
            trial->answer(refusal(m_signIn
                ? tr("The Core could not keep this sign-in. The one from before is still in use.")
                : tr("The Core could not keep this sign-in.")));
            return;
        }
        use(trial->signIn, true);
        m_checkNow = true;
        if (other) {
            note([](LogbookStore& store) { return LotwLog(store).setSince({}); });
        }
        trial->answer({{"ok", true}});
    });
}

void LotwService::signOut(const LogDevice& device, Answer answer)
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
        // Contacts are still sent: that needs TQSL and no password.
        use(std::nullopt, false);
        answer({{"ok", true}});
    });
}

} // namespace NereusSDR
