// =================================================================
// src/core/spectrum/SpectrumReducer.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See SpectrumReducer.h for why this
// is a refactor rather than a relocation.
//
// The arithmetic below is transcribed from SpectrumWidget, and the
// transcription is deliberately literal: same floor/ceil convention, same
// clamp order, same guards, same detector and avenger argument lists in the
// same order. The only substitutions are
//
//   m_centerHz     -> m_cfg.centreHz          m_ddcCenterHz  -> m_cfg.streamCentreHz
//   m_bandwidthHz  -> m_cfg.spanHz            m_sampleRateHz -> m_cfg.sampleRateHz
//   displayWidth   -> m_cfg.pixels
//
// where displayWidth was qMax(width() - effectiveStripW(), 800).
//
// Upstream citations travelling with the transcribed code are preserved
// verbatim from the widget per the inline-comment-preservation rule.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-08-02  J.J. Boyd / KG4VCF  Remote daemon R1, extraction 3 of 9.
//                                    AI-assisted transformation via
//                                    Anthropic Claude Code.
//   2026-10-23  J.J. Boyd / KG4VCF  reduce() can also write the row the
//                                    noise floor measures while the average
//                                    warms up. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-12-05  J.J. Boyd / KG4VCF  Issue #813: display decimation as
//                                    pixel decimation (ReducerConfig::
//                                    decimation), after Thetis display.cs
//                                    [v2.10.3.14]. AI-assisted via
//                                    Anthropic Claude Code.
//   2026-12-05  J.J. Boyd / KG4VCF  Issue #813: joinColumns lays the trace
//                                    plane's columns as one point each
//                                    joined by lines, after Thetis
//                                    display.cs:5241-5242, 5376-5377
//                                    [v2.10.3.14]. AI-assisted via
//                                    Anthropic Claude Code.
// =================================================================

#include "core/spectrum/SpectrumReducer.h"

#include "core/spectrum/SpectrumDetector.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

namespace {

// Issue #813: lays `columns` decimated values over `width` output pixels.
// Pixel x takes column x * columns / width, so each column covers the
// pixels under its own frequency range: N wide when width is a multiple of
// N, N or N - 1 otherwise. Behavior from Thetis display.cs [v2.10.3.14]:
// the trace puts value i at x = i * N and draws its fill line N pixels
// wide (5241-5247, 5323), and the waterfall copies each value into the
// N - 1 pixels after it so the row has no gaps (7582-7590).
// Thetis asks for W / N values, so its last W % N pixels go undrawn and
// its columns sit up to N pixels left of their frequency at the right
// edge; NereusSDR asks for ceil(W / N) and spreads them exactly instead.
void expandColumns(const QVector<float>& columnValues, int width, QVector<float>& out)
{
    const qint64 columns = columnValues.size();
    if (out.size() != width) {
        out.resize(width);
    }
    if (columns <= 0) { return; }
    for (int x = 0; x < width; ++x) {
        out[x] = columnValues[static_cast<int>((static_cast<qint64>(x) * columns) / width)];
    }
}

// Issue #813: lays `columns` decimated values over `width` output pixels as
// one point per column joined by straight lines (ReducerConfig::joinColumns).
// From Thetis display.cs:5241-5242 [v2.10.3.14]:
//     point.X = i * local_Decimation;
// and display.cs:5376-5377 [v2.10.3.14], each point joined to the one before:
//     _d2dRenderTarget.DrawLine(previousPoint, point, lineBrush, line_width);
//     previousPoint = point;
// NereusSDR puts each point at its column's middle pixel
// (SpectrumReducer::columnPointPixel) rather than at i * N, so the columns
// spread over the whole width on their true frequencies; the pixels before
// the first point and after the last hold those points' values. Each point
// pixel holds its column's value exactly, so a peak reads what the blocks
// would have shown. Interpolation is in dB, the scale the trace is drawn in.
void joinColumns(const QVector<float>& columnValues, int width, QVector<float>& out)
{
    const int columns = static_cast<int>(columnValues.size());
    if (out.size() != width) {
        out.resize(width);
    }
    if (columns <= 0 || width <= 0) { return; }
    int previousX = SpectrumReducer::columnPointPixel(0, columns, width);
    float previous = columnValues[0];
    for (int x = 0; x <= previousX; ++x) {
        out[x] = previous;
    }
    for (int c = 1; c < columns; ++c) {
        const int pointX = SpectrumReducer::columnPointPixel(c, columns, width);
        const float value = columnValues[c];
        const float span = static_cast<float>(pointX - previousX);
        for (int x = previousX + 1; x < pointX; ++x) {
            const float t = static_cast<float>(x - previousX) / span;
            out[x] = previous + (value - previous) * t;
        }
        out[pointX] = value;
        previousX = pointX;
        previous = value;
    }
    for (int x = previousX + 1; x < width; ++x) {
        out[x] = previous;
    }
}

// The trace plane joins its columns; the waterfall lays them as blocks.
void layColumns(const ReducerConfig& cfg, const QVector<float>& columnValues, int width,
                QVector<float>& out)
{
    if (cfg.joinColumns) {
        joinColumns(columnValues, width, out);
    } else {
        expandColumns(columnValues, width, out);
    }
}

}  // namespace

int SpectrumReducer::columnPointPixel(int column, int columns, int width)
{
    // The first pixel x with x * columns / width == c is ceil(c * width / columns).
    const qint64 w = width;
    const qint64 n = columns;
    const qint64 first = (static_cast<qint64>(column) * w + n - 1) / n;
    const qint64 next = (static_cast<qint64>(column + 1) * w + n - 1) / n;
    return static_cast<int>(first + (next - first - 1) / 2);
}

// Transcribed from SpectrumWidget::visibleBinRange (SpectrumWidget.cpp:4061-4084).
std::pair<int, int> SpectrumReducer::visibleBinRange(int binCount,
                                                     const ReducerConfig& cfg)
{
    if (binCount <= 0 || !std::isfinite(cfg.sampleRateHz) || cfg.sampleRateHz <= 0.0
        || !std::isfinite(cfg.streamCentreHz) || !std::isfinite(cfg.centreHz)
        || !std::isfinite(cfg.spanHz)) {
        return {0, -1};  // empty range, callers compute count = 0
    }

    double binWidth = cfg.sampleRateHz / binCount;
    double fftLowHz = cfg.streamCentreHz - cfg.sampleRateHz / 2.0;

    double displayLowHz  = cfg.centreHz - cfg.spanHz / 2.0;
    double displayHighHz = cfg.centreHz + cfg.spanHz / 2.0;

    if (!std::isfinite(fftLowHz) || !std::isfinite(displayLowHz)
        || !std::isfinite(displayHighHz) || binWidth <= 0.0) {
        return {0, -1};
    }
    // Remote requests can be finite but far outside the source. Clamp in
    // floating point before narrowing: an out-of-range double-to-int cast
    // is undefined even when an integer clamp follows it.
    const double lastIndex = binCount - 1;
    int firstBin = static_cast<int>(std::clamp(
        std::floor((displayLowHz - fftLowHz) / binWidth), 0.0, lastIndex));
    int lastBin = static_cast<int>(std::clamp(
        std::ceil((displayHighHz - fftLowHz) / binWidth), 0.0, lastIndex));

    if (firstBin > lastBin) {
        firstBin = lastBin;
    }

    return {firstBin, lastBin};
}

// Transcribed from the reduction section of
// SpectrumWidget::updateSpectrumLinear (SpectrumWidget.cpp:2679-2734).
void SpectrumReducer::reduce(const QVector<float>& binsLinear,
                             double windowEnb,
                             double dbmOffset,
                             QVector<float>& pixelsOut,
                             QVector<float>* measurementOut)
{
    if (measurementOut) { measurementOut->clear(); }
    // updateSpectrumLinear's first line: no bins, no update. The previously
    // rendered frame stays on screen.
    if (binsLinear.isEmpty()) { return; }

    // Display pixel count. In the widget this was
    //   const int displayWidth = qMax(width() - effectiveStripW(), 800);
    // with the comment: per Thetis Display.cs:4970 DrawPanadapterDX2D(int W,
    // ...) signature and :4993 nDecimatedWidth = W / m_nDecimation
    // [v2.10.3.13]. Thetis S16 display-side decimation (an additional W / N
    // reduction) is a Phase 2 follow-up; for now we use the full panel width.
    // [Issue #813: that follow-up is done below. The detector and avenger
    // run on `columns` = ceil(W / N) values and layColumns lays them
    // over the W output pixels: blocks, or joined points for the trace.]
    const int displayWidth = m_cfg.pixels;

    // New input domain: pixels is caller-supplied now, so it can be
    // non-positive in a way widget geometry never allowed (that expression
    // floored at 800). Bail before any resize() sees a negative length.
    if (displayWidth <= 0) { return; }

    const double fftWindowEnb = qMax(windowEnb, 1e-9);

    // Visible bin slice -- CTUN zoom support.  visibleBinRange() maps the
    // current centre +/- span/2 window against the stream centre + sample
    // rate.  When zoomed out, slice == full FFT.
    auto [firstBin, lastBin] = visibleBinRange(binsLinear.size(), m_cfg);
    const int sliceCount = lastBin - firstBin + 1;
    if (sliceCount <= 0) { return; }

    // Issue #813: display decimation is pixel decimation. From Thetis
    // display.cs:4993 [v2.10.3.14] nDecimatedWidth = W / m_nDecimation,
    // rounded up here so the last pixels are drawn too.
    const int decimation = std::max(1, m_cfg.decimation);
    const int columns = (decimation == 1)
        ? displayWidth
        : static_cast<int>((static_cast<qint64>(displayWidth) + decimation - 1) / decimation);

    const double pixPerBin = static_cast<double>(columns) / sliceCount;
    const double binPerPix = (pixPerBin > 0.0) ? 1.0 / pixPerBin : 1.0;
    const double invEnb    = 1.0 / fftWindowEnb;
    // dbmOffset folded into the avenger's power-domain scale so that
    // 10·log10(linear · scale) == 10·log10(linear) + dbmOffset, matching
    // FFTEngine.cpp:348 [v2.10.3.13] (binsDbm = 10·log10 + offset).
    const double dbmScale  = std::pow(10.0, dbmOffset / 10.0);

    const QVector<double> noCorrection;  // per-pixel sub-band gain compensation

    // --- detector -> avenger -> output (dBm) ---
    if (m_linearPixels.size() != columns) {
        m_linearPixels.resize(columns);
    }
    if (m_avenger.numPixels() != columns) {
        m_avenger.resize(columns);
    }
    applySpectrumDetector(m_cfg.detector,
                          sliceCount,
                          columns,
                          pixPerBin,
                          binPerPix,
                          binsLinear.constData() + firstBin,
                          m_linearPixels.data(),
                          invEnb,
                          0.0,
                          static_cast<double>(sliceCount),
                          0.0);
    if (m_cfg.averageMode == SpectrumAvenger::kTimeWindowMode) {
        m_avenger.setNumAverage(m_cfg.averageFrames);
    }
    // At decimation 1 the avenger writes straight through the caller's
    // buffer, as before (see reduce()'s note on the hot path).
    QVector<float>& averagedOut = (columns == displayWidth) ? pixelsOut : m_columnDb;
    m_avenger.apply(m_linearPixels,
                    m_cfg.averageMode,
                    m_cfg.averageAlpha,
                    dbmScale,
                    noCorrection,
                    false,
                    0.0,
                    averagedOut);
    if (columns != displayWidth) {
        layColumns(m_cfg, m_columnDb, displayWidth, pixelsOut);
    }
    if (measurementOut && m_avenger.warmingUp()) {
        if (columns == displayWidth) {
            m_avenger.unseededDb(dbmScale, *measurementOut);
        } else {
            // Empty means "measure pixelsOut", as at decimation 1.
            m_avenger.unseededDb(dbmScale, m_columnMeasurementDb);
            if (!m_columnMeasurementDb.isEmpty()) {
                layColumns(m_cfg, m_columnMeasurementDb, displayWidth, *measurementOut);
            }
        }
    }
}

}  // namespace NereusSDR
