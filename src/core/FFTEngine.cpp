// =================================================================
// src/core/FFTEngine.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/display.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - connectLinearFrames, connectDbmFrames, connectAutoAgcFrames:
//                frames for a reader on another thread, at most about 2 s of
//                them waiting. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-12-14 - Reduce display FFT work and pace overlapping display frames.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12 - #864. Keep AUTO and leveler measurements on the raw
//                primary during diversity. J.J. Boyd (KG4VCF), AI-assisted
//                via OpenAI Codex.
//   2026-11-02 — #720: AUTO acquisition epochs hold pre-TX estimates and
//                 reject stale/mixed TX frames without changing display DSP.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-09-23: setTransformsFollowFrameRate, NereusSDR-original: while
//               nereusd's Core is busy a transform advances a whole frame
//               period, so a lower frame rate saves FFT work (R-R3-08,
//               R-R3-40). J.J. Boyd (KG4VCF), with AI-assisted
//               implementation via Anthropic Claude Code.
//   2026-09-26: the constructor makes FFTW's single-precision planner
//               thread-safe before replanFft() can plan: every pan's
//               engine replans on its own spectrum thread (R-R3-39).
//               NereusSDR-original. J.J. Boyd (KG4VCF), with AI-assisted
//               implementation via Anthropic Claude Code.
//   2026-09-27: the decimation cite corrected: Thetis's range is 1 to 16;
//               1 to 32 is NereusSDR's own (R-IOS-06). J.J. Boyd (KG4VCF),
//               with AI-assisted implementation via Anthropic Claude Code.
//               (Corrected 2026-12-05, issue #813: Thetis's control is
//               pixel decimation, not I/Q sample decimation; the range is
//               now 1 to 16 here too.)
//   2026-10-11: Follow-up wave F6, NereusSDR-original: each frame carries
//               the generation of the input purge it was computed after.
//               J.J. Boyd (KG4VCF), with AI-assisted implementation via
//               Anthropic Claude Code.
//   2026-10-21: NereusSDR-original: feedIQ counts the I/Q pairs it takes
//               (frameInputPosition, for the Core's sample-time stamps), and
//               a skip under the 5 ms minimum gap is counted and logged
//               instead of silent. J.J. Boyd (KG4VCF), with AI-assisted
//               implementation via Anthropic Claude Code.
//   2026-10-22: feedIQ takes a pending window reset first, ported from
//               Longpath src/core/FFTEngine.cpp:241-249 [@383f058]
//               (Longpath PR 62, caddf95b): after a lost I/Q packet the
//               next frame is built only from samples after the gap.
//               Longpath's banner on this file is NereusSDR's own header
//               renamed, with no Longpath author entry, so it is not
//               copied; the project-level LICENSE applies. Ported by
//               J.J. Boyd (KG4VCF), with AI-assisted transformation via
//               Claude Code.
//   2026-10-23: NereusSDR-original stall bound on that reset
//               (applyPendingWindowReset, frameIntervalPairs): with no frame
//               for kGapResetStallFrameIntervals frame intervals, the gap is
//               let through and counted in windowResetsSkipped(). JJ's
//               ruling (option a). J.J. Boyd (KG4VCF), with AI-assisted
//               implementation via Claude Code.
//   2026-10-24: Once a gap has been let through, every gap is let through
//               until a whole window of samples passes with no gap
//               (m_lettingGapsThrough, m_pairsSinceGap). JJ's ruling (option
//               i): a lossy link keeps its full frame rate with a slight
//               smear. J.J. Boyd (KG4VCF), with AI-assisted implementation
//               via Claude Code.
//   2026-10-24: JJ's ruling (option c) replaces that one-window rule
//               (m_lettingGapsThrough is gone): a gap less than
//               kGapLossyLinkWindows windows after the last gap of any kind
//               is let through once a frame has come since the last reset
//               (m_pairsSinceGap, m_refillingAfterReset), so gaps one to
//               four windows apart no longer crawl. J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Claude Code.
//   2026-10-26: The 5 ms minimum frame gap reads a test's clock when one is
//               set (setFrameGapClockForTest). J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Claude Code.
//   2026-12-05: Issue #813: Display Decimation no longer drops I/Q pairs
//               before the FFT. In Thetis it is pixel decimation
//               (display.cs:1139-1141 [v2.10.3.14]); the column step lives
//               in SpectrumReducer now. feedIQ feeds every pair. J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Claude Code.
// =================================================================

//=================================================================
// display.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley (W5WC)
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Waterfall AGC Modifications Copyright (C) 2013 Phil Harman (VK6APH)
// Transitions to directX and continual modifications Copyright (C) 2020-2025 Richard Samphire (MW0LGE)
//=================================================================
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

// Modification history (NereusSDR):
// 2026-09-27: Use the approved shared decimation bounds.
// J.J. Boyd (KG4VCF), AI-assisted implementation via OpenAI Codex.

#include "core/ControlRanges.h"
#include "EventBacklog.h"
#include "FFTEngine.h"
#include "FftwPlanner.h"
#include "LogCategories.h"
#include "MemoryLock.h"
#include "PerfMonitor.h"

#include <QElapsedTimer>
#include <QMetaMethod>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace NereusSDR {

FFTEngine::FFTEngine(int receiverId, QObject* parent)
    : QObject(parent)
    , m_receiverId(receiverId)
{
    // R-R3-39: replanFft() plans with single-precision FFTW on this
    // engine's spectrum thread while other engines, and WDSP in double
    // precision, plan on theirs. FFTW's thread-safe switch is per
    // precision library, so the float planner is made thread-safe here,
    // before any plan, whether or not a WdspEngine exists.
    makeFftwPlannersThreadSafe();
}

FFTEngine::~FFTEngine()
{
#ifdef HAVE_FFTW3
    if (m_plan) {
        fftwf_destroy_plan(m_plan);
    }
    // Unlock BEFORE free so the kernel doesn't carry a stale lock
    // past the lifetime of the page (paired with the lockMemory calls
    // in replanFft).
    const std::size_t fftBytes =
        sizeof(fftwf_complex) * m_currentFftSize;
    if (m_iqRaw) {
        unlockMemory(m_iqRaw, fftBytes);
        fftwf_free(m_iqRaw);
    }
    if (m_fftIn) {
        unlockMemory(m_fftIn, fftBytes);
        fftwf_free(m_fftIn);
    }
    if (m_fftOut) {
        unlockMemory(m_fftOut, fftBytes);
        fftwf_free(m_fftOut);
    }
#endif
}

void FFTEngine::setFftSize(int size)
{
    if (size < 1024 || size > kMaxFftSize) {
        return;
    }
    if ((size & (size - 1)) != 0) {
        return;
    }
    // Capture the size we'll appear-to-be at after this call.  The actual
    // m_currentFftSize change is deferred to the next feedIQ replan, but
    // m_fftSize.load() already returns the new value to outside callers,
    // so the comparison must use it as the post-state -- old vs new is
    // captured against m_fftSize.load() before the store below.
    const int oldSize = m_fftSize.load();
    if (oldSize != size) {
        m_fftSize.store(size);
    }
    // Defer the actual replan to next feedIQ call -- coalesces rapid
    // slider changes into a single replan.
    m_pendingFftSize.store(size);
    if (oldSize != size) {
        // Mirrors Thetis setup.cs:16162-16165 [v2.10.3.13]:
        //   if (old_fft != ...FFTSize)
        //       SpectrumSettingsChangedHandlers?.Invoke(1);
        emit spectrumSettingsChanged(m_receiverId);
    }
}

void FFTEngine::setWindowFunction(WindowFunction wf)
{
    m_windowFunc.store(static_cast<int>(wf));
    // Trigger window recompute on next FFT frame.  Without this the new
    // window function would be silently ignored until the FFT size also
    // changes (which is the only other path that calls computeWindow).
    m_windowDirty.store(true);
}

// From Thetis specHPSDR.cs:145 [v2.10.3.13] -- Kaiser window shape parameter.
// Range mirrors Thetis's runtime range (any positive double); Thetis's UI
// surfaces a numeric editor rather than a slider for this control.
void FFTEngine::setKaiserPi(double pi)
{
    if (pi <= 0.0) { return; }
    m_kaiserPi.store(pi);
    // Kaiser shape parameter feeds the bessi0 coefficients in computeWindow;
    // changing it requires the same recompute as a window-function change.
    m_windowDirty.store(true);
}

// FFT size display calibration offset.  Mirrors Thetis Display.cs:1393-1396
// [v2.10.3.13] RX1FFTSizeOffset setter (a plain field assignment with no
// side effects).  Consumers (RadioModel auto-AGC) read via
// fftSizeOffsetDb() each time they recompute the cal offset.
void FFTEngine::setFftSizeOffsetDb(double db)
{
    m_fftSizeOffsetDb.store(db);
}

// FFT-size baseline (NereusSDR-original).  Same validity check as
// setFftSize: powers of two in [1024, kMaxFftSize].  Unlike setFftSize,
// this does NOT trigger a replan -- it's pure state for the auto-zoom
// lambda to read.  Set by the DisplaySetupPages slider handler alongside
// setFftSize so they stay in lock-step at the user's intent.
void FFTEngine::setFftSizeBaseline(int size)
{
    if (size < 1024 || size > kMaxFftSize) { return; }
    if ((size & (size - 1)) != 0) { return; }
    const int oldSize = m_fftSizeBaseline.exchange(size);

    // Rulings wave R2: every FFT size change passes through here (a pan's
    // Display pill, Setup, a station setting change, a new stream's engine),
    // so the offset is set here and not by Setup's slider alone.
    //
    // FFTSizeOffset = slider.Value * 2 dB.  Mirrors Thetis
    // setup.cs:16154 [v2.10.3.13]:
    //   Display.RX1FFTSizeOffset = tbDisplayFFTSize.Value * 2;
    // Subtracted from agc_cal_offset in RadioModel auto-AGC (full
    // formula at console.cs:33304).
    setFftSizeOffsetDb(fftSizeOffsetDbForSize(size));

    // Whoever owns a noise-floor tracker fed by this engine restarts its
    // fast attack on this signal (MainWindow). Once per change: a size that
    // is already the baseline says nothing.
    if (oldSize != size) {
        emit fftSizeBaselineChanged(size);
    }
}

void FFTEngine::announceFftSizingChanged()
{
    const int size = m_fftSizeBaseline.load();
    setFftSizeOffsetDb(fftSizeOffsetDbForSize(size));
    emit fftSizeBaselineChanged(size);
}

// The slider position of `size` is log2(size / 4096): position 0 is 4096
// (Thetis setup.cs:16148 [v2.10.3.13], FFTSize = 4096 * 2^slider.Value), and
// the offset is that position times 2 dB (setup.cs:16154 [v2.10.3.13]).
double FFTEngine::fftSizeOffsetDbForSize(int size)
{
    if (size <= 0) { return 0.0; }
    const int position = std::countr_zero(static_cast<unsigned int>(size))
                         - std::countr_zero(static_cast<unsigned int>(kFftSizeOffsetZeroSize));
    return static_cast<double>(position) * kFftSizeOffsetDbPerPosition;
}

// Atomic store; the auto-zoom lambda in MainWindow reads it on each
// bandwidthChangeRequested signal.  Negative or NaN inputs are clamped
// to 0 (disabled).  Atypically large values (>200 Hz/bin) round-trip
// fine but produce sub-baseline FFT sizes which the MainWindow floor
// will overwrite — effectively a no-op.
void FFTEngine::setHzPerBinTarget(double hzPerBin)
{
    if (!(hzPerBin > 0.0)) { hzPerBin = 0.0; }  // catches NaN + negatives
    m_hzPerBinTarget.store(hzPerBin);
}

// Modified Bessel function of the first kind, order 0.  Verbatim port of
// WDSP analyzer.c:33-50 [v2.10.3.13] (Numerical Recipes polynomial
// approximations: low-x branch via 6th-order series in (x/3.75)^2,
// high-x branch via asymptotic expansion).  Used by the Kaiser window
// constructor in computeWindow().
//
// From WDSP analyzer.c:7 -- Copyright (C) 2012 David McQuate, WA8YWQ
// "Kaiser window & Bessel function added".
static double bessi0(double x)
{
    double ax, ans, y;
    if ((ax = std::fabs(x)) < 3.75) {
        y = x / 3.75;
        y = y * y;
        ans = 1.0 + y * (3.5156229 + y * (3.0899424 + y * (1.2067492
            + y * (0.2659732 + y * (0.360768e-1 + y * 0.45813e-2)))));
    } else {
        y = 3.75 / ax;
        ans = (std::exp(ax) / std::sqrt(ax)) * (0.39894228 + y * (0.1328592e-1
            + y * (0.225319e-2 + y * (-0.157565e-2 + y * (0.916281e-2
            + y * (-0.2057706e-1 + y * (0.2635537e-1 + y * (-0.1647633e-1
            + y * 0.392377e-2))))))));
    }
    return ans;
}

void FFTEngine::setSampleRate(double rateHz)
{
    m_sampleRate.store(rateHz);
}

QMetaObject::Connection FFTEngine::connectLinearFrames(QObject* context,
    std::function<void(int, const QVector<float>&, double, double, quint64)> reader)
{
    struct Frame {
        int receiverId{0};
        QVector<float> bins;
        double windowEnb{0.0};
        double dbmOffset{0.0};
        quint64 inputGeneration{0};
    };
    const auto frames = makeFrameBacklog<Frame>(context, kFrameWaitSeconds * kMaxOutputFps,
                                                [reader = std::move(reader)](const Frame& f) {
        reader(f.receiverId, f.bins, f.windowEnb, f.dbmOffset, f.inputGeneration);
    });
    return connect(this, &FFTEngine::fftReadyLinear, context,
                   [this, frames](int receiverId, const QVector<float>& bins, double windowEnb,
                                  double dbmOffset, quint64 inputGeneration) {
        frames->push({receiverId, bins, windowEnb, dbmOffset, inputGeneration},
                     std::size_t(framesHeld()));
    }, Qt::DirectConnection);
}

QMetaObject::Connection FFTEngine::connectDbmFrames(QObject* context,
    std::function<void(int, const QVector<float>&)> reader)
{
    struct Frame {
        int receiverId{0};
        QVector<float> bins;
    };
    const auto frames = makeFrameBacklog<Frame>(context, kFrameWaitSeconds * kMaxOutputFps,
                                                [reader = std::move(reader)](const Frame& f) {
        reader(f.receiverId, f.bins);
    });
    return connect(this, &FFTEngine::fftReady, context,
                   [this, frames](int receiverId, const QVector<float>& bins) {
        frames->push({receiverId, bins}, std::size_t(framesHeld()));
    }, Qt::DirectConnection);
}

QMetaObject::Connection FFTEngine::connectAutoAgcFrames(QObject* context,
    std::function<void(int, const QVector<float>&, quint64)> reader)
{
    struct Frame {
        int receiverId{0};
        QVector<float> bins;
        quint64 epoch{0};
    };
    const auto frames = makeFrameBacklog<Frame>(context, kFrameWaitSeconds * kMaxOutputFps,
                                                [reader = std::move(reader)](const Frame& f) {
        reader(f.receiverId, f.bins, f.epoch);
    });
    return connect(this, &FFTEngine::autoAgcFrameReady, context,
                   [this, frames](int receiverId, const QVector<float>& bins, quint64 epoch) {
        frames->push({receiverId, bins, epoch}, std::size_t(framesHeld()));
    }, Qt::DirectConnection);
}

void FFTEngine::setOutputFps(int fps)
{
    m_targetFps.store(qBound(1, fps, kMaxOutputFps));
}

void FFTEngine::setTransformsFollowFrameRate(bool on)
{
    m_transformsFollowFrameRate.store(on);
}

// The control is Thetis's udDisplayDecimation (setup.designer.cs:33732
// [v2.10.3.13]), whose range is 1 to 16:
// From Thetis Project Files/Source/Console/setup.designer.cs:33834-33843 [v2.10.3.15]
//   this.udDisplayDecimation.Maximum = new decimal(new int[] { 16, 0, 0, 0});
//   this.udDisplayDecimation.Minimum = new decimal(new int[] { 1, 0, 0, 0});
// JJ approved matching Thetis on 2026-09-27. The shared control range
// governs local engines and remote requests.
// Issue #813: the value is held here for the display, which reads it to
// draw ceil(width / N) columns N pixels wide (SpectrumReducer). The engine
// itself always transforms every I/Q pair: in Thetis, Display.Decimation
// only asks the analyzer for fewer pixels,
// From Thetis display.cs:1139 [v2.10.3.14]:
//   console.specRX.GetSpecRX(0).Pixels = displayTargetWidth / m_nDecimation;
void FFTEngine::setDecimation(int factor)
{
    if (factor < ControlRanges::kDisplayDecimationMin
        || factor > ControlRanges::kDisplayDecimationMax) { return; }
    m_decimation.store(factor);
}

void FFTEngine::feedIQ(const QVector<float>& interleavedIQ)
{
    feedIQWithAutoAgcEpoch(interleavedIQ, 1);
}

void FFTEngine::feedIQForAutoAgc(const QVector<float>& interleavedIQ, quint64 epoch)
{
    feedIQWithAutoAgcEpoch(interleavedIQ, epoch);
}

void FFTEngine::feedDiversityPrimary(const QVector<float>& raw, quint64 epoch)
{
    // Only the affected desktop stream needs a second transform. It runs
    // on the same spectrum thread and publishes no display frames to the
    // pool. Use the usual acquisition gate, FFT geometry and calibration.
    if (!m_diversityMeasurement) {
        m_diversityMeasurement = std::make_unique<FFTEngine>(m_receiverId);
        m_diversityMeasurement->setFftSize(fftSize());
        m_diversityMeasurement->setFrameGapClockForTest(m_frameGapClockForTest);
        connect(m_diversityMeasurement.get(), &FFTEngine::autoAgcFrameReady,
                this, &FFTEngine::autoAgcFrameReady);
    }
    FFTEngine& measurement = *m_diversityMeasurement;
    const int size = fftSize();
    if (measurement.fftSize() != size) { measurement.setFftSize(size); }
    const WindowFunction window = windowFunction();
    if (measurement.windowFunction() != window) { measurement.setWindowFunction(window); }
    const double pi = kaiserPi();
    if (measurement.kaiserPi() != pi) { measurement.setKaiserPi(pi); }
    measurement.setOutputFps(outputFps());
    measurement.setSampleRate(sampleRate());
    measurement.setFftSizeOffsetDb(fftSizeOffsetDb());
    measurement.feedIQForAutoAgc(raw, epoch);
}

void FFTEngine::requestRadioWindowReset()
{
    // The raw hold flushes before this call. While it feeds the
    // measurement engine, the MIXED gap comes later, between its own
    // blocks. An early reset here would put it before a whole DSP drain.
    if (m_diversityMeasurement) {
        m_diversityMeasurement->requestWindowReset();
    } else {
        requestWindowReset();
    }
}

void FFTEngine::feedIQWithAutoAgcEpoch(const QVector<float>& interleavedIQ, quint64 epoch)
{
    if (m_autoAgcInputEpoch != epoch) {
        m_autoAgcInputEpoch = epoch;
        m_autoAgcCleanSamples = 0;
    }
#ifdef HAVE_FFTW3
    // From Longpath src/core/FFTEngine.cpp:241-249 [@383f058] (PR 62).
    // Ein Loch im Strom macht das angefangene Fenster wertlos: der
    // Sprung an der Nahtstelle ist breitbandig und malt einen Schmierer
    // ueber das ganze Bild. requestWindowReset() setzt die Fahne von
    // irgendeinem Faden, abgeholt wird sie hier, auf dem Faden, dem das
    // Fenster gehoert.
    // NereusSDR: the flag is taken in applyPendingWindowReset(), which
    // drops the window as Longpath does (m_iqWritePos = 0 and the count)
    // unless the bound lets the gap through (see requestWindowReset()).
    applyPendingWindowReset();

    // Apply any pending FFT size change (coalesces rapid slider drags)
    int pending = m_pendingFftSize.exchange(0);
    if (pending > 0 && pending != m_currentFftSize) {
        m_fftSize.store(pending);
        replanFft();
    }

    // Append interleaved I/Q to RAW ring buffer (m_iqRaw).
    // processFrame() applies the window into m_fftIn just
    // before fftwf_execute and advances the head over the consumed
    // samples -- mirrors the WDSP analyzer overlap pattern
    // driven by Thetis specHPSDR.cs:155 [v2.10.3.13] overlap=30000.
    // Issue #813: every pair reaches the FFT whatever the display
    // decimation. Thetis's udDisplayDecimation is pixel decimation
    // (display.cs:1139-1141 [v2.10.3.14]: the analyzer is asked for
    // displayTargetWidth / m_nDecimation pixels); it never drops I/Q.
    // Dropping every Nth pair here, with no filter, narrowed the bins to
    // rate / N while the pan still laid them over the full rate.
    const int numPairs = interleavedIQ.size() / 2;
    // R-R3-08/40: a skip left from a transform while transforms followed
    // the frame rate ends as soon as they no longer do.
    if (!m_transformsFollowFrameRate.load()) {
        m_skipPending = 0;
    }
    for (int i = 0; i < numPairs; ++i) {
        // NereusSDR-original (2026-10-23): input since the last frame, for
        // the gap-reset stall bound; skipped pairs count too, as they pass
        // in time between frames.
        ++m_pairsSinceFrame;
        // NereusSDR-original (2026-10-24), option c: input since the last
        // gap, for the lossy-link rule.
        ++m_pairsSinceGap;
        if (m_skipPending > 0) {
            // Between two transforms' windows: not analysed.
            --m_skipPending;
            continue;
        }
        if (m_iqWritePos >= m_currentFftSize) {
            // NereusSDR-original (2026-10-21): where this frame's samples
            // end, in pairs fed (frameInputPosition).
            m_frameInputPosition = m_inputPairsFed + i;
            // Buffer full -- process and advance the head.
            processFrame();
            // If processFrame returned WITHOUT running the FFT (defensive
            // 5 ms cap fired), m_iqWritePos is still at fftSize.  Drop
            // the rest of this batch; buffer stays full; next feedIQ
            // call retries processFrame (timer will have advanced past
            // the cap by then).  Without this guard we'd overflow
            // m_iqRaw on the next sample write.
            if (m_iqWritePos >= m_currentFftSize) {
                // NereusSDR-original (2026-10-21): the dropped pairs still
                // passed in time, so the count takes the whole batch.
                if (m_minimumGapHeldFrame) {
                    noteMinimumGapSkip(numPairs - i);
                }
                m_inputPairsFed += numPairs;
                return;
            }
            // R-R3-08/40 (NereusSDR-original): this sample triggered the
            // transform and is the first after its window. When the
            // transform opened a gap, it belongs to the gap, not to
            // position 0 of the next window.
            if (m_skipPending > 0) {
                --m_skipPending;
                continue;
            }
        }
        // Swap I<->Q for spectrum display.  Matches Thetis analyzer.c:
        // 1757-1758 [v2.10.3.13].  Audio path (WDSP fexchange2) uses
        // normal I/Q order; display is inverted.  Window is applied later
        // in processFrame so we can reuse raw samples after the overlap
        // shift.
        // setFftSize accepts powers of two only.
        const int slot = (m_iqHead + m_iqWritePos) & (m_currentFftSize - 1);
        m_iqRaw[slot][0] = interleavedIQ[i * 2 + 1];  // Q -> I
        m_iqRaw[slot][1] = interleavedIQ[i * 2];      // I -> Q
        m_iqWritePos++;
        // Count at each append, not after the batch: a batch can contain
        // several transforms, including its first mixed-context window.
        m_autoAgcCleanSamples = qMin(m_autoAgcCleanSamples + 1, m_currentFftSize);
    }
    m_inputPairsFed += numPairs;
#else
    Q_UNUSED(interleavedIQ);
#endif
}

bool FFTEngine::applyPendingWindowReset()
{
    if (!m_windowResetPending.exchange(false)) {
        return false;
    }
    // NereusSDR-original (2026-10-23), JJ's ruling (option a): the stall
    // bound. Each reset makes the next frame wait for a whole window of new
    // samples, so a link that loses packets more often than once a window
    // would never finish one and the display would freeze on its last
    // frame. After kGapResetStallFrameIntervals frame intervals with no
    // frame, the gap is let through: the window keeps what it has, and the
    // next frame shows a slightly smeared line instead.
    // 2026-10-24, JJ's ruling (option c): a link that lost a packet within
    // the last kGapLossyLinkWindows windows (counted in feedIQ from the
    // last gap, let through or reset) is lossy, and its gap is let through
    // too, so gaps up to that many windows apart keep the normal frame
    // rate, each frame slightly smeared. While the window refills after a
    // reset, with no frame since, the stall bound alone decides. On a
    // healthy link a single gap still drops the window below.
    const bool lossyLink = !m_refillingAfterReset
        && m_pairsSinceGap
            < static_cast<qint64>(kGapLossyLinkWindows) * m_currentFftSize;
    const bool stalled = m_pairsSinceFrame
        >= static_cast<qint64>(kGapResetStallFrameIntervals) * frameIntervalPairs();
    m_pairsSinceGap = 0;
    if (lossyLink || stalled) {
        m_windowResetsSkipped.fetch_add(1);
        return false;
    }
    // From Longpath src/core/FFTEngine.cpp:246-249 [@383f058] (PR 62).
    m_iqWritePos = 0;
    m_iqHead = 0;
    m_autoAgcCleanSamples = 0;
    m_refillingAfterReset = true;
    m_windowResets.fetch_add(1);
    return true;
}

qint64 FFTEngine::frameIntervalPairs() const
{
    // NereusSDR-original (2026-10-23): the advance processFrame() takes
    // between frames, in input pairs. Clamped to the FFT size as
    // there, unless transforms follow the frame rate, when the samples
    // skipped between windows make up the rest of the interval.
    const double sr  = m_sampleRate.load();
    const int    fps = qMax(1, m_targetFps.load());
    qint64 advance = (sr > 0.0)
        ? static_cast<qint64>(std::round(sr / static_cast<double>(fps)))
        : static_cast<qint64>(m_currentFftSize);
    advance = std::max<qint64>(1, advance);
    if (!m_transformsFollowFrameRate.load() && m_currentFftSize > 0) {
        advance = std::min<qint64>(advance, m_currentFftSize);
    }
    return advance;
}

void FFTEngine::noteMinimumGapSkip(int droppedPairs)
{
    // NereusSDR-original (2026-10-21). The skip itself is processFrame's
    // rule, unchanged. It was silent: a burst of input (the engine thread
    // late, a radio packet burst) could lose tens of milliseconds of samples
    // with nothing to show for it. Each is counted. A skip with overlapping
    // transforms also joins the overlap tail to samples after a gap, so
    // those are logged too, at most once an interval with the counts since
    // the last line. Without overlap (the FFT shorter than one frame's
    // advance) skips are the normal rate limit and are only counted.
    m_minimumGapSkips.fetch_add(1);
    m_minimumGapDroppedPairs.fetch_add(static_cast<quint64>(std::max(0, droppedPairs)));
    if (m_lastOverlap <= 0) {
        return;
    }
    if (m_minimumGapWarningTimer.isValid()
        && m_minimumGapWarningTimer.elapsed() < kMinimumGapWarningIntervalMs) {
        return;
    }
    m_minimumGapWarningTimer.start();
    const quint64 skips = m_minimumGapSkips.load();
    const quint64 pairs = m_minimumGapDroppedPairs.load();
    qCWarning(lcDsp) << "FFTEngine" << m_receiverId
                     << ": the 5 ms minimum frame gap dropped input:"
                     << (skips - m_minimumGapSkipsWarned) << "skips,"
                     << (pairs - m_minimumGapPairsWarned) << "I/Q pairs since the last report ("
                     << skips << "skips in all)";
    m_minimumGapSkipsWarned = skips;
    m_minimumGapPairsWarned = pairs;
}

void FFTEngine::resetInputHistory()
{
    m_diversityMeasurement.reset();
    // This method runs on the engine's worker thread.  m_iqWritePos gates
    // every read of m_iqRaw, so resetting it makes prior partial input and
    // the overlap tail unreachable without an unnecessary memset of the
    // FFTW buffer.  Restarting the rate limiter also lets the first wholly
    // new-context frame through immediately.
    m_iqWritePos = 0;
    m_iqHead = 0;
    m_autoAgcCleanSamples = 0;
    m_skipPending = 0;
    m_frameTimerStarted = false;
    m_frameTimer.invalidate();
}

// NereusSDR-original. The stamp changes on the thread that computes the
// frames, at the purge itself, so no frame holding samples from before the
// purge can carry the new generation.
void FFTEngine::purgeInputForGeneration(quint64 generation)
{
    resetInputHistory();
    m_inputGeneration.store(generation);
}

void FFTEngine::replanFft()
{
#ifdef HAVE_FFTW3
    int size = m_fftSize.load();
    qCInfo(lcDsp) << "FFTEngine: replanning FFT size" << size;

    // Destroy old plan and buffers.  Unlock memory BEFORE free so the
    // kernel doesn't carry a stale lock past the lifetime of the page.
    if (m_plan) {
        fftwf_destroy_plan(m_plan);
        m_plan = nullptr;
    }
    if (m_iqRaw) {
        unlockMemory(m_iqRaw, sizeof(fftwf_complex) * m_currentFftSize);
        fftwf_free(m_iqRaw);
        m_iqRaw = nullptr;
    }
    if (m_fftIn) {
        unlockMemory(m_fftIn, sizeof(fftwf_complex) * m_currentFftSize);
        fftwf_free(m_fftIn);
        m_fftIn = nullptr;
    }
    if (m_fftOut) {
        unlockMemory(m_fftOut, sizeof(fftwf_complex) * m_currentFftSize);
        fftwf_free(m_fftOut);
        m_fftOut = nullptr;
    }

    // Allocate aligned buffers.  m_iqRaw holds the un-windowed sliding
    // sample window so we can overlap successive FFT frames without
    // losing data to the per-frame window multiply.
    m_iqRaw  = fftwf_alloc_complex(size);
    m_fftIn  = fftwf_alloc_complex(size);
    // The windowed input is disposable. On the Pi 5 the in-place FFTW
    // plan for a large pan avoids cache-unfriendly strides and saves one
    // full complex buffer. Keep independent ownership of each allocation.
    constexpr int kInPlaceMinSize = 131072;
    const bool inPlace = m_remoteDisplay && size >= kInPlaceMinSize;
    if (!inPlace) {
        m_fftOut = fftwf_alloc_complex(size);
    }

    // 2026-05-26 KG4VCF: pin the FFT scratch buffers so heavy memory
    // pressure under build load can not compress them.  These get
    // touched every FFT frame; a compression stall here would block
    // the spectrum thread and starve the waterfall ticker.
    const std::size_t fftBytes = sizeof(fftwf_complex) * size;
    lockMemory(m_iqRaw,  fftBytes, "FFTEngine::m_iqRaw");
    lockMemory(m_fftIn,  fftBytes, "FFTEngine::m_fftIn");
    if (m_fftOut) {
        lockMemory(m_fftOut, fftBytes, "FFTEngine::m_fftOut");
    }

    // FFTW_ESTIMATE: fast plan without measurement (avoids global FFTW mutex
    // contention with WDSP audio thread). Startup wisdom covers common sizes.
    m_plan = fftwf_plan_dft_1d(size, m_fftIn, inPlace ? m_fftIn : m_fftOut,
                               FFTW_FORWARD, FFTW_ESTIMATE);

    m_currentFftSize = size;
    m_iqWritePos = 0;
    m_iqHead = 0;
    m_autoAgcCleanSamples = 0;

    // Recompute window coefficients
    computeWindow();
    m_windowDirty.store(false);  // computeWindow just ran; clear pending bit

    qCInfo(lcDsp) << "FFTEngine: plan created, window computed";
#endif
}

// Window function coefficients.
// From gpu-waterfall.md lines 184-216, constants match Thetis WDSP SetAnalyzer options.
void FFTEngine::computeWindow()
{
    int size = m_currentFftSize;
    m_window.resize(size);

    WindowFunction wf = static_cast<WindowFunction>(m_windowFunc.load());

    // Diagnostic log -- helps confirm the dirty-flag path runs when the
    // user changes the window combo.  Static last-logged value avoids
    // log spam from same-window FFT-size changes (which also re-run
    // computeWindow via replanFft).
    static int lastLoggedWf = -1;
    static int lastLoggedSize = 0;
    const int wfInt = static_cast<int>(wf);
    if (wfInt != lastLoggedWf || size != lastLoggedSize) {
        qCInfo(lcDsp) << "FFTEngine::computeWindow: window=" << wfInt
                      << " size=" << size
                      << " kaiserPi=" << m_kaiserPi.load();
        lastLoggedWf = wfInt;
        lastLoggedSize = size;
    }

    // All 7 cases mirror WDSP analyzer.c:52-173 [v2.10.3.13] new_window()
    // switch ordering exactly (case 0 = Rectangular ... case 6 = BH-7T).
    // WDSP normalises the window in-place by inv_coherent_gain at line 79
    // / 95 / 113 / 128 / 144 / 168; NereusSDR keeps the raw window and
    // applies the gain compensation post-FFT via m_dbmOffset (computed
    // below from sum), so coefficient values here are the bare
    // mathematical definitions without WDSP's normalisation step.
    const double pi = M_PI;
    const double arg0 = (size > 1) ? 2.0 * pi / static_cast<double>(size - 1) : 0.0;

    switch (wf) {
    case WindowFunction::Rectangular:
        // From WDSP analyzer.c:59-66 [v2.10.3.13] case 0 -- all 1.0.
        std::fill(m_window.begin(), m_window.end(), 1.0f);
        break;

    case WindowFunction::BlackmanHarris4: {
        // From WDSP analyzer.c:67-83 [v2.10.3.13] case 1 -- 4-term BH.
        for (int i = 0; i < size; ++i) {
            const double a = arg0 * static_cast<double>(i);
            m_window[i] = static_cast<float>(
                  0.35875
                - 0.48829 * std::cos(a)
                + 0.14128 * std::cos(2.0 * a)
                - 0.01168 * std::cos(3.0 * a));
        }
        break;
    }

    case WindowFunction::Hann:
        // From WDSP analyzer.c:84-99 [v2.10.3.13] case 2 -- Hann.
        for (int i = 0; i < size; ++i) {
            m_window[i] = static_cast<float>(
                0.5 * (1.0 - std::cos(static_cast<double>(i) * arg0)));
        }
        break;

    case WindowFunction::FlatTop:
        // From WDSP analyzer.c:100-116 [v2.10.3.13] case 3 -- 5-term flat-top
        // (note: WDSP's flat-top uses the .21557895 / .41663158 / .277263158
        // / .083578947 / .006947368 normalised coefficients, which differ
        // from the un-normalised set NereusSDR previously shipped).
        for (int i = 0; i < size; ++i) {
            const double a = arg0 * static_cast<double>(i);
            m_window[i] = static_cast<float>(
                  0.21557895
                - 0.41663158  * std::cos(a)
                + 0.277263158 * std::cos(2.0 * a)
                - 0.083578947 * std::cos(3.0 * a)
                + 0.006947368 * std::cos(4.0 * a));
        }
        break;

    case WindowFunction::Hamming:
        // From WDSP analyzer.c:117-132 [v2.10.3.13] case 4 -- Hamming.
        for (int i = 0; i < size; ++i) {
            m_window[i] = static_cast<float>(
                0.54 - 0.46 * std::cos(static_cast<double>(i) * arg0));
        }
        break;

    case WindowFunction::Kaiser: {
        // From WDSP analyzer.c:133-148 [v2.10.3.13] case 5 -- Kaiser via
        // bessi0 (modified Bessel function of the first kind, order 0).
        // I(beta * sqrt(1 - (2i/(N-1) - 1)^2)) / I(beta), beta = PiAlpha.
        const double piAlpha = m_kaiserPi.load();
        const double i0Beta  = bessi0(piAlpha);
        const double denom   = static_cast<double>(size - 1);
        for (int i = 0; i < size; ++i) {
            const double t = (denom > 0.0)
                ? (2.0 * static_cast<double>(i) / denom - 1.0)
                : 0.0;
            const double arg = piAlpha * std::sqrt(std::max(0.0, 1.0 - t * t));
            m_window[i] = static_cast<float>(bessi0(arg) / i0Beta);
        }
        break;
    }

    case WindowFunction::BlackmanHarris7: {
        // From WDSP analyzer.c:149-172 [v2.10.3.13] case 6 -- 7-term BH
        // expressed as a Chebyshev polynomial in cos(arg).  Note the
        // WDSP source uses Horner-form evaluation; coefficients preserved
        // verbatim including scientific notation.
        for (int i = 0; i < size; ++i) {
            const double c = std::cos(arg0 * static_cast<double>(i));
            m_window[i] = static_cast<float>(
                + 6.3964424114390378e-02
                + c * (- 2.3993864599352804e-01
                + c * (+ 3.5015956323820469e-01
                + c * (- 2.4774111897080783e-01
                + c * (+ 8.5438256055858031e-02
                + c * (- 1.2320203369293225e-02
                + c * (+ 4.3778825791773474e-04 ))))))
            );
        }
        break;
    }

    case WindowFunction::Count:
    default:
        // Sentinel value -- treat as Rectangular to avoid undefined state.
        std::fill(m_window.begin(), m_window.end(), 1.0f);
        break;
    }

    // Compute window coherent gain for dBm normalization.
    // Power normalization: divide |X[k]|² by (sum of window)² to get
    // correct absolute power. The dBm offset accounts for this.
    double sum = 0.0;       // Σw[i]
    double sumSq = 0.0;     // Σw[i]²  — needed for ENB
    for (float w : m_window) {
        sum   += w;
        sumSq += static_cast<double>(w) * static_cast<double>(w);
    }
    // dbmOffset: 10*log10(1/sum²) = -20*log10(sum)
    // This normalizes the FFT output so a full-scale sine reads 0 dBFS.
    m_dbmOffset = -20.0f * std::log10(sum > 0.0 ? static_cast<float>(sum) : 1.0f);

    // Equivalent Noise Bandwidth — N × Σw[i]² / (Σw[i])²  (in bins).
    // Required by Thetis WDSP analyzer detector function for inv_enb scaling
    // of Average / Sample / RMS modes (analyzer.c:368-441 [v2.10.3.13]).
    // For rectangular ENB = 1.0; Hann ≈ 1.50; BH-4T ≈ 2.00; Flat-Top ≈ 3.77.
    if (sum > 0.0) {
        m_windowEnb = static_cast<double>(m_window.size()) * sumSq / (sum * sum);
    } else {
        m_windowEnb = 1.0;
    }
}

void FFTEngine::processFrame()
{
#ifdef HAVE_FFTW3
    m_minimumGapHeldFrame = false;
    if (!m_plan || m_iqWritePos < m_currentFftSize) {
        return;
    }

    // Defensive emit-rate ceiling.  With the overlap design (advance =
    // sampleRate / targetFps, see overlap-shift block at the bottom of
    // this function) the natural FFT emit rate equals targetFps, which
    // setOutputFps clamps to [1, 60] for overlapping windows. Short
    // windows may fill faster. The cap also protects against burst-processing
    // jitter where two buffer-full events arrive within microseconds
    // of each other.
    //
    // Threshold: 5 ms (= 200 fps cap).  Old code used 16 ms, which sat
    // right at the natural 16.67 ms emit interval at targetFps=60 and
    // tripped on small timing jitter -- and that cap-fire path used to
    // reset m_iqWritePos = 0, discarding the accumulated overlap region
    // (~13k samples worth of progress).  At 768 kHz DDC + 60 fps that
    // discard caused visible frame drops on JJ's bench when zooming
    // (each cap-fire silently lost 17 ms of accumulated samples).
    //
    // Cap-fire NO LONGER resets the buffer.  m_iqWritePos stays at
    // fftSize so the next feedIQ call sees a full buffer and retries
    // processFrame; the feedIQ loop has a matching guard that drops
    // its remaining batch samples when processFrame returned without
    // running the FFT.  This preserves the overlap region across the
    // (rare) cap fire.
    // The remote pan can spend most of a frame period in the transform.
    // Bound starts for overlapping display windows so compute time counts
    // towards the guard. Leave short windows and measurement cadence alone.
    const bool paceStarts = m_remoteDisplay && frameIntervalPairs() < m_currentFftSize;
    const qint64 startMs = paceStarts && m_frameGapClockForTest ? m_frameGapClockForTest() : 0;
    if (m_frameTimerStarted) {
        // The timer is read only once started (an invalid one is undefined).
        const qint64 sinceFrameMs = m_frameGapClockForTest
            ? (paceStarts ? startMs : m_frameGapClockForTest()) - m_frameGapTestStampMs
            : m_frameTimer.elapsed();
        if (sinceFrameMs < 5) {
            m_minimumGapHeldFrame = true;  // NereusSDR-original: feedIQ counts it
            return;  // buffer stays full; next feedIQ call retries
        }
    }

    // 2026-05-26 KG4VCF perf instrumentation: time the FFT compute
    // path (window apply -> fftwf_execute -> dBm conversion ->
    // post-FFT detector/avenger) so the in-spectrum perf overlay can
    // report avg/max FFT cost per frame.
    QElapsedTimer perfTimer;
    perfTimer.start();

    // Window-recompute pending?  Set by setWindowFunction or setKaiserPi
    // since the last FFT frame.  Without this check, window changes via
    // the combo are silently ignored until the FFT size also changes.
    if (m_windowDirty.exchange(false)) {
        computeWindow();
    }

    // Apply window function to raw I/Q -> windowed FFT input.  m_iqRaw
    // holds the un-windowed sliding sample window; the multiply happens
    // here so the un-windowed tail can be overlapped into the next FFT
    // frame's head without needing to undo a window multiply.
    // Traverse each contiguous part once. Window coefficients always start
    // at zero in logical time, including after the physical buffer wraps.
    const float* window = m_window.constData();
    const auto applyWindow = [this, window](int dst, int src, int count) {
        for (int i = 0; i < count; ++i) {
            m_fftIn[dst + i][0] = m_iqRaw[src + i][0] * window[dst + i];
            m_fftIn[dst + i][1] = m_iqRaw[src + i][1] * window[dst + i];
        }
    };
    const int first = m_currentFftSize - m_iqHead;
    applyWindow(0, m_iqHead, first);
    applyWindow(first, 0, m_iqHead);

    // Execute FFT
    fftwf_execute(m_plan);

    // Convert to dBm: 10 * log10(I² + Q²) + normalization
    // Complex I/Q FFT: output all N bins with FFT-shift.
    // Raw FFT order: [DC..+fs/2, -fs/2..DC)
    // Shifted order:  [-fs/2..DC..+fs/2) — matches spectrum display left-to-right
    const int N = m_currentFftSize;
    const int half = N / 2;
    // The daemon consumes linear bins. Avoid a full-band log conversion
    // unless a dBm consumer is connected, including an AGC-only listener.
    static const QMetaMethod dbmSignal = QMetaMethod::fromSignal(&FFTEngine::fftReady);
    static const QMetaMethod agcSignal = QMetaMethod::fromSignal(&FFTEngine::autoAgcFrameReady);
    const bool cleanEpoch = (m_autoAgcInputEpoch & 1U) == 0 && m_autoAgcCleanSamples == N;
    const bool needDbm = isSignalConnected(dbmSignal) || (cleanEpoch && isSignalConnected(agcSignal));
    QVector<float> binsDbm;
    // Linear-power side-channel for the Thetis-faithful detector + avenger
    // pipeline (analyzer.c:283-554 [v2.10.3.13]).  Same FFT-shifted ordering
    // as binsDbm; values are |X[k]|² post-FFT, no log conversion, no dBm
    // offset (the avenger applies window-gain scaling and 10·log₁₀ later).
    QVector<float> binsLinear(N);

    // Normalization: the FFT output magnitude needs to be divided by the
    // window's coherent gain (sum of window coefficients) to get correct
    // power. We apply this as a dB offset: m_dbmOffset = -20*log10(sum).
    // FFT-shift: swap halves so negative freqs are on left.
    // I/Q swap in feedIQ handles spectrum orientation (no mirror needed).
    float* linear = binsLinear.data();
    const fftwf_complex* output = m_fftOut ? m_fftOut : m_fftIn;
    const auto power = [output, linear, half](int dst, int src) {
        for (int i = 0; i < half; ++i) {
            const float re = output[src + i][0];
            const float im = output[src + i][1];
            linear[dst + i] = re * re + im * im;
        }
    };
    power(0, half);
    power(half, 0);
    if (needDbm) {
        binsDbm.resize(N);
        float* dbm = binsDbm.data();
        for (int i = 0; i < N; ++i) {
            const float powerSq = linear[i];
            // Avoid log(0) — floor at -200 dBm
            // From Thetis display.cs:2842 — initializes display data to -200
            if (powerSq < 1e-20f) {
                dbm[i] = -200.0f;
            } else {
                dbm[i] = 10.0f * std::log10(powerSq) + m_dbmOffset;
            }
        }
    }

    if (paceStarts) {
        m_frameTimer = perfTimer;
        m_frameGapTestStampMs = startMs;
    } else {
        m_frameTimer.start();
        if (m_frameGapClockForTest) {
            m_frameGapTestStampMs = m_frameGapClockForTest();
        }
    }
    m_frameTimerStarted = true;
    // NereusSDR-original (2026-10-23): the gap-reset stall bound counts
    // from here.
    m_pairsSinceFrame = 0;
    // NereusSDR-original (2026-10-24, option c): a frame after a reset ends
    // the refill, so the lossy-link rule applies again.
    m_refillingAfterReset = false;

    // Publish requested outputs in lock-step. fftReady serves chrome / AGC
    // consumers that need full-band dBm (ClarityController, NoiseFloorTracker);
    // fftReadyLinear feeds the Thetis-faithful spectrum render pipeline
    // (detector + avenger) which operates on linear-domain bins.  The
    // downstream detector needs windowEnb for invEnb scaling (analyzer.c:
    // 368-441 [v2.10.3.13]) and the avenger needs dbmOffset to apply the
    // window coherent-gain compensation that binsDbm gets via the +offset
    // term at line 348 above.  Both ride the same signal — keeps slot
    // and bins in lock-step without a separate setter coordination dance.
    if (needDbm) {
        emit fftReady(m_receiverId, binsDbm);
        if (cleanEpoch) {
            emit autoAgcFrameReady(m_receiverId, binsDbm, m_autoAgcInputEpoch);
        }
    }
    emit fftReadyLinear(m_receiverId, binsLinear,
                        m_windowEnb, static_cast<double>(m_dbmOffset),
                        m_inputGeneration.load());

    // Retain the trailing (fftSize - advance) samples without copying.
    // The next input fills the slots just vacated by the head.
    // 'advance' is the number of NEW samples consumed per FFT frame =
    // sampleRate / targetFps, clamped to the FFT size so very small
    // FFTs don't get pinned to a 1-sample advance.  This decouples FFT
    // frame rate from FFT size: at fftSize=262144 with sampleRate=768k
    // and target 30 fps, advance ~ 25600, frame rate stays ~30 fps
    // (vs ~3 fps without overlap).  Mirrors the WDSP analyzer overlap
    // pattern driven by Thetis specHPSDR.cs:155 [v2.10.3.13]
    // private int overlap = 30000.
    const double sr  = m_sampleRate.load();
    const int    fps = qMax(1, m_targetFps.load());
    int advance = (sr > 0.0)
        ? static_cast<int>(std::round(sr / static_cast<double>(fps)))
        : m_currentFftSize;
    advance = std::max(1, advance);
    // R-R3-08/40 (NereusSDR-original): while transforms follow the frame
    // rate, an advance past the FFT size skips the gap between windows, so
    // transforms per second equal the frame rate. Otherwise the advance is
    // clamped to the FFT size as before.
    if (advance > m_currentFftSize && m_transformsFollowFrameRate.load()) {
        m_skipPending = advance - m_currentFftSize;
    }
    advance = std::min(advance, m_currentFftSize);
    const int overlap = m_currentFftSize - advance;
    m_lastOverlap = overlap;
    if (overlap > 0) {
        m_iqHead = (m_iqHead + advance) & (m_currentFftSize - 1);
        m_iqWritePos = overlap;
        m_autoAgcCleanSamples = qMin(m_autoAgcCleanSamples, overlap);
    } else {
        m_iqWritePos = 0;
        m_autoAgcCleanSamples = 0;
    }

    // 2026-05-26 KG4VCF: record FFT compute time after all per-frame
    // post-processing (detector / avenger / overlap-shift).  ns to ms
    // via nsecsElapsed() for sub-millisecond precision; the perf
    // overlay rounds for display.
    NereusSDR::PerfMonitor::instance().recordFftCompute(
        static_cast<double>(perfTimer.nsecsElapsed()) / 1e6);
#endif
}

} // namespace NereusSDR
