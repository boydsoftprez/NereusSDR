// =================================================================
// src/gui/spectrum/WaterfallCatchUp.h  (NereusSDR-native)
// =================================================================
// 2026-11-27  J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code
//             (screen-thread plan, D9).
// no-port-check: NereusSDR-original.
//
// How far a local pan's waterfall picture is held back while it catches
// up after the screen thread stalled.
//
// Bench symptom 2026-11-27 KG4VCF: "the waterfall still has an occasional
// slight hitch". The 10:37 recording showed jumps of 8, 10 and 15 rows
// after stalls of 290 to 577 ms. The waterfall ticker runs on its own
// thread (WaterfallTicker.h), so the ticks of a stall queue up and their
// rows are all written the moment the screen thread is free. The glide
// (renderGpuFrame) covers only the newest row, so the picture jumped by
// every row of the burst in one frame.
//
// The picture's position is counted in rows: the rows written, less the
// glide (1 just after a row, 0 at rest). Today's glide gives that position
// for every frame. This class holds the picture back from it by the
// "debt" below, in rows:
//   * A frame moves the picture at most its frame cap: kMaxRowsPerFrame
//     rows, or kNormalPaceMargin times the rows of one display timer
//     interval when rows come faster than that (10 ms rows at 30 frames a
//     second move 3.3 rows a frame in steady running). The rest of today's
//     move becomes debt. The time a frame counts toward its cap is at most
//     one display timer interval, so the first frame after a stall moves
//     no further than a normal frame may.
//   * While there is debt, each frame moves the picture by the time since
//     the last frame over the row period, kCatchUpRate times that while the
//     picture trails the newest row by more than one row, never more than
//     its frame cap, and never past today's position.
//   * A picture that would trail by more than kMaxTrailMs of rows snaps to
//     today's position, as it did before.
// In steady running a frame moves the picture under its cap (at 30 ms rows
// and 30 frames a second or more, about one row a frame at most), so there
// is never debt and the glide is today's to the bit. No row is dropped or
// delayed: only the frames that show them change.
//
// The remote pans keep RemoteWaterfallRowClock, which already plays a
// backlog out at most two rows a frame. Rows written by anything other
// than the local ticker (a transmit row, a remote row) clear the debt.
//
// Pure logic, no Qt objects: the widget passes the time (ms, the clock
// its glide reads), the row period and the display timer's interval.
//
// 2026-11-30 - kWaterfallRingMarginRows: the waterfall ring holds this
//              many rows below the ones shown, so a picture held back
//              shows real older rows at its bottom edge instead of the
//              oldest row repeated. J.J. Boyd (KG4VCF), AI-assisted via
//              Anthropic Claude Code.
// =================================================================
#pragma once

#include "gui/NereusGuiExport.h"

#include <QtGlobal>

namespace NereusSDR {

class NEREUS_GUI_EXPORT WaterfallCatchUp {
public:
    // The most rows the picture moves in one drawn frame.
    static constexpr double kMaxRowsPerFrame = 2.0;
    // The speed, in row periods, at which a picture more than one row
    // behind the newest row catches up.
    static constexpr double kCatchUpRate = 2.0;
    // A picture that would trail by more than this snaps.
    static constexpr double kMaxTrailMs = 500.0;
    // A frame's cap over the rows of one display timer interval, so that the
    // jitter of rows against frames in steady running never makes debt.
    static constexpr double kNormalPaceMargin = 1.5;

    // 2027-01-01 (J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code):
    // a ticker row starts its glide this long after the tick was due, whenever
    // the screen thread got to it. A tick handled up to this late no longer
    // rests the glide and then jumps it, as RemoteWaterfallRowClock does for
    // a remote pan. The waterfall runs this much further behind the trace.
    static constexpr qint64 kTickerRowHoldMs = 40;

    // A row whose glide starts at nowMs (ahead of the clock for a held row).
    void rowWritten(qint64 nowMs);

    // A drawn frame at nowMs. periodMs is the row period and frameMs the
    // display timer's interval (the longest gap between frames in steady
    // running). Returns the debt in rows: the picture is held back this
    // many rows from today's glide, or kept ahead of it when negative (a held
    // row after a rest, kTickerRowHoldMs). The first frame after a reset() moves
    // nothing and returns 0.
    double advance(qint64 nowMs, double periodMs, double frameMs);

    double debtRows() const { return m_debtRows; }

    // Clears the debt and forgets the last frame. Called when rows come from
    // elsewhere, the waterfall is paused or cleared, or the pan is remote.
    void reset();

    // Today's glide progress, 0 as a row's glide starts and 1 at rest, and
    // below 0 while a held row waits for its start (kTickerRowHoldMs at
    // most): the formula renderGpuFrame applies.
    static double glideProgress(qint64 nowMs, qint64 lastRowMs, double periodMs);

private:
    // Today's position of the picture, in rows, at nowMs.
    double todayPosition(qint64 nowMs, double periodMs) const;

    bool   m_haveRow{false};
    qint64 m_lastRowMs{0};
    qint64 m_rowsWritten{0};
    bool   m_haveFrame{false};
    qint64 m_lastFrameMs{0};
    double m_lastTodayPosition{0.0};
    double m_debtRows{0.0};
    // 2027-01-01: how far the picture stays ahead of today's position. The
    // first held row after the glide came to rest (an un-key, a stall) puts
    // today's position back by the hold; the picture waits there instead of
    // stepping up, until today's position has caught up.
    double m_aheadRows{0.0};
    // Debt below this is none, so the glide after a catch-up is today's
    // to the bit again.
    static constexpr double kNoDebtRows = 1e-6;
};

// The rows the waterfall ring holds below the rows it shows
// (SpectrumWidget::rebuildWaterfallImage). A picture held back by the
// catch-up reads that many rows further down, so these rows fill the bottom
// edge with real older rows instead of the oldest row repeated. The
// largest hold-back is kMaxTrailMs of rows at the shortest row period; the
// glide adds one row and the shader's four-row blend reads one row past
// it. About 532 KB a pan at 2560 px wide, on the CPU and on the GPU.
inline constexpr int kWaterfallRingMarginRows = 52;
// The shortest row period the widget takes (SpectrumWidget::
// setWfUpdatePeriodMs bounds it to 10..500 ms).
inline constexpr double kWaterfallMinRowPeriodMs = 10.0;

namespace detail {
constexpr int ceilToInt(double value)
{
    const int whole = static_cast<int>(value);
    return (value > static_cast<double>(whole)) ? whole + 1 : whole;
}
} // namespace detail

static_assert(kWaterfallRingMarginRows
                  >= detail::ceilToInt(WaterfallCatchUp::kMaxTrailMs
                                       / kWaterfallMinRowPeriodMs) + 2,
              "the waterfall ring's margin must cover the longest catch-up");

} // namespace NereusSDR
