// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original log of a test that keeps in step with a stand-in Wavelog.
#pragma once
#include "FakeWavelogServer.h"
#include "core/LogbookStore.h"
#include "core/logbook/LogbookService.h"
#include "core/logbook/LogbookWorker.h"
#include "core/logbook/ServiceQueue.h"
#include "core/wavelog/WavelogLinks.h"
#include "core/wavelog/WavelogMirror.h"
#include "core/wavelog/WavelogSync.h"
#include "core/wavelog/WavelogUploads.h"

#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QtTest>

#include <memory>
#include <optional>

namespace NereusSDR::Test {

inline const QString kKey = QStringLiteral("wl2_walrus-lantern");

inline QVariant one(const QString& path, const QString& sql)
{
    const QString name = QUuid::createUuid().toString();
    QVariant out;
    {
        QSqlDatabase db = QSqlDatabase::addDatabase("QSQLITE", name);
        db.setDatabaseName(path);
        QSqlQuery query(db);
        if (!db.open() || !query.exec(sql)) { qFatal("%s", qPrintable(sql)); }
        if (query.next()) { out = query.value(0); }
    }
    QSqlDatabase::removeDatabase(name);
    return out;
}

// One run of a program that owns a log and keeps it in step with Wavelog.
struct Run {
    const std::shared_ptr<QDateTime> clock;
    LogbookService logbook;
    WavelogSync sync;
    WavelogUploads* const uploads;
    Run(const QString& path, const QDateTime& now, WavelogSync::Reader radio = [] { return std::optional<WavelogRadio>(); })
        : clock(std::make_shared<QDateTime>(now)),
          logbook({path, path + ".backups", QFileInfo(path).path()}, [at = clock] { return *at; }), sync(std::move(radio)),
          uploads(sync.uploads())
    {
        inLog<bool>([](LogbookStore&) { return true; });
        uploads->setLogbook(&logbook);
        uploads->setClock([at = clock] { return *at; });
    }
    template <class R> R inLog(std::function<R(LogbookStore&)> work)
    {
        std::optional<R> out;
        logbook.worker()->ask<R>(&logbook, std::move(work), [&](R result) { out = std::move(result); });
        if (!QTest::qWaitFor([&] { return out.has_value(); }, 20000)) { qFatal("no log"); }
        return *out;
    }
    void use(const FakeWavelogServer& server, const QString& key = kKey, int station = 3)
    {
        sync.configure(server.address(), "Desk", key, false);
        uploads->enableServiceStation(station);
    }
    // The operator has seen both logs, and they were read just now.
    void compared()
    {
        if (!QTest::qWaitFor([&] { return !uploads->mirror()->place().isEmpty() && !uploads->busy(); }, 10000)) { qFatal("no account"); }
        const bool saved = inLog<bool>([target = uploads->destination(), place = uploads->mirror()->place(),
                                        now = clock->toSecsSinceEpoch()](LogbookStore& store) {
            ServiceQueue queue(store, "wavelog", target);
            WavelogLinks links(queue, place);
            return links.setLogsCompared(true) && links.remember({{"readAt", now}, {"lookedAt", now}});
        });
        if (!saved) { qFatal("not saved"); }
        uploads->wake();
    }
    void start(const FakeWavelogServer& server)
    {
        use(server);
        compared();
    }
    // Time goes by, and the Core looks at the clock.
    void pass(int seconds)
    {
        idle();
        *clock = clock->addSecs(seconds);
        uploads->mirror()->checkTime();
    }
    void idle()
    {
        if (!QTest::qWaitFor([&] { return !uploads->busy(); }, 20000)) { qFatal("still busy"); }
    }
    ApplyResult apply(LogAction action, const QUuid& uid, const QMap<QString, QString>& fields = {},
                      LogSource source = LogSource::Operator)
    {
        ChangeSet set;
        set.opId = QUuid::createUuid();
        set.source = source;
        const qint64 rev = inLog<qint64>([uid](LogbookStore& store) {
            const auto contact = store.contact(uid);
            return contact ? contact->rev : 0;
        });
        set.changes.append({uid, action, rev, fields});
        return apply(set);
    }
    ApplyResult apply(const ChangeSet& set)
    {
        m_last = set.opId;
        std::optional<ApplyResult> out;
        logbook.apply(set, uploads->destination(), &logbook, [&](const ApplyResult& result) { out = result; });
        if (!QTest::qWaitFor([&] { return out.has_value(); }, 20000)) { qFatal("no log"); }
        return *out;
    }
    QUuid add(const QString& call, const QMap<QString, QString>& more = {}, const QString& time = "140509")
    {
        QMap<QString, QString> fields{{"CALL", call}, {"QSO_DATE", "20260131"}, {"TIME_ON", time}, {"BAND", "20m"},
                                      {"MODE", "SSB"}, {"FREQ", "14.205500"}, {"RST_SENT", "59"}, {"RST_RCVD", "57"}};
        for (auto it = more.cbegin(); it != more.cend(); ++it) { fields[it.key()] = it.value(); }
        const QUuid uid = QUuid::createUuid();
        if (apply(LogAction::Add, uid, fields).status != ApplyResult::Status::Applied) { qFatal("not added"); }
        return uid;
    }
    void undo() { undo(m_last); }
    void undo(const QUuid& group)
    {
        bool done = false;
        logbook.undo(group, QUuid::createUuid(), {}, &logbook, [&](const ApplyResult&) { done = true; });
        if (!QTest::qWaitFor([&] { return done; }, 20000)) { qFatal("no log"); }
    }
    // Now, whatever was being done.
    void retry()
    {
        idle();
        uploads->retry();
    }
    QJsonObject ask(QJsonObject request)
    {
        if (!request.contains("request")) {
            request.insert("request", "service");
            request.insert("service", "wavelog");
        }
        std::optional<QJsonObject> out;
        logbook.request(request, {}, &logbook, [&](const QJsonObject& answer) { out = answer; });
        if (!QTest::qWaitFor([&] { return out.has_value(); }, 20000)) { qFatal("no answer"); }
        return *out;
    }
    QUuid m_last;
};

} // namespace NereusSDR::Test
