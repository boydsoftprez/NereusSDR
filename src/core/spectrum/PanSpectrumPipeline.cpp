// =================================================================
// src/core/spectrum/PanSpectrumPipeline.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See PanSpectrumPipeline.h. The body of
// process() is transcribed from SpectrumWidget::updateSpectrumLinear as of
// 3686a157d, in the same order and with the same expressions; the only
// substitutions are widget members for the input's fields
// (m_spectrumDetector -> input.spectrum.detector, displayWidth ->
// input.geometry.pixels, m_fullLinearBins -> input.binsLinear, and so on).
// Comments and citations travel with their lines.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-12 - Round the replan fade contributions separately.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-26 - Spectrum reduction moved off the screen thread
//                (screen-thread plan Task 15). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-11-27 - processQueued: frames that waited together reduce in one
//                job. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                Code.
//   2026-12-05 - Issue #813: the spectrum plane joins its decimated columns
//                with lines (ReducerConfig::joinColumns), the waterfall plane
//                keeps blocks, as Thetis draws them (display.cs:5241-5242,
//                5376-5377, 7582-7590 [v2.10.3.14]). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/spectrum/PanSpectrumPipeline.h"

#include "core/spectrum/SpectrumDetector.h"

#include <QtGlobal>

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace NereusSDR {

WaterfallRowMiddle waterfallRowMiddle(const float* rowDb, int count)
{
    // The selection WaterfallImpulseBlanker::judge runs (medianInPlace),
    // stopped at the two values it reads.
    WaterfallRowMiddle middle;
    middle.valid = true;
    std::vector<float> finite;
    finite.reserve(static_cast<std::size_t>(std::max(count, 0)));
    for (int i = 0; i < count; ++i) {
        if (std::isfinite(rowDb[i])) {
            finite.push_back(rowDb[i]);
        }
    }
    middle.finiteCount = static_cast<int>(finite.size());
    if (finite.empty()) {
        return middle;
    }
    const std::size_t n = finite.size();
    float* const first = finite.data();
    float* const mid = first + n / 2;
    std::nth_element(first, mid, first + n);
    middle.upper = *mid;
    middle.lower = (n % 2 == 1) ? middle.upper : *std::max_element(first, mid);
    return middle;
}

PanReducedFrame PanSpectrumPipeline::process(PanReductionInput input)
{
    PanReducedFrame out;
    out.renderedPixels = std::move(input.renderedPixels);
    out.wfRenderedPixels = std::move(input.wfRenderedPixels);

    // State the screen thread changed since the last frame. An averaging
    // reset: a new mode must not inherit the old one's running state
    // (WDSP analyzer.c:1854 [v2.10.3.13] SetDisplayAverageMode re-init).
    if (input.clearSpectrumAveraging) {
        m_spectrumReducer.clearAveraging();
        m_extendedSpectrumAvenger.clear();
    }
    if (input.clearWaterfallAveraging) {
        m_waterfallReducer.clearAveraging();
        m_extendedWaterfallAvenger.clear();
    }
    // FFT size change detection.  When the FFTEngine replans (e.g. via
    // auto-zoom on bandwidth change), the per-pixel resolution shifts:
    // each output pixel now represents a different number of input bins.
    // The avenger's running per-pixel state becomes stale -- old smoothed
    // values reflect the OLD resolution and cross-blend with NEW values
    // for ~10 frames, manifesting as a "ghost smear" in the waterfall
    // and a visible step in the spectrum trace.  Clearing both avengers
    // here trades a brief 1-2 frame flicker of un-smoothed data for the
    // cleaner cross-resolution transition.
    if (input.replan) {
        // Capture the last good trace BEFORE clearing the avenger.  The
        // first kReplanFadeFrames frames at the new resolution will blend
        // against this snapshot so the new trace dissolves in instead of
        // snapping into place.  No fade if m_renderedPixels was empty
        // (cold start — no prior frame to blend against).
        if (!out.renderedPixels.isEmpty()) {
            m_postReplanFrozenDb = out.renderedPixels;
            m_postReplanFrameCount = 0;
        } else {
            m_postReplanFrozenDb.clear();
        }
        m_spectrumReducer.clearAveraging();
        m_waterfallReducer.clearAveraging();
        m_extendedSpectrumAvenger.clear();
        m_extendedWaterfallAvenger.clear();
    }

    const QVector<float>& binsLinear = input.binsLinear;
    const double windowEnb = input.windowEnb;
    const double dbmOffset = input.dbmOffset;
    const int displayWidth = input.geometry.pixels;
    const int firstBin = input.firstBin;
    const int sliceCount = input.sliceCount;
    const int islandFirstPx = input.islandFirstPx;
    const int islandLastPx = input.islandLastPx;
    const int islandWidth = islandLastPx - islandFirstPx + 1;
    const bool islandVisible = input.islandVisible;

    const double pixPerBin = islandVisible
        ? static_cast<double>(islandWidth) / sliceCount
        : 1.0;
    const double binPerPix = (pixPerBin > 0.0) ? 1.0 / pixPerBin : 1.0;
    const double invEnb    = 1.0 / qMax(windowEnb, 1e-9);
    // dbmOffset folded into the avenger's power-domain scale so that
    // 10·log10(linear · scale) == 10·log10(linear) + dbmOffset, matching
    // FFTEngine.cpp:348 [v2.10.3.13] (binsDbm = 10·log10 + offset).
    const double dbmScale  = std::pow(10.0, dbmOffset / 10.0);
    const QVector<double> noCorrection;

    // 3DSS wide channel feed: m_fullLinearBins (this whole FFT frame,
    // unsliced) converted to dBm at full bin resolution, so
    // buildDssWideRow() can window bins outside visibleBinRange() using
    // the SAME calibration as the exact channel above (same dbmScale).
    // Deliberately skips detector reduction and avenger averaging -- both
    // are display-pixel/view-width concerns, and DssRenderer applies its
    // own independent temporal smoothing to whatever it receives (see
    // smoothDssRow() in DssRenderer.cpp), so a second averaging pass here
    // would just blur what that smoothing already handles. The conversion
    // itself mirrors SpectrumAvenger::apply()'s avMode==0 "no averaging"
    // case -- WDSP avenger() analyzer.c:464-554 [v2.10.3.13], case 0 at
    // analyzer.c:495-501: dbm = 10*log10(scale * linear) -- with the same
    // 1.0e-60 log floor SpectrumAvenger.cpp:65 uses. Gated on Mode3D:
    // nothing reads m_lastFullBinsDbm in 2D (pushDssRow() never runs).
    if (input.fullBinsDbm) {
        out.fullBinsDbmValid = true;
        out.fullBinsDbm.resize(binsLinear.size());
        for (int i = 0; i < binsLinear.size(); ++i) {
            out.fullBinsDbm[i] = static_cast<float>(
                10.0 * std::log10(dbmScale * binsLinear[i] + 1.0e-60));
        }
    }

    // Copies the wing pixels the screen thread computed into a plane's
    // composition buffer (fillWidebandWings writes every pixel outside the
    // island and none inside it).
    const auto placeWings = [islandFirstPx, islandLastPx](QVector<float>& linearPixels,
                                                         const QVector<float>& wings) {
        if (wings.size() != linearPixels.size()) { return; }
        for (int x = 0; x < linearPixels.size(); ++x) {
            if (x >= islandFirstPx && x <= islandLastPx) { continue; }
            linearPixels[x] = wings[x];
        }
    };

    ReducerConfig cfg = input.geometry;

    // --- Spectrum plane: detector -> avenger -> m_renderedPixels (dBm) ---
    cfg.detector      = input.spectrum.detector;
    cfg.averageMode   = input.spectrum.averageMode;
    cfg.averageAlpha  = input.spectrum.averageAlpha;
    cfg.averageFrames = input.spectrum.averageFrames;
    // Issue #813: at a display decimation above 1 the trace is the line
    // through one point per column, as Thetis draws it (display.cs
    // :5241-5242, 5376-5377 [v2.10.3.14]).
    cfg.joinColumns   = true;
    m_spectrumReducer.setConfig(cfg);
    if (!input.extendedMode) {
        // Keep the extracted reducer as the normal display path and as the
        // implementation shared with nereusd.
        m_spectrumReducer.reduce(binsLinear, windowEnb, dbmOffset,
                                 out.renderedPixels, &out.noiseFloorMeasurement);
    } else {
        // Extended mode composes the DDC island and the wideband wings in
        // linear power before the common avenger runs.
        if (m_extendedSpectrumLinearPixels.size() != displayWidth) {
            m_extendedSpectrumLinearPixels.resize(displayWidth);
        }
        if (m_extendedSpectrumAvenger.numPixels() != displayWidth) {
            m_extendedSpectrumAvenger.resize(displayWidth);
        }
        if (islandVisible) {
            NereusSDR::applySpectrumDetector(
                input.spectrum.detector, sliceCount, islandWidth, pixPerBin,
                binPerPix, binsLinear.constData() + firstBin,
                m_extendedSpectrumLinearPixels.data() + islandFirstPx,
                invEnb, 0.0, static_cast<double>(sliceCount), 0.0);
        }
        placeWings(m_extendedSpectrumLinearPixels, input.spectrumWings);
        if (cfg.averageMode == SpectrumAvenger::kTimeWindowMode) {
            m_extendedSpectrumAvenger.setNumAverage(cfg.averageFrames);
        }
        m_extendedSpectrumAvenger.apply(
            m_extendedSpectrumLinearPixels,
            input.spectrum.averageMode,
            input.spectrum.averageAlpha, dbmScale,
            noCorrection, false, 0.0, out.renderedPixels);
        // The row the noise floor measures, as the Core's
        // ExtendedSpectrumReducer writes it: the average with its starting
        // value taken out while it warms up, and no data (NaN) at a wing
        // pixel that had none or whose average still holds a placeholder.
        const QVector<bool>& placeholder = input.spectrumPlaceholder;
        const int pixels = static_cast<int>(placeholder.size());
        if (m_extendedSpectrumFramesWithData.size() != pixels) {
            m_extendedSpectrumFramesWithData.fill(std::numeric_limits<int>::max(), pixels);
        }
        const int averageMode = input.spectrum.averageMode;
        const double averageAlpha = input.spectrum.averageAlpha;
        const int averageFrames = m_extendedSpectrumAvenger.numAverage();
        const auto pixelWarm = [&](int x) {
            return SpectrumAvenger::warmAfterFrames(m_extendedSpectrumFramesWithData[x],
                                                    averageMode, averageAlpha, averageFrames);
        };
        bool anyNoData = false;
        for (int x = 0; x < pixels; ++x) {
            int& frames = m_extendedSpectrumFramesWithData[x];
            if (placeholder[x]) {
                frames = 0;
            } else if (frames < std::numeric_limits<int>::max()) {
                ++frames;
            }
            anyNoData = anyNoData || !pixelWarm(x);
        }
        out.noiseFloorMeasurement.clear();
        if (m_extendedSpectrumAvenger.warmingUp()) {
            m_extendedSpectrumAvenger.unseededDb(dbmScale, out.noiseFloorMeasurement);
        }
        if (anyNoData && pixels == out.renderedPixels.size()) {
            if (out.noiseFloorMeasurement.size() != pixels) {
                out.noiseFloorMeasurement = out.renderedPixels;
            }
            for (int x = 0; x < pixels; ++x) {
                if (!pixelWarm(x)) {
                    out.noiseFloorMeasurement[x] = std::numeric_limits<float>::quiet_NaN();
                }
            }
        }
    }

    // FFT-replan crossfade (Option A from the 2026-05-08 design).  For the
    // first kReplanFadeFrames after a resolution change, blend the
    // avenger's output with the frozen pre-replan trace using a linear
    // ramp so the new trace dissolves in instead of snapping.  The
    // avenger's own history rebuilds during these same frames; by the
    // time the fade finishes the smoothed values are real.
    if (!m_postReplanFrozenDb.isEmpty()
        && m_postReplanFrozenDb.size() == out.renderedPixels.size()
        && m_postReplanFrameCount < kReplanFadeFrames) {
        const float t = static_cast<float>(m_postReplanFrameCount + 1)
                      / static_cast<float>(kReplanFadeFrames);
        const float oneMinusT = 1.0f - t;
        for (int i = 0; i < out.renderedPixels.size(); ++i) {
            // Round both contributions before adding, as in the recorded trace.
            const float incoming = t * out.renderedPixels[i];
            const float frozen = oneMinusT * m_postReplanFrozenDb[i];
            out.renderedPixels[i] = incoming + frozen;
        }
        ++m_postReplanFrameCount;
        if (m_postReplanFrameCount >= kReplanFadeFrames) {
            m_postReplanFrozenDb.clear();  // free the buffer once done
        }
    }

    // Visual notch, spectrum plane (SpectrumWidget::updateSpectrumLinear has
    // the Thetis citations for where the dent goes and what reads the
    // undented copy).
    if (input.notchDent) {
        out.undentedPixels = out.renderedPixels;
        input.notchDent(out.renderedPixels);
    }

    // --- Waterfall plane: own detector + avenger -> m_wfRenderedPixels ---
    // Thetis runs separate analyzer planes for spectrum and waterfall (see
    // ANALYZER_INFO[] in analyzer.c).  DetType + AvMode are independent,
    // which is why this is a second reducer and not a second call on the
    // first: each carries its own avenger accumulators.
    cfg.detector      = input.waterfall.detector;
    cfg.averageMode   = input.waterfall.averageMode;
    cfg.averageAlpha  = input.waterfall.averageAlpha;
    cfg.averageFrames = input.waterfall.averageFrames;
    // Issue #813: the waterfall keeps N-wide blocks, as Thetis fills its
    // row (display.cs:7582-7590 [v2.10.3.14]).
    cfg.joinColumns   = false;
    m_waterfallReducer.setConfig(cfg);
    if (!input.extendedMode) {
        m_waterfallReducer.reduce(binsLinear, windowEnb, dbmOffset,
                                  out.wfRenderedPixels);
    } else {
        if (m_extendedWaterfallLinearPixels.size() != displayWidth) {
            m_extendedWaterfallLinearPixels.resize(displayWidth);
        }
        if (m_extendedWaterfallAvenger.numPixels() != displayWidth) {
            m_extendedWaterfallAvenger.resize(displayWidth);
        }
        if (islandVisible) {
            NereusSDR::applySpectrumDetector(
                input.waterfall.detector, sliceCount, islandWidth, pixPerBin,
                binPerPix, binsLinear.constData() + firstBin,
                m_extendedWaterfallLinearPixels.data() + islandFirstPx,
                invEnb, 0.0, static_cast<double>(sliceCount), 0.0);
        }
        placeWings(m_extendedWaterfallLinearPixels, input.waterfallWings);
        if (cfg.averageMode == SpectrumAvenger::kTimeWindowMode) {
            m_extendedWaterfallAvenger.setNumAverage(cfg.averageFrames);
        }
        m_extendedWaterfallAvenger.apply(
            m_extendedWaterfallLinearPixels,
            input.waterfall.averageMode,
            input.waterfall.averageAlpha, dbmScale,
            noCorrection, false, 0.0, out.wfRenderedPixels);
    }

    // Visual notch, waterfall plane (SpectrumWidget::updateSpectrumLinear
    // has the citations).
    if (input.notchDent) {
        input.notchDent(out.wfRenderedPixels);
    }

    // The waterfall row's median for the impulse blanker, taken here rather
    // than on the screen thread when the row is drawn.
    out.wfRowMiddle = waterfallRowMiddle(out.wfRenderedPixels.constData(),
                                         static_cast<int>(out.wfRenderedPixels.size()));
    return out;
}

std::vector<PanReducedFrame> PanSpectrumPipeline::processQueued(std::vector<PanReductionInput> inputs)
{
    std::vector<PanReducedFrame> frames;
    frames.reserve(inputs.size());
    for (std::size_t i = 0; i < inputs.size(); ++i) {
        PanReductionInput& input = inputs[i];
        if (i > 0) {
            // What the screen thread drew from the frame before this one,
            // and would have handed this one (SpectrumWidget::attachDrawnRows).
            input.renderedPixels = m_lastRenderedPixels;
            input.wfRenderedPixels = m_lastWfRenderedPixels;
        }
        frames.push_back(process(std::move(input)));
        m_lastRenderedPixels = frames.back().renderedPixels;
        m_lastWfRenderedPixels = frames.back().wfRenderedPixels;
    }
    // Shared with the frames handed back; released so the screen thread's
    // copies do not detach later.
    m_lastRenderedPixels = {};
    m_lastWfRenderedPixels = {};
    return frames;
}

}  // namespace NereusSDR
