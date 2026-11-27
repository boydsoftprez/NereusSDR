#pragma once
// =================================================================
// src/core/spectrum/PanSpectrumPipeline.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. The reduction a local pan runs on
// every FFT frame, lifted out of SpectrumWidget::updateSpectrumLinear so it
// can run off the screen thread (screen-thread plan Task 15, D7). The
// arithmetic is SpectrumWidget's, moved line for line; the upstream
// citations that travelled with it stay on their lines in
// PanSpectrumPipeline.cpp. The WDSP detector and avenger ports it calls
// live in SpectrumDetector.h / SpectrumAvenger.h, and the normal plane is
// SpectrumReducer (R1 Task 5).
//
// What the pipeline holds is what the widget used to hold between frames
// for the reduction alone: the two planes' averagers, the extended view's
// composition buffers and averagers, and the FFT-replan fade. Everything a
// frame needs from the widget arrives by value in PanReductionInput, taken
// on the screen thread when the frame arrives, so the pipeline never reads
// the widget and needs no lock.
//
// One pipeline serves one pan. Frames are processed strictly in arrival
// order, one at a time; SpectrumWidget keeps that order.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-26 - Spectrum reduction moved off the screen thread
//                (screen-thread plan Task 15). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/spectrum/SpectrumAvenger.h"
#include "core/spectrum/SpectrumDetectorMode.h"
#include "core/spectrum/SpectrumReducer.h"

#include <QVector>

#include <functional>
#include <vector>

namespace NereusSDR {

/// One display plane's reduction settings (WDSP keeps one ANALYZER_INFO
/// plane per display, each with its own detector and averaging).
struct PanReductionPlane {
    SpectrumDetectorMode detector{SpectrumDetectorMode::Peak};
    /// WDSP av_mode wire code, as ReducerConfig::averageMode.
    int averageMode{0};
    double averageAlpha{0.12};
    int averageFrames{SpectrumAvenger::kMinWindowFrames};
};

/// The two middle values of a waterfall row's finite bins, so the impulse
/// blanker can take the row's median without selecting it again on the
/// screen thread (WaterfallImpulseBlanker::judge's own selection, moved).
/// With an odd count the median is `upper`; with an even one it is
/// 0.5f * (lower + upper), as the blanker computes it.
struct WaterfallRowMiddle {
    bool valid{false};
    int finiteCount{0};
    float lower{0.0f};
    float upper{0.0f};
};

/// The middle values of `count` dB bins, ignoring bins that are not finite.
WaterfallRowMiddle waterfallRowMiddle(const float* rowDb, int count);

/// Everything one frame's reduction reads, by value.
struct PanReductionInput {
    // The frame, as FFTEngine::fftReadyLinear hands it over.
    QVector<float> binsLinear;
    double windowEnb{1.0};
    double dbmOffset{0.0};

    // Pixel count and crop window (ReducerConfig's first five fields; the
    // plane fields below override its detector and averaging).
    ReducerConfig geometry;
    PanReductionPlane spectrum;
    PanReductionPlane waterfall;

    // Pipeline state the screen thread changed before this frame: an
    // averaging reset (a new mode, clearAvengers) and an FFT replan.
    bool clearSpectrumAveraging{false};
    bool clearWaterfallAveraging{false};
    bool replan{false};

    // Extended view (SpectrumWidget::m_extendedMode): the DDC island's bins
    // and pixels, already clipped, and the wideband wings the screen thread
    // computed for this frame (SpectrumWidget::fillWidebandWings). A wing
    // vector is either empty (no wing written) or `geometry.pixels` long;
    // only its pixels outside the island are read.
    bool extendedMode{false};
    bool islandVisible{false};
    int firstBin{0};
    int sliceCount{0};
    int islandFirstPx{0};
    int islandLastPx{-1};
    QVector<float> spectrumWings;
    QVector<float> waterfallWings;
    QVector<bool> spectrumPlaceholder;

    // The visual notch dent (SpectrumWidget::applyVisualNotchDent with the
    // markers and window of this frame), empty when nothing dents.
    std::function<void(QVector<float>&)> notchDent;

    // 3DSS: also convert the whole frame to dBm at bin resolution.
    bool fullBinsDbm{false};

    // The widget's drawn rows when the frame leaves the queue: a frame that
    // reduces to nothing leaves them as they were, and a replan fades from
    // the drawn trace.
    QVector<float> renderedPixels;
    QVector<float> wfRenderedPixels;
};

/// One frame's reduced rows.
struct PanReducedFrame {
    QVector<float> renderedPixels;        // the trace, dBm, dented
    QVector<float> undentedPixels;        // the trace before the dent, or empty
    QVector<float> wfRenderedPixels;      // the waterfall row, dBm, dented
    QVector<float> noiseFloorMeasurement; // see SpectrumReducer::reduce
    bool fullBinsDbmValid{false};
    QVector<float> fullBinsDbm;
    WaterfallRowMiddle wfRowMiddle;       // of wfRenderedPixels
};

class PanSpectrumPipeline {
public:
    // FFT-replan crossfade: the frames of the new resolution that fade from
    // the frozen trace (SpectrumWidget::kReplanFadeFrames, moved).
    static constexpr int kReplanFadeFrames = 8;

    /// Reduces one frame. Not thread-safe: one caller at a time, frames in
    /// arrival order.
    PanReducedFrame process(PanReductionInput input);

    /// Reduces frames that waited together, in order, as process() one
    /// after another. The first starts from the drawn rows its input
    /// carries; each later one from the rows the frame before it reduced,
    /// which the pipeline keeps between them: the rows the screen thread
    /// would have drawn and handed it.
    std::vector<PanReducedFrame> processQueued(std::vector<PanReductionInput> inputs);

private:
    SpectrumReducer m_spectrumReducer;
    SpectrumReducer m_waterfallReducer;

    // Extended mode needs one composition buffer and avenger per plane so
    // the DDC island and wideband wings can be combined in linear power.
    QVector<float> m_extendedSpectrumLinearPixels;
    QVector<float> m_extendedWaterfallLinearPixels;
    SpectrumAvenger m_extendedSpectrumAvenger;
    SpectrumAvenger m_extendedWaterfallAvenger;
    // Per pixel the frames with data since it last held none.
    QVector<int> m_extendedSpectrumFramesWithData;

    QVector<float> m_postReplanFrozenDb;
    int m_postReplanFrameCount{0};

    // The rows the last frame of processQueued reduced, for the next.
    QVector<float> m_lastRenderedPixels;
    QVector<float> m_lastWfRenderedPixels;
};

}  // namespace NereusSDR
