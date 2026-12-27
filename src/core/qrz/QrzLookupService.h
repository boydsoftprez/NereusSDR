// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original QRZ lookups for every device.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"
#include "core/logbook/ServiceHttp.h"
#include "core/logbook/ServiceQueue.h"
#include "core/logbook/SignInStore.h"

#include <QDeadlineTimer>
#include <QHash>
#include <QHostAddress>
#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QPointer>
#include <QThreadPool>
#include <QUrl>

#include <functional>
#include <memory>
#include <optional>

namespace NereusSDR {

class LogbookService;
struct QrzRecord;

// Looks callsigns up on QRZ with one sign-in, for this program and every device
// that is paired with it. What was found, and what QRZ does not have, is kept
// until the program ends or the sign-in changes.
class NEREUS_CORE_EXPORT QrzLookupService final : public QObject, public LogService {
    Q_OBJECT
public:
    // Without a store there is no sign-in and none can be made. Whether QRZ
    // refused the password before is kept in the log.
    QrzLookupService(LogbookService* logbook, std::unique_ptr<SignInStore> signIns, QObject* parent = nullptr);
    ~QrzLookupService() override;

    // LogService. "lookup" takes "call" and "photo", and is answered
    //   {"ok","signedIn","found","record","source","problem"}
    // or, with "photo" true, {"ok","signedIn","photo"}: a JPEG in base64, or
    // nothing. A callsign that QRZ does not have is an answer, not a problem.
    // "problem" is for the operator, and "ok" is false when nothing could be
    // looked up. "signIn" and "test" take "user" and "password", and "test"
    // without them tries the ones in use. No answer holds a user or a password.
    QString id() const override { return QStringLiteral("qrz"); }
    void work() override { next(); }
    QJsonObject told() const override;
    void request(const QJsonObject& request, const LogDevice& device,
                 std::function<void(QJsonObject)> answer) override;

    // A record as "lookup" gives it.
    static QJsonObject jsonOf(const QrzRecord& record);

    // Makes the JPEG that is sent out of a file from the internet, or nothing.
    // The core library has no code for pictures, so the program gives it
    // smallPhoto() before the first service is made. Without it there are no
    // photos. It is called on a thread of its own.
    static void setPhotoMaker(std::function<QByteArray(const QByteArray&)> maker);
    // On the internet, and not in this computer's own network.
    static bool isPublic(const QHostAddress& address);

    // A stand-in for QRZ, and one for whoever has the photos, with what a host
    // name stands for.
    void setEndpointForTest(const QUrl& endpoint);
    void setMostKeptForTest(int answers) { m_mostKept = answers; }
    using Places = std::function<QList<QHostAddress>(const QString& host)>;
    void setPhotosForTest(const QUrl& standIn, Places places);

private:
    struct Line;
    struct Trial;
    struct Result {
        ServiceProblem problem{ServiceProblem::None};
        bool signedIn{true};
        bool found{false};
        QJsonObject record;
        bool kept{false}; // Known already.
    };
    struct Wanted {
        QString call;
        QList<std::function<void(Result)>> askers;
    };

    std::unique_ptr<Line> newLine();
    void use(const std::optional<SignIn>& signIn, const QString& sessionKey = {});
    bool known() const { return m_loaded && (!m_signIn || m_refused.has_value()); }
    void findOut();
    // Runs `then` once it is known whether there is a sign-in that may be used.
    void whenKnown(std::function<void()> then);
    void lookUp(const QString& call, std::function<void(Result)> done);
    void next();
    void lookedUp(bool found, const QrzRecord& answered);
    void tellFirst(const Result& result);
    void tellAll(const Result& result);
    void refused();
    QString stateNow() const;
    // To every device, when it is another than before.
    void tellIfChanged();
    ServiceQueue::Key key() const;

    void answerLookup(const QJsonObject& request, std::function<void(QJsonObject)> answer);
    void answerState(const std::function<void(QJsonObject)>& answer);
    void trySignIn(const QJsonObject& request, bool keep, const LogDevice& device,
                   std::function<void(QJsonObject)> answer);
    void tryNow(std::unique_ptr<Trial> trial);
    void tried(bool ok);
    void signOut(const LogDevice& device, std::function<void(QJsonObject)> answer);

    using PhotoDone = std::function<void(QByteArray)>;
    void findPhoto(const QString& address, PhotoDone done);
    void checkPlaces(const QString& address, const QUrl& url, const QList<QHostAddress>& places);
    void fetchPhoto(const QString& address, const QUrl& url);
    void photoDone(const QString& address, const QByteArray& photo, bool keep);

    QPointer<LogbookService> m_logbook;
    std::shared_ptr<SignInStore> m_signIns;
    QUrl m_endpoint;
    std::unique_ptr<Line> m_line; // Null without a sign-in.
    std::optional<SignIn> m_signIn;
    bool m_loaded{false};
    std::optional<bool> m_refused; // Not known until the log has said.
    bool m_asking{false};          // The log.
    int m_turn{0};                 // Moves on with every other sign-in.
    QList<std::function<void()>> m_whenKnown;
    ServiceProblem m_problem{ServiceProblem::None};
    QJsonObject m_told;
    QDeadlineTimer m_rest{0}; // No new session before this.

    int m_mostKept{5000}; // Answers.
    bool m_busy{false}; // The first of m_wanted is being looked up.
    QList<Wanted> m_wanted;
    QHash<QString, Result> m_kept;

    std::unique_ptr<Trial> m_trial;
    int m_trials{0};

    ServiceHttp m_photoHttp;
    QUrl m_photoStandIn;
    Places m_places;
    QHash<QString, QList<PhotoDone>> m_photosWanted; // By address.
    QHash<QString, QByteArray> m_photos;             // An empty one is known to be none.

    std::unique_ptr<SignInWorker> m_signInWork;
    QThreadPool m_pool; // For the pictures. It goes first, and waits.
};

} // namespace NereusSDR
