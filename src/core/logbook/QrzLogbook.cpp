// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original client of the QRZ logbook. No code is taken from another program.
//
// What QRZ is asked and what it says was learned from how these programs use
// it. It was not tried with QRZ itself.
//   Longpath  QrzLogbookFetcher and QrzLogbookUploader: the pages by LOGID, the
//             ADIF that is the rest of the answer, a COUNT that may be missing,
//             and that a refusal after the first page means no more.
//   Wavelog   controllers/Qrz.php and models/Logbook_model.php: the
//             confirmations since a day, ACTION=STATUS, what a refused key and
//             a duplicate look like, and the kinds of refused contacts.
//   QLog      service/qrzcom/QRZ.cpp: one contact in one form post.
#include "QrzLogbook.h"
#include "AnswerFile.h"
#include "Confirmations.h"
#include "ContactFields.h"
#include "LogFiles.h"
#include "LogbookBackups.h"
#include "LogbookService.h"
#include "LogbookWorker.h"
#include "QrzComparison.h"
#include "core/AdifLog.h"
#include "core/AppSettings.h"
#include "core/LogbookStore.h"

#include <QCryptographicHash>
#include <QHash>
#include <QJsonArray>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>
#include <QTimeZone>
#include <QUuid>

#include <algorithm>
#include <utility>

namespace NereusSDR {
namespace {

constexpr int kLogRetryMs = 30 * 1000;       // When the log could not be used.
constexpr int kMostSleepMs = 10 * 60 * 1000; // The clock may be set meanwhile.
constexpr int kReadRetrySec = 15 * 60;       // When confirmations could not be saved.
constexpr int kMostPages = 2000;             // Half a million contacts.
constexpr int kAgainMs = 100;
constexpr int kLongestWait = 5000;
constexpr int kTooLargeSec = 24 * 60 * 60;   // It will be as large in an hour.
constexpr qsizetype kLongestAnswer = 1024 * 1024; // To what has a short one, which is read here.
constexpr int kLongestReason = 200;
constexpr int kLongestKey = 200;
constexpr int kLongestValue = 100;           // In a row for a device.
constexpr int kMostCalls = 12;
constexpr int kNightHour = 3;                // Local. Confirmations are due then.
constexpr auto kConfirmations = "confirmations"; // The queue's name for them.
const QString kAccount = QStringLiteral("account"); // With the key: which logbook it is for.
constexpr auto kBeginning = "1900-01-01";

QJsonObject refusal(const QString& reason) { return {{"ok", false}, {"reason", reason}}; }

bool has(const QString& text, const char* words) { return text.contains(QLatin1StringView(words), Qt::CaseInsensitive); }

// None when there is an answer to read.
ServiceProblem problemWith(const ServiceReply& reply)
{
    if (reply.failure == ServiceReply::Failure::NoAnswer || reply.status == 408 || reply.status == 429
        || reply.status >= 500) { return ServiceProblem::NoAnswer; }
    if (reply.failure == ServiceReply::Failure::TooLarge) { return ServiceProblem::AnswerTooLarge; }
    if (reply.failure == ServiceReply::Failure::NoRoom) { return ServiceProblem::StorageFull; }
    return reply.status == 200 ? ServiceProblem::None : ServiceProblem::BadAnswer;
}
ServiceProblem problemWithShort(const ServiceReply& reply)
{
    const ServiceProblem problem = problemWith(reply);
    return problem == ServiceProblem::None && reply.body.size() > kLongestAnswer ? ServiceProblem::BadAnswer : problem;
}

QString timeIn(const QDateTime& at) { return at.isValid() ? at.toUTC().toString(Qt::ISODate) : QString(); }

QDateTime lastNight(const QDateTime& now)
{
    const QDateTime tonight(now.date(), QTime(kNightHour, 0), now.timeZone());
    return tonight <= now ? tonight : tonight.addDays(-1);
}

bool isPlainText(const QString& value)
{
    return std::none_of(value.cbegin(), value.cend(), [](QChar c) { return c.category() == QChar::Other_Control; });
}

QString inRow(const QString& value) { return value.simplified().left(kLongestValue); }

// Without what says where or how it is operated: K1ABC of VP9/K1ABC/P.
QString ownCall(const QString& call)
{
    QString out;
    for (const QString& part : call.trimmed().toUpper().split(u'/')) {
        if (part.size() > out.size()) { out = part; }
    }
    return out;
}

QString logIdOf(const LogEntry& record)
{
    return LogContact{0, {}, 0, {}, record, {}}.field(QStringLiteral("APP_QRZLOG_LOGID")).trimmed();
}

QString bandOf(const LogEntry& record)
{
    const QString band = ContactFields::normalized(QStringLiteral("BAND"), record.band);
    return band.isEmpty() ? ContactFields::bandOf(record.freqMHz) : band;
}

QString gone() { return QrzLogbook::tr("This device is no longer paired with the Core."); }

} // namespace

// What the log says there is to do.
struct QrzLogbook::Look {
    bool on{false};
    bool more{false}; // Contacts to put in the queue.
    ServiceQueue::Status status;
    std::optional<ServiceQueue::Contact> next;
    qint64 rev{0}; // Of that one.
    ServiceQueue::Status confirmations;
    QString since;
};

struct QrzLogbook::Trial {
    SignIn signIn;
    bool keep{false};
    LogDevice device;
    std::function<void(QJsonObject)> answer;
};

struct QrzLogbook::Compare {
    QString id{QUuid::createUuid().toString(QUuid::WithoutBraces)};
    enum class Phase { Reading, Comparing, Done, Failed } phase{Phase::Reading};
    QString problem;
    QDateTime at; // When it was done.
    int pages{0};
    qint64 after{0};
    QSet<QString> seen; // Numbers of records.
    QVector<LogEntry> records; // This and `seen` are the log's thread's while a page is read.
    int read{0};
    std::shared_ptr<QrzComparison> result;
};

struct QrzLogbook::Bring {
    struct Edit {
        QUuid uid;
        QVector<QrzComparison::Difference::Field> fields;
        bool confirmed{false};
        QString date;
    };
    enum class Phase { Running, Done, Failed } phase{Phase::Running};
    QUuid group{QUuid::createUuid()};
    LogDevice device;
    // On the log's thread, until the changes are made.
    std::optional<LogFiles::Planner> planner;
    bool planned{false};
    QVector<Edit> edits;
    qsizetype nextEdit{0};
    QVector<ContactChange> changes;
    // Here.
    qsizetype next{0};
    int asked{0}; // Contacts to add.
    int added{0}, confirmed{0}, changed{0}, left{0};
    QVector<QUuid> uids; // Of those added.
    QString problem;
};

// The confirmations as they came, in a file. For the log's thread.
struct QrzLogbook::Fetched {
    explicit Fetched(const ServiceReply& reply) : from(reply) {}
    // Looks through all of it, a part at a time, without using anything yet.
    // False when `said` and `records` are there.
    bool next();

    ServiceReply from;
    Reply said;
    std::optional<AnswerRecords> records;

private:
    static constexpr int kPieces = 4; // At a time.
    QByteArray m_head;                // What it says before the records.
    QByteArray m_rest;                // After the last one.
    qint64 m_start{0};
    AnswerFile::Written m_written{AnswerFile::Written::Plain};
    std::optional<AnswerFile> m_file;
    int m_count{0};
};

QrzLogbook::QrzLogbook(LogbookService* logbook, std::unique_ptr<SignInStore> signIns, QObject* parent)
    : QObject(parent), m_logbook(logbook), m_signIns(std::move(signIns)), m_now([] { return QDateTime::currentDateTime(); }),
      m_stationCall([] {
          const AppSettings& settings = AppSettings::instance();
          const QString call = settings.value(QStringLiteral("User/Callsign")).toString().trimmed();
          return call.isEmpty() ? settings.value(QStringLiteral("StationCallsign")).toString().trimmed() : call;
      }),
      m_endpoint(QString::fromLatin1(kDestination))
{
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &QrzLogbook::step);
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

QrzLogbook::~QrzLogbook()
{
    m_signInWork.reset(); // What it was told to do is done.
    m_http.cancel();
    if (m_logbook) { m_logbook->removeService(this); }
}

ServiceLog QrzLogbook::logIn(LogbookStore& store)
{
    // How this program, Longpath, Wavelog and QRZ itself mark a contact that is
    // there.
    return ServiceLog(store, QString::fromLatin1(kService), QString::fromLatin1(kDestination),
                      {QStringLiteral("<APP_LONGPATH_QRZUP:1>Y"), QStringLiteral("<APP_NEREUS_QRZUP:1>Y"),
                       QStringLiteral("<QRZCOM_QSO_UPLOAD_STATUS:1>Y"), QStringLiteral("<APP_QRZLOG_LOGID:"),
                       QStringLiteral("<APP_QRZLOG_STATUS:")});
}

// A comparison can have half a million contacts, and only to free them takes
// a while. The log's thread does that.
template <class T> void QrzLogbook::letGo(std::shared_ptr<T>& thing)
{
    if (!thing || !m_logbook) {
        thing.reset();
        return;
    }
    const auto last = std::make_shared<std::shared_ptr<T>>(std::move(thing));
    thing.reset();
    m_logbook->worker()->ask<bool>(this, [last](LogbookStore&) {
        last->reset();
        return true;
    }, {});
}

void QrzLogbook::cancel()
{
    ++m_turn;
    m_http.cancel();
    m_timer.stop();
    m_busy = false;
    if (const std::unique_ptr<Trial> trial = std::move(m_trial)) {
        trial->answer(refusal(tr("The QRZ logbook key changed meanwhile. Try again.")));
    }
}

void QrzLogbook::use(const std::optional<SignIn>& signIn, bool replaced)
{
    cancel();
    m_signIn = signIn;
    m_replaced = m_replaced || replaced;
    m_refused = false;
    m_notRead.clear();
    m_readAfter = {};
    m_checkNow = false;
    letGo(m_compare); // It was another logbook's.
    work();
}

ServiceQueue::Key QrzLogbook::key() const
{
    return {QString::fromLatin1(kDestination), m_signIn ? m_signIn->secret : QString(), m_refused};
}

// A new key for the same logbook is the same account. The callsign and QRZ's
// number of the logbook say so, or else only the same key does.
QString QrzLogbook::accountOf(const SignIn& signIn)
{
    if (const QString kept = signIn.options.value(kAccount).toString(); !kept.isEmpty()) { return kept; }
    const QString call = signIn.options.value(QLatin1StringView("callsign")).toString();
    if (!call.isEmpty()) { return call; }
    return QString::fromLatin1(QCryptographicHash::hash(signIn.secret.toUtf8(), QCryptographicHash::Sha256).toHex().left(16));
}

QString QrzLogbook::option(const char* name) const
{
    return m_signIn ? m_signIn->options.value(QLatin1StringView(name)).toString() : QString();
}

bool QrzLogbook::isOtherCallsign() const
{
    const QString theirs = ownCall(option("callsign"));
    const QString mine = ownCall(m_stationCall());
    return !theirs.isEmpty() && !mine.isEmpty() && theirs != mine && option("acceptedFor") != mine;
}

QString QrzLogbook::clean(const QString& words, const QString& secret) const
{
    QString out = words.simplified();
    if (!secret.isEmpty()) { out.replace(secret, QStringLiteral("(key)"), Qt::CaseInsensitive); }
    return out.left(kLongestReason);
}

// ---- what QRZ says ---------------------------------------------------------

QrzLogbook::Reply QrzLogbook::read(const QByteArray& body)
{
    using Kind = Reply::Kind;
    static const QRegularExpression adifStart(QStringLiteral("(?:^|&)ADIF="), QRegularExpression::CaseInsensitiveOption);
    static const QRegularExpression ids(QStringLiteral("<APP_QRZLOG_LOGID:\\d+(?::[^>]*)?>(\\d+)"), QRegularExpression::CaseInsensitiveOption);
    const QString text = QString::fromUtf8(body).trimmed();
    // A comment may hold "&" and "=", so the records are the whole rest and
    // nothing else is looked for in them.
    QString head = text;
    QString adif;
    if (const QRegularExpressionMatch match = adifStart.match(text); match.hasMatch()) {
        head = text.left(match.capturedStart());
        adif = text.mid(match.capturedEnd());
        const qsizetype end = adif.lastIndexOf(QStringLiteral("<EOR>"), -1, Qt::CaseInsensitive);
        if (end >= 0 && adif.mid(end + 5).startsWith(u'&')) {
            head += adif.mid(end + 5);
            adif.truncate(end + 5);
        }
        if (!adif.contains(u'<') && has(adif, "%3C")) { adif = QUrl::fromPercentEncoding(adif.toUtf8()); }
        if (!adif.contains(u'<') && has(adif, "&lt;")) {
            adif.replace(QStringLiteral("&lt;"), QStringLiteral("<")).replace(QStringLiteral("&gt;"), QStringLiteral(">"))
                .replace(QStringLiteral("&quot;"), QStringLiteral("\"")).replace(QStringLiteral("&#039;"), QStringLiteral("'"))
                .replace(QStringLiteral("&amp;"), QStringLiteral("&"));
        }
    }
    QHash<QString, QString> values;
    for (const QString& part : head.split(u'&', Qt::SkipEmptyParts)) {
        const qsizetype at = part.indexOf(u'=');
        if (at <= 0) { continue; }
        QString value = part.mid(at + 1);
        if (!value.contains(u' ') && !has(value, "%20")) { value.replace(u'+', u' '); }
        values.insert(part.left(at).trimmed().toUpper(), QUrl::fromPercentEncoding(value.toUtf8()).trimmed());
    }
    Reply out;
    const QString result = values.value(QStringLiteral("RESULT")).toUpper();
    const QString status = values.value(QStringLiteral("STATUS")).toUpper();
    out.reason = values.value(QStringLiteral("REASON"));
    out.logId = values.value(QStringLiteral("LOGID"));
    static const QRegularExpression callsign(QStringLiteral("^[A-Z0-9/]{3,20}$"));
    if (const QString call = values.value(QStringLiteral("CALLSIGN")).toUpper(); callsign.match(call).hasMatch()) { out.callsign = call; }
    static const QRegularExpression number(QStringLiteral("^\\d{1,12}$"));
    if (const QString book = values.value(QStringLiteral("BOOKID")); number.match(book).hasMatch()) { out.book = book; }
    for (const QString& one : values.value(QStringLiteral("LOGIDS")).split(u',', Qt::SkipEmptyParts)) {
        out.lastId = std::max(out.lastId, one.trimmed().toLongLong());
    }
    const bool counted = values.contains(QStringLiteral("COUNT"));
    out.count = values.value(QStringLiteral("COUNT")).toInt();

    if (result == u"OK" || result == u"REPLACE") {
        out.kind = Kind::Ok;
        out.problem = ServiceProblem::None;
        const QString records = adif.trimmed();
        out.adif = records.toUtf8();
        if (out.lastId < 0) {
            for (auto all = ids.globalMatch(records); all.hasNext();) { out.lastId = std::max(out.lastId, all.next().captured(1).toLongLong()); }
        }
        const int there = int(records.count(QStringLiteral("<EOR>"), Qt::CaseInsensitive));
        if (!counted) { out.count = there; }
        out.whole = records.isEmpty() ? out.count == 0
                                      : records.endsWith(QStringLiteral("<EOR>"), Qt::CaseInsensitive) && there >= std::min(out.count, kPage);
        return out;
    }
    if (result.isEmpty() && status.isEmpty()) { return out; }
    // A subscription is named before a key is: "valid subscription" is about it.
    if (has(out.reason, "subscription") || has(out.reason, "subscriber")) {
        out.problem = ServiceProblem::SubscriptionEnded;
        out.kind = Kind::Refused;
    } else if (result == u"AUTH" || status == u"AUTH" || has(out.reason, "api key") || has(out.reason, "access key")) {
        out.problem = ServiceProblem::KeyRefused;
        out.kind = Kind::Refused;
    } else if (result == u"FAIL" || status == u"FAIL") {
        static const QRegularExpression nothing(QStringLiteral("^no (?:\\w+ )?(?:logs?|logbook entries|entries|records?|results?|qsos?|contacts|match(?:es)?)\\b"),
                                                QRegularExpression::CaseInsensitiveOption);
        out.problem = ServiceProblem::None;
        out.kind = has(out.reason, "duplicate") ? Kind::Duplicate
            : nothing.match(out.reason).hasMatch() || (counted && out.count == 0 && out.reason.isEmpty()) ? Kind::Nothing
                                                                                                          : Kind::Refused;
    }
    return out;
}

bool QrzLogbook::Fetched::next()
{
    constexpr qsizetype kEnd = 5; // <EOR>
    if (!m_file) {
        static const QRegularExpression start(QStringLiteral("(?:^\\s*|&)ADIF="), QRegularExpression::CaseInsensitiveOption);
        const QRegularExpressionMatch match = start.match(QString::fromLatin1(from.head)); // So that a letter is a byte.
        if (!match.hasMatch()) {
            said = read(from.head);
            return false;
        }
        m_head = from.head.first(match.capturedStart());
        m_start = match.capturedEnd();
        const QByteArray first = from.head.mid(m_start);
        if (!first.contains('<')) {
            m_written = first.toUpper().contains("%3C") ? AnswerFile::Written::Percent
                : first.contains("&lt;")                ? AnswerFile::Written::Html
                                                        : AnswerFile::Written::Plain;
        }
        m_file.emplace(from.file, m_start, m_written);
    }
    for (int i = 0; i < kPieces; ++i) {
        const QByteArray piece = m_file->piece();
        if (!piece.isEmpty()) {
            // From just before it, where an <EOR> may begin.
            const QByteArray text = m_rest.right(kEnd - 1) + piece;
            const QByteArray upper = text.toUpper();
            if (const qsizetype last = upper.lastIndexOf("<EOR>"); last >= 0) {
                m_count += int(upper.count("<EOR>"));
                m_rest = text.mid(last + kEnd);
            } else {
                m_rest += piece;
            }
            // Only a little can come after the records.
            if (m_rest.size() > 2 * ServiceHttp::kHeadBytes) { m_rest = m_rest.right(ServiceHttp::kHeadBytes); }
            continue;
        }
        const QByteArray rest = m_rest.trimmed();
        const bool ends = rest.isEmpty() || rest.startsWith('&');
        said = read(m_head + (ends ? rest : QByteArray()));
        if (m_file->failed()) {
            said = {};
        } else if (said.kind == Reply::Kind::Ok) {
            if (said.count == 0) { said.count = m_count; }
            said.whole = m_count > 0 ? ends && m_count >= std::min(said.count, kPage) : rest.isEmpty() && said.count == 0;
        }
        records.emplace(AnswerFile(from.file, m_start, m_written));
        return false;
    }
    return true;
}

QByteArray QrzLogbook::recordFor(const QByteArray& adif)
{
    static const QSet<QString> kKept{QStringLiteral("NOTES"), QStringLiteral("NOTES_INTL"), QStringLiteral("EMAIL"),
                                     QStringLiteral("ADDRESS"), QStringLiteral("ADDRESS_INTL")};
    QMap<QString, QString> fields = LogbookStore::fieldsIn(adif);
    fields.removeIf([](const auto& field) {
        return field.key().startsWith(u"APP_") || field.key().contains(u"QSL") || field.key().contains(u"UPLOAD") || kKept.contains(field.key());
    });
    return LogbookStore::recordFrom(fields);
}

void QrzLogbook::ask(const QString& secret, const char* action, const QList<QPair<QByteArray, QByteArray>>& more, bool toFile,
                     std::function<void(const ServiceReply&)> done)
{
    // A form has "+" for a space, so every value is written out in full.
    QByteArray form = "KEY=" + QUrl::toPercentEncoding(secret) + "&ACTION=" + action;
    for (const auto& [name, value] : more) { form += '&' + name + '=' + QByteArray(QUrl::toPercentEncoding(QString::fromUtf8(value))); }
    QNetworkRequest request(m_endpoint);
    request.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("NereusSDR"));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/x-www-form-urlencoded");
    if (toFile && m_logbook) {
        m_http.fetch(request, "POST", form, m_logbook->places().stateFolder, this, std::move(done));
    } else {
        m_http.send(request, "POST", form, this, std::move(done));
    }
}

// ---- what is due -----------------------------------------------------------

void QrzLogbook::work()
{
    if (m_busy) {
        m_again = true;
    } else if (m_loaded && m_signIn) {
        m_timer.start(0);
    }
}

void QrzLogbook::rest(int ms)
{
    m_busy = false;
    m_timer.start(ms);
}

std::optional<QrzLogbook::Look> QrzLogbook::lookIn(LogbookStore& store, const ServiceQueue::Key& key, const QDateTime& now)
{
    ServiceLog log = logIn(store);
    Look out;
    const std::optional<bool> on = log.isOn();
    if (!on) { return std::nullopt; }
    out.on = *on;
    const QString service = QString::fromLatin1(kService);
    const auto look = ServiceQueue(store, service, QString::fromLatin1(kDestination), key).look(now);
    const auto confirmations = ServiceQueue(store, service, QString::fromLatin1(kConfirmations), key).look(now);
    const auto since = log.resume(QString::fromLatin1(kConfirmations));
    if (!look || !confirmations || !since) { return std::nullopt; }
    out.status = look->status;
    out.next = look->next;
    if (out.next) {
        const std::optional<LogContact> contact = store.contact(out.next->uid);
        out.rev = contact ? contact->rev : 0;
    }
    out.confirmations = confirmations->status;
    out.since = *since;
    return out;
}

void QrzLogbook::step()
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
        if (replaced && !ServiceQueue(store, QString::fromLatin1(kService), key.account, key).signInReplaced()) { return std::nullopt; }
        ServiceLog log = logIn(store);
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

void QrzLogbook::looked(const Look& look)
{
    m_refused = isSignInRefused(look.status.problem);
    if (m_refused) { // Until there is another key.
        if (m_compare && m_compare->phase == Compare::Phase::Reading) { compareFailed(problemText(id(), ServiceProblem::KeyRefused, look.status.waiting)); }
        return;
    }
    if (look.more) {
        m_timer.start(0);
    } else if (isOtherCallsign()) {
        return; // Until the operator says that it is right.
    } else if (m_compare && m_compare->phase == Compare::Phase::Reading) {
        readPage(); // The operator waits for this.
    } else if (look.on && look.next) {
        send(*look.next, look.rev);
    } else {
        sleep(look);
    }
}

// Nothing to send: the confirmations, when they are due, or nothing for a while.
void QrzLogbook::sleep(const Look& look)
{
    const QDateTime now = m_now();
    const QDateTime night = lastNight(now);
    const ServiceQueue::Status& last = look.confirmations;
    const bool nightly = m_signIn->options.value("confirmations").toBool(true);
    const auto isLater = [&now](const QDateTime& at) { return at.isValid() && at > now; };
    const bool due = nightly && !isLater(last.nextAttempt) && !isLater(m_readAfter)
        && (!last.lastSuccess.isValid() || last.lastSuccess < night || last.problem != ServiceProblem::None);
    if (std::exchange(m_checkNow, false) || due) {
        readConfirmations(std::exchange(m_checkAll, false) || look.since.isEmpty() ? QString::fromLatin1(kBeginning) : look.since);
        return;
    }
    qint64 next = kMostSleepMs;
    const auto until = [&](const QDateTime& at) {
        if (isLater(at)) { next = std::min(next, now.msecsTo(at)); }
    };
    if (look.on) { until(look.status.nextAttempt); }
    if (nightly) {
        until(last.nextAttempt);
        until(m_readAfter);
        until(night.addDays(1));
    }
    m_timer.start(m_again ? 0 : int(next));
}

void QrzLogbook::note(Outcome outcome)
{
    m_outcome = std::move(outcome);
    m_busy = true;
    writeOutcome();
}

void QrzLogbook::writeOutcome()
{
    if (!m_logbook) { return; }
    m_logbook->worker()->ask<bool>(this, *m_outcome, [this, turn = m_turn](bool saved) {
        if (!saved) {
            // Whatever is in use by now: what QRZ has must not be sent again.
            m_notSaved = tr("The logbook could not note what QRZ answered. Nothing more is sent until it can.");
            if (turn == m_turn) { m_busy = false; }
            m_timer.start(kLogRetryMs);
            return;
        }
        m_notSaved.clear();
        m_outcome.reset();
        if (turn != m_turn) {
            work();
        } else {
            rest(m_pauseMs);
        }
    });
}

void QrzLogbook::keyRefused()
{
    m_refused = true;
    const ServiceQueue::Key mine = key();
    note([mine, now = m_now()](LogbookStore& store) {
        return ServiceQueue(store, QString::fromLatin1(kService), mine.account, mine).failed({}, ServiceProblem::KeyRefused, now);
    });
}

// ---- sending ---------------------------------------------------------------

void QrzLogbook::send(const ServiceQueue::Contact& contact, qint64 rev)
{
    m_busy = true;
    ask(m_signIn->secret, "INSERT", {{"ADIF", recordFor(contact.adif)}}, false, [this, contact, rev, key = key()](const ServiceReply& reply) {
        using Kind = Reply::Kind;
        const QDateTime now = m_now();
        ServiceProblem problem = problemWithShort(reply);
        const Reply said = problem == ServiceProblem::None ? read(reply.body) : Reply();
        if (problem == ServiceProblem::None) { problem = said.problem; }
        if (problem == ServiceProblem::KeyRefused) {
            keyRefused();
            return;
        }
        const QString service = id();
        const QString target = QString::fromLatin1(kDestination);
        if (problem != ServiceProblem::None) {
            // What is wrong with the whole logbook is not this contact's fault.
            const ServiceQueue::Contact one = problem == ServiceProblem::BadAnswer ? contact : ServiceQueue::Contact();
            note([=, after = reply.retryAfterSec](LogbookStore& store) {
                return ServiceQueue(store, service, target, key).failed(one, problem, now, after);
            });
            return;
        }
        if (said.kind == Kind::Ok || said.kind == Kind::Duplicate) {
            const ServiceLog::Sent sent{contact.uid, rev, said.logId.left(kLongestReason)};
            note([=](LogbookStore& store) {
                return logIn(store).sent({sent}, now) && ServiceQueue(store, service, target, key).sent(contact, now);
            });
            return;
        }
        const QString why = clean(said.reason, key.secret);
        note([=, reason = why.isEmpty() ? QStringLiteral("QRZ did not add it and gave no reason.") : why](LogbookStore& store) {
            return ServiceQueue(store, service, target, key).refused(contact, reason);
        });
    });
}

// ---- confirmations ---------------------------------------------------------

void QrzLogbook::readConfirmations(const QString& since)
{
    m_busy = true;
    const QByteArray what = "MODSINCE:" + since.toLatin1() + ";STATUS:CONFIRMED;TYPE:ADIF";
    ask(m_signIn->secret, "FETCH", {{"OPTION", what}}, true, [this, began = m_now()](const ServiceReply& reply) {
        if (const ServiceProblem problem = problemWith(reply); problem != ServiceProblem::None) {
            confirmationsFailed(problem, problem == ServiceProblem::AnswerTooLarge ? kTooLargeSec : reply.retryAfterSec);
        } else if (m_logbook) {
            // Not on this thread: the first answer can hold years of them.
            const auto fetched = std::make_shared<Fetched>(reply);
            m_logbook->worker()->inBatches(this, [fetched](LogbookStore&) { return fetched->next(); }, [this, fetched, began, turn = m_turn] {
                if (turn == m_turn) { takeConfirmations(fetched, began); }
            });
        }
    });
}

void QrzLogbook::takeConfirmations(const std::shared_ptr<Fetched>& fetched, const QDateTime& began)
{
    using Kind = Reply::Kind;
    const Reply& said = fetched->said;
    if (said.problem == ServiceProblem::KeyRefused) {
        keyRefused();
        return;
    }
    if (said.kind == Kind::Nothing) {
        confirmationsDone(began, {});
        return;
    }
    if (said.problem != ServiceProblem::None || said.kind != Kind::Ok || !said.whole) {
        confirmationsFailed(said.problem == ServiceProblem::None ? ServiceProblem::BadAnswer : said.problem, fetched->from.retryAfterSec);
        return;
    }
    const NextConfirmations next = [fetched](QVector<LogEntry>& out, int most, QString& problem) {
        if (!fetched->records) { return false; }
        const bool more = fetched->records->next(out, most);
        if (fetched->records->failed()) { problem = QStringLiteral("The answer could not be read from the disk."); }
        return more;
    };
    applyConfirmations(m_logbook, LogSource::QrzLogbook, next, this, [this, began, count = said.count, turn = m_turn](const ConfirmationReport& report) {
        if (turn != m_turn) { return; }
        if (!report.problem.isEmpty()) {
            // The same ones are asked for again, and what is marked stays so.
            m_notRead = tr("The confirmations from QRZ could not be saved. They are asked for again later. %1").arg(report.problem);
            m_readAfter = m_now().addSecs(kReadRetrySec);
            rest(m_pauseMs);
        } else if (count > 0 && report.confirmed + report.already + report.others + report.unmatched == 0) {
            confirmationsFailed(ServiceProblem::BadAnswer);
        } else {
            confirmationsDone(began, report);
        }
    });
}

void QrzLogbook::confirmationsFailed(ServiceProblem problem, int retryAfterSec)
{
    note([problem, retryAfterSec, key = key(), now = m_now()](LogbookStore& store) {
        return ServiceQueue(store, QString::fromLatin1(kService), QString::fromLatin1(kConfirmations), key).failed({}, problem, now, retryAfterSec);
    });
}

void QrzLogbook::confirmationsDone(const QDateTime& began, const ConfirmationReport& report)
{
    m_notRead.clear();
    m_readAfter = {};
    m_confirmed = report.confirmed;
    m_notInLog = report.unmatched;
    // QRZ does not say in which time zone its days are.
    const QString since = began.toUTC().date().addDays(-1).toString(QStringLiteral("yyyy-MM-dd"));
    note([since, key = key(), now = m_now()](LogbookStore& store) {
        const QString what = QString::fromLatin1(kConfirmations);
        return logIn(store).setResume(what, since) && ServiceQueue(store, QString::fromLatin1(kService), what, key).sent({}, now);
    });
}

// ---- comparing -------------------------------------------------------------

void QrzLogbook::startCompare(std::function<void(QJsonObject)> answer)
{
    using Phase = Compare::Phase;
    if (m_bring && m_bring->phase == Bring::Phase::Running) {
        answer(refusal(tr("Contacts from QRZ are being added. Compare again when that is done.")));
        return;
    }
    if (!m_compare || m_compare->phase == Phase::Done || m_compare->phase == Phase::Failed) {
        letGo(m_compare);
        m_compare = std::make_shared<Compare>();
        m_bring.reset();
        work();
    }
    answer({{"ok", true}, {"compare", m_compare->id}});
}

void QrzLogbook::readPage()
{
    m_busy = true;
    QByteArray what = "MAX:" + QByteArray::number(kPage);
    if (m_compare->after > 0) { what += ",AFTERLOGID:" + QByteArray::number(m_compare->after); }
    ask(m_signIn->secret, "FETCH", {{"OPTION", what}}, false, [this, id = m_compare->id](const ServiceReply& reply) {
        if (m_compare && m_compare->id == id) {
            pageArrived(reply);
        } else {
            rest(m_pauseMs); // It was given up.
        }
    });
}

void QrzLogbook::pageArrived(const ServiceReply& reply)
{
    if (const ServiceProblem problem = problemWith(reply); problem != ServiceProblem::None) {
        pageRead(problem, {}, 0, false);
        return;
    }
    struct Page {
        Reply said;
        int fresh{0};
        bool any{false};
    };
    // Not on this thread: 250 contacts can be long ones.
    m_logbook->worker()->ask<Page>(this, [body = reply.body, compare = m_compare](LogbookStore&) {
        Page page{read(body), 0, false};
        if (page.said.kind != Reply::Kind::Ok || !page.said.whole) { return page; }
        for (const LogEntry& record : AdifLog::parse(std::exchange(page.said.adif, {}))) {
            page.any = true;
            const QString number = logIdOf(record);
            if (!number.isEmpty() && compare->seen.contains(number)) { continue; }
            if (!number.isEmpty()) { compare->seen.insert(number); }
            compare->records.append(record);
            ++page.fresh;
        }
        return page;
    }, [this, compare = m_compare, turn = m_turn](const Page& page) {
        if (turn != m_turn) { return; }
        if (compare != m_compare) {
            rest(m_pauseMs); // It was given up.
            return;
        }
        const bool half = page.said.problem == ServiceProblem::None && page.said.kind == Reply::Kind::Ok && !page.said.whole;
        pageRead(half ? ServiceProblem::BadAnswer : page.said.problem, page.said, page.fresh, page.any);
    });
}

// `any` record was in it, and `fresh` ones were not in a page before.
void QrzLogbook::pageRead(ServiceProblem problem, const Reply& said, int fresh, bool any)
{
    using Kind = Reply::Kind;
    if (problem != ServiceProblem::None) {
        // Half of a logbook would make contacts look missing.
        m_logbook->worker()->ask<int>(this, [key = key(), now = m_now()](LogbookStore& store) {
            const auto look = lookIn(store, key, now);
            return look ? look->status.waiting : -1;
        }, [this, problem, compare = m_compare](int waiting) {
            if (compare == m_compare) { compareFailed(problemText(id(), problem, waiting)); }
        });
        if (problem == ServiceProblem::KeyRefused) {
            keyRefused();
        } else {
            rest(m_pauseMs);
        }
        return;
    }
    if (said.kind != Kind::Ok) {
        if (m_compare->pages > 0 || said.kind == Kind::Nothing) {
            compareLogs(); // There are no more.
        } else {
            const QString why = clean(said.reason, m_signIn->secret);
            compareFailed(why.isEmpty() ? tr("QRZ did not give the logbook and gave no reason.") : tr("QRZ did not give the logbook: %1").arg(why));
        }
        rest(m_pauseMs);
        return;
    }
    ++m_compare->pages;
    m_compare->read = int(m_compare->records.size());
    const bool more = said.count >= kPage && said.lastId > m_compare->after && fresh > 0;
    if (!any && said.count > 0) {
        compareFailed(problemText(id(), ServiceProblem::BadAnswer, 0));
    } else if (more && m_compare->pages >= kMostPages) {
        compareFailed(tr("Your QRZ logbook is too large to compare."));
    } else if (more) {
        m_compare->after = said.lastId;
    } else {
        compareLogs();
    }
    rest(m_pauseMs);
}

void QrzLogbook::compareFailed(const QString& problem)
{
    m_compare->phase = Compare::Phase::Failed;
    m_compare->problem = problem;
    auto records = std::make_shared<QVector<LogEntry>>(std::exchange(m_compare->records, {}));
    letGo(records);
}

void QrzLogbook::compareLogs()
{
    const std::shared_ptr<Compare> compare = m_compare;
    compare->phase = Compare::Phase::Comparing;
    auto seen = std::make_shared<QSet<QString>>(std::exchange(compare->seen, {}));
    letGo(seen);
    const auto result = std::make_shared<QrzComparison>(std::exchange(compare->records, {}));
    const auto problem = std::make_shared<QString>();
    m_logbook->worker()->inBatches(this, [result, problem](LogbookStore& store) {
        const bool more = result->next(store);
        *problem = store.error();
        return more;
    }, [this, compare, result, problem] {
        if (compare != m_compare) { return; }
        if (!problem->isEmpty()) {
            compareFailed(*problem);
            return;
        }
        compare->result = result;
        compare->at = m_now();
        compare->phase = Compare::Phase::Done;
    });
}

void QrzLogbook::tellCompared(const QJsonObject& request, std::function<void(QJsonObject)> answer)
{
    const QString list = request.value("list").toString();
    const qsizetype after = std::max<qsizetype>(0, request.value("after").toInteger());
    const auto tell = [answer](const QJsonArray& rows, qsizetype from, qsizetype total) {
        QJsonObject out{{"ok", true}, {"total", total}, {"rows", rows}};
        if (from + rows.size() < total) { out.insert("next", from + rows.size()); }
        answer(out);
    };
    const auto uidOf = [](const QUuid& uid) { return uid.toString(QUuid::WithoutBraces); };
    if (list == "changed") {
        struct Read {
            QJsonArray rows;
            qsizetype total{-1};
        };
        m_logbook->worker()->ask<Read>(this, [after, uidOf](LogbookStore& store) {
            const auto changed = logIn(store).changedSince();
            if (!changed) { return Read(); }
            Read out{{}, changed->size()};
            for (const ServiceLog::Changed& one : changed->mid(std::min(after, changed->size()), kMostRows)) {
                const LogContact contact = store.contact(one.uid).value_or(LogContact());
                out.rows.append(QJsonObject{{"uid", uidOf(one.uid)}, {"call", inRow(contact.entry.call.toUpper())},
                                            {"at", timeIn(contact.entry.timeOn)}, {"band", inRow(bandOf(contact.entry))},
                                            {"mode", inRow(ContactFields::modeName(contact.entry.mode, contact.entry.submode))},
                                            {"deleted", one.deleted}});
            }
            return out;
        }, [tell, answer, after](const Read& read) {
            if (read.total < 0) {
                answer(refusal(tr("The logbook could not be read. Try again in a moment.")));
            } else {
                tell(read.rows, after, read.total);
            }
        });
        return;
    }
    QJsonArray rows;
    if (list == "added") {
        const QVector<QUuid> added = m_bring ? m_bring->uids : QVector<QUuid>();
        for (const QUuid& uid : added.mid(std::min(after, added.size()), kMostRows)) { rows.append(QJsonObject{{"uid", uidOf(uid)}}); }
        tell(rows, after, added.size());
        return;
    }
    if (!m_compare || !m_compare->result || request.value("compare").toString() != m_compare->id) {
        answer(refusal(tr("This comparison is over. Compare again.")));
        return;
    }
    const QrzComparison& result = *m_compare->result;
    const auto fill = [&](const auto& all, const auto& row) {
        for (qsizetype at = after; at < std::min<qsizetype>(all.size(), after + kMostRows); ++at) {
            QJsonObject one = row(all.at(at));
            one.insert("row", at);
            rows.append(one);
        }
        tell(rows, after, all.size());
    };
    if (list == "onlyThere") {
        fill(result.onlyThere, [](const LogEntry& entry) {
            const LogContact contact{0, {}, 0, {}, entry, {}};
            return QJsonObject{{"call", inRow(entry.call.toUpper())}, {"at", timeIn(entry.timeOn)}, {"band", inRow(bandOf(entry))},
                               {"mhz", entry.freqMHz}, {"mode", inRow(ContactFields::modeName(entry.mode, entry.submode))},
                               {"country", inRow(ContactFields::derive(entry).country)},
                               {"confirmed", contact.field(QStringLiteral("APP_QRZLOG_STATUS")).trimmed().toUpper() == u"C"}};
        });
    } else if (list == "onlyHere") {
        fill(result.onlyHere, [&uidOf](const QrzComparison::Here& one) {
            return QJsonObject{{"uid", uidOf(one.uid)}, {"call", inRow(one.call)}, {"at", timeIn(one.at)}, {"band", inRow(one.band)}, {"mode", inRow(one.mode)}};
        });
    } else if (list == "different") {
        fill(result.different, [&uidOf](const QrzComparison::Difference& one) {
            QJsonArray fields;
            for (const auto& field : one.fields) {
                fields.append(QJsonObject{{"name", field.name}, {"here", inRow(field.here)}, {"there", inRow(field.there)}});
            }
            return QJsonObject{{"uid", uidOf(one.uid)}, {"call", inRow(one.call)}, {"at", timeIn(one.at)}, {"fields", fields}};
        });
    } else {
        answer(refusal(tr("The QRZ logbook does not know that request.")));
    }
}

// ---- bringing in -----------------------------------------------------------

void QrzLogbook::bringIn(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    if (m_bring && m_bring->phase == Bring::Phase::Running) {
        answer(refusal(tr("Contacts from QRZ are being added already.")));
        return;
    }
    if (!m_compare || !m_compare->result || request.value("compare").toString() != m_compare->id) {
        answer(refusal(tr("This comparison is over. Compare again.")));
        return;
    }
    // It is all put together on the log's thread: every contact may be picked.
    const auto bring = std::make_shared<Bring>();
    const std::shared_ptr<Bring> before = std::exchange(m_bring, bring); // Another one is refused from now on.
    bring->device = device;
    m_logbook->worker()->ask<bool>(this, [bring, result = m_compare->result, request](LogbookStore&) {
        const QJsonObject contacts = request.value("contacts").toObject();
        const bool all = contacts.value("all").toBool();
        QSet<qint64> named;
        for (const QJsonValue& row : contacts.value(QLatin1StringView(all ? "except" : "only")).toArray()) { named.insert(row.toInteger(-1)); }
        QByteArray adif = LogFiles::adifHeader();
        for (qsizetype row = 0; row < result->onlyThere.size(); ++row) {
            if (named.contains(row) == all) { continue; }
            adif += result->onlyThere.at(row).toAdifRecord().toUtf8() + '\n';
            ++bring->asked;
        }
        bring->planner.emplace(adif);
        QMap<QUuid, Bring::Edit> edits;
        if (request.value("confirmations").toBool()) {
            for (const QrzComparison::Confirmed& one : result->confirmed) { edits.insert(one.uid, {one.uid, {}, true, one.date}); }
        }
        for (const QJsonValue& use : request.value("use").toArray()) {
            const qint64 row = use["row"].toInteger(-1);
            if (row < 0 || row >= result->different.size()) { continue; }
            const QrzComparison::Difference& one = result->different.at(row);
            const QJsonArray names = use["fields"].toArray();
            for (const auto& field : one.fields) {
                if (!names.contains(field.name)) { continue; }
                Bring::Edit& edit = edits[one.uid];
                edit.uid = one.uid;
                edit.fields.append(field);
            }
        }
        bring->edits = edits.values();
        return bring->asked > 0 || !bring->edits.isEmpty();
    }, [this, bring, before, answer](bool any) {
        if (!any) {
            if (m_bring == bring) { m_bring = before; }
            answer(refusal(tr("Nothing is picked.")));
            return;
        }
        letGo(m_compare); // What is in the log is different after this.
        answer({{"ok", true}});
        planBring(bring);
    });
}

void QrzLogbook::planBring(const std::shared_ptr<Bring>& bring)
{
    if (!m_logbook) { return; }
    m_logbook->worker()->inBatches(this, [bring, backups = m_logbook->backups(), now = m_now()](LogbookStore& store) {
        if (bring->device.isRemoved()) {
            bring->problem = gone();
            return false;
        }
        if (!bring->planned) {
            if (bring->planner->next(store)) { return true; }
            const ImportPlan& plan = bring->planner->plan();
            bring->planned = true;
            bring->problem = plan.problem;
            bring->changes = plan.toAdd;
            bring->left = plan.duplicate + plan.similar + plan.unreadable;
            bring->planner.reset();
            return bring->problem.isEmpty();
        }
        for (int done = 0; done < LogbookStore::kBatch && bring->nextEdit < bring->edits.size(); ++done, ++bring->nextEdit) {
            const Bring::Edit& edit = bring->edits.at(bring->nextEdit);
            const std::optional<LogContact> contact = store.contact(edit.uid);
            if (!store.error().isEmpty()) {
                bring->problem = store.error();
                return false;
            }
            ContactChange change{edit.uid, LogAction::Edit, contact ? contact->rev : 0, {}};
            if (contact && !contact->deletedAt.isValid()) {
                // One that was changed after the comparison stays as it is.
                for (const auto& field : edit.fields) {
                    if (contact->field(field.name).simplified() == field.here) { change.fields.insert(field.name, field.there); }
                }
                if (edit.confirmed && contact->field(QStringLiteral("APP_QRZLOG_STATUS")).trimmed().toUpper() != u"C") {
                    change.fields.insert(QStringLiteral("APP_QRZLOG_STATUS"), QStringLiteral("C"));
                    if (!edit.date.isEmpty()) { change.fields.insert(QStringLiteral("APP_QRZLOG_QSLDATE"), edit.date); }
                }
            }
            if (change.fields.isEmpty()) {
                ++bring->left;
            } else {
                bring->changes.append(change);
            }
        }
        if (bring->nextEdit < bring->edits.size()) { return true; }
        // The backup is not one that may fail: without it nothing is changed.
        if (const QString reason = backups->beforeChange(store, bring->group, bring->changes.size(), now); !reason.isEmpty()) {
            bring->problem = tr("Nothing was added, because the log could not be backed up first. %1").arg(reason);
        }
        return false;
    }, [this, bring] {
        if (!bring->problem.isEmpty()) {
            bring->phase = Bring::Phase::Failed;
        } else {
            bringNext(bring);
        }
    });
}

void QrzLogbook::bringNext(const std::shared_ptr<Bring>& bring)
{
    const auto over = [this, bring](Bring::Phase phase) {
        bring->phase = phase;
        auto changes = std::make_shared<QVector<ContactChange>>(std::exchange(bring->changes, {}));
        letGo(changes);
    };
    if (bring->next >= bring->changes.size() || !m_logbook) {
        over(Bring::Phase::Done);
        return;
    }
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.groupId = bring->group;
    set.source = LogSource::QrzLogbook;
    set.device = bring->device.name;
    set.deviceId = bring->device.id;
    set.title = tr("Brought in from QRZ");
    set.changes = bring->changes.mid(bring->next, LogbookStore::kBatch);
    bring->next += set.changes.size();
    m_logbook->worker()->ask<ApplyResult>(this, [set, now = m_now()](LogbookStore& store) {
        const ApplyResult result = store.apply(set); // No destination: nothing of it waits for a service.
        QVector<ServiceLog::Sent> there;
        for (const ContactChange& change : set.changes) {
            if (change.action != LogAction::Add) { continue; }
            there.append({change.uid, 0, change.fields.value(QStringLiteral("APP_QRZLOG_LOGID"))});
        }
        // Each also has QRZ's own number or came from there, so this is only
        // for one that lacks the number.
        if (result.status == ApplyResult::Status::Applied && !there.isEmpty()) { logIn(store).sent(there, now); }
        return result;
    }, [this, bring, set, over](const ApplyResult& result) {
        if (result.status != ApplyResult::Status::Applied) {
            bring->problem = result.reason.isEmpty() ? tr("The logbook did not take these contacts.") : result.reason;
            over(Bring::Phase::Failed);
            return;
        }
        for (const ContactChange& change : set.changes) {
            if (change.action == LogAction::Add) {
                ++bring->added;
                bring->uids.append(change.uid);
                continue;
            }
            const bool confirmed = change.fields.contains(QStringLiteral("APP_QRZLOG_STATUS"));
            bring->confirmed += confirmed ? 1 : 0;
            const int marks = confirmed ? 1 + int(change.fields.contains(QStringLiteral("APP_QRZLOG_QSLDATE"))) : 0;
            bring->changed += change.fields.size() > marks ? 1 : 0;
        }
        bringNext(bring);
    });
}

// ---- what is asked of it ---------------------------------------------------

void QrzLogbook::request(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString what = request.value("do").toString();
    if (!m_logbook) {
        answer(refusal(tr("The logbook is not open. Try again in a moment.")));
    } else if (what == "state") {
        tellState(std::move(answer));
    } else if (what == "test" || what == "signIn") {
        trySignIn(request, what == "signIn", device, std::move(answer));
    } else if (what == "signOut") {
        signOut(device, std::move(answer));
    } else if (what == "set") {
        changeSettings(request, device, std::move(answer));
    } else if (what == "compared") {
        tellCompared(request, std::move(answer));
    } else if (what == "stop") {
        letGo(m_compare);
        answer({{"ok", true}});
    } else if (what == "bringIn") {
        bringIn(request, device, std::move(answer));
    } else if (what == "retry" || what == "checkConfirmations" || what == "compare") {
        if (!m_signIn) {
            answer(refusal(tr("Enter your QRZ logbook key in Setup first.")));
        } else if (m_refused) {
            answer(refusal(tr("QRZ refused the key. Enter a new one in Setup.")));
        } else if (isOtherCallsign()) {
            answer(refusal(tr("Confirm first that this key is for the right logbook.")));
        } else if (what == "retry") {
            retry(std::move(answer));
        } else if (what == "compare") {
            startCompare(std::move(answer));
        } else {
            m_checkNow = true;
            m_checkAll = request.value("all").toBool();
            work();
            answer({{"ok", true}});
        }
    } else {
        answer(refusal(tr("The QRZ logbook does not know that request.")));
    }
}

void QrzLogbook::retry(std::function<void(QJsonObject)> answer)
{
    m_checkNow = true;
    m_checkAll = false;
    m_logbook->worker()->ask<bool>(this, [key = key()](LogbookStore& store) {
        return ServiceQueue(store, QString::fromLatin1(kService), QString::fromLatin1(kDestination), key).retry();
    }, [this, answer = std::move(answer)](bool saved) {
        work();
        answer(saved ? QJsonObject{{"ok", true}} : refusal(tr("The logbook could not be changed. Try again in a moment.")));
    });
}

QString QrzLogbook::problemIn(const Look& look) const
{
    const int waiting = look.status.waiting;
    if (m_refused || isSignInRefused(look.status.problem)) { return problemText(id(), ServiceProblem::KeyRefused, waiting); }
    if (isOtherCallsign()) {
        return tr("This QRZ logbook key is for %1, and your callsign is %2. Nothing is sent or read until you confirm that this is right.")
            .arg(option("callsign"), m_stationCall().trimmed().toUpper());
    }
    if (!m_notSaved.isEmpty()) { return m_notSaved; }
    if (!m_notRead.isEmpty()) { return m_notRead; }
    if (look.on && look.status.problem != ServiceProblem::None) { return problemText(id(), look.status.problem, waiting); }
    if (look.confirmations.problem != ServiceProblem::None) { return problemText(id(), look.confirmations.problem, waiting); }
    if (look.on && look.status.refused > 0) {
        return look.status.refused == 1 ? tr("QRZ did not take 1 contact. Correct it in the log and try again.")
                                        : tr("QRZ did not take %1 contacts. Correct them in the log and try again.").arg(look.status.refused);
    }
    return {};
}

void QrzLogbook::tellState(std::function<void(QJsonObject)> answer)
{
    struct Read {
        std::optional<Look> look;
        std::optional<QVector<ServiceQueue::Refusal>> refusals;
        std::optional<int> older;
        std::optional<ServiceLog::Before> before;
        qsizetype changed{0};
    };
    const QDateTime now = m_now();
    m_logbook->worker()->ask<Read>(this, [key = key(), now](LogbookStore& store) {
        Read read;
        read.look = lookIn(store, key, now);
        read.refusals = ServiceQueue(store, QString::fromLatin1(kService), QString::fromLatin1(kDestination), key).refusals();
        ServiceLog log = logIn(store);
        read.older = log.older(ServiceLog::dayOf(now));
        read.before = log.before();
        read.changed = log.changedSince().value_or(QVector<ServiceLog::Changed>()).size();
        return read;
    }, [this, answer = std::move(answer)](const Read& read) {
        if (!read.look) {
            answer(refusal(tr("The logbook could not be read. Try again in a moment.")));
            return;
        }
        const Look& look = *read.look;
        const QString problem = m_signIn ? problemIn(look) : QString();
        const bool other = isOtherCallsign();
        const bool refusedKey = m_signIn && (m_refused || isSignInRefused(look.status.problem));
        const bool stopped = refusedKey || other || !m_notSaved.isEmpty();
        const bool trouble = !m_notRead.isEmpty() || (look.on && look.status.problem != ServiceProblem::None)
            || look.confirmations.problem != ServiceProblem::None;
        QJsonArray refused;
        for (const ServiceQueue::Refusal& one : read.refusals.value_or(QVector<ServiceQueue::Refusal>())) {
            refused.append(QJsonObject{{"uid", one.uid.toString(QUuid::WithoutBraces)}, {"call", one.call},
                                       {"attempts", one.attempts}, {"reason", one.reason}});
        }
        // Without anything to wait for, only the operator can put it right.
        const QString state = !m_signIn    ? QStringLiteral("off")
            : stopped                      ? QStringLiteral("broken")
            : trouble                      ? QStringLiteral("waiting")
            : !problem.isEmpty()           ? QStringLiteral("broken")
            : !look.on                     ? QStringLiteral("off")
            : look.status.waiting > 0      ? QStringLiteral("waiting")
                                           : QStringLiteral("ok");
        QJsonObject out{{"ok", true}, {"service", id()}, {"signedIn", m_signIn.has_value()},
                        {"canSignIn", m_signIns && m_signIns->canWrite()}, {"enabled", look.on}, {"state", state},
                        {"problem", problem}, {"keyRefused", refusedKey}, {"waiting", look.status.waiting}, {"refused", refused},
                        {"callsign", option("callsign")}, {"otherCallsign", other},
                        {"nightly", !m_signIn || m_signIn->options.value("confirmations").toBool(true)},
                        {"changedSinceSent", read.changed}, {"lastOk", timeIn(look.status.lastSuccess)},
                        {"nextTry", timeIn(look.status.nextAttempt)}, {"confirmationsAt", timeIn(look.confirmations.lastSuccess)},
                        {"confirmed", m_confirmed}, {"notInLog", m_notInLog}};
        if (read.older) { out.insert("older", *read.older); }
        if (read.before) {
            out.insert("before", read.before->contacts);
            out.insert("beforeDay", read.before->day.isValid() ? read.before->day.date().toString(Qt::ISODate) : QString());
        }
        if (m_compare) {
            using Phase = Compare::Phase;
            const Phase phase = m_compare->phase;
            QJsonObject compare{{"id", m_compare->id}, {"read", m_compare->read}, {"problem", m_compare->problem},
                                {"phase", phase == Phase::Reading     ? "reading"
                                     : phase == Phase::Comparing ? "comparing"
                                     : phase == Phase::Done      ? "done"
                                                                 : "failed"}};
            if (m_compare->result) {
                const QrzComparison& result = *m_compare->result;
                QJsonArray calls;
                for (const QrzComparison::Confirmed& one : result.confirmed.mid(0, kMostCalls)) { calls.append(inRow(one.call)); }
                compare.insert("at", timeIn(m_compare->at));
                compare.insert("onlyThere", result.onlyThere.size());
                compare.insert("onlyHere", result.onlyHere.size());
                compare.insert("different", result.different.size());
                compare.insert("confirmations", result.confirmed.size());
                compare.insert("confirmedCalls", calls);
                compare.insert("same", result.same);
                compare.insert("deletedHere", result.deletedHere);
                compare.insert("unreadable", result.unreadable);
            }
            out.insert("compare", compare);
        }
        if (m_bring) {
            using Phase = Bring::Phase;
            const bool any = m_bring->added + m_bring->confirmed + m_bring->changed > 0;
            out.insert("bringIn", QJsonObject{{"phase", m_bring->phase == Phase::Running ? "running" : m_bring->phase == Phase::Done ? "done" : "failed"},
                                              {"asked", m_bring->asked}, {"added", m_bring->added}, {"confirmed", m_bring->confirmed},
                                              {"changed", m_bring->changed}, {"left", m_bring->left}, {"problem", m_bring->problem},
                                              {"group", any ? m_bring->group.toString(QUuid::WithoutBraces) : QString()}});
        }
        answer(out);
    });
}

void QrzLogbook::changeOption(const QString& name, const QJsonValue& value, const LogDevice& device,
                              std::function<void(QJsonObject)> answer)
{
    if (!m_signIn || !m_signInWork) {
        answer(refusal(tr("Enter your QRZ logbook key in Setup first.")));
        return;
    }
    const auto removed = std::make_shared<bool>(false);
    m_signInWork->change(id(), [name, value, device, removed, secret = m_signIn->secret](const std::optional<SignIn>& kept) {
        *removed = device.isRemoved();
        if (*removed || !kept || kept->secret != secret) { return std::optional<SignIn>(); }
        std::optional<SignIn> next = kept;
        next->options.insert(name, value);
        return next;
    }, [this, name, value, removed, answer, turn = m_turn](bool ok) {
        if (!ok || *removed) {
            answer(refusal(*removed ? gone() : tr("The Core could not change this. Nothing was changed.")));
            return;
        }
        if (m_signIn && turn == m_turn) { m_signIn->options.insert(name, value); }
        work();
        answer({{"ok", true}});
    });
}

void QrzLogbook::changeSettings(const QJsonObject& request, const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString no = tr("The Core could not change this. Nothing was changed.");
    if (request.value("acceptCallsign").toBool()) {
        changeOption(QStringLiteral("acceptedFor"), ownCall(m_stationCall()), device, std::move(answer));
        return;
    }
    if (request.value("confirmations").isBool()) {
        changeOption(QStringLiteral("confirmations"), request.value("confirmations"), device, std::move(answer));
        return;
    }
    if (!request.value("enabled").isBool()) {
        answer(refusal(no));
        return;
    }
    const bool on = request.value("enabled").toBool();
    if (on && !m_signIn) {
        answer(refusal(tr("Enter your QRZ logbook key first.")));
        return;
    }
    const std::optional<bool> older = request.value("older").isBool() ? std::optional(request.value("older").toBool()) : std::nullopt;
    m_logbook->worker()->ask<QJsonObject>(this, [on, older, device, no, today = ServiceLog::dayOf(m_now())](LogbookStore& store) {
        ServiceLog log = logIn(store);
        if (device.isRemoved()) { return refusal(gone()); }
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

void QrzLogbook::trySignIn(const QJsonObject& request, bool keep, const LogDevice& device, std::function<void(QJsonObject)> answer,
                           int waited)
{
    const bool inUse = !keep && !request.contains("key");
    const QString secret = inUse ? key().secret : request.value("key").toString().trimmed();
    if (secret.isEmpty() || secret.size() > kLongestKey || !isPlainText(secret)) {
        answer(refusal(tr("Enter your QRZ logbook key. It is on the Settings page of your logbook on QRZ.com, and is not your password.")));
        return;
    }
    if (inUse && m_refused) {
        answer(refusal(tr("QRZ refused the key. Enter a new one in Setup.")));
        return;
    }
    if (keep && (!m_signIns || !m_signIns->canWrite())) {
        answer(refusal(tr("This Core has no safe place to keep a key.")));
        return;
    }
    if (m_busy && waited < kLongestWait) { // Mostly it is over in a moment.
        QTimer::singleShot(kAgainMs, this, [=, this] { trySignIn(request, keep, device, answer, waited + kAgainMs); });
        return;
    }
    if (m_busy) {
        // "busy" tells a page to ask again by itself.
        answer({{"ok", false}, {"busy", true}, {"reason", tr("Something else is being done with your QRZ logbook. Try again in a moment.")}});
        return;
    }
    m_timer.stop();
    m_busy = true;
    m_trial = std::make_unique<Trial>(Trial{{{}, secret, {}}, keep, device, std::move(answer)});
    ask(secret, "STATUS", {}, false, [this](const ServiceReply& reply) { tried(reply); });
}

void QrzLogbook::tried(const ServiceReply& reply)
{
    const std::shared_ptr<Trial> trial = std::move(m_trial);
    ServiceProblem problem = problemWithShort(reply);
    const Reply said = problem == ServiceProblem::None ? read(reply.body) : Reply();
    if (problem == ServiceProblem::None) { problem = said.problem; }
    if (problem == ServiceProblem::None && said.kind != Reply::Kind::Ok) { problem = ServiceProblem::BadAnswer; }
    const QString theirs = clean(said.callsign, trial->signIn.secret);
    if (problem != ServiceProblem::None || !trial->keep) {
        if (problem == ServiceProblem::KeyRefused && m_signIn && !m_refused && m_signIn->secret == trial->signIn.secret) {
            keyRefused();
        } else {
            rest(m_pauseMs);
        }
        if (problem == ServiceProblem::None) {
            trial->answer({{"ok", true}, {"callsign", theirs}});
            return;
        }
        m_logbook->worker()->ask<int>(this, [key = key(), now = m_now()](LogbookStore& store) {
            const auto look = lookIn(store, key, now);
            return look ? look->status.waiting : -1;
        }, [this, trial, problem](int waiting) { trial->answer(refusal(problemText(id(), problem, waiting))); });
        return;
    }
    if (!theirs.isEmpty()) { trial->signIn.options.insert("callsign", theirs); }
    if (m_signIn) { trial->signIn.options.insert("confirmations", m_signIn->options.value("confirmations").toBool(true)); }
    const bool same = m_signIn && m_signIn->secret == trial->signIn.secret;
    const QString account = same ? accountOf(*m_signIn) : accountOf(trial->signIn) + (said.book.isEmpty() ? QString() : u'/' + said.book);
    trial->signIn.options.insert(kAccount, account);
    m_signInWork->write(id(), trial->signIn, [trial] { return !trial->device.isRemoved(); },
                        [this, trial, theirs, account, turn = m_turn](bool saved) {
        if (!saved) {
            if (turn == m_turn) { m_busy = false; }
            work();
            trial->answer(refusal(trial->device.isRemoved() ? gone()
                : m_signIn ? tr("The Core could not keep this key. The one from before is still in use.")
                           : tr("The Core could not keep this key.")));
            return;
        }
        // Before use(), which begins to send.
        m_logbook->worker()->ask<bool>(this, [account](LogbookStore& store) {
            return logIn(store).useAccount(account).value_or(false);
        }, [this, trial, theirs](bool isNew) {
            trial->answer({{"ok", true}, {"callsign", theirs}, {"otherCallsign", isOtherCallsign()}, {"newAccount", isNew}});
        });
        use(trial->signIn, true);
        // It may be another logbook, so all its confirmations are read once.
        m_checkNow = true;
        m_checkAll = true;
    });
}

void QrzLogbook::signOut(const LogDevice& device, std::function<void(QJsonObject)> answer)
{
    const QString no = tr("The Core could not remove the key.");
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
        // Another key later must not start sending by itself.
        m_logbook->worker()->ask<bool>(this, [](LogbookStore& store) {
            ServiceLog log = logIn(store);
            return log.turnOff() && log.setResume(QString::fromLatin1(kConfirmations), {});
        }, [answer](bool) { answer({{"ok", true}}); });
    });
}

} // namespace NereusSDR
