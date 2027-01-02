// =================================================================
// src/gui/spectrum/WaterfallCatchUp.cpp  (NereusSDR-native)
// =================================================================
// 2026-11-27  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//             (screen-thread plan, D9).
// no-port-check: NereusSDR-original. See WaterfallCatchUp.h.
// =================================================================
#include "WaterfallCatchUp.h"

#include <algorithm>

namespace NereusSDR {

double WaterfallCatchUp::glideProgress(qint64 nowMs, qint64 lastRowMs, double periodMs)
{
    if (periodMs <= 0.0) {
        return 1.0;
    }
    const double elapsedMs = double(std::max<qint64>(-kTickerRowHoldMs, nowMs - lastRowMs));
    return std::min(elapsedMs / periodMs, 1.0);
}

double WaterfallCatchUp::todayPosition(qint64 nowMs, double periodMs) const
{
    if (!m_haveRow) {
        return 0.0;
    }
    return double(m_rowsWritten) - 1.0 + glideProgress(nowMs, m_lastRowMs, periodMs);
}

void WaterfallCatchUp::rowWritten(qint64 nowMs)
{
    m_haveRow = true;
    m_lastRowMs = nowMs;
    ++m_rowsWritten;
}

double WaterfallCatchUp::advance(qint64 nowMs, double periodMs, double frameMs)
{
    if (periodMs <= 0.0) {
        reset();
        return 0.0;
    }
    const double today = todayPosition(nowMs, periodMs);
    if (!m_haveFrame) {
        m_haveFrame = true;
        m_lastFrameMs = nowMs;
        m_lastTodayPosition = today;
        m_debtRows = 0.0;
        m_aheadRows = 0.0;
        return 0.0;
    }
    const double elapsedMs = double(std::max<qint64>(0, nowMs - m_lastFrameMs));
    const double elapsedRows = elapsedMs / periodMs;
    // The most this frame moves: two rows, or a normal frame's rows and a
    // margin when rows come faster than frames. A stall's frame counts one
    // timer interval at most toward it.
    const double cap = std::max(kMaxRowsPerFrame,
        kNormalPaceMargin * std::min(elapsedMs, std::max(0.0, frameMs)) / periodMs);
    // How far today's glide moved the picture since the last frame: the
    // rows written meanwhile and the glide between them. Never backwards.
    // A move back is kept as rows ahead, and used up before the picture moves.
    const double moveOn = today - m_lastTodayPosition - m_aheadRows;
    m_aheadRows = moveOn < -kNoDebtRows ? -moveOn : 0.0;
    const double todayMove = std::max(0.0, moveOn);
    const double glide = m_haveRow ? 1.0 - glideProgress(nowMs, m_lastRowMs, periodMs) : 0.0;
    // How far the picture would trail the newest row if it stayed put.
    const double trailIfStill = glide + todayMove + m_debtRows;
    double limit = cap;
    if (m_debtRows > 0.0) {
        const double rate = trailIfStill > 1.0 ? kCatchUpRate : 1.0;
        limit = std::min(cap, rate * elapsedRows);
    }
    const double available = todayMove + m_debtRows;
    const double move = std::min(available, limit);
    double debt = available - move;
    if (debt < kNoDebtRows || (glide + debt) * periodMs > kMaxTrailMs) {
        debt = 0.0;
    }
    m_debtRows = debt;
    m_lastFrameMs = nowMs;
    m_lastTodayPosition = today;
    return m_debtRows - m_aheadRows;
}

void WaterfallCatchUp::reset()
{
    m_haveFrame = false;
    m_debtRows = 0.0;
    m_aheadRows = 0.0;
}

} // namespace NereusSDR
