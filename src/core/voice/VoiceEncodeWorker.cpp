// no-port-check: NereusSDR-original. See VoiceEncodeWorker.h.
// =================================================================
// src/core/voice/VoiceEncodeWorker.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Created (R-DV-09, R-DV-10). The
//                 background thread moved here from NeuralVoiceChannel.cpp.
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include "core/voice/VoiceEncodeWorker.h"

#include "core/platform/ThreadPlacement.h"

#include <QCoreApplication>
#include <QPointer>
#include <QThread>
#include <QThreadPool>

#include <condition_variable>
#include <deque>
#include <mutex>
#include <utility>

namespace NereusSDR {

namespace {

// Among the decoders, whose channels are slice numbers: nereusd gives the
// encoder a fast core by the same rule, after the decoders.
constexpr int kPlacementChannel = 1000;

QThreadPool* backgroundPool()
{
    static QPointer<QThreadPool> pool;
    if (!pool && QCoreApplication::instance() != nullptr) {
        pool = new QThreadPool(QCoreApplication::instance());
        pool->setMaxThreadCount(1);
        pool->setStackSize(kVoiceThreadStackBytes);
        pool->setObjectName(QStringLiteral("VoiceOpen"));
    }
    return pool;
}

}  // namespace

void runInVoiceBackground(std::function<void()> job)
{
    if (QThreadPool* pool = backgroundPool()) {
        pool->start(std::move(job));
    } else {
        job();  // no application, so no event loop to hold up
    }
}

// Shared with the thread, which outlives the worker while a job runs.
struct VoiceEncodeWorker::State {
    std::mutex mutex;  // held only to move jobs
    std::condition_variable wake;
    std::deque<std::function<void()>> jobs;
    bool stop{false};
    bool busy{false};

    void run()
    {
        const bool placed = ThreadPlacement::managesThreadPriority();
        if (placed) {
            ThreadPlacement::instance().registerCurrentThread(ThreadRole::RadeDecoder,
                                                              kPlacementChannel);
        }
        std::unique_lock<std::mutex> lock(mutex);
        for (;;) {
            wake.wait(lock, [this] { return stop || !jobs.empty(); });
            if (stop) {
                break;
            }
            std::function<void()> job = std::move(jobs.front());
            jobs.pop_front();
            busy = true;
            lock.unlock();
            job();
            job = {};  // what it held may close a model: not under the lock
            lock.lock();
            busy = false;
        }
        lock.unlock();
        if (placed) {
            ThreadPlacement::instance().deregisterCurrentThread();
        }
    }
};

VoiceEncodeWorker::VoiceEncodeWorker()
    : m_state(std::make_shared<State>())
{
}

VoiceEncodeWorker::~VoiceEncodeWorker()
{
    std::deque<std::function<void()>> dropped;
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->stop = true;
        dropped.swap(m_state->jobs);
    }
    m_state->wake.notify_all();
    if (m_thread) {
        runInVoiceBackground([thread = std::move(m_thread)] { thread->wait(); });
    }
}

void VoiceEncodeWorker::post(std::function<void()> job)
{
    if (!m_thread) {
        m_thread.reset(QThread::create([state = m_state] { state->run(); }));
        m_thread->setObjectName(QStringLiteral("VoiceTx"));
        m_thread->setStackSize(kVoiceThreadStackBytes);
        m_thread->start();
    }
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->jobs.push_back(std::move(job));
    }
    m_state->wake.notify_one();
}

#ifdef NEREUS_BUILD_TESTS
bool VoiceEncodeWorker::idleForTest() const
{
    std::lock_guard<std::mutex> lock(m_state->mutex);
    return m_state->jobs.empty() && !m_state->busy;
}
#endif

}  // namespace NereusSDR
