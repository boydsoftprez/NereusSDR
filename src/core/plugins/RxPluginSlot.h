// =================================================================
// src/core/plugins/RxPluginSlot.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. One receive plugin slot, owned by an
// RxChannel and run on the DSP thread after DFNR and MNR.
//
// Design: docs/architecture/2026-12-19-rx-vst3-plugins-design.md (V2-V7,
//         4.3); plan Task 4.
//
// Threads
//   Main thread: publish, setOn, retire, collectRetired, resetAfterNaN,
//   clearBypass and every reader of state. DSP thread: process() only.
//   Nothing here locks, allocates or logs on the DSP thread.
//
// Publishing (as DFNR, RxChannel.h:1621-1639): the plugin is prepared and
// stored first, its pointer published (release), and only then "on" set.
//
// Retiring without a lock: process() sets m_busy, then loads the pointer,
// and clears m_busy when it is done; retire() clears the pointer and parks
// the plugin. collectRetired() (a main-thread timer) frees a parked plugin
// once it has seen m_busy false after the pointer was cleared. Both sides
// use sequentially consistent operations, so either the DSP thread loads
// the cleared pointer, or the main thread sees it busy and waits for a
// later look. The main thread never waits on the DSP thread.
//
// A plugin that outputs a value that is not a number, or overruns its
// budget on average over several windows of blocks, is bypassed (dry audio) with
// the reason; the
// DSP thread does not call a bypassed plugin, so the main thread may reset
// it then. Only the main thread clears a bypass.
//
// Modification history (NereusSDR):
//   2026-12-23 - The overrun budget is set per slot: a plugin running alone
//                 gets kSoleBudgetNs. Brian Sutton (W4KZO), AI-assisted
//                 via Anthropic Claude Code.
//   2026-12-22 - The overrun rule leaves out each window's longest call
//                 and needs kSlowWindows slow windows in a row; the last
//                 slow window's figures, for the log. Brian Sutton (W4KZO),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 4). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/plugins/AudioPlugin.h"

#include <QtGlobal>

#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace NereusSDR {

class RxPluginSlot {
public:
    enum class Bypass : int {
        None = 0,
        Overrun = 1,      // too slow on average over a window (design V6)
        NotANumber = 2,   // NaN or Inf in its output (design V7)
    };

    // The largest block a published plugin is called with (plan 4.4).
    static constexpr int kMaxBlockFrames = 1024;

    // Overrun: the slot is bypassed when the plugin's mean time per call
    // over a window of kWindowBlocks calls exceeds kBudgetNs (design V6).
    //
    // Measured 2026-12-19 on this branch's development Mac (Apple Silicon,
    // RelWithDebInfo) with tst_vst3_plugin's timesPluginsPerBlock, 3750
    // stereo blocks of 64 samples at 48 kHz, three runs:
    //   adelay (Steinberg sample)  mean 0.1 us, p99 0.2 us, max 0.3 us
    //   Clear (a commercial voice  mean 124.5 us, median 0.8 us,
    //   clarity plugin)            p99 760-780 us, max 800-1510 us
    // Clear works in larger frames inside: most calls are nearly free and
    // about one in six costs up to a whole block. A per-call limit would
    // bypass it for spikes it pays back at once, so the limit is on the
    // mean. Every receiver shares one DSP thread and a 64-sample block
    // lasts 1333 us (RadioModel.cpp:24628); a quarter of that, 333 us, per
    // plugin leaves Clear 2.7x headroom and still stops one plugin from
    // taking the thread from the other receivers. 94 calls is 125 ms of
    // audio: a page fault or a plugin's first-call setup averages out.
    //
    // 2026-12-22: a call is timed by the clock, so a moment the system gives
    // the DSP thread to another thread counts too. On a busy Windows Core
    // (the official Clear spikes to 10.5 ms there; transmitting starts and
    // stops several streams) one such call in a window was enough to bypass
    // Clear every few minutes. So each window's mean leaves out its single
    // longest call, and the slot is bypassed only when kSlowWindows windows
    // in a row are over budget: 375 ms of a plugin that is really too slow.
    //
    // 2026-12-23: a quarter of a block is each plugin's share when several
    // receivers run one. Clear averages 334-450 us on some Windows PCs
    // (Xeon W-2223, i5-14500T) and was bypassed there with nothing else to
    // protect, so a plugin running alone may use half a block
    // (RxPluginController::shareBudget sets it).
    static constexpr qint64 kBudgetNs = 333'000;
    static constexpr qint64 kSoleBudgetNs = 2 * kBudgetNs;
    static constexpr int kWindowBlocks = 94;
    static constexpr int kSlowWindows = 3;

    RxPluginSlot();
    ~RxPluginSlot();

    RxPluginSlot(const RxPluginSlot&) = delete;
    RxPluginSlot& operator=(const RxPluginSlot&) = delete;

    // ── Main thread ──────────────────────────────────────────────────
    // A prepared plugin (prepare(48000, kMaxBlockFrames) already true). Any
    // plugin already here is retired first. The slot stays off until setOn.
    void publish(std::unique_ptr<AudioPlugin> plugin);
    // Retire the current plugin (off, unpublished, parked until the DSP
    // thread has let go). Returns false when there was none.
    bool retire();
    // Free parked plugins the DSP thread has let go of. Call from a timer
    // while hasRetiring(); returns how many were freed.
    int collectRetired();
    bool hasRetiring() const { return !m_retiring.empty(); }

    // The published plugin for parameter and window calls, or null.
    AudioPlugin* plugin() const { return m_owned.get(); }

    void setOn(bool on);
    bool isOn() const { return m_on.load(std::memory_order_acquire); }

    Bypass bypass() const { return static_cast<Bypass>(m_bypass.load(std::memory_order_acquire)); }
    // The mean time per call the plugin may use, kBudgetNs until set.
    void setBudgetNs(qint64 ns) { m_budgetNs.store(ns, std::memory_order_relaxed); }
    qint64 budgetNs() const { return m_budgetNs.load(std::memory_order_relaxed); }

    // After a NaN bypass: reset the plugin (the DSP thread is not calling a
    // bypassed plugin) and clear the bypass. Returns false when there was
    // nothing to do.
    bool resetAfterNaN();
    // Clears any bypass (turning FX off and on, design 4.8).
    void clearBypass();

    qint64 nanBlocks() const { return m_nanBlocks.load(std::memory_order_relaxed); }
    // Windows whose mean (less their longest call) exceeded the budget.
    qint64 overrunWindows() const { return m_overrunWindows.load(std::memory_order_relaxed); }
    // The last over-budget window's mean (less its longest call), its longest
    // call and the budget it was held to, in nanoseconds, for the log.
    qint64 lastSlowMeanNs() const { return m_lastSlowMeanNs.load(std::memory_order_relaxed); }
    qint64 lastSlowLongestNs() const { return m_lastSlowLongestNs.load(std::memory_order_relaxed); }
    qint64 lastSlowBudgetNs() const { return m_lastSlowBudgetNs.load(std::memory_order_relaxed); }

    // Tests: the clock process() times calls with, in nanoseconds.
    void setClockForTest(std::function<qint64()> clock) { m_clock = std::move(clock); }

    // ── DSP thread ───────────────────────────────────────────────────
    // Runs the plugin on the block in place when on, published and not
    // bypassed. Returns the call's elapsed nanoseconds, or -1 when the
    // plugin was not called (the audio is untouched).
    qint64 process(float* left, float* right, int frames) noexcept;

private:
    std::unique_ptr<AudioPlugin> m_owned;            // main thread
    std::atomic<AudioPlugin*> m_live{nullptr};
    std::atomic<bool> m_on{false};
    std::atomic<bool> m_busy{false};
    std::atomic<int> m_bypass{static_cast<int>(Bypass::None)};
    std::atomic<qint64> m_budgetNs{kBudgetNs};
    std::atomic<qint64> m_nanBlocks{0};
    std::atomic<qint64> m_overrunWindows{0};
    std::atomic<qint64> m_lastSlowMeanNs{0};
    std::atomic<qint64> m_lastSlowLongestNs{0};
    std::atomic<qint64> m_lastSlowBudgetNs{0};

    int m_windowCalls{0};                             // DSP thread
    qint64 m_windowNs{0};
    qint64 m_windowLongestNs{0};
    int m_slowWindowsInARow{0};
    std::vector<float> m_dryLeft;                     // kMaxBlockFrames, never resized
    std::vector<float> m_dryRight;

    struct Retiring {
        std::unique_ptr<AudioPlugin> plugin;
    };
    std::vector<Retiring> m_retiring;                 // main thread
    std::function<qint64()> m_clock;
};

} // namespace NereusSDR
