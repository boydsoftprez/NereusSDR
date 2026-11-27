// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-11-26 - One window flush per spectrum frame: holds a paced
//                window's raster UpdateRequest until the spectrum's next
//                frame, at most 25 ms. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.

#include "FlushPacer.h"

#include <utility>

namespace NereusSDR {

FlushPacer::FlushPacer(Hooks hooks)
    : m_hooks(std::move(hooks))
{
}

void FlushPacer::setEnabled(bool enabled)
{
    if (m_enabled == enabled) {
        return;
    }
    m_enabled = enabled;
    if (!m_enabled) {
        // Nothing stays held once pacing is off.
        for (auto it = m_windows.begin(); it != m_windows.end(); ++it) {
            if (it->holding) {
                release(it.key(), *it);
            }
        }
    }
}

void FlushPacer::notePacerFrame(WindowKey window)
{
    if (window == nullptr) {
        return;
    }
    WindowState& state = m_windows[window];
    state.lastFrameMs = m_hooks.nowMs();
    state.hasFrame = true;
    if (state.holding) {
        // Qt sees its request as still out (the held one), so the frame's
        // update() posts none: the redelivery carries the frame and the
        // held regions together.
        release(window, state);
        return;
    }
    state.framePending = true;
}

void FlushPacer::noteInput(WindowKey window)
{
    const auto it = m_windows.find(window);
    if (it == m_windows.end()) {
        return;
    }
    it->lastInputMs = m_hooks.nowMs();
    it->hasInput = true;
    if (it->holding) {
        release(window, *it);
    }
}

bool FlushPacer::admit(WindowKey window)
{
    const auto it = m_windows.find(window);
    if (it == m_windows.end()) {
        return true;
    }
    WindowState& state = *it;
    const qint64 now = m_hooks.nowMs();
    bool deliver = false;
    if (state.releaseTokens > 0) {
        --state.releaseTokens;
        deliver = true;
    } else if (!m_enabled || !paced(state, now)) {
        deliver = true;
    } else if (state.framePending) {
        deliver = true;
    } else if (state.hasInput && now - state.lastInputMs <= kInputImmediateMs) {
        deliver = true;
    }

    if (deliver) {
        // This flush carries every region marked so far, the frame's too.
        state.framePending = false;
        state.holding = false;
        ++state.counts.flushes;
        return true;
    }

    ++state.counts.held;
    if (!state.holding) {
        state.holding = true;
        state.holdSinceMs = now;
        m_hooks.armHoldTimer(window, kMaxHoldMs);
    }
    return false;
}

void FlushPacer::onHoldTimeout(WindowKey window)
{
    const auto it = m_windows.find(window);
    if (it == m_windows.end() || !it->holding) {
        return;
    }
    release(window, *it);
}

void FlushPacer::forgetWindow(WindowKey window)
{
    const auto it = m_windows.find(window);
    if (it == m_windows.end()) {
        return;
    }
    const bool wasHolding = it->holding;
    m_windows.erase(it);
    if (wasHolding) {
        // Unknown now, so admit() lets the redelivery through.
        m_hooks.redeliver(window);
    }
}

bool FlushPacer::isPaced(WindowKey window) const
{
    const auto it = m_windows.constFind(window);
    return it != m_windows.cend() && m_enabled && paced(*it, m_hooks.nowMs());
}

bool FlushPacer::isHolding(WindowKey window) const
{
    const auto it = m_windows.constFind(window);
    return it != m_windows.cend() && it->holding;
}

QHash<FlushPacer::WindowKey, FlushPacer::WindowCounts> FlushPacer::takeCounts()
{
    QHash<WindowKey, WindowCounts> counts;
    for (auto it = m_windows.begin(); it != m_windows.end(); ++it) {
        counts.insert(it.key(), it->counts);
        it->counts = WindowCounts{};
    }
    return counts;
}

bool FlushPacer::paced(const WindowState& state, qint64 now) const
{
    return state.hasFrame && now - state.lastFrameMs <= kPacedFrameWindowMs;
}

void FlushPacer::release(WindowKey window, WindowState& state)
{
    state.holding = false;
    ++state.releaseTokens;
    m_hooks.redeliver(window);
}

} // namespace NereusSDR
