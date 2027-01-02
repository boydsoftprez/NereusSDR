// no-port-check: NereusSDR-original.
// =================================================================
// src/core/voice/VoiceModeDetector.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original (R-DV-18). Says which digital voice mode is on a
// slice's frequency, whatever mode the slice is in. The detector itself is
// third_party/dvdetect, by Pieter Ibelings (N4IP).
//
// The DSP thread gives the slice's I/Q to a VoiceDetectorBridge, which makes
// 8 kHz audio of one sideband and leaves it in a ring. The detector's own
// thread, below normal priority, reads it. The DSP thread never waits: with
// the ring full the audio is dropped and the detector starts again.
//
// Modification history (NereusSDR):
//   2027-01-01  J.J. Boyd (KG4VCF)  Created (R-DV-18). stop() no longer
//                 waits; a receiver that moves under the same dial does not
//                 start the detector again. AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"
#include "core/audio/AudioRingSpsc.h"

#include <QObject>
#include <QtGlobal>

#include <array>
#include <atomic>
#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <utility>

class QThread;

namespace NereusSDR {

class RadeSidebands;

enum class HeardVoiceMode { None, RadeV1, RadeV2, NoraV1, NoraV2, Pace, Mondrian };

// Between the DSP thread and one detector's thread. Shared by both, so
// neither outlives it. Everything is allocated when it is made.
//
// The epoch counts fresh starts. Audio carries the epoch it belongs to, and
// the detector forgets everything when a new one begins.
class NEREUS_CORE_EXPORT VoiceDetectorBridge {
public:
    // The detector's step: 20 ms at 8 kHz.
    static constexpr int kBlockSamples = 160;
    struct Block {
        quint32 epoch{0};
        std::array<float, kBlockSamples> audio{};
    };
    // One second. A detector further behind than that starts again.
    static constexpr size_t kRingBytes = 32768;

    VoiceDetectorBridge();
    ~VoiceDetectorBridge();
    VoiceDetectorBridge(const VoiceDetectorBridge&) = delete;
    VoiceDetectorBridge& operator=(const VoiceDetectorBridge&) = delete;

    // ── DSP thread ────────────────────────────────────────────────────────
    // I/Q as the radio sends it. `shiftHz` is the receiver's applied shift.
    // Another rate or sideband than last time is a fresh start. Another shift
    // is not: the receiver may have moved under the same dial. Tuning is
    // VoiceModeDetector::reset().
    void feed(const float* i, const float* q, int samples, int rate, double shiftHz, bool upper);
    // The audio stops here; what follows later is a fresh start.
    void interrupt();

    // ── Any thread ────────────────────────────────────────────────────────
    // A fresh start; returns its epoch.
    quint32 restart();
    quint32 epoch() const { return m_epoch.load(std::memory_order_acquire); }
    // While gated, feed() takes nothing.
    void setGated(bool gated) { m_gated.store(gated, std::memory_order_release); }
    quint64 blocksPushed() const { return m_pushed.load(std::memory_order_acquire); }
    quint64 drops() const { return m_drops.load(std::memory_order_relaxed); }

private:
    friend class VoiceModeDetector;

    void take(const float* i, const float* q, int samples, int rate, double shiftHz, bool upper);
    void stopFeeding();
    void wake();
    bool pop(Block& block);

    // Frames of 24 kHz one call to RadeSidebands may give.
    static constexpr int kChunkSamples = 1024;

    AudioRingSpsc<kRingBytes> m_ring;
    std::atomic<quint32> m_epoch{0};
    std::atomic<quint32> m_wake{0};
    std::atomic<bool> m_gated{false};
    std::atomic<quint64> m_pushed{0};
    std::atomic<quint64> m_drops{0};
    // A DSP worker being replaced drops its audio instead of racing the new one.
    std::atomic_flag m_producer = ATOMIC_FLAG_INIT;
    // Below: whoever holds m_producer.
    std::unique_ptr<RadeSidebands> m_sidebands;
    std::array<float, 2 * kChunkSamples> m_pairs{};
    Block m_block;
    bool m_feeding{false};
    bool m_upper{true};
    int m_rate{0};
    double m_shiftHz{0.0};
    int m_skip{0};    // 24 kHz samples until the next one kept
    int m_filled{0};  // samples in m_block
    // Held by the detector thread that reads the ring: after stop() and
    // start() the new one waits for the old one to leave.
    std::atomic_flag m_consumer = ATOMIC_FLAG_INIT;
    std::atomic<quint64> m_processed{0};
    std::mutex m_idleMutex;
    std::condition_variable m_idle;
};

// One slice's detector. Lives on the main thread; its signal comes there.
class NEREUS_CORE_EXPORT VoiceModeDetector : public QObject {
    Q_OBJECT
public:
    explicit VoiceModeDetector(int sliceId, QObject* parent = nullptr);
    ~VoiceModeDetector() override;

    int sliceId() const { return m_sliceId; }
    // For RxDspWorker::setVoiceDetector.
    std::shared_ptr<VoiceDetectorBridge> bridge() const { return m_bridge; }

    // The thread and about 31 MB exist between these two. stop() does not
    // wait: the thread ends after the step it is on and frees what it had,
    // without this object. Only the end of the application waits for it, for
    // kExitWaitMs at most.
    static constexpr int kExitWaitMs = 2000;
    void start();
    void stop();
    bool isRunning() const { return m_run != nullptr; }

    // Forget what was heard. Call it when the slice is tuned: that can't be
    // seen from the I/Q.
    void reset();
    // True while the radio transmits: nothing is listened to, and what was
    // heard is forgotten.
    void setGated(bool gated);

    HeardVoiceMode heard() const { return m_heard; }

#ifdef NEREUS_BUILD_TESTS
    // Runs on the detector's thread before each block. Set it before start().
    void setBeforeBlockHookForTest(std::function<void()> hook) { m_beforeBlockHook = std::move(hook); }
    // Until every block pushed so far has been worked on.
    bool waitIdleForTest(int timeoutMs);
#endif

signals:
    // `offsetHz`: how far the signal lies above its place in the audio, as
    // known when the mode was named. None means that the signal has ended.
    // reset(), setGated(true) and stop() forget without this signal, and no
    // name from before them comes after them.
    void heardChanged(int sliceId, NereusSDR::HeardVoiceMode mode, float offsetHz);

private:
    // What one thread works with; it outlives this object when it has to.
    struct Run;

    void deliver(quint32 epoch, HeardVoiceMode mode, float offsetHz);

    const int m_sliceId;
    const std::shared_ptr<VoiceDetectorBridge> m_bridge;
    std::shared_ptr<Run> m_run;
    std::unique_ptr<QThread> m_thread;
    HeardVoiceMode m_heard{HeardVoiceMode::None};
    // Tests only, but in every build, so the class has one layout.
    std::function<void()> m_beforeBlockHook;
};

}  // namespace NereusSDR
