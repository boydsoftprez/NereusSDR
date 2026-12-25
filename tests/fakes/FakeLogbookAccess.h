// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test double.
#pragma once
#include "core/logbook/LogbookWorker.h"
#include "models/logbook/LogbookAccess.h"

#include <QList>

#include <memory>

namespace NereusSDR::Test {

// A station log for a test of what uses one. It is ready and empty until it is
// told otherwise, and remembers what it was asked. With openLog() the changes
// are made in a real log at that path.
class FakeLogbookAccess final : public LogbookAccess {
public:
    using LogbookAccess::LogbookAccess;

    void openLog(const QString& path)
    {
        worker = std::make_unique<LogbookWorker>(path);
        connect(worker.get(), &LogbookWorker::changed, this, &LogbookAccess::changed);
    }
    void setState(State state, const QString& reason)
    {
        m_state = state;
        m_reason = reason;
        emit stateChanged();
    }
    void setDocument(const QJsonObject& json)
    {
        m_document = json;
        emit documentChanged();
    }

    State state() const override { return m_state; }
    QString unavailableReason() const override { return m_reason; }
    LogbookWorker* log() const override { return worker.get(); }
    int waiting() const override { return m_document.value("waiting").toInt(); }
    QJsonObject document() const override { return m_document; }
    void apply(ChangeSet set, std::function<void(ApplyResult)> done) override
    {
        if (set.opId.isNull()) { set.opId = QUuid::createUuid(); }
        applied.append(set);
        if (!worker) {
            if (done) { done(result); }
            return;
        }
        worker->ask<ApplyResult>(this, [set](LogbookStore& store) { return store.apply(set); }, std::move(done));
    }
    void undo(const QUuid& groupId, std::function<void(ApplyResult)> done) override
    {
        undone.append(groupId);
        if (!worker) {
            if (done) { done(result); }
            return;
        }
        worker->ask<ApplyResult>(this, [groupId, opId = QUuid::createUuid()](LogbookStore& store) {
            return store.undo(groupId, opId, {});
        }, std::move(done));
    }
    void ask(const QJsonObject& request, std::function<void(QJsonObject)> done) override
    {
        asked.append(request);
        if (holds) {
            held.append(std::move(done));
            return;
        }
        // An empty answer is no answer yet.
        const QJsonObject said = answers ? answers(request) : answer;
        if (done && !said.isEmpty()) { done(m_state == State::Ready ? said : QJsonObject{{"ok", false}, {"reason", m_reason}}); }
    }
    void wake() override { ++wakes; }

    QList<ChangeSet> applied;
    QList<QUuid> undone;
    QList<QJsonObject> asked;
    int wakes{0};
    // What it says without a log, and to every request.
    ApplyResult result{ApplyResult::Status::Applied, 1, {}, {}};
    QJsonObject answer{{"ok", true}};
    std::function<QJsonObject(const QJsonObject&)> answers; // Instead, where it depends on the request.
    // Answers nothing by itself. The test calls what is kept.
    bool holds{false};
    QList<std::function<void(QJsonObject)>> held;
    std::unique_ptr<LogbookWorker> worker;

private:
    State m_state{State::Ready};
    QString m_reason;
    QJsonObject m_document;
};

} // namespace NereusSDR::Test
