// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook thread.
#include "LogbookWorker.h"

#include <QDir>
#include <QFileInfo>
#include <QMutex>
#include <QTimer>

#include <atomic>
#include <optional>
#include <tuple>

namespace NereusSDR {
namespace {

constexpr int kLookAgainMs = 30 * 1000;

// Who is waiting for an answer. The context can be deleted on its own thread
// while the answer is on its way.
struct Listener {
    QMutex mutex;
    QObject* context{nullptr};
    QMetaObject::Connection gone;
};

std::shared_ptr<Listener> listenerFor(QObject* context)
{
    auto listener = std::make_shared<Listener>();
    listener->context = context;
    listener->gone = QObject::connect(context, &QObject::destroyed, [listener] {
        const QMutexLocker lock(&listener->mutex);
        listener->context = nullptr;
    });
    return listener;
}

void tell(const std::shared_ptr<Listener>& listener, const std::function<void()>& answer)
{
    const QMutexLocker lock(&listener->mutex);
    if (!listener->context) { return; }
    QMetaObject::invokeMethod(listener->context, [listener, answer] {
        QObject::disconnect(listener->gone);
        answer();
    }, Qt::QueuedConnection);
}

} // namespace

class LogbookWorker::Inside final : public QObject {
public:
    Inside(LogbookWorker* worker, const QString& path)
        : m_worker(worker), m_path(path), m_store(std::make_unique<LogbookStore>())
    {
    }

    void open()
    {
        m_store = std::make_unique<LogbookStore>();
        m_usable = m_store->open(m_path);
        LogbookStore::keeperHasOpened(m_path, QThread::currentThread());
        // From here the rest of the program can open it too. This look through
        // the whole file can take seconds.
        if (m_usable && !m_store->readAndAddOnly()) { m_store->checkForDamage(); }
        afterWork();
        const auto [ok, readOnly, reason] = *m_said;
        if (ok && !readOnly) {
            m_lookAgain.reset();
        } else if (!m_lookAgain) {
            m_lookAgain = std::make_unique<QTimer>();
            connect(m_lookAgain.get(), &QTimer::timeout, this, &Inside::open);
            m_lookAgain->start(kLookAgainMs);
        }
    }

    void run(const std::shared_ptr<Listener>& listener, const std::function<Answer(LogbookStore&)>& work)
    {
        const Answer answer = work(*m_store);
        afterWork();
        tell(listener, answer);
    }

    void batch(const std::shared_ptr<Listener>& listener, const std::function<bool(LogbookStore&)>& next, const Answer& done)
    {
        if (stopping) { return; }
        const bool more = next(*m_store);
        afterWork();
        if (more) {
            // Behind whatever was asked meanwhile.
            QMetaObject::invokeMethod(this, [this, listener, next, done] { batch(listener, next, done); },
                                      Qt::QueuedConnection);
        } else {
            tell(listener, done);
        }
    }

    void close()
    {
        m_lookAgain.reset();
        m_store.reset();
        QThread::currentThread()->quit();
    }

    std::atomic<bool> stopping{false};

private:
    using Said = std::tuple<bool, bool, QString>;

    // Says what the work changed. The worker outlives this thread.
    void afterWork()
    {
        const bool damaged = m_store->damaged();
        const Said now{m_usable && !damaged, m_usable && (damaged || m_store->readAndAddOnly()), m_store->upgradeNotice()};
        if (m_said != now) {
            m_said = now;
            QMetaObject::invokeMethod(m_worker, [worker = m_worker, now] {
                emit worker->opened(std::get<0>(now), std::get<1>(now), std::get<2>(now));
            }, Qt::QueuedConnection);
        }
        if (!m_usable || damaged) { return; }
        const qint64 head = m_store->headSeq();
        if (m_head != head) {
            m_head = head;
            QMetaObject::invokeMethod(m_worker, [worker = m_worker, head] { emit worker->changed(head); },
                                      Qt::QueuedConnection);
        }
        const int questions = m_store->openQuestionCount();
        if (m_questions != questions) {
            m_questions = questions;
            QMetaObject::invokeMethod(m_worker, [worker = m_worker, questions] { emit worker->questionsChanged(questions); },
                                      Qt::QueuedConnection);
        }
    }

    LogbookWorker* m_worker;
    QString m_path;
    std::unique_ptr<LogbookStore> m_store;
    std::unique_ptr<QTimer> m_lookAgain;
    bool m_usable{false};
    std::optional<Said> m_said;
    std::optional<qint64> m_head;
    int m_questions{0};
};

LogbookWorker::LogbookWorker(const QString& path, QObject* parent)
    : QObject(parent), m_path(path), m_inside(std::make_unique<Inside>(this, path))
{
    m_thread.setObjectName(QStringLiteral("Logbook"));
    // The log is known by its folder, so that has to be there.
    if (!path.isEmpty()) { QDir().mkpath(QFileInfo(path).absolutePath()); }
    LogbookStore::keepOn(path, &m_thread);
    m_inside->moveToThread(&m_thread);
    m_thread.start(QThread::LowPriority);
    QMetaObject::invokeMethod(m_inside.get(), &Inside::open, Qt::QueuedConnection);
}

LogbookWorker::~LogbookWorker()
{
    m_inside->stopping = true;
    QMetaObject::invokeMethod(m_inside.get(), &Inside::close, Qt::QueuedConnection);
    m_thread.wait();
    LogbookStore::letGo(m_path, &m_thread);
}

void LogbookWorker::post(QObject* context, std::function<Answer(LogbookStore&)> work)
{
    Inside* inside = m_inside.get();
    QMetaObject::invokeMethod(inside, [inside, listener = listenerFor(context ? context : this), work = std::move(work)] {
        inside->run(listener, work);
    }, Qt::QueuedConnection);
}

void LogbookWorker::inBatches(QObject* context, std::function<bool(LogbookStore&)> nextBatch, std::function<void()> done)
{
    Inside* inside = m_inside.get();
    QMetaObject::invokeMethod(inside, [inside, listener = listenerFor(context ? context : this),
                                       nextBatch = std::move(nextBatch), done = std::move(done)] {
        inside->batch(listener, nextBatch, done ? done : Answer([] {}));
    }, Qt::QueuedConnection);
}

} // namespace NereusSDR
