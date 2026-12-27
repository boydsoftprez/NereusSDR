// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test bench: one Core with a station
// logbook, and paired devices with a copy of it, over the loopback.
#pragma once
#include "core/AppSettings.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/security/ClientDeviceIdentity.h"
#include "core/security/DeviceStore.h"
#include "core/security/StationIdentity.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"
#include "models/RadioModel.h"
#include "models/logbook/RemoteLogbookAccess.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>
#include <optional>

namespace NereusSDR::Test {

constexpr int kLogbookWaitMs = 30000;

// A second connection to a log, for what no part of the program does.
struct RawLog {
    explicit RawLog(const QString& path) : name(QUuid::createUuid().toString())
    {
        db = QSqlDatabase::addDatabase("QSQLITE", name);
        db.setConnectOptions("QSQLITE_BUSY_TIMEOUT=5000");
        db.setDatabaseName(path);
        db.open();
    }
    ~RawLog()
    {
        db = {};
        QSqlDatabase::removeDatabase(name);
    }
    bool run(const QString& sql, const QVariantList& values = {})
    {
        QSqlQuery query(db);
        query.prepare(sql);
        for (const QVariant& value : values) { query.addBindValue(value); }
        const bool ok = query.exec();
        if (!ok) { qWarning() << sql << query.lastError().text(); }
        return ok;
    }
    QVariant one(const QString& sql)
    {
        QSqlQuery query(db);
        return query.exec(sql) && query.next() ? query.value(0) : QVariant();
    }
    QString name;
    QSqlDatabase db;
};

// Every contact with what it says, whatever order its record has.
inline QMap<QString, QString> contactsIn(const QString& path)
{
    RawLog raw(path);
    QMap<QString, QString> out;
    QSqlQuery query(raw.db);
    query.exec("SELECT uid,rev,deleted_at IS NOT NULL,adif FROM contacts");
    while (query.next()) {
        QJsonObject fields;
        const auto held = LogbookStore::fieldsIn(query.value(3).toByteArray());
        for (auto it = held.cbegin(); it != held.cend(); ++it) { fields.insert(it.key(), it.value()); }
        out.insert(query.value(0).toString(), query.value(1).toString() + (query.value(2).toBool() ? " deleted " : " ")
                                                  + QString::fromUtf8(QJsonDocument(fields).toJson(QJsonDocument::Compact)));
    }
    return out;
}

// Runs `work` on the thread of the log and waits for the answer.
template <class R> R inLog(LogbookWorker& log, std::function<R(LogbookStore&)> work)
{
    std::optional<R> out;
    QObject context;
    log.ask<R>(&context, std::move(work), [&out](R result) { out = std::move(result); });
    if (!QTest::qWaitFor([&out] { return out.has_value(); }, kLogbookWaitMs)) { qFatal("The logbook did not answer."); }
    return *out;
}

struct LogbookCore {
    LogbookCore()
        : settings(dir.filePath("station.settings")), logPath(LogbookStore::corePath(settings.filePath())),
          logbook(LogbookPlaces::beside(settings.filePath()), [] { return QDateTime::currentDateTime(); })
    {
        model.setLogbookService(&logbook);
        server = std::make_unique<StationServer>(&model, settings, withSharedTlsIdentity(seedCoreIdentity(dir.filePath("security"))));
        identity = server->stationIdentity().fingerprint();
    }
    qint64 head()
    {
        return inLog<qint64>(*logbook.worker(), [](LogbookStore& store) { return store.headSeq(); });
    }
    ApplyResult apply(ChangeSet set)
    {
        if (set.opId.isNull()) { set.opId = QUuid::createUuid(); }
        return inLog<ApplyResult>(*logbook.worker(), [set](LogbookStore& store) { return store.apply(set); });
    }

    QTemporaryDir dir;
    AppSettings settings;
    QString logPath;
    LogbookService logbook;
    RadioModel model;
    std::unique_ptr<StationServer> server;
    QByteArray identity;
};

struct LogbookDevice {
    // `clock` moves only when a test moves it.
    LogbookDevice(LogbookCore& station, const QString& deviceName, qint64* clock = nullptr)
        : core(station), name(deviceName), path(dir.filePath("logbook-replicas/copy.sqlite")), model(RadioModel::Role::Remote)
    {
        key = std::make_shared<const ClientDeviceIdentity>(ClientDeviceIdentity::loadOrCreate(dir.filePath("key")));
        PairedDevice record;
        record.id = key->fingerprint();
        record.publicKeySpki = key->publicKeySpki();
        record.name = name;
        record.kind = "computer";
        core.server->deviceStore()->add(record);
        client = std::make_unique<StationClient>(&model, &proxy);
        client->setDeviceIdentity(key, name);
        if (clock) { now = [clock] { return *clock; }; }
    }
    ~LogbookDevice() { disconnect(); }
    void open()
    {
        log = std::make_unique<RemoteLogbookAccess>(path, core.identity, nullptr, now);
        log->setClient(client.get());
        QObject::connect(log.get(), &RemoteLogbookAccess::notice, log.get(), [this](const QString& words) { notices << words; });
    }
    bool connect()
    {
        transport = new LoopbackTransport("device");
        auto* const station = new LoopbackTransport("station");
        transport->setPeerCertificateSha256(QByteArray::fromHex(core.server->certificateFingerprint().remove(':').toLatin1()));
        station->linkTo(transport);
        QObject::connect(transport, &LoopbackTransport::outboundText, transport, [this](const QByteArray& wire) {
            if (wire.contains("logbook.exchange")) { sent << wire; }
        });
        if (rewrite) { transport->setRewritesIncoming(rewrite); }
        client->startSession(transport, {}, {}, core.identity);
        core.server->acceptTransport(station);
        return QTest::qWaitFor([this] { return client->stationLinkReady(); }, kLogbookWaitMs);
    }
    void disconnect()
    {
        if (transport) { client->disconnectFromStation("done"); }
        const auto gone = [this] { return !log || log->state() == LogbookAccess::State::NotConnected; };
        if (!QTest::qWaitFor(gone, kLogbookWaitMs)) { qWarning() << name << "is still connected"; }
    }
    // Nothing waits, and the copy has what the Core has, to its last change.
    bool inStep()
    {
        const auto same = [this] {
            return log->state() == LogbookAccess::State::Ready && log->waiting() == 0
                && inLog<int>(*log->log(), [](LogbookStore& store) { return store.waitingForCore(); }) == 0
                && RawLog(path).one("SELECT value FROM meta WHERE key='core_seq'")
                    == RawLog(core.logPath).one("SELECT value FROM meta WHERE key='head_seq'")
                && contactsIn(path) == contactsIn(core.logPath);
        };
        const bool ok = QTest::qWaitFor(same, kLogbookWaitMs);
        if (!ok) { qWarning() << name << log->status() << log->waiting() << contactsIn(path) << contactsIn(core.logPath); }
        return ok;
    }
    ApplyResult apply(const ChangeSet& set)
    {
        std::optional<ApplyResult> out;
        log->apply(set, [&out](const ApplyResult& result) { out = result; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, kLogbookWaitMs)) { qWarning() << name << "got no answer"; }
        return out.value_or(ApplyResult());
    }
    ApplyResult undo(const QUuid& group)
    {
        std::optional<ApplyResult> out;
        log->undo(group, [&out](const ApplyResult& result) { out = result; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, kLogbookWaitMs)) { qWarning() << name << "got no answer"; }
        return out.value_or(ApplyResult());
    }
    QJsonObject ask(const QJsonObject& request)
    {
        std::optional<QJsonObject> out;
        log->ask(request, [&out](const QJsonObject& answer) { out = answer; });
        if (!QTest::qWaitFor([&out] { return out.has_value(); }, kLogbookWaitMs)) { qWarning() << name << "got no answer"; }
        return out.value_or(QJsonObject());
    }
    int count()
    {
        RawLog raw(path);
        return raw.one("SELECT count(*) FROM contacts WHERE " + QString(raw.one("PRAGMA user_version").toInt() > 1
                                                                            ? "deleted_at IS NULL" : "1")).toInt();
    }

    LogbookCore& core;
    QString name;
    QTemporaryDir dir;
    QString path;
    RadioModel model;
    SettingsProxy proxy;
    std::shared_ptr<const ClientDeviceIdentity> key;
    std::unique_ptr<StationClient> client;
    QPointer<LoopbackTransport> transport;
    std::function<QByteArray(const QByteArray&)> rewrite;
    std::function<qint64()> now;
    std::unique_ptr<RemoteLogbookAccess> log;
    QList<QByteArray> sent;
    QStringList notices;
};

inline QMap<QString, QString> logbookFields(const QString& call, int second = 0)
{
    const QDateTime at = QDateTime(QDate(2026, 12, 20), QTime(12, 0), QTimeZone::utc()).addSecs(second);
    return {{"CALL", call}, {"QSO_DATE", at.toString("yyyyMMdd")}, {"TIME_ON", at.toString("HHmmss")}, {"BAND", "20m"}, {"MODE", "SSB"}};
}
inline ChangeSet logbookSet(const QVector<ContactChange>& changes, const QString& title = {})
{
    ChangeSet set;
    set.opId = QUuid::createUuid();
    set.title = title;
    set.changes = changes;
    return set;
}

} // namespace NereusSDR::Test
