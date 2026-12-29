// =================================================================
// src/core/plugins/RxPluginSlot.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See RxPluginSlot.h.
//
// Modification history (NereusSDR):
//   2026-12-22 - The overrun rule: longest call left out, kSlowWindows in
//                 a row. Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 4). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/plugins/RxPluginSlot.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace NereusSDR {

namespace {

qint64 steadyNowNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

bool allFinite(const float* samples, int frames)
{
    for (int i = 0; i < frames; ++i) {
        if (!std::isfinite(samples[i])) {
            return false;
        }
    }
    return true;
}

} // namespace

RxPluginSlot::RxPluginSlot()
    : m_dryLeft(kMaxBlockFrames, 0.0f)
    , m_dryRight(kMaxBlockFrames, 0.0f)
    , m_clock(&steadyNowNs)
{
}

RxPluginSlot::~RxPluginSlot()
{
    // The channel is gone from the DSP thread by now (its owner stops the
    // lane before destroying it), so everything can go.
    m_live.store(nullptr, std::memory_order_seq_cst);
    m_retiring.clear();
}

void RxPluginSlot::publish(std::unique_ptr<AudioPlugin> plugin)
{
    retire();
    if (!plugin) {
        return;
    }
    m_bypass.store(static_cast<int>(Bypass::None), std::memory_order_release);
    m_owned = std::move(plugin);
    m_live.store(m_owned.get(), std::memory_order_seq_cst);
}

bool RxPluginSlot::retire()
{
    m_on.store(false, std::memory_order_seq_cst);
    if (!m_owned) {
        return false;
    }
    m_live.store(nullptr, std::memory_order_seq_cst);
    m_retiring.push_back(Retiring{std::move(m_owned)});
    return true;
}

int RxPluginSlot::collectRetired()
{
    if (m_retiring.empty()) {
        return 0;
    }
    // Seen idle once after the pointer was cleared: no call that loaded
    // the old pointer is still running (see the header).
    if (m_busy.load(std::memory_order_seq_cst)) {
        return 0;
    }
    const int freed = static_cast<int>(m_retiring.size());
    m_retiring.clear();
    return freed;
}

void RxPluginSlot::setOn(bool on)
{
    if (on) {
        clearBypass();
    }
    m_on.store(on, std::memory_order_seq_cst);
}

bool RxPluginSlot::resetAfterNaN()
{
    if (bypass() != Bypass::NotANumber || !m_owned) {
        return false;
    }
    m_owned->reset();
    m_bypass.store(static_cast<int>(Bypass::None), std::memory_order_release);
    return true;
}

void RxPluginSlot::clearBypass()
{
    m_bypass.store(static_cast<int>(Bypass::None), std::memory_order_release);
}

qint64 RxPluginSlot::process(float* left, float* right, int frames) noexcept
{
    if (!m_on.load(std::memory_order_acquire)) {
        m_windowCalls = 0;
        m_windowNs = 0;
        m_windowLongestNs = 0;
        m_slowWindowsInARow = 0;
        return -1;
    }
    if (m_bypass.load(std::memory_order_acquire) != static_cast<int>(Bypass::None)) {
        return -1;
    }
    if (frames <= 0 || frames > kMaxBlockFrames) {
        return -1;
    }

    m_busy.store(true, std::memory_order_seq_cst);
    AudioPlugin* plugin = m_live.load(std::memory_order_seq_cst);
    if (plugin == nullptr) {
        m_busy.store(false, std::memory_order_seq_cst);
        return -1;
    }

    std::copy_n(left, frames, m_dryLeft.data());
    std::copy_n(right, frames, m_dryRight.data());

    const qint64 start = m_clock();
    plugin->processStereo(left, right, frames);
    const qint64 elapsed = m_clock() - start;

    m_busy.store(false, std::memory_order_seq_cst);

    if (!allFinite(left, frames) || !allFinite(right, frames)) {
        std::copy_n(m_dryLeft.data(), frames, left);
        std::copy_n(m_dryRight.data(), frames, right);
        m_nanBlocks.fetch_add(1, std::memory_order_relaxed);
        m_bypass.store(static_cast<int>(Bypass::NotANumber), std::memory_order_release);
        m_windowCalls = 0;
        m_windowNs = 0;
        m_windowLongestNs = 0;
        m_slowWindowsInARow = 0;
        return elapsed;
    }

    m_windowNs += elapsed;
    m_windowLongestNs = std::max(m_windowLongestNs, elapsed);
    if (++m_windowCalls >= kWindowBlocks) {
        // The longest call left out: one stall that was not the plugin's own
        // doing does not decide (RxPluginSlot.h, kSlowWindows).
        const qint64 meanNs = (m_windowNs - m_windowLongestNs) / (kWindowBlocks - 1);
        const qint64 budgetNs = m_budgetNs.load(std::memory_order_relaxed);
        if (meanNs > budgetNs) {
            m_overrunWindows.fetch_add(1, std::memory_order_relaxed);
            m_lastSlowMeanNs.store(meanNs, std::memory_order_relaxed);
            m_lastSlowLongestNs.store(m_windowLongestNs, std::memory_order_relaxed);
            m_lastSlowBudgetNs.store(budgetNs, std::memory_order_relaxed);
            if (++m_slowWindowsInARow >= kSlowWindows) {
                m_bypass.store(static_cast<int>(Bypass::Overrun), std::memory_order_release);
                m_slowWindowsInARow = 0;
            }
        } else {
            m_slowWindowsInARow = 0;
        }
        m_windowCalls = 0;
        m_windowNs = 0;
        m_windowLongestNs = 0;
    }
    return elapsed;
}

} // namespace NereusSDR
