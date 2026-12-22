#pragma once
// =================================================================
// src/core/spectrum/SpectrumReducer.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. The reduction mathematics is lifted
// verbatim out of SpectrumWidget::updateSpectrumLinear() and
// SpectrumWidget::visibleBinRange() (src/gui/SpectrumWidget.cpp:2679-2734
// and :4061-4084 as of 2026-08-02); those two blocks are themselves
// NereusSDR-original glue around the WDSP analyzer.c ports that live in
// SpectrumDetector.h / SpectrumAvenger.h, and their own upstream citations
// travel with them into SpectrumReducer.cpp.
//
// Why this is a refactor and not a relocation: the stage lived inside a
// QRhiWidget, visibleBinRange() was private and read member state, and the
// output pixel count was derived from widget geometry:
//
//   const int displayWidth = qMax(width() - effectiveStripW(), 800);
//
// where effectiveStripW() is itself a visibility query on the dBm scale
// strip. Design section 9.4 requires the pixel count to be per-endpoint and
// client-requested, so it becomes an explicit input (ReducerConfig::pixels)
// and the crop window becomes explicit too (centreHz / spanHz against
// streamCentreHz / sampleRateHz) instead of reading m_centerHz /
// m_bandwidthHz / m_ddcCenterHz / m_sampleRateHz off a widget.
//
// SpectrumWidget keeps computing displayWidth from its own width and feeds
// it in as ReducerConfig::pixels, so local rendering is unchanged; the
// daemon supplies its own value with no widget in the process.
//
// One instance == one plane. SpectrumWidget holds two (spectrum trace and
// waterfall), matching WDSP's per-plane ANALYZER_INFO[] model where
// detector type and averaging mode are independent per plane.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-08-02  J.J. Boyd / KG4VCF  Remote daemon R1, extraction 3 of 9.
//                                    AI-assisted transformation via
//                                    Anthropic Claude Code.
//   2026-10-23  J.J. Boyd / KG4VCF  reduce() can also write the row the
//                                    noise floor measures while the average
//                                    warms up: the average with its
//                                    starting value taken out.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-12-05  J.J. Boyd / KG4VCF  Issue #813: ReducerConfig::decimation,
//                                    Thetis's display decimation as pixel
//                                    decimation (display.cs:1139-1141,
//                                    5241-5247, 7585-7590 [v2.10.3.14]):
//                                    ceil(pixels / N) columns over the same
//                                    span, each drawn N pixels wide.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-12-05  J.J. Boyd / KG4VCF  Issue #813: ReducerConfig::joinColumns
//                                    and columnPointPixel: the trace plane
//                                    joins one point per column with lines,
//                                    as Thetis draws it (display.cs
//                                    :5241-5242, 5376-5377 [v2.10.3.14]).
//                                    AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/spectrum/SpectrumAvenger.h"
#include "core/spectrum/SpectrumDetectorMode.h"

#include <QVector>

#include <utility>

namespace NereusSDR {

/// Everything the crop-and-reduce stage needs, with no widget in sight.
///
/// The crop window is (centreHz +/- spanHz/2) evaluated against a stream
/// whose bins span (streamCentreHz +/- sampleRateHz/2). These are the
/// former SpectrumWidget members m_centerHz, m_bandwidthHz, m_ddcCenterHz
/// and m_sampleRateHz respectively.
struct ReducerConfig {
    /// Output pixel count. Explicit input, never widget geometry: per
    /// design section 9.4a this is a per-endpoint, client-requested
    /// bandwidth lever. SpectrumWidget passes its own displayWidth here.
    int    pixels        {1024};
    double centreHz      {0.0};    // crop window centre
    double spanHz        {0.0};    // crop window width
    double streamCentreHz{0.0};    // DDC centre the bins are relative to
    double sampleRateHz  {0.0};

    /// Bin-to-pixel reduction policy (WDSP analyzer detector modes).
    SpectrumDetectorMode detector {SpectrumDetectorMode::Peak};

    /// WDSP av_mode wire code: -1 peak-hold / 0 none / 1 recursive linear /
    /// 2 window linear / 3 recursive log. See SpectrumAvenger.h. Kept as an
    /// int rather than an enum because that is the wire format, and because
    /// the GUI's SpectrumAveraging enum stays GUI-side.
    int    averageMode   {0};

    /// Recursive-averaging back-multiplier, passed straight through as
    /// SpectrumAvenger::apply()'s avBackmult argument (modes 1 and 3).
    /// SpectrumWidget supplies m_spectrumAverageAlpha here, which it
    /// derives from a time constant via the Thetis formula
    /// alpha = exp(-1 / (fps * tau)) (specHPSDR.cs:351-380 [v2.10.3.13]).
    /// This field held the alpha, not the tau, so it was named averageTau
    /// for one release and is now named for what it carries, matching the
    /// widget's own setAverageAlpha.
    double averageAlpha  {0.12};

    /// Per-plane Time Window depth; legacy requests retain two frames.
    int averageFrames {SpectrumAvenger::kMinWindowFrames};

    /// Display decimation N (Setup > Display > Decimation, 1 to 16; below 1
    /// is taken as 1). Issue #813: pixel decimation, as Thetis does it. The
    /// detector and the averaging run on ceil(pixels / N) columns spread
    /// over the same crop window, and each column fills the output pixels
    /// that lie under it, N wide (N or N - 1 when pixels is not a multiple
    /// of N, so every column keeps its true frequency), or with joinColumns
    /// is one point joined to the next by a line. The output is still
    /// `pixels` long, so a picture keeps its width and its frequency scale.
    /// Behavior from Thetis display.cs:1139-1141 [v2.10.3.14], where the
    /// analyzer is asked for the display width over the decimation in
    /// pixels and never sees fewer I/Q samples.
    int decimation {1};

    /// How the columns are laid over the pixels when decimation is above 1
    /// (no effect at 1). false: each column fills the pixels under it, the
    /// N-wide blocks Thetis draws on the waterfall (display.cs:7582-7590
    /// [v2.10.3.14]). true: each column is one point, at the pixel nearest
    /// its centre (columnPointPixel), and the pixels between two points
    /// lie on the straight line joining them, as Thetis draws the
    /// panadapter trace, one point per value joined by lines (display.cs
    /// :5241-5242, 5376-5377 [v2.10.3.14]). Anything that draws the output
    /// as a line through its samples (local trace, remote windows, phone)
    /// then draws that polyline. The trace plane sets it; the waterfall
    /// plane leaves it false.
    bool joinColumns {false};
};

/// Crop a linear-power FFT bin array to a frequency window and reduce it to
/// a fixed pixel count, then apply frame averaging and convert to dB.
///
/// Owns the per-plane state that used to be SpectrumWidget members: the
/// detector's linear-power scratch buffer, the SpectrumAvenger accumulators,
/// and the dB output buffer.
class SpectrumReducer {
public:
    void setConfig(const ReducerConfig& cfg) { m_cfg = cfg; }
    const ReducerConfig& config() const { return m_cfg; }

    /// binsLinear is |X[k]|^2 as FFTEngine::fftReadyLinear emits.
    /// Writes exactly config().pixels dBm values (at decimation N, runs of
    /// about N equal values, one run per column, or with joinColumns the
    /// line through one point per column) into pixelsOut, resizing it if
    /// needed. Never resizes to a widget.
    ///
    /// windowEnb is the FFT window's equivalent noise bandwidth in bins,
    /// clamped to 1e-9 before inversion exactly as the widget did.
    /// dbmOffset is folded into the avenger's power-domain scale, so that
    /// 10*log10(linear * scale) == 10*log10(linear) + dbmOffset.
    ///
    /// pixelsOut is a caller-owned out-parameter rather than a reference to
    /// an internal buffer, and that is load-bearing on the render hot path.
    /// QVector is implicitly shared: handing back a reference to a member
    /// would put the caller's buffer and ours on one data block at refcount
    /// 2, and the avenger's non-const pixelsOut[i] writes on the NEXT frame
    /// would detach -- a fresh allocation plus a full-buffer memcpy that is
    /// then immediately overwritten, every frame, on both planes. Writing
    /// through the caller's buffer keeps it at refcount 1 and allocates
    /// nothing in steady state.
    ///
    /// Degenerate input (empty bins, a crop window that selects no bins --
    /// which happens whenever sampleRateHz is still 0 -- or a non-positive
    /// pixel count) is a no-op leaving pixelsOut untouched. That mirrors
    /// updateSpectrumLinear's early returns, which leave the last good frame
    /// on screen.
    ///
    /// measurementOut, when given, is the row a noise floor should measure
    /// besides pixelsOut: while the average is still warming up from its
    /// starting value (SpectrumAvenger::warmingUp), the average with that
    /// value taken out (SpectrumAvenger::unseededDb: this frame alone on
    /// the first, then the weighted mean of the frames so far); once it is
    /// warm, empty, meaning pixelsOut itself.
    void reduce(const QVector<float>& binsLinear,
                double windowEnb,
                double dbmOffset,
                QVector<float>& pixelsOut,
                QVector<float>* measurementOut = nullptr);

    /// Drop accumulated averaging history. Callers use this on anything
    /// that invalidates the running average: FFT size change, averaging
    /// mode change, sample rate change. Mirrors WDSP
    /// SetDisplayAverageMode's re-init at analyzer.c:1854 [v2.10.3.13].
    void clearAveraging() { m_avenger.clear(); }

    /// First and last source bin covered by the crop window, clamped to range.
    ///
    /// Returns {0, -1} -- an empty range, so that (last - first + 1) <= 0 --
    /// when there are no bins or the stream rate is not yet known. Callers
    /// must treat a non-positive count as "skip this frame"; they must not
    /// index the bin array with the returned pair without checking.
    static std::pair<int, int> visibleBinRange(int binCount,
                                               const ReducerConfig& cfg);

    /// Issue #813: the output pixel that carries column `column` of
    /// `columns` laid over `width` pixels when joinColumns is set. Column c
    /// covers the pixels x with x * columns / width == c; its point is the
    /// middle one of them (the left of the two middle ones when there is an
    /// even number), so it sits within half a pixel of the column's centre
    /// frequency and holds the column's value exactly. Requires
    /// 0 <= column < columns <= width.
    static int columnPointPixel(int column, int columns, int width);

private:
    ReducerConfig  m_cfg;
    QVector<float> m_linearPixels;  // detector output, linear power
    QVector<float> m_columnDb;      // decimated columns, dB (decimation > 1)
    QVector<float> m_columnMeasurementDb;  // their noise-floor row, likewise
    SpectrumAvenger m_avenger;
};

}  // namespace NereusSDR
