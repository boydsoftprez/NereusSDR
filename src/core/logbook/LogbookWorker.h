// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook thread.
#pragma once
#include "core/LogbookStore.h"
#include "core/NereusCoreExport.h"

#include <QObject>
#include <QString>
#include <QThread>

#include <functional>
#include <memory>

namespace NereusSDR {

// Keeps one log open on a thread of its own, and does everything asked of it
// there, one thing after another. What was asked before this is deleted is
// still done.
class NEREUS_CORE_EXPORT LogbookWorker final : public QObject {
    Q_OBJECT
public:
    // `newLog` is asked on the log's thread before a log is made because its file
    // is missing or empty. What it answers is why none may be made, for the
    // operator: then nothing is, and opened() says so.
    explicit LogbookWorker(const QString& path, QObject* parent = nullptr, std::function<QString()> newLog = {});
    ~LogbookWorker() override;

    // Runs `work` on the log's thread, then `done` with the result on the
    // thread of `context`, unless `context` is gone by then. Call it on that
    // thread. `work` always runs, also in a log that could not be opened, where
    // the store says why.
    template <class R>
    void ask(QObject* context, std::function<R(LogbookStore&)> work, std::function<void(R)> done)
    {
        post(context, [work = std::move(work), done = std::move(done)](LogbookStore& store) -> Answer {
            auto result = std::make_shared<R>(work(store));
            return [done, result] {
                if (done) { done(std::move(*result)); }
            };
        });
    }
    // Runs `nextBatch` until it returns false, meaning there is no more, and
    // then `done` as above. Whatever else is asked is done between two batches.
    // A batch is up to LogbookStore::kBatch contacts. When this is deleted the
    // batches stop and `done` is not run.
    void inBatches(QObject* context, std::function<bool(LogbookStore&)> nextBatch, std::function<void()> done);

    // Closes a log that is missing or damaged, runs `put`, which may put another
    // file at path(), and opens what is there. `done` has the reason when that
    // was not done, which `put` answers too. A log that works is left alone.
    void replace(QObject* context, std::function<QString()> put, std::function<void(QString)> done);
    QString path() const { return m_path; }

    const QThread* logThread() const { return &m_thread; }

signals:
    // After the log was opened, and again when what can be done with it changes.
    //   ok, not readOnly   everything works.
    //   ok, readOnly       it could not be upgraded: read and add only.
    //   not ok, readOnly   it is damaged: what can be read can be exported.
    //   not ok otherwise   it cannot be used at all, or is not there.
    // `reason` says why in words for the operator. Until all is well the worker
    // looks again every half minute.
    void opened(bool ok, bool readOnly, const QString& reason);
    void changed(qint64 headSeq);
    void questionsChanged(int open);

private:
    using Answer = std::function<void()>;
    class Inside;
    void post(QObject* context, std::function<Answer(LogbookStore&)> work);

    QString m_path;
    QThread m_thread;
    std::unique_ptr<Inside> m_inside; // Lives on the thread.
};

} // namespace NereusSDR
