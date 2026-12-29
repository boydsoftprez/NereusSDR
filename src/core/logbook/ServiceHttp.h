// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original requests to the logging services.
#pragma once
#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QObject>
#include <QString>
#include <QThreadPool>

#include <functional>
#include <memory>

class QTemporaryFile;

namespace NereusSDR {

struct ServiceReply {
    int status{0}; // 0 with any failure: nothing of such a reply is used.
    QByteArray body;
    QString contentType;
    int retryAfterSec{0};
    enum class Failure { None, NoAnswer, Insecure, Redirect, TooLarge, NoRoom } failure{Failure::None};
    // From fetch() only. `body` is empty then: the answer is in the file, which
    // goes when nobody uses it any more, and its two ends are here.
    std::shared_ptr<QTemporaryFile> file;
    qint64 size{0};
    QByteArray head, tail;
};

// Every request that carries a sign-in goes through here. It is sent over
// HTTPS, or to this computer, and to no other place than the one it names. No
// address, header or body of a request is ever logged.
class NEREUS_CORE_EXPORT ServiceHttp {
public:
    static constexpr int kTimeoutMs = 30 * 1000;
    static constexpr int kWholeMs = 120 * 1000;
    static constexpr qint64 kMaxBytes = 32LL * 1024 * 1024;
    // For an answer that goes to a file.
    static constexpr int kFileWholeMs = 30 * 60 * 1000;
    static constexpr qint64 kMaxFileBytes = 512LL * 1024 * 1024;
    static constexpr qsizetype kHeadBytes = 64 * 1024;
    static constexpr qsizetype kTailBytes = 4 * 1024;
    explicit ServiceHttp(int timeoutMs = kTimeoutMs, qint64 maxBytes = kMaxBytes, int wholeMs = kWholeMs);
    ~ServiceHttp();
    Q_DISABLE_COPY_MOVE(ServiceHttp)

    // HTTPS, or HTTP to 127.0.0.1, ::1 or localhost, with no name or password
    // in the address.
    static bool isAllowed(const QUrl& url);

    // `done` runs once on the thread of `context`, which is this one, and
    // never before send() returns. It does not run when `context` is gone or
    // after cancel(). A reply that stops halfway, one with nothing new in it
    // for `timeoutMs`, and one that takes `wholeMs` in all, is NoAnswer. Every
    // request asks for English, whatever this computer speaks, because some
    // answers can only be told apart by their words.
    void send(const QNetworkRequest& request, const QByteArray& verb, const QByteArray& body, QObject* context,
              std::function<void(ServiceReply)> done);
    // The same for an answer that can be long, which goes to a file in
    // `folder`. It is written beside this thread, a piece at a time, and what
    // the service still has waits meanwhile. NoRoom when the disk is nearly full.
    void fetch(const QNetworkRequest& request, const QByteArray& verb, const QByteArray& body, const QString& folder,
               QObject* context, std::function<void(ServiceReply)> done);
    void cancel();

private:
    struct Saving;
    QNetworkReply* start(const QNetworkRequest& request, const QByteArray& verb, const QByteArray& body, int wholeMs, QObject* context,
                         const std::function<void(ServiceReply)>& done);
    void saveNext(const std::shared_ptr<Saving>& saving);
    static ServiceReply answerOf(QNetworkReply* reply);
    const int m_timeoutMs;
    const qint64 m_maxBytes;
    const int m_wholeMs;
    QNetworkAccessManager m_network;
    int m_turn{0}; // Moves on when what was asked is given up.
    QObject m_here;
    QThreadPool m_writer; // Of one thread. It goes first, and waits.
};

} // namespace NereusSDR
