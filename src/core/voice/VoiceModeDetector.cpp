// no-port-check: NereusSDR-original. See VoiceModeDetector.h.
// =================================================================
// src/core/voice/VoiceModeDetector.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2027-01-01  J.J. Boyd (KG4VCF)  Created (R-DV-18). AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include "core/voice/VoiceModeDetector.h"

#include "core/RadeSidebands.h"

#include "dvdetect.h"

#include <QCoreApplication>
#include <QDeadlineTimer>
#include <QLoggingCategory>
#include <QMetaObject>
#include <QThread>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <type_traits>
#include <utility>
#include <vector>

#if defined(Q_OS_MAC)
#include <pthread.h>
#include <pthread/qos.h>
#elif defined(Q_OS_LINUX)
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

namespace NereusSDR {

namespace {

Q_LOGGING_CATEGORY(lcVoiceDetector, "nereus.voicedetector")

// dvdetect needs about 150 kB, and a macOS thread gets 512 kB by default.
constexpr unsigned kThreadStackBytes = 1024u * 1024u;

// RadeSidebands gives 24 kHz; the detector takes 8 kHz.
constexpr int kKeepEvery = 3;

// Behind audio, the decoders and the window. On Windows start() does it. The
// thread does not register with ThreadPlacement, which would raise it: in
// nereusd it stays on the cores for everything else, where it was made.
void lowerOwnPriority()
{
#if defined(Q_OS_MAC)
    (void)pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#elif defined(Q_OS_LINUX)
    // A new thread takes over its maker's policy, and a nice value counts only
    // under the ordinary one. QThread's priorities do nothing there.
    constexpr int kNice = 10;
    const sched_param ordinary{};
    (void)sched_setscheduler(0, SCHED_OTHER, &ordinary);
    (void)setpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid)), kNice);
#endif
}

HeardVoiceMode modeOf(int dvdMode)
{
    switch (dvdMode) {
    case DVD_RADE_V1: return HeardVoiceMode::RadeV1;
    case DVD_RADE_V2: return HeardVoiceMode::RadeV2;
    case DVD_NORA_V1: return HeardVoiceMode::NoraV1;
    case DVD_NORA_V2: return HeardVoiceMode::NoraV2;
    case DVD_MONDRIAN: return HeardVoiceMode::Mondrian;
    case DVD_PACE: return HeardVoiceMode::Pace;
    default: return HeardVoiceMode::None;
    }
}

// ── Threads told to stop and not yet gone. Main thread only. ────────────────

std::vector<std::unique_ptr<QThread>>& retiredThreads()
{
    static std::vector<std::unique_ptr<QThread>> threads;
    return threads;
}

// Lets go of those that are gone, without waiting for the others.
void sweepRetiredThreads()
{
    std::erase_if(retiredThreads(), [](const std::unique_ptr<QThread>& thread) {
        return thread->wait(QDeadlineTimer(0));
    });
}

// At the end of the application.
void waitForRetiredThreads()
{
    const QDeadlineTimer deadline(VoiceModeDetector::kExitWaitMs);
    for (std::unique_ptr<QThread>& thread : retiredThreads()) {
        if (!thread->wait(deadline)) {
            // A running QThread must not be deleted. The process ends with it.
            (void)thread.release();
        }
    }
    retiredThreads().clear();
}

void retireThread(std::unique_ptr<QThread> thread)
{
    sweepRetiredThreads();
    retiredThreads().push_back(std::move(thread));
    if (QCoreApplication::instance() == nullptr || QCoreApplication::closingDown()) {
        waitForRetiredThreads();
        return;
    }
    // Once, however often a detector stops.
    qRemovePostRoutine(waitForRetiredThreads);
    qAddPostRoutine(waitForRetiredThreads);
}

}  // namespace

// ── VoiceDetectorBridge ─────────────────────────────────────────────────────

VoiceDetectorBridge::VoiceDetectorBridge()
    : m_sidebands(std::make_unique<RadeSidebands>(RadeSidebands::kDetectorPassband))
{
}

VoiceDetectorBridge::~VoiceDetectorBridge() = default;

void VoiceDetectorBridge::wake()
{
    m_wake.fetch_add(1, std::memory_order_release);
    m_wake.notify_one();
}

quint32 VoiceDetectorBridge::restart()
{
    const quint32 epoch = m_epoch.fetch_add(1, std::memory_order_acq_rel) + 1;
    wake();
    return epoch;
}

void VoiceDetectorBridge::feed(const float* i, const float* q, int samples, int rate,
                               double shiftHz, bool upper)
{
    if (m_producer.test_and_set(std::memory_order_acquire)) {
        return;
    }
    if (m_gated.load(std::memory_order_acquire)) {
        stopFeeding();
    } else {
        take(i, q, samples, rate, shiftHz, upper);
    }
    m_producer.clear(std::memory_order_release);
}

void VoiceDetectorBridge::interrupt()
{
    if (m_producer.test_and_set(std::memory_order_acquire)) {
        return;
    }
    stopFeeding();
    m_producer.clear(std::memory_order_release);
}

void VoiceDetectorBridge::stopFeeding()
{
    if (m_feeding) {
        m_feeding = false;
        restart();
    }
}

void VoiceDetectorBridge::take(const float* i, const float* q, int samples, int rate,
                               double shiftHz, bool upper)
{
    if (!m_feeding || rate != m_rate || upper != m_upper || m_block.epoch != epoch()
        || !std::isfinite(shiftHz) || !std::isfinite(m_shiftHz)) {
        m_feeding = true;
        m_rate = rate;
        m_shiftHz = shiftHz;
        m_upper = upper;
        m_skip = 0;
        m_filled = 0;
        m_sidebands->reset(rate, shiftHz);
        m_block.epoch = restart();
    } else if (shiftHz != m_shiftHz) {
        // The receiver moved under the same dial (a panadapter was dragged).
        m_shiftHz = shiftHz;
        m_sidebands->setShift(rate, shiftHz);
    }
    static_assert(std::is_trivially_copyable_v<Block>);
    const int side = upper ? 0 : 1;
    for (int from = 0; from < samples; from += kChunkSamples) {
        const int frames = m_sidebands->process(i + from, q + from,
                                                std::min(kChunkSamples, samples - from),
                                                m_pairs.data(), kChunkSamples);
        for (; m_skip < frames; m_skip += kKeepEvery) {
            m_block.audio[size_t(m_filled)] = m_pairs[size_t(2 * m_skip + side)];
            if (++m_filled < kBlockSamples) {
                continue;
            }
            m_filled = 0;
            if (m_ring.tryPushCopy(reinterpret_cast<const uint8_t*>(&m_block), sizeof(Block)) == 0) {
                // Too far behind. What it still has goes too: a hole in the
                // middle would be taken for the signal.
                m_drops.fetch_add(1, std::memory_order_relaxed);
                stopFeeding();
                return;
            }
            m_pushed.fetch_add(1, std::memory_order_release);
            wake();
        }
        m_skip -= frames;
    }
}

bool VoiceDetectorBridge::pop(Block& block)
{
    // A block is written whole, so it is there whole or not at all.
    return m_ring.popInto(reinterpret_cast<uint8_t*>(&block), sizeof(Block)) == qint64(sizeof(Block));
}

// ── VoiceModeDetector ───────────────────────────────────────────────────────

struct VoiceModeDetector::Run {
    int sliceId{0};
    std::shared_ptr<VoiceDetectorBridge> bridge;
    std::function<void()> beforeBlockHook;
    std::atomic<bool> stopping{false};
    // Main thread only; none once stop() was called.
    VoiceModeDetector* owner{nullptr};

    static void work(const std::shared_ptr<Run>& run);
    static void report(const std::shared_ptr<Run>& run, quint32 epoch, HeardVoiceMode mode,
                       float offsetHz);
};

VoiceModeDetector::VoiceModeDetector(int sliceId, QObject* parent)
    : QObject(parent), m_sliceId(sliceId), m_bridge(std::make_shared<VoiceDetectorBridge>())
{
}

VoiceModeDetector::~VoiceModeDetector()
{
    stop();
}

void VoiceModeDetector::start()
{
    if (m_run) {
        return;
    }
    m_bridge->restart();
    m_run = std::make_shared<Run>();
    m_run->sliceId = m_sliceId;
    m_run->bridge = m_bridge;
    m_run->beforeBlockHook = m_beforeBlockHook;
    m_run->owner = this;
    // The thread's share goes when its work is done, not with the QThread.
    m_thread.reset(QThread::create([run = m_run]() mutable {
        const std::shared_ptr<Run> mine = std::move(run);
        Run::work(mine);
    }));
    m_thread->setObjectName(QStringLiteral("VoiceDetect%1").arg(m_sliceId));
    m_thread->setStackSize(kThreadStackBytes);
    if (QCoreApplication* const app = QCoreApplication::instance()) {
        connect(m_thread.get(), &QThread::finished, app, [] { sweepRetiredThreads(); },
                Qt::QueuedConnection);
    }
#if defined(Q_OS_WIN)
    m_thread->start(QThread::LowPriority);
#else
    m_thread->start();
#endif
}

void VoiceModeDetector::stop()
{
    if (!m_run) {
        return;
    }
    m_run->owner = nullptr;
    m_run->stopping.store(true, std::memory_order_release);
    m_run.reset();
    reset();  // wakes the thread
    retireThread(std::move(m_thread));
}

void VoiceModeDetector::reset()
{
    m_bridge->restart();
    m_heard = HeardVoiceMode::None;
}

void VoiceModeDetector::setGated(bool gated)
{
    m_bridge->setGated(gated);
    if (gated) {
        reset();
    }
}

// To the main thread, by way of the application: the detector may be gone.
void VoiceModeDetector::Run::report(const std::shared_ptr<Run>& run, quint32 epoch,
                                    HeardVoiceMode mode, float offsetHz)
{
    QCoreApplication* const app = QCoreApplication::instance();
    if (app == nullptr || run->stopping.load(std::memory_order_acquire)) {
        return;
    }
    QMetaObject::invokeMethod(
        app,
        [run, epoch, mode, offsetHz] {
            if (run->owner != nullptr) {
                run->owner->deliver(epoch, mode, offsetHz);
            }
        },
        Qt::QueuedConnection);
}

void VoiceModeDetector::deliver(quint32 epoch, HeardVoiceMode mode, float offsetHz)
{
    // A name from before a fresh start.
    if (mode != HeardVoiceMode::None && epoch != m_bridge->epoch()) {
        return;
    }
    if (mode == m_heard) {
        return;
    }
    m_heard = mode;
    emit heardChanged(m_sliceId, mode, offsetHz);
}

void VoiceModeDetector::Run::work(const std::shared_ptr<Run>& run)
{
    lowerOwnPriority();
    const std::unique_ptr<dvd, decltype(&dvd_close)> detector(dvd_open(), &dvd_close);
    if (!detector) {
        qCWarning(lcVoiceDetector) << "Not enough memory to listen for digital voice modes on slice"
                                   << run->sliceId;
        return;
    }
    const std::atomic<bool>& stopping = run->stopping;
    VoiceDetectorBridge& bridge = *run->bridge;
    while (bridge.m_consumer.test_and_set(std::memory_order_acquire)) {
        bridge.m_consumer.wait(true, std::memory_order_acquire);
    }
    VoiceDetectorBridge::Block block;
    quint32 epoch = bridge.epoch();
    HeardVoiceMode reported = HeardVoiceMode::None;
    while (!stopping.load(std::memory_order_acquire)) {
        const quint32 seen = bridge.m_wake.load(std::memory_order_acquire);
        bool more = true;
        while (more && !stopping.load(std::memory_order_acquire)) {
            more = bridge.pop(block);
            if (more && run->beforeBlockHook) {
                run->beforeBlockHook();
            }
            if (const quint32 now = bridge.epoch(); now != epoch) {
                epoch = now;
                dvd_reset(detector.get());
                if (reported != HeardVoiceMode::None) {
                    reported = HeardVoiceMode::None;
                    report(run, epoch, reported, 0.0f);
                }
            }
            if (!more) {
                break;
            }
            if (block.epoch == epoch
                && dvd_push(detector.get(), block.audio.data(), int(block.audio.size())) != 0) {
                const dvd_state state = dvd_get(detector.get());
                reported = modeOf(state.mode);
                report(run, epoch, reported, state.tune);
            }
            bridge.m_processed.fetch_add(1, std::memory_order_release);
        }
#ifdef NEREUS_BUILD_TESTS
        {
            const std::lock_guard<std::mutex> lock(bridge.m_idleMutex);
        }
        bridge.m_idle.notify_all();
#endif
        if (!stopping.load(std::memory_order_acquire)) {
            bridge.m_wake.wait(seen, std::memory_order_acquire);
        }
    }
    bridge.m_consumer.clear(std::memory_order_release);
    bridge.m_consumer.notify_one();
}

#ifdef NEREUS_BUILD_TESTS
bool VoiceModeDetector::waitIdleForTest(int timeoutMs)
{
    const quint64 target = m_bridge->blocksPushed();
    std::unique_lock<std::mutex> lock(m_bridge->m_idleMutex);
    return m_bridge->m_idle.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] {
        return m_bridge->m_processed.load(std::memory_order_acquire) >= target;
    });
}
#endif

}  // namespace NereusSDR
