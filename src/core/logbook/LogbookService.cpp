// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook service.
#include "LogbookService.h"
#include "Confirmations.h"
#include "ContactFields.h"
#include "LogbookBackups.h"
#include "LogbookWire.h"
#include "LogbookWorker.h"
#include "ServiceQueue.h"
#include "SpotSender.h"
#include "core/LogbookStore.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QLocale>
#include <QPointer>
#include <QTimeZone>

#include <atomic>
#include <limits>

namespace NereusSDR {
namespace {

QJsonObject refused(const QString& reason) { return {{"ok", false}, {"reason", reason}}; }

QJsonObject jsonOf(const BackupEntry& entry)
{
    return {{"id", entry.id}, {"at", entry.at.toUTC().toString(Qt::ISODate)}, {"why", entry.why},
            {"bytes", entry.bytes}, {"contacts", entry.contacts}};
}

constexpr int kMostUnmatched = 200; // In one answer.

QJsonObject unmatchedIn(LogbookStore& store)
{
    const UnmatchedConfirmations found = Confirmations::unmatched(store, kMostUnmatched);
    if (!store.error().isEmpty()) { return refused(store.error()); }
    QJsonArray rows;
    for (const UnmatchedConfirmation& one : found.rows) {
        const LogEntry& record = one.record;
        const auto text = [](const QString& value) { return value.simplified().left(40); };
        QString band = ContactFields::normalized(QStringLiteral("BAND"), record.band);
        if (band.isEmpty()) { band = ContactFields::bandOf(record.freqMHz); }
        rows.append(QJsonObject{{"id", one.id}, {"service", one.service}, {"call", text(record.call.toUpper())},
                                {"at", record.timeOn.isValid() ? record.timeOn.toUTC().toString(Qt::ISODate) : QString()},
                                {"band", text(band)}, {"mode", text(ContactFields::modeName(record.mode, record.submode))},
                                {"several", one.several}, {"withStation", one.withStation}});
    }
    return {{"ok", true}, {"total", found.total}, {"confirmations", rows}};
}

QJsonObject locationsIn(LogbookStore& store, const QString& action, const QString& id, const QJsonObject& location)
{
    if (action == "save") {
        if (const auto wrong = ContactFields::findLocationProblem(location)) { return refused(wrong->words); }
        if (!store.saveLocation(location)) { return refused(store.error()); }
    }
    QHash<QString, qint64> contacts = store.contactsByLocation();
    if (action == "remove") {
        if (contacts.value(id) > 0) { return refused(QStringLiteral("It has contacts, so it stays.")); }
        if (!store.removeLocation(id)) { return refused(store.error()); }
    }
    QJsonArray rows;
    for (QJsonObject row : store.locations()) {
        row.insert("contacts", contacts.value(row.value("id").toString()));
        rows.append(row);
    }
    return store.error().isEmpty() ? QJsonObject{{"ok", true}, {"locations", rows}} : refused(store.error());
}

} // namespace

LogbookPlaces LogbookPlaces::beside(const QString& settingsPath, const QString& stateFolder)
{
    const QString log = LogbookStore::corePath(settingsPath);
    if (log.isEmpty()) { return {}; }
    const QString state = stateFolder.isEmpty() ? QFileInfo(log).absolutePath() : stateFolder;
    return {log, QDir(state).filePath("logbook-backups"), state};
}

// Whether a log may be made where there is none. Not by itself when there are
// backups: then the one before is lost, and the operator says what to do.
struct LogbookService::NewLog {
    std::atomic<bool> allowed{false};
    std::atomic<bool> missing{false};
    QString refusal(const QString& folder)
    {
        const std::optional<BackupEntry> newest = allowed ? std::nullopt : LogbookBackups::newestIn(folder);
        missing = newest.has_value();
        if (!newest) { return {}; }
        return QStringLiteral("The log file is missing or empty. The newest backup is from %1 and has %2 %3. "
                              "Use it, or start a new log, under Backups.")
            .arg(QLocale::c().toString(newest->at.toLocalTime(), QStringLiteral("d MMM yyyy HH:mm")), QLocale::c().toString(newest->contacts),
                 newest->contacts == 1 ? QStringLiteral("contact") : QStringLiteral("contacts"));
    }
};

LogbookService::LogbookService(const LogbookPlaces& places, std::function<QDateTime()> now, QObject* parent)
    : QObject(parent), m_places(places), m_newLog(std::make_shared<NewLog>()), m_now(std::move(now)),
      m_worker(std::make_unique<LogbookWorker>(places.logPath, nullptr, [allowed = m_newLog, folder = places.backupFolder] {
          return allowed->refusal(folder);
      })),
      m_backups(std::make_unique<LogbookBackups>(*m_worker, places.backupFolder, m_now))
{
    connect(m_worker.get(), &LogbookWorker::opened, this, &LogbookService::logOpened);
    connect(m_worker.get(), &LogbookWorker::changed, this, [this](qint64 headSeq) {
        m_headSeq = headSeq;
        for (LogService* service : std::as_const(m_services)) { service->work(); }
        emit documentChanged();
    });
    connect(m_worker.get(), &LogbookWorker::changed, this, &LogbookService::compareConfirmations);
    connect(m_worker.get(), &LogbookWorker::questionsChanged, this, [this](int open) {
        m_questions = open;
        emit documentChanged();
    });
    connect(m_backups.get(), &LogbookBackups::changed, this, &LogbookService::documentChanged);
    m_backups->start();
}

LogbookService::~LogbookService()
{
    // What is still asked of the log uses the backups.
    m_worker.reset();
    m_backups.reset();
}

void LogbookService::logOpened(bool ok, bool readOnly, const QString& reason)
{
    m_ready = true;
    m_usable = ok;
    if (ok) {
        m_newLog->missing = false;
        m_newLog->allowed = false; // That was for one new log, not for the next one that is lost.
    }
    m_readable = ok || readOnly;
    m_problem = reason;
    emit documentChanged();
    if (ok) {
        if (!readOnly) { compareConfirmations(); } // It may have been closed before that was done.
        return;
    }
    m_backups->findNewestGood(this, [this, reason](const std::optional<BackupEntry>& newest) {
        if (!newest || m_usable || m_problem != reason) { return; }
        const QString at = QLocale::c().toString(newest->at.toTimeZone(m_now().timeZone()), QStringLiteral("d MMM yyyy HH:mm"));
        m_problem += QStringLiteral(" The newest good backup is from %1 and has %2 %3.")
                         .arg(at, QLocale::c().toString(newest->contacts),
                              newest->contacts == 1 ? QStringLiteral("contact") : QStringLiteral("contacts"));
        emit documentChanged();
    });
}

void LogbookService::compareConfirmations()
{
    if (m_comparing) {
        m_compareAgain = true;
        return;
    }
    m_comparing = true;
    m_compareAgain = false;
    compareConfirmationsAfter(0);
}

void LogbookService::compareConfirmationsAfter(qint64 id)
{
    using Again = Confirmations::Again;
    m_worker->ask<Again>(this, [id](LogbookStore& store) { return Confirmations::compareAgain(store, id); },
                         [this](const Again& again) {
        if (again.last == 0) {
            m_comparing = false;
            if (m_compareAgain) { compareConfirmations(); }
        } else if (again.records.isEmpty()) {
            compareConfirmationsAfter(again.last);
        } else {
            applyConfirmations(this, again.source, again.records, this, [this, last = again.last](const ConfirmationReport& report) {
                // What could not be saved is compared at the next change.
                compareConfirmationsAfter(report.problem.isEmpty() ? last : std::numeric_limits<qint64>::max());
            });
        }
    });
}

void LogbookService::apply(const ChangeSet& set, const QString& destination, QObject* context,
                           std::function<void(ApplyResult)> done)
{
    m_worker->ask<ApplyResult>(context, [backups = m_backups.get(), set, destination, now = m_now()](LogbookStore& store) {
        backups->beforeChange(store, set, now); // Undo works without it.
        return store.apply(set, destination);
    }, std::move(done));
}

void LogbookService::undo(const QUuid& groupId, const QUuid& opId, const LogDevice& device, QObject* context,
                          std::function<void(ApplyResult)> done)
{
    m_worker->ask<ApplyResult>(context, [backups = m_backups.get(), groupId, opId, device, now = m_now()](LogbookStore& store) {
        ChangeSet set;
        set.opId = opId;
        set.undoes = groupId;
        backups->beforeChange(store, set, now);
        return store.undo(groupId, opId, device);
    }, std::move(done));
}

void LogbookService::addService(LogService* service) { m_services.insert(service->id(), service); }

void LogbookService::removeService(LogService* service)
{
    if (m_services.value(service->id()) == service) { m_services.remove(service->id()); }
}

void LogbookService::request(const QJsonObject& request, const LogDevice& device, QObject* context,
                             std::function<void(QJsonObject)> answer)
{
    const QString action = request.value("action").toString();
    const QString id = request.value("id").toString();
    const bool backup = request.value("request").toString() == "backup";
    if (backup && action == "list") {
        // Filled in on the log's thread, before the list is.
        const auto damaged = std::make_shared<bool>(false);
        m_worker->ask<bool>(context, [damaged](LogbookStore& store) { return *damaged = store.damaged(); }, {});
        m_backups->list(context, [answer = std::move(answer), log = m_newLog, damaged](const QVector<BackupEntry>& entries) {
            QJsonArray rows;
            for (const BackupEntry& entry : entries) { rows.append(jsonOf(entry)); }
            QJsonObject out{{"ok", true}, {"backups", rows}};
            if (log->missing || *damaged) { out.insert("replace", true); }
            if (log->missing) { out.insert("missing", true); }
            answer(out);
        });
    } else if (backup && (action == "useInstead" || action == "startNew")) {
        const auto said = [answer = std::move(answer)](const QString& reason) {
            answer(reason.isEmpty() ? QJsonObject{{"ok", true}} : refused(reason));
        };
        if (action == "useInstead") {
            m_backups->useInstead(id, device, context, said);
        } else {
            m_worker->replace(context, [log = m_newLog, device] {
                if (device.isRemoved()) { return QStringLiteral("This device is no longer paired with the Core."); }
                if (!log->missing) { return QStringLiteral("There is a log, so no new one was started."); }
                log->allowed = true;
                return QString();
            }, said);
        }
    } else if (backup && action == "make") {
        m_backups->make(context, [answer = std::move(answer)](const QString& reason) {
            answer(reason.isEmpty() ? QJsonObject{{"ok", true}} : refused(reason));
        }, device);
    } else if (backup && action == "preview") {
        m_backups->preview(id, context, [answer = std::move(answer)](const std::optional<BackupPreview>& preview,
                                                                    const QString& reason) {
            if (!preview) {
                answer(refused(reason));
                return;
            }
            QJsonArray samples;
            for (const QUuid& uid : preview->samples) { samples.append(uid.toString(QUuid::WithoutBraces)); }
            answer({{"ok", true}, {"bringsBack", preview->bringsBack}, {"movesToDeleted", preview->movesToDeleted},
                    {"changes", preview->changes}, {"leftOut", preview->leftOut}, {"samples", samples},
                    {"sampleWords", QJsonArray::fromStringList(preview->words)}});
        });
    } else if (backup && action == "contacts") {
        m_backups->contacts(id, request.value("after").toInteger(), context,
                            [answer = std::move(answer)](const std::optional<BackupPart>& part, const QString& reason) {
            answer(!part ? refused(reason)
                         : QJsonObject{{"ok", true}, {"records", part->records}, {"unreadable", part->unreadable},
                                       {"next", part->next}});
        });
    } else if (backup && action == "restore") {
        QUuid opId(request.value("opId").toString());
        if (opId.isNull() && !request.value("opId").toString().isEmpty()) {
            m_worker->ask<bool>(context, [](LogbookStore&) { return true; }, [answer = std::move(answer)](bool) {
                answer(refused(QStringLiteral("The Core could not read this restore request.")));
            });
            return;
        }
        if (opId.isNull()) { opId = QUuid::createUuid(); }
        m_backups->restore(id, opId, device, context, [answer = std::move(answer), opId](const ApplyResult& result) {
            const bool ok = result.status == ApplyResult::Status::Applied
                || result.status == ApplyResult::Status::AlreadyApplied;
            answer(ok ? QJsonObject{{"ok", true}, {"headSeq", result.headSeq},
                                    {"groupId", opId.toString(QUuid::WithoutBraces)}}
                      : refused(result.reason));
        });
    } else if (request.value("request").toString() == "answer") {
        const QUuid question(request.value("question").toString());
        const QString choice = request.value("choice").toString();
        if (choice == "merge" || choice == "putBack" || choice == "deleteHere" || choice == "firstLook" || choice == "useWavelog") {
            // Only with what Wavelog has at this moment.
            QJsonObject asked = request;
            asked.insert("service", "wavelog");
            asked.insert("do", "answer");
            askService(asked, device, context, std::move(answer));
            return;
        }
        m_worker->ask<ApplyResult>(context, [question, choice, device](LogbookStore& store) {
            if (question.isNull() || device.isRemoved()) {
                return ApplyResult{ApplyResult::Status::Refused, 0, QStringLiteral("The Core could not read this answer."), {}};
            }
            return store.answerQuestion(question, choice, QUuid::createUuid(), device);
        }, [answer = std::move(answer)](const ApplyResult& result) {
            const bool ok = result.status == ApplyResult::Status::Applied
                || result.status == ApplyResult::Status::AlreadyApplied;
            answer(ok ? QJsonObject{{"ok", true}, {"headSeq", result.headSeq}} : refused(result.reason));
        });
    } else if (request.value("request").toString() == "lookup" && request.value("call").isString()) {
        askService({{"service", "qrz"}, {"do", "lookup"}, {"call", request.value("call")}, {"photo", request.value("photo")}},
                   device, context, std::move(answer));
    } else if (request.value("request").toString() == "confirmations" && (action == "list" || action == "hide")) {
        const qint64 which = request.value("id").toInteger();
        const bool hidden = request.value("hidden").toBool(true);
        m_worker->ask<QJsonObject>(context, [action, which, hidden, device](LogbookStore& store) {
            if (action == "list") { return unmatchedIn(store); }
            if (device.isRemoved()) { return refused(QStringLiteral("This device is no longer paired with the Core.")); }
            return Confirmations::hideUnmatched(store, which, hidden) ? QJsonObject{{"ok", true}} : refused(store.error());
        }, std::move(answer));
    } else if (request.value("request").toString() == "locations" && (action == "list" || action == "save" || action == "remove")) {
        m_worker->ask<QJsonObject>(context, [action, id, location = request.value("location").toObject(), device](LogbookStore& store) {
            if (device.isRemoved()) { return refused(QStringLiteral("This device is no longer paired with the Core.")); }
            return locationsIn(store, action, id, location);
        }, std::move(answer));
    } else if (request.value("request").toString() == "service"
               && !serviceName(request.value("service").toString()).isEmpty()
               && !request.value("do").toString().isEmpty()) {
        askService(request, device, context, std::move(answer));
    } else if (request.value("request").toString() == "spot") {
        sendSpot(request, device, context, std::move(answer));
    } else {
        m_worker->ask<bool>(context, [](LogbookStore&) { return true; }, [answer = std::move(answer)](bool) {
            QJsonObject unknown = refused(QString::fromLatin1(LogbookWire::kUnknownRequest));
            unknown.insert("unknown", true);
            answer(unknown);
        });
    }
}

void LogbookService::setSpotSender(SpotSender* sender) { m_spotSender = sender; }

void LogbookService::sendSpot(const QJsonObject& request, const LogDevice& device, QObject* context,
                              std::function<void(QJsonObject)> answer)
{
    const auto reply = [to = QPointer<QObject>(context), answer = std::move(answer)](const QJsonObject& out) {
        if (to) { QMetaObject::invokeMethod(to.data(), [answer, out] { answer(out); }, Qt::QueuedConnection); }
    };
    if (m_spotSender) {
        m_spotSender->send(request, device, reply);
    } else {
        reply(refused(QStringLiteral("This Core does not offer sending spots.")));
    }
}

QJsonArray LogbookService::toldServices() const
{
    QStringList ids = m_services.keys();
    ids.sort();
    QJsonArray out;
    for (const QString& id : std::as_const(ids)) {
        const QJsonObject one = m_services.value(id)->told();
        if (!one.isEmpty()) { out.append(one); }
    }
    return out;
}

void LogbookService::askService(const QJsonObject& request, const LogDevice& device, QObject* context,
                                std::function<void(QJsonObject)> answer)
{
    const QString service = request.value("service").toString();
    const auto reply = [to = QPointer<QObject>(context), answer = std::move(answer)](const QJsonObject& out) {
        if (to) { QMetaObject::invokeMethod(to.data(), [answer, out] { answer(out); }, Qt::QueuedConnection); }
    };
    LogService* const running = m_services.value(service);
    if (device.isRemoved()) {
        reply(refused(QStringLiteral("This device is no longer paired with the Core.")));
    } else if (running) {
        running->request(request, device, reply);
    } else if (request.value("do").toString() == "state") {
        reply({{"ok", true}, {"service", service}, {"state", "off"}, {"problem", ""}, {"waiting", 0}});
    } else {
        reply(refused(QStringLiteral("%1 is not set up on this Core.").arg(serviceName(service))));
    }
}

void LogbookService::exchange(const QString& request, const LogDevice& device, const QString& destination,
                              QObject* context, std::function<void(QString, bool)> done)
{
    LogbookWire::Asker asker{device, destination,
                             [backups = m_backups.get(), now = m_now()](LogbookStore& store, const ChangeSet& set) {
                                 backups->beforeChange(store, set, now);
                             }};
    m_worker->ask<LogbookWire::Answer>(context, [request, asker = std::move(asker)](LogbookStore& store) {
        if (asker.device.isRemoved()) { return LogbookWire::Answer{LogbookWire::refusal({}), false, {}}; }
        return LogbookWire::answer(store, request, asker);
    }, [service = QPointer<LogbookService>(this), device, context, done = std::move(done)](const LogbookWire::Answer& answer) {
        if (answer.document && service) { emit service->documentChanged(); } // For every device.
        if (!answer.text.isEmpty() || !service || device.isRemoved()) {
            done(answer.text.isEmpty() ? LogbookWire::refusal({}) : answer.text, answer.changed);
            return;
        }
        QJsonObject asked = answer.forService;
        asked.insert("request", asked.value("type"));
        service->request(asked, device, context, [asked, done](const QJsonObject& reply) {
            done(LogbookWire::serviceReply(asked, reply), reply.contains("headSeq"));
        });
    });
}

QJsonObject LogbookService::document() const
{
    const QVector<BackupEntry> entries = m_backups->entries();
    QJsonObject backup{{"problem", m_backups->problem()}, {"count", entries.size()}};
    if (!entries.isEmpty()) { backup.insert("last", jsonOf(entries.first())); }
    return {{"ready", m_ready}, {"usable", m_usable}, {"readable", m_readable}, {"problem", m_problem},
            {"headSeq", m_headSeq}, {"questions", m_questions}, {"backup", backup}};
}

} // namespace NereusSDR
