// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original requests to the logging services.
#include "ServiceHttp.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QIODevice>
#include <QNetworkReply>
#include <QPointer>
#include <QStorageInfo>
#include <QTemporaryFile>
#include <QTimer>

#include <algorithm>
#include <memory>
#include <utility>

namespace NereusSDR {
namespace {

constexpr int kLongestRetryAfterSec = 24 * 60 * 60;

int retryAfter(const QByteArray& header)
{
    bool ok = false;
    qint64 seconds = header.trimmed().toLongLong(&ok);
    if (!ok) {
        // "Tue, 22 Dec 2026 12:00:00 GMT", and Qt knows no "GMT" there.
        const QString text = QString::fromLatin1(header.trimmed()).replace(QStringLiteral("GMT"), QStringLiteral("+0000"));
        const QDateTime at = QDateTime::fromString(text, Qt::RFC2822Date);
        seconds = at.isValid() ? QDateTime::currentDateTimeUtc().secsTo(at) : 0;
    }
    return int(std::clamp<qint64>(seconds, 0, kLongestRetryAfterSec));
}

// What a request brings, for one sending. When the connection ends without an
// answer, Qt 6.8 sends the request again by itself, and a service that had
// taken the contact would get it once more. It has to rewind this first, which
// it cannot, so the request ends without an answer instead.
// Not a QBuffer: Qt would take the bytes out of one and rewind those.
class SentOnce final : public QIODevice {
public:
    SentOnce(QByteArray bytes, QObject* parent) : QIODevice(parent), m_bytes(std::move(bytes))
    {
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    }
    qint64 size() const override { return m_bytes.size(); }
    bool reset() override { return false; }

protected:
    qint64 readData(char* to, qint64 most) override
    {
        const qint64 count = std::min(most, m_bytes.size() - pos());
        std::copy_n(m_bytes.constData() + pos(), count, to);
        return count;
    }
    qint64 writeData(const char*, qint64) override { return -1; }

private:
    const QByteArray m_bytes;
};

} // namespace

ServiceHttp::ServiceHttp(int timeoutMs, qint64 maxBytes, int wholeMs)
    : m_timeoutMs(timeoutMs), m_maxBytes(maxBytes), m_wholeMs(wholeMs)
{
    m_writer.setMaxThreadCount(1);
}

ServiceHttp::~ServiceHttp() { cancel(); }

bool ServiceHttp::isAllowed(const QUrl& url)
{
    if (!url.isValid() || url.host().isEmpty() || !url.userInfo().isEmpty()) { return false; }
    const QString host = url.host();
    const bool here = host == u"127.0.0.1" || host == u"::1" || host == u"localhost";
    return url.scheme() == u"https" || (here && url.scheme() == u"http");
}

void ServiceHttp::cancel()
{
    ++m_turn;
    for (QNetworkReply* reply : m_network.findChildren<QNetworkReply*>()) {
        reply->disconnect();
        reply->abort();
        reply->deleteLater();
    }
}

QNetworkReply* ServiceHttp::start(const QNetworkRequest& asked, const QByteArray& verb, const QByteArray& body, int wholeMs,
                                  QObject* context, const std::function<void(ServiceReply)>& done)
{
    if (!isAllowed(asked.url())) {
        QMetaObject::invokeMethod(context, [done] {
            ServiceReply out;
            out.failure = ServiceReply::Failure::Insecure;
            done(out);
        }, Qt::QueuedConnection);
        return nullptr;
    }
    QNetworkRequest request = asked;
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    // Nothing a service sets is carried from one request to the next.
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    request.setTransferTimeout(m_timeoutMs);
    request.setRawHeader("Accept-Language", "en");
    // Asking twice changes nothing. Everything else goes once.
    SentOnce* const once = verb == "GET" ? nullptr : new SentOnce(body, &m_network);
    QNetworkReply* const reply = !once ? m_network.get(request)
        : verb == "POST"              ? m_network.post(request, once)
                                      : m_network.sendCustomRequest(request, verb, once);
    if (once) { once->setParent(reply); }
    reply->setParent(&m_network);
    QTimer::singleShot(wholeMs, reply, &QNetworkReply::abort);
    return reply;
}

// How it ended, without what was in it.
ServiceReply ServiceHttp::answerOf(QNetworkReply* reply)
{
    // Errors up to 199 are the connection's. The others stand for a status,
    // which the service has to explain itself.
    const bool broken = reply->error() != QNetworkReply::NoError && reply->error() < 200;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    ServiceReply out;
    if (status >= 300 && status < 400) {
        out.failure = ServiceReply::Failure::Redirect;
    } else if (broken || status == 0) {
        out.failure = ServiceReply::Failure::NoAnswer;
    } else {
        out.status = status;
        out.contentType = reply->header(QNetworkRequest::ContentTypeHeader).toString();
        out.retryAfterSec = retryAfter(reply->rawHeader("Retry-After"));
    }
    return out;
}

void ServiceHttp::send(const QNetworkRequest& asked, const QByteArray& verb, const QByteArray& body, QObject* context,
                       std::function<void(ServiceReply)> done)
{
    QNetworkReply* const reply = start(asked, verb, body, m_wholeMs, context, done);
    if (!reply) { return; }
    struct Read {
        QByteArray body;
        bool tooLarge{false};
    };
    const auto read = std::make_shared<Read>();
    const auto take = [reply, read, most = m_maxBytes] {
        if (read->tooLarge) { return; }
        const qint64 told = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong();
        read->body += reply->readAll();
        if (told <= most && read->body.size() <= most) { return; }
        read->tooLarge = true;
        read->body.clear();
        reply->abort();
    };
    QObject::connect(reply, &QNetworkReply::readyRead, reply, take);
    QObject::connect(reply, &QNetworkReply::finished, reply, &QObject::deleteLater);
    QObject::connect(reply, &QNetworkReply::finished, context, [reply, read, take, done = std::move(done)] {
        ServiceReply out = answerOf(reply);
        if (out.failure != ServiceReply::Failure::NoAnswer) { take(); }
        if (read->tooLarge) {
            out = {};
            out.failure = ServiceReply::Failure::TooLarge;
        } else if (out.status != 0) {
            out.body = read->body;
        }
        done(out);
    });
}

// ---- to a file ---------------------------------------------------------------

struct ServiceHttp::Saving {
    QPointer<QNetworkReply> reply;
    QPointer<QObject> context;
    std::function<void(ServiceReply)> done;
    QString folder;
    int turn{0};
    ServiceReply answer;
    bool writing{false};
    ServiceReply::Failure failure{ServiceReply::Failure::None};
    // Beside this thread, and only while `writing`.
    std::shared_ptr<QTemporaryFile> file;
    qint64 checkedAt{0};
};

namespace {

constexpr qint64 kPieceBytes = 1024 * 1024;
constexpr qint64 kLookAtDiskBytes = 16 * kPieceBytes;
constexpr qint64 kLeaveFreeBytes = 256LL * 1024 * 1024; // For the log and the rest of the Core.
constexpr int kOldFileSec = 24 * 60 * 60;
const QString kFileName = QStringLiteral("service-answer-");

// One that a crash left behind.
void removeOldFiles(const QString& folder)
{
    const QDateTime old = QDateTime::currentDateTimeUtc().addSecs(-kOldFileSec);
    for (const QFileInfo& one : QDir(folder).entryInfoList({kFileName + QStringLiteral("*.part")}, QDir::Files)) {
        if (one.lastModified() < old) { QFile::remove(one.absoluteFilePath()); }
    }
}

} // namespace

void ServiceHttp::fetch(const QNetworkRequest& asked, const QByteArray& verb, const QByteArray& body, const QString& folder,
                        QObject* context, std::function<void(ServiceReply)> done)
{
    QNetworkReply* const reply = start(asked, verb, body, std::max(m_wholeMs, kFileWholeMs), context, done);
    if (!reply) { return; }
    reply->setReadBufferSize(2 * kPieceBytes);
    const auto saving = std::make_shared<Saving>();
    saving->reply = reply;
    saving->context = context;
    saving->done = std::move(done);
    saving->folder = folder;
    saving->turn = m_turn;
    QObject::connect(reply, &QNetworkReply::readyRead, &m_here, [this, saving] { saveNext(saving); });
    QObject::connect(reply, &QNetworkReply::finished, &m_here, [this, saving] { saveNext(saving); });
}

void ServiceHttp::saveNext(const std::shared_ptr<Saving>& saving)
{
    using Failure = ServiceReply::Failure;
    if (saving->turn != m_turn || !saving->reply || saving->writing) { return; }
    QNetworkReply* const reply = saving->reply;
    ServiceReply& out = saving->answer;
    const bool tooLarge = reply->header(QNetworkRequest::ContentLengthHeader).toLongLong() > kMaxFileBytes || out.size > kMaxFileBytes;
    if (saving->failure == Failure::None && tooLarge) { saving->failure = Failure::TooLarge; }
    const QByteArray piece = saving->failure == Failure::None ? reply->read(kPieceBytes) : QByteArray();
    if (piece.isEmpty() && (reply->isFinished() || saving->failure != Failure::None)) {
        ServiceReply ended = answerOf(reply);
        if (saving->failure != Failure::None) {
            ended = {};
            ended.failure = saving->failure;
        } else if (ended.status != 0) {
            ended.file = std::exchange(saving->file, nullptr);
            ended.size = out.size;
            ended.head = out.head;
            ended.tail = out.tail;
        }
        saving->reply.clear();
        reply->disconnect(&m_here);
        reply->abort();
        reply->deleteLater();
        if (saving->context) { saving->done(ended); }
        return;
    }
    if (piece.isEmpty()) { return; }
    out.size += piece.size();
    if (out.head.size() < kHeadBytes) { out.head += piece.first(std::min(piece.size(), kHeadBytes - out.head.size())); }
    out.tail = (out.tail + piece.last(std::min(piece.size(), kTailBytes))).last(std::min<qint64>(out.size, kTailBytes));
    saving->writing = true;
    m_writer.start([this, saving, piece, size = out.size] {
        bool ok = true;
        if (!saving->file) {
            removeOldFiles(saving->folder);
            // Only the operator may read it.
            saving->file = std::make_shared<QTemporaryFile>(saving->folder + u'/' + kFileName + QStringLiteral("XXXXXX.part"));
            ok = saving->file->open() && !saving->file->fileName().isEmpty();
        }
        if (ok && (size - saving->checkedAt >= kLookAtDiskBytes || saving->checkedAt == 0)) {
            saving->checkedAt = size;
            const QStorageInfo disk(saving->folder);
            ok = !disk.isValid() || disk.bytesAvailable() > kLeaveFreeBytes;
        }
        ok = ok && saving->file->write(piece) == piece.size() && saving->file->flush();
        QMetaObject::invokeMethod(&m_here, [this, saving, ok] {
            saving->writing = false;
            if (!ok) { saving->failure = Failure::NoRoom; }
            saveNext(saving);
        }, Qt::QueuedConnection);
    });
}

} // namespace NereusSDR
