// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original QRZ lookups for every device.
#include "QrzLookupService.h"
#include "QrzClient.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"

#include <QHostInfo>
#include <QNetworkInterface>
#include <QRegularExpression>

#include <algorithm>
#include <iterator>
#include <utility>

namespace NereusSDR {
namespace {

constexpr int kQrzMs = 15 * 1000;
constexpr qint64 kMostXmlBytes = 1024 * 1024;
constexpr qint64 kMostPhotoBytes = 8 * 1024 * 1024;
// After QRZ would not start a session for another reason than the password.
constexpr int kRestMs = 60 * 1000;
constexpr qsizetype kMostPhotos = 100;
constexpr int kLongestField = 200;
constexpr int kLongestAddress = 1000;
constexpr int kLongestSignIn = 200;

std::function<QByteArray(const QByteArray&)>& photoMaker()
{
    static std::function<QByteArray(const QByteArray&)> maker;
    return maker;
}

QJsonObject refusal(const QString& reason) { return {{"ok", false}, {"reason", reason}}; }

QNetworkRequest requestFor(const QUrl& url)
{
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("NereusSDR"));
    return request;
}

// "yes", "no" or nothing. QRZ writes them in several ways.
QString yesNo(const QString& value)
{
    const QString flag = value.trimmed().toLower();
    if (flag == u"1" || flag == u"y" || flag == u"yes") { return QStringLiteral("yes"); }
    if (flag == u"0" || flag == u"n" || flag == u"no") { return QStringLiteral("no"); }
    return {};
}

QString nameIn(const QrzRecord& record)
{
    if (!record.nameFmt.isEmpty()) { return record.nameFmt; }
    const QString both = QString(record.fname + u' ' + record.name).simplified();
    return both.isEmpty() ? record.nickname : both;
}

bool isLater(const ServiceReply& reply)
{
    return reply.failure == ServiceReply::Failure::NoAnswer || reply.status == 408 || reply.status == 429
        || reply.status >= 500;
}

bool isPhotoType(const QString& contentType)
{
    const QString type = contentType.section(u';', 0, 0).trimmed().toLower();
    return type == u"image/jpeg" || type == u"image/png" || type == u"image/gif";
}

} // namespace

QJsonObject QrzLookupService::jsonOf(const QrzRecord& record)
{
    const auto text = [](const QString& value) { return value.simplified().left(kLongestField); };
    const auto address = [](const QString& value) {
        return value.size() <= kLongestAddress ? value.trimmed() : QString();
    };
    return {{"call", text(record.call)}, {"name", text(nameIn(record))}, {"attn", text(record.attn)},
            {"street", text(record.street)}, {"city", text(record.city)}, {"state", text(record.state)},
            {"zip", text(record.zip)}, {"county", text(record.county)},
            {"country", text(record.country.isEmpty() ? record.land : record.country)}, {"grid", text(record.grid)},
            {"lat", text(record.lat)}, {"lon", text(record.lon)}, {"class", text(record.licenseClass)},
            {"previousCall", text(record.previousCall)}, {"born", text(record.born)}, {"email", text(record.email)},
            {"web", address(record.pageUrl)}, {"qslVia", text(record.qslMgr)}, {"lotw", yesNo(record.lotw)},
            {"eqsl", yesNo(record.eqsl)}, {"mailQsl", yesNo(record.paperQsl)}, {"photoUrl", address(record.imageUrl)}};
}

// One sign-in at QRZ, and what QRZ last said to it.
struct QrzLookupService::Line {
    ServiceHttp http{kQrzMs, kMostXmlBytes, kQrzMs};
    QrzClient client;
    ServiceProblem trouble{ServiceProblem::None}; // With the last answer as a whole.
    QrzReply heard;                               // Empty when there is trouble.
    bool startingSession{false};                  // What was asked last.

    Line()
    {
        client.setTransport([this](const QUrl& url, const QrzClient::ReplyHandler& deliver) {
            startingSession = client.sessionKey().isEmpty();
            http.send(requestFor(url), "GET", {}, &client, [this, deliver](const ServiceReply& reply) {
                trouble = isLater(reply)       ? ServiceProblem::NoAnswer
                        : reply.status == 200 ? ServiceProblem::None
                                              : ServiceProblem::BadAnswer;
                const bool whole = trouble == ServiceProblem::None;
                heard = whole ? parseQrzXml(reply.body) : QrzReply();
                // Any words do, because only `trouble` is told.
                deliver(reply.body, whole ? QString() : QStringLiteral("QRZ"));
            });
        });
    }

    // Why the last thing asked was not done. None when QRZ does not have the
    // callsign, which only QRZ's own words say: a web page from something in
    // between can be XML too.
    ServiceProblem problem() const
    {
        if (trouble != ServiceProblem::None) { return trouble; }
        if (!heard.parseError.isEmpty()) { return ServiceProblem::BadAnswer; }
        const auto says = [this](const char* words) {
            return heard.error.contains(QLatin1StringView(words), Qt::CaseInsensitive);
        };
        if (!heard.sessionKey.isEmpty()) {
            if (heard.error.startsWith(u"Not found", Qt::CaseInsensitive)) { return ServiceProblem::None; }
            return says("subscription") ? ServiceProblem::SubscriptionEnded : ServiceProblem::BadAnswer;
        }
        if (says("password") || says("username")) { return ServiceProblem::PasswordRefused; }
        if (says("subscription")) { return ServiceProblem::SubscriptionEnded; }
        // QRZ gives no service now, and does not say why.
        return says("connection refused") ? ServiceProblem::NoAnswer : ServiceProblem::BadAnswer;
    }
};

struct QrzLookupService::Trial {
    SignIn signIn;
    bool keep{false};
    bool inUse{false};
    LogDevice device;
    std::function<void(QJsonObject)> answer;
    std::unique_ptr<Line> line;
};

QrzLookupService::QrzLookupService(LogbookService* logbook, std::unique_ptr<SignInStore> signIns, QObject* parent)
    : QObject(parent), m_logbook(logbook), m_signIns(std::move(signIns)), m_photoHttp(kQrzMs, kMostPhotoBytes)
{
    m_pool.setMaxThreadCount(1);
    m_pool.setThreadPriority(QThread::LowPriority);
    if (logbook) { logbook->addService(this); }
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
        use(*kept);
    });
}

QrzLookupService::~QrzLookupService()
{
    m_signInWork.reset(); // What it was told to do is done.
    if (m_logbook) { m_logbook->removeService(this); }
}

void QrzLookupService::setPhotoMaker(std::function<QByteArray(const QByteArray&)> maker)
{
    photoMaker() = std::move(maker);
}

void QrzLookupService::setEndpointForTest(const QUrl& endpoint)
{
    m_endpoint = endpoint;
    if (m_line) { m_line->client.setEndpointForTest(endpoint); }
}

void QrzLookupService::setPhotosForTest(const QUrl& standIn, Places places)
{
    m_photoStandIn = standIn;
    m_places = std::move(places);
}

std::unique_ptr<QrzLookupService::Line> QrzLookupService::newLine()
{
    auto line = std::make_unique<Line>();
    if (!m_endpoint.isEmpty()) { line->client.setEndpointForTest(m_endpoint); }
    return line;
}

// The user is a part of the secret, so another user with the same password is
// tried.
ServiceQueue::Key QrzLookupService::key() const
{
    return {QStringLiteral("https://xmldata.qrz.com"),
            m_signIn ? QString(m_signIn->user + u'\n' + m_signIn->secret) : QString(), m_refused.value_or(false)};
}

void QrzLookupService::use(const std::optional<SignIn>& signIn, const QString& sessionKey)
{
    ++m_turn;
    m_line.reset(); // With what it was asked. That is asked again below.
    m_busy = false;
    m_asking = false;
    m_kept.clear();
    m_problem = ServiceProblem::None;
    m_rest = QDeadlineTimer(0);
    m_refused.reset();
    m_signIn = signIn;
    if (m_signIn) {
        m_line = newLine();
        m_line->client.setCredentials(m_signIn->user, m_signIn->secret);
        m_line->client.restoreSession(sessionKey);
        connect(&m_line->client, &QrzClient::lookupReady, this, [this](const QrzRecord& record) { lookedUp(true, record); });
        connect(&m_line->client, &QrzClient::lookupFailed, this, [this] { lookedUp(false, {}); });
        if (!sessionKey.isEmpty()) {
            m_refused = false; // QRZ took it just now.
            if (m_logbook) {
                m_logbook->worker()->ask<bool>(this, [service = id(), key = key()](LogbookStore& store) {
                    return ServiceQueue(store, service, key.account, key).signInReplaced();
                }, {});
            }
        }
    }
    findOut();
}

void QrzLookupService::findOut()
{
    if (!m_loaded || m_asking) { return; }
    if (!known() && m_logbook) {
        m_asking = true;
        m_logbook->worker()->ask<std::optional<bool>>(this, [service = id(), key = key()](LogbookStore& store) {
            return ServiceQueue(store, service, key.account, key).isKeyRefused();
        }, [this, turn = m_turn](std::optional<bool> refused) {
            if (turn != m_turn) { return; }
            m_asking = false;
            // A log that cannot say must not stop the lookups for good.
            m_refused = refused.value_or(false);
            if (*m_refused) { m_problem = ServiceProblem::PasswordRefused; }
            findOut();
        });
        return;
    }
    if (!known()) { m_refused = false; }
    tellIfChanged();
    for (const auto& then : std::exchange(m_whenKnown, {})) { then(); }
    next();
}

void QrzLookupService::whenKnown(std::function<void()> then)
{
    if (known()) {
        then();
    } else {
        m_whenKnown.append(std::move(then));
    }
}

void QrzLookupService::refused()
{
    m_refused = true;
    m_problem = ServiceProblem::PasswordRefused;
    tellIfChanged();
    if (!m_logbook) { return; }
    m_logbook->worker()->ask<bool>(this, [service = id(), key = key()](LogbookStore& store) {
        return ServiceQueue(store, service, key.account, key)
            .failed({}, ServiceProblem::PasswordRefused, QDateTime::currentDateTimeUtc());
    }, {});
}

void QrzLookupService::lookUp(const QString& call, std::function<void(Result)> done)
{
    if (const auto kept = m_kept.constFind(call); kept != m_kept.cend()) {
        done(*kept);
        return;
    }
    for (Wanted& wanted : m_wanted) {
        if (wanted.call == call) {
            wanted.askers.append(std::move(done));
            return;
        }
    }
    m_wanted.append({call, {std::move(done)}});
    next();
}

void QrzLookupService::next()
{
    if (m_busy || m_wanted.isEmpty() || !known()) { return; }
    if (!m_signIn) {
        Result none;
        none.signedIn = false;
        tellAll(none);
    } else if (*m_refused || !m_rest.hasExpired()) {
        Result stopped;
        stopped.problem = m_problem;
        tellAll(stopped);
    } else {
        m_busy = true;
        // The client can know the answer already, and then QRZ says nothing.
        m_line->trouble = ServiceProblem::None;
        m_line->heard = QrzReply();
        m_line->startingSession = false;
        m_line->client.lookup(m_wanted.first().call);
    }
}

void QrzLookupService::lookedUp(bool found, const QrzRecord& answered)
{
    if (!m_busy) { return; }
    Result result;
    result.found = found;
    if (found) {
        // QRZ leaves out most of a record then, and says so each time.
        if (m_line->heard.subExp.compare(u"non-subscriber", Qt::CaseInsensitive) == 0) {
            result.problem = ServiceProblem::SubscriptionEnded;
        }
        QrzRecord record = answered; // About the callsign that was asked, wherever it came from.
        if (record.call.isEmpty()) { record.call = m_wanted.first().call; }
        result.record = jsonOf(record);
    } else {
        result.problem = m_line->problem();
    }
    m_problem = result.problem;
    if (m_problem != ServiceProblem::PasswordRefused) { tellIfChanged(); }
    if (found || result.problem == ServiceProblem::None) {
        if (m_kept.size() >= m_mostKept) { m_kept.clear(); }
        Result kept = result;
        kept.kept = true;
        m_kept.insert(m_wanted.first().call, kept);
        tellFirst(result);
        return;
    }
    if (result.problem == ServiceProblem::PasswordRefused) {
        refused();
    } else if (result.problem == ServiceProblem::BadAnswer && !m_line->startingSession) {
        tellFirst(result); // It may be about this callsign only.
        return;
    } else if (m_line->startingSession && m_line->trouble != ServiceProblem::NoAnswer) {
        // The password is not sent again with every callsign.
        m_rest = QDeadlineTimer(kRestMs);
    }
    // The others would each wait as long for the same.
    tellAll(result);
}

void QrzLookupService::tellFirst(const Result& result)
{
    const Wanted wanted = m_wanted.takeFirst();
    m_busy = false;
    for (const auto& asker : wanted.askers) { asker(result); }
    // Later, because the client is still telling about this one.
    QMetaObject::invokeMethod(this, [this] { next(); }, Qt::QueuedConnection);
}

void QrzLookupService::tellAll(const Result& result)
{
    const QList<Wanted> all = std::exchange(m_wanted, {});
    m_busy = false;
    for (const Wanted& wanted : all) {
        for (const auto& asker : wanted.askers) { asker(result); }
    }
}

void QrzLookupService::request(const QJsonObject& request, const LogDevice& device,
                               std::function<void(QJsonObject)> answer)
{
    const QString what = request.value("do").toString();
    if (what == "lookup") {
        answerLookup(request, std::move(answer));
    } else if (what == "state") {
        whenKnown([this, answer = std::move(answer)] { answerState(answer); });
    } else if (what == "test" || what == "signIn") {
        trySignIn(request, what == "signIn", device, std::move(answer));
    } else if (what == "signOut") {
        signOut(device, std::move(answer));
    } else if (what == "retry") {
        whenKnown([this, answer = std::move(answer)] {
            if (m_refused.value_or(false)) {
                answer(refusal(problemText(id(), ServiceProblem::PasswordRefused, 0)));
                return;
            }
            m_rest = QDeadlineTimer(0);
            answer({{"ok", true}});
        });
    } else {
        answer(refusal(tr("QRZ does not know that request.")));
    }
}

void QrzLookupService::answerLookup(const QJsonObject& request, std::function<void(QJsonObject)> answer)
{
    static const QRegularExpression callsign(QStringLiteral("\\A[A-Z0-9/]{3,20}\\z"));
    const QString call = qrzNormalizeCall(request.value("call").toString());
    if (!callsign.match(call).hasMatch()) {
        answer(refusal(tr("Enter a callsign.")));
        return;
    }
    lookUp(call, [this, photo = request.value("photo").toBool(), answer = std::move(answer)](const Result& result) {
        const QString words = result.signedIn ? problemText(id(), result.problem, 0)
                                              : tr("QRZ is not set up on this Core.");
        const bool ok = result.signedIn && (result.found || result.problem == ServiceProblem::None);
        QJsonObject out{{"ok", ok}, {"signedIn", result.signedIn}};
        if (!ok) { out.insert("reason", words); }
        if (!photo) {
            out.insert("found", result.found);
            out.insert("record", result.record);
            out.insert("source", result.kept ? "cache" : "qrz");
            out.insert("problem", words);
            answer(out);
            return;
        }
        findPhoto(result.record.value("photoUrl").toString(), [out, answer](const QByteArray& jpeg) {
            QJsonObject with = out;
            with.insert("photo", QString::fromLatin1(jpeg.toBase64()));
            answer(with);
        });
    });
}

QString QrzLookupService::stateNow() const
{
    return !m_signIn                        ? QStringLiteral("off")
        : m_refused.value_or(false)         ? QStringLiteral("broken")
        : m_problem != ServiceProblem::None ? QStringLiteral("waiting")
                                            : QStringLiteral("ok");
}

QJsonObject QrzLookupService::told() const
{
    if (!known()) { return {}; }
    return {{"id", id()}, {"state", stateNow()}, {"problem", problemText(id(), m_problem, 0)}, {"waiting", 0}, {"lastOk", QString()}};
}

void QrzLookupService::tellIfChanged()
{
    const QJsonObject now = told();
    if (now.isEmpty() || now == m_told) { return; }
    m_told = now;
    if (m_logbook) { m_logbook->serviceChanged(); }
}

void QrzLookupService::answerState(const std::function<void(QJsonObject)>& answer)
{
    answer({{"ok", true}, {"service", id()}, {"signedIn", m_signIn.has_value()},
            {"canSignIn", m_signIns && m_signIns->canWrite()}, {"state", stateNow()},
            {"problem", problemText(id(), m_problem, 0)}, {"waiting", 0}});
}

void QrzLookupService::trySignIn(const QJsonObject& request, bool keep, const LogDevice& device,
                                 std::function<void(QJsonObject)> answer)
{
    auto trial = std::make_unique<Trial>();
    trial->signIn.user = request.value("user").toString().trimmed();
    trial->signIn.secret = request.value("password").toString();
    trial->keep = keep;
    trial->inUse = !keep && !request.contains("user") && !request.contains("password");
    trial->device = device;
    trial->answer = std::move(answer);
    if (!trial->inUse) {
        tryNow(std::move(trial));
        return;
    }
    const auto waiting = std::make_shared<std::unique_ptr<Trial>>(std::move(trial));
    whenKnown([this, waiting] {
        if (m_refused.value_or(false)) {
            (*waiting)->answer(refusal(problemText(id(), ServiceProblem::PasswordRefused, 0)));
            return;
        }
        (*waiting)->signIn = m_signIn.value_or(SignIn());
        tryNow(std::move(*waiting));
    });
}

void QrzLookupService::tryNow(std::unique_ptr<Trial> trial)
{
    const SignIn& signIn = trial->signIn;
    if (signIn.user.isEmpty() || signIn.secret.isEmpty() || signIn.user.size() > kLongestSignIn
        || signIn.secret.size() > kLongestSignIn) {
        trial->answer(refusal(tr("Enter your QRZ username and password.")));
        return;
    }
    if (trial->keep && (!m_signIns || !m_signIns->canWrite())) {
        trial->answer(refusal(tr("This Core has no safe place to keep a sign-in.")));
        return;
    }
    if (m_trial) {
        trial->answer(refusal(tr("Another QRZ sign-in is being tried. Try again in a moment.")));
        return;
    }
    m_trial = std::move(trial);
    m_trial->line = newLine();
    const auto end = [this, number = ++m_trials](bool ok) {
        if (m_trial && number == m_trials) { tried(ok); }
    };
    QrzClient* const client = &m_trial->line->client;
    // Queued, because this ends the client that tells it.
    connect(client, &QrzClient::signedIn, this, [end] { end(true); }, Qt::QueuedConnection);
    connect(client, &QrzClient::signInFailed, this, [end] { end(false); }, Qt::QueuedConnection);
    client->setCredentials(m_trial->signIn.user, m_trial->signIn.secret);
    client->signIn();
}

void QrzLookupService::tried(bool ok)
{
    const std::shared_ptr<Trial> trial = std::move(m_trial);
    if (!ok) {
        const ServiceProblem problem = trial->line->problem();
        if (problem == ServiceProblem::PasswordRefused && m_signIn && m_signIn->user == trial->signIn.user
            && m_signIn->secret == trial->signIn.secret && !m_refused.value_or(false)) {
            refused();
        }
        // "Not found" is no answer to a sign-in.
        trial->answer(refusal(problemText(id(), problem == ServiceProblem::None ? ServiceProblem::BadAnswer : problem, 0)));
        return;
    }
    if (!trial->keep) {
        trial->answer({{"ok", true}});
        return;
    }
    m_signInWork->write(id(), trial->signIn, [trial] { return !trial->device.isRemoved(); }, [this, trial](bool saved) {
        if (!saved) {
            trial->answer(refusal(m_signIn
                ? tr("The Core could not keep this sign-in. The one from before is still in use.")
                : tr("The Core could not keep this sign-in.")));
            return;
        }
        use(trial->signIn, trial->line->client.sessionKey());
        trial->answer({{"ok", true}});
    });
}

void QrzLookupService::signOut(const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString no = tr("The Core could not remove the sign-in.");
    if (!m_signInWork) {
        answer(refusal(no));
        return;
    }
    // One that is being tried must not be kept after this.
    if (const std::unique_ptr<Trial> trial = std::move(m_trial)) {
        trial->answer(refusal(tr("The QRZ sign-in changed meanwhile. Try again.")));
    }
    m_signInWork->forget(id(), [device] { return !device.isRemoved(); }, [this, no, answer](bool ok) {
        if (ok) { use(std::nullopt); }
        answer(ok ? QJsonObject{{"ok", true}} : refusal(no));
    });
}

bool QrzLookupService::isPublic(const QHostAddress& address)
{
    bool isV4 = false;
    const quint32 v4 = address.toIPv4Address(&isV4); // One mapped into IPv6 too.
    if (isV4) {
        struct Net {
            quint32 from;
            int bits;
        };
        // The special ranges of RFC 6890, and multicast and all after it.
        static constexpr Net kNets[] = {
            {0x00000000, 8},  {0x0A000000, 8},  {0x64400000, 10}, {0x7F000000, 8},  {0xA9FE0000, 16},
            {0xAC100000, 12}, {0xC0000000, 24}, {0xC0000200, 24}, {0xC0A80000, 16}, {0xC6120000, 15},
            {0xC6336400, 24}, {0xCB007100, 24}, {0xE0000000, 3}};
        return std::none_of(std::begin(kNets), std::end(kNets), [v4](const Net& net) {
            return (v4 >> (32 - net.bits)) == (net.from >> (32 - net.bits));
        });
    }
    if (address.protocol() != QAbstractSocket::IPv6Protocol) { return false; }
    const Q_IPV6ADDR v6 = address.toIPv6Address();
    const auto inside = [&v6](int at) {
        return QHostAddress((quint32(v6[at]) << 24) | (quint32(v6[at + 1]) << 16) | (quint32(v6[at + 2]) << 8)
                            | quint32(v6[at + 3]));
    };
    // Two ways to write an IPv4 address: where a network has no IPv4 of its
    // own (64:ff9b::/96), and 6to4 (2002::/16).
    if (address.isInSubnet(QHostAddress(QStringLiteral("64:ff9b::")), 96)) { return isPublic(inside(12)); }
    if (v6[0] == 0x20 && v6[1] == 0x02) { return isPublic(inside(2)); }
    // Only 2000::/3 is on the internet. In it 2001::/23 is special, and
    // 2001:db8::/32 is for examples.
    return (v6[0] & 0xE0) == 0x20 && !address.isInSubnet(QHostAddress(QStringLiteral("2001::")), 23)
        && !address.isInSubnet(QHostAddress(QStringLiteral("2001:db8::")), 32);
}

void QrzLookupService::findPhoto(const QString& address, PhotoDone done)
{
    if (address.isEmpty()) {
        done({});
        return;
    }
    if (const auto kept = m_photos.constFind(address); kept != m_photos.cend()) {
        done(*kept);
        return;
    }
    QList<PhotoDone>& waiting = m_photosWanted[address];
    waiting.append(std::move(done));
    if (waiting.size() > 1) { return; }
    // QRZ leaves the start out at times.
    const QUrl url(address.startsWith(u"//")    ? "https:" + address
                   : address.contains(u"://")   ? address
                                                : "https://" + address);
    if (url.scheme() != u"https" || !ServiceHttp::isAllowed(url)) {
        photoDone(address, {}, true);
        return;
    }
    const QString host = url.host();
    if (const QHostAddress itself(host); !itself.isNull()) {
        checkPlaces(address, url, {itself});
    } else if (m_places) {
        checkPlaces(address, url, m_places(host));
    } else {
        QHostInfo::lookupHost(host, this, [this, address, url](const QHostInfo& info) {
            checkPlaces(address, url, info.addresses());
        });
    }
}

// The request looks the name up again. If the answer is another one by then, a
// computer in here still has no certificate for that name and gets no request.
void QrzLookupService::checkPlaces(const QString& address, const QUrl& url, const QList<QHostAddress>& places)
{
    const QList<QHostAddress> own = QNetworkInterface::allAddresses();
    const bool fine = std::all_of(places.cbegin(), places.cend(), [&own](const QHostAddress& place) {
        return isPublic(place) && !own.contains(place);
    });
    if (places.isEmpty() || !fine) {
        photoDone(address, {}, !places.isEmpty());
        return;
    }
    fetchPhoto(address, url);
}

void QrzLookupService::fetchPhoto(const QString& address, const QUrl& url)
{
    QUrl from = url;
    if (!m_photoStandIn.isEmpty()) {
        from = m_photoStandIn;
        from.setPath(url.path());
    }
    QNetworkRequest request = requestFor(from);
    request.setRawHeader("Accept", "image/jpeg, image/png, image/gif");
    m_photoHttp.send(request, "GET", {}, this, [this, address](const ServiceReply& reply) {
        if (reply.status != 200 || !isPhotoType(reply.contentType)) {
            photoDone(address, {}, !isLater(reply));
            return;
        }
        if (!photoMaker()) {
            photoDone(address, {}, true);
            return;
        }
        // Never on this thread, which answers every device.
        m_pool.start([this, address, file = reply.body, make = photoMaker()] {
            const QByteArray photo = make(file);
            QMetaObject::invokeMethod(this, [this, address, photo] { photoDone(address, photo, true); },
                                      Qt::QueuedConnection);
        });
    });
}

void QrzLookupService::photoDone(const QString& address, const QByteArray& photo, bool keep)
{
    if (keep) {
        if (m_photos.size() >= kMostPhotos) { m_photos.clear(); }
        m_photos.insert(address, photo);
    }
    for (const PhotoDone& done : m_photosWanted.take(address)) { done(photo); }
}

} // namespace NereusSDR
