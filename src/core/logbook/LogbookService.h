// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook service.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/LogTypes.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>

#include <functional>
#include <memory>

namespace NereusSDR {

class LogbookBackups;
class LogbookWorker;
class LogService;
class SpotSender;

struct NEREUS_CORE_EXPORT LogbookPlaces {
    QString logPath;
    QString backupFolder;
    QString stateFolder;
    // The log is beside the settings. The backups are in the service's state
    // folder on a Core that has one, and beside the log otherwise.
    static LogbookPlaces beside(const QString& settingsPath, const QString& stateFolder = {});
};

// The station log of a program that owns a radio: one for all its radios. It
// runs the same on a Core and inside a desktop window. Every answer comes on
// the thread of its `context`, and not at all once that is gone.
class NEREUS_CORE_EXPORT LogbookService final : public QObject {
    Q_OBJECT
public:
    // `now` gives local time.
    LogbookService(const LogbookPlaces& places, std::function<QDateTime()> now, QObject* parent = nullptr);
    ~LogbookService() override;

    const LogbookPlaces& places() const { return m_places; }
    LogbookWorker* worker() const { return m_worker.get(); }
    LogbookBackups* backups() const { return m_backups.get(); }

    // As LogbookStore::apply and undo, with a backup first where one is due.
    void apply(const ChangeSet& set, const QString& destination, QObject* context,
               std::function<void(ApplyResult)> done);
    void undo(const QUuid& groupId, const QUuid& opId, const LogDevice& device, QObject* context,
              std::function<void(ApplyResult)> done);

    // {"request":"answer","question":"<uuid>","choice":"keepOne"} answers an
    // open question. LogbookStore::answerQuestion says what each choice does.
    // "merge", "putBack" and "deleteHere" are about Wavelog, and the mirror
    // answers them with what Wavelog has at that moment.
    //
    // {"request":"backup","action":"list"}, "make", or "preview" or "restore"
    // with an "id". "useInstead", with an "id", and "startNew" are for a log
    // that is missing or damaged, which "list" says as "replace", and as
    // "missing". A restore may carry an "opId", a UUID of its own. Sent
    // again with the same one it restores nothing more and is answered as the
    // first time. The answer has "ok" and, when that is false, a
    // "reason" for the operator, and "unknown" when it is not such a request.
    //
    // "contacts" with an "id" answers some "records" of that backup as ADIF, how
    // many were "unreadable", and "next", which goes into the next request as
    // "after" until it is 0. Nothing is changed by it.
    //
    // {"request":"service","service":"<id>","do":"..."} goes to that service,
    // as LogService::request takes it.
    //
    // {"request":"confirmations","action":"list"} answers "total" and
    // "confirmations", those that fit no contact or several, and "hide" with an
    // "id" and "hidden" takes one off that list or puts it back.
    //
    // {"request":"locations","action":"list"} answers the station "locations",
    // each with how many "contacts" were logged from it. "save" takes a
    // "location", with a new id for a new one, and "remove" an "id" that has
    // no contacts. Both answer the new list.
    //
    // {"request":"lookup","call":"K1ABCD","photo":false} asks QRZ about a
    // station. QrzLookupService says how it is answered.
    //
    // {"request":"spot","call":"K1ABCD","hz":14250000,"comment":"","to":["cluster"]}
    // sends a spot, as SpotSender::send answers it.
    void request(const QJsonObject& request, const LogDevice& device, QObject* context,
                 std::function<void(QJsonObject)> answer);
    // What sends the spots. Not owned.
    void setSpotSender(SpotSender* sender);

    // The logging services this program runs, one for each id. A service takes
    // itself off before it goes.
    void addService(LogService* service);
    void removeService(LogService* service);
    // What LogService::told() of one says is different now.
    void serviceChanged() { emit documentChanged(); }
    // Of every service that tells it, in the order of their ids.
    QJsonArray toldServices() const;

    // Answers the text of one logbook.exchange.v2 request (LogbookWire) from a
    // paired device. `changed` says that the log is different now, and
    // `destination` is where new contacts go. What a device that is removed
    // was still waiting for is not done.
    void exchange(const QString& request, const LogDevice& device, const QString& destination, QObject* context,
                  std::function<void(QString reply, bool changed)> done);

    // The state of the log, without any contact:
    //   ready      the log has been opened, or could not be
    //   usable     contacts can be added
    //   readable   contacts can be read
    //   problem    why not everything works, for the operator
    //   headSeq, questions
    //   backup     {problem, count, last: {id, at, why, bytes, contacts}}
    QJsonObject document() const;

signals:
    void documentChanged();

private:
    void sendSpot(const QJsonObject& request, const LogDevice& device, QObject* context,
                  std::function<void(QJsonObject)> answer);
    void askService(const QJsonObject& request, const LogDevice& device, QObject* context,
                    std::function<void(QJsonObject)> answer);
    void logOpened(bool ok, bool readOnly, const QString& reason);
    // Compares the confirmations that fitted no contact with what is new in the
    // log. No service is asked.
    void compareConfirmations();
    void compareConfirmationsAfter(qint64 id);

    // Used on the log's thread too.
    struct NewLog;
    LogbookPlaces m_places;
    std::shared_ptr<NewLog> m_newLog;
    std::function<QDateTime()> m_now;
    std::unique_ptr<LogbookWorker> m_worker;
    std::unique_ptr<LogbookBackups> m_backups;
    QHash<QString, LogService*> m_services;
    QPointer<SpotSender> m_spotSender;
    bool m_ready{false};
    bool m_usable{false};
    bool m_readable{false};
    QString m_problem;
    qint64 m_headSeq{0};
    int m_questions{0};
    bool m_comparing{false};
    bool m_compareAgain{false}; // The log changed meanwhile.
};

} // namespace NereusSDR
