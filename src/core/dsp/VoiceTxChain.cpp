/*  meter.c

This file is part of a program that implements a Software-Defined Radio.

Copyright (C) 2013, 2026 Warren Pratt, NR0V

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at  

warren@pratt.one

*/

//
// =================================================================
// src/core/dsp/VoiceTxChain.cpp  (NereusSDR)
// =================================================================
//
// Ported from TAPR OpenHPSDR-wdsp meter.c at
// 92e842f90aa903f56f48a5df9a9375cdb1db7c38 (WDSP 2.2.0), with the vendored
// copy's non-finite change: the meter arithmetic in measure() and
// clearMeter(). Its header is above. Everything else here is
// NereusSDR-original; the leveler was written for TxWorkerThread.cpp. See
// VoiceTxChain.h for what the class does and its threads.
//
// Modification history (NereusSDR):
//   2026-12-31 - Created by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code. xmeter runs on a
//                 mono float block and publishes its results as atomics.
// =================================================================

#include "VoiceTxChain.h"

#include "core/LogCategories.h"
#include "core/wdsp_api.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <utility>

namespace NereusSDR {

namespace {

// create_eqp keeps this many points (third_party/wdsp/src/eq.h
// EQ_MAXIMUM_CONTROL_POINTS) and coefficients (EQ_MAXIMUM_COEFFICIENTS).
constexpr std::size_t kMaxEqPoints = 256;
constexpr int kMaxTransmitterEqNc = 16384;
constexpr int kTransmitterRateOverOurs = 2;  // 96 kHz over 48 kHz

// The transmit meters' time constants (third_party/wdsp/src/TXA.c, micmeter,
// eqmeter and lvlrmeter).
constexpr double kMeterTauAverageSec = 0.100;
constexpr double kMeterTauPeakDecaySec = 0.100;
constexpr double kMeterOffDb = -400.0;

// One in use, one filling beside it, one waiting to be picked up, and one to
// build the next change in.
constexpr std::size_t kEqFilters = 4;

bool allFinite(const std::vector<double>& values)
{
    return std::all_of(values.begin(), values.end(),
                       [](double value) { return std::isfinite(value); });
}

}  // namespace

// One built EQ with its own buffer, which WDSP's FFT plans point into. The
// filter writes two blocks of complex samples there, the first of them the
// result, so the buffer is as long as TXA.c's midbuff.
struct VoiceTxChain::EqFilter {
    EqFilter(int blockFrames, int coefficients, bool minimumPhase)
        : nc(coefficients)
        , mp(minimumPhase)
        , frames(static_cast<std::size_t>(blockFrames))
        , buffer(4 * frames, 0.0)
    {
    }
    ~EqFilter()
    {
#ifdef HAVE_WDSP
        if (eqp != nullptr) {
            destroy_eqp(eqp);
        }
#endif
    }
    EqFilter(const EqFilter&) = delete;
    EqFilter& operator=(const EqFilter&) = delete;

    void run(const float* mono) noexcept
    {
        for (std::size_t i = 0; i < frames; ++i) {
            buffer[2 * i] = static_cast<double>(mono[i]);
            buffer[2 * i + 1] = 0.0;
        }
#ifdef HAVE_WDSP
        xeqp(eqp);
#endif
    }

#ifdef HAVE_WDSP
    _eqp* eqp{nullptr};
#endif
    int nc;
    bool mp;
    std::size_t frames;
    std::vector<double> buffer;
    EqFilter* nextRetired{nullptr};
};

VoiceTxChain::VoiceTxChain(int blockFrames, int sampleRate)
    : m_blockFrames(blockFrames)
    , m_sampleRate(sampleRate)
    // From TAPR WDSP meter.c calc_meter [@92e842f]
    , m_meterMultAverage(std::exp(-1.0 / (sampleRate * kMeterTauAverageSec)))
    , m_meterMultPeak(std::exp(-1.0 / (sampleRate * kMeterTauPeakDecaySec)))
{
    m_eqNc = std::max(m_eqNc, m_blockFrames);
}

VoiceTxChain::~VoiceTxChain()
{
    const std::unique_ptr<EqFilter> pending(m_eqPending.exchange(nullptr, std::memory_order_acquire));
    const std::unique_ptr<EqFilter> next(m_eqNext);
    const std::unique_ptr<EqFilter> active(m_eqActive);
    collectRetiredEqs();
}

// ── Setters' thread ─────────────────────────────────────────────────────────

void VoiceTxChain::setMicGain(double linear)
{
    if (!std::isfinite(linear) || linear < 0.0) {
        qCWarning(lcDsp) << "VoiceTxChain::setMicGain: ignoring gain" << linear;
        return;
    }
    m_micGain.store(static_cast<float>(linear), std::memory_order_relaxed);
}

void VoiceTxChain::setEqRunning(bool on)
{
    if (on && m_eqStale) {
        // Ahead of the switch, so the first block with the EQ on has it.
        rebuildEq();
    }
    m_eqRunning.store(on, std::memory_order_release);
}

void VoiceTxChain::setEqProfile(const std::vector<double>& f, const std::vector<double>& g,
                                const std::vector<double>& q)
{
    // Entry [0] is not a point, so two points are three entries.
    if (f.size() < 3 || f.size() > kMaxEqPoints + 1 || g.size() != f.size()
        || (!q.empty() && q.size() != f.size())) {
        qCWarning(lcDsp) << "VoiceTxChain::setEqProfile: sizes" << f.size() << g.size()
                         << q.size() << "are not a profile; ignoring it";
        return;
    }
    if (!allFinite(f) || !allFinite(g) || !allFinite(q)) {
        qCWarning(lcDsp) << "VoiceTxChain::setEqProfile: a value is not finite; ignoring it";
        return;
    }
    if (f == m_eqF && g == m_eqG && q == m_eqQ) {
        return;
    }
    m_eqF = f;
    m_eqG = g;
    m_eqQ = q;
    eqSettingChanged();
}

void VoiceTxChain::setEqNc(int transmitterNc)
{
    if (transmitterNc <= 0 || transmitterNc > kMaxTransmitterEqNc
        || !std::has_single_bit(static_cast<unsigned>(transmitterNc))) {
        qCWarning(lcDsp) << "VoiceTxChain::setEqNc: ignoring filter length" << transmitterNc;
        return;
    }
    const int nc = std::max(transmitterNc / kTransmitterRateOverOurs, m_blockFrames);
    if (nc != m_eqNc) {
        m_eqNc = nc;
        eqSettingChanged();
    }
}

void VoiceTxChain::setEqMp(bool minimumPhase)
{
    if (minimumPhase != m_eqMp) {
        m_eqMp = minimumPhase;
        eqSettingChanged();
    }
}

void VoiceTxChain::setEqCtfmode(int mode)
{
    if (mode != m_eqCtfmode) {
        m_eqCtfmode = mode;
        eqSettingChanged();
    }
}

void VoiceTxChain::setEqWintype(int wintype)
{
    if (wintype != m_eqWintype) {
        m_eqWintype = wintype;
        eqSettingChanged();
    }
}

void VoiceTxChain::setLevelerOn(bool on)
{
    m_levelerOn.store(on, std::memory_order_relaxed);
}

void VoiceTxChain::setLevelerMaxGainDb(double dB)
{
    if (!std::isfinite(dB)) {
        qCWarning(lcDsp) << "VoiceTxChain::setLevelerMaxGainDb: ignoring gain" << dB;
        return;
    }
    m_levelerMaxGainDb.store(static_cast<float>(dB), std::memory_order_relaxed);
}

void VoiceTxChain::setLevelerDecayMs(int ms)
{
    m_levelerDecayMs.store(ms, std::memory_order_relaxed);
}

void VoiceTxChain::eqSettingChanged()
{
    m_eqStale = true;
    if (m_eqRunning.load(std::memory_order_relaxed)) {
        rebuildEq();
    }
}

bool VoiceTxChain::canRunEq() const noexcept
{
    return m_blockFrames > 0 && std::has_single_bit(static_cast<unsigned>(m_blockFrames));
}

void VoiceTxChain::prepareEq()
{
#ifdef HAVE_WDSP
    if (!canRunEq()) {
        return;
    }
    while (m_eqSpare.size() < kEqFilters) {
        m_eqSpare.push_back(makeEq());
    }
#endif
}

// A flat EQ, its FFTs planned, that holds no audio.
std::unique_ptr<VoiceTxChain::EqFilter> VoiceTxChain::makeEq() const
{
    auto filter = std::make_unique<EqFilter>(m_blockFrames, m_eqNc, m_eqMp);
#ifdef HAVE_WDSP
    std::vector<double> f{0.0, 1000.0, 2000.0};
    std::vector<double> g{0.0, 0.0, 0.0};
    filter->eqp = create_eqp(1, m_blockFrames, m_eqNc, m_eqMp ? 1 : 0, filter->buffer.data(),
                             filter->buffer.data(), static_cast<int>(f.size()) - 1, f.data(), g.data(),
                             m_eqCtfmode, m_eqWintype, m_sampleRate);
#endif
    return filter;
}

void VoiceTxChain::rebuildEq()
{
    collectRetiredEqs();
#ifdef HAVE_WDSP
    if (m_eqF.empty()) {
        return;
    }
    if (!canRunEq()) {
        qCWarning(lcDsp) << "VoiceTxChain: no EQ for blocks of" << m_blockFrames;
        return;
    }
    // Only a change of length or phase needs one of another make.
    std::erase_if(m_eqSpare, [this](const std::unique_ptr<EqFilter>& spare) {
        return spare->nc != m_eqNc || spare->mp != m_eqMp;
    });
    if (m_eqSpare.empty()) {
        m_eqSpare.push_back(makeEq());
    }
    std::unique_ptr<EqFilter> filter = std::move(m_eqSpare.back());
    m_eqSpare.pop_back();
    flush_eqp(filter->eqp);
    NereusSetShape_eqp(filter->eqp, m_eqCtfmode, m_eqWintype);
    NereusSetProfile_eqp(filter->eqp, static_cast<int>(m_eqF.size()) - 1, m_eqF.data(), m_eqG.data(),
                         m_eqQ.empty() ? nullptr : m_eqQ.data());
    m_eqStale = false;
    // A filter process() has not picked up yet is superseded.
    std::unique_ptr<EqFilter> superseded(
        m_eqPending.exchange(filter.release(), std::memory_order_acq_rel));
    if (superseded != nullptr) {
        m_eqSpare.push_back(std::move(superseded));
    }
#endif
}

void VoiceTxChain::collectRetiredEqs()
{
    EqFilter* retired = m_eqRetired.exchange(nullptr, std::memory_order_acquire);
    while (retired != nullptr) {
        EqFilter* const next = std::exchange(retired->nextRetired, nullptr);
        m_eqSpare.emplace_back(retired);
        retired = next;
    }
}

// ── process() thread ────────────────────────────────────────────────────────

void VoiceTxChain::process(float* mono, int frames) noexcept
{
    if (mono == nullptr || frames <= 0) {
        return;
    }
    if (frames != m_blockFrames) {
        std::fill_n(mono, frames, 0.0f);
        return;
    }

    const float gain = m_micGain.load(std::memory_order_relaxed);
    applyMicGain(mono, gain);
    measure(m_micMeter, mono);

    const bool eqOn = m_eqRunning.load(std::memory_order_acquire);
    // A muted microphone skips the EQ and drops what it holds: the block is
    // already silent, and nothing said before the mute comes out after it.
    runEq(mono, eqOn && gain != 0.0f);
    if (eqOn) {
        measure(m_eqMeter, mono);
    } else {
        m_eqMeter.avgDb.store(kMeterOffDb, std::memory_order_relaxed);
        m_eqMeter.peakDb.store(kMeterOffDb, std::memory_order_relaxed);
    }

    if (m_levelerOn.load(std::memory_order_relaxed)) {
        const double levelerGain = runLeveler(mono);
        measure(m_levelerMeter, mono);
        m_levelerGainDb.store(20.0 * std::log10(levelerGain + 1.0e-40), std::memory_order_relaxed);
    } else {
        m_levelerMeter.avgDb.store(kMeterOffDb, std::memory_order_relaxed);
        m_levelerMeter.peakDb.store(kMeterOffDb, std::memory_order_relaxed);
        m_levelerGainDb.store(0.0, std::memory_order_relaxed);
    }
}

void VoiceTxChain::reset() noexcept
{
    clearEqHistory();
    m_levelerPeakEnv = 0.0f;
    clearMeter(m_micMeter);
    clearMeter(m_eqMeter);
    clearMeter(m_levelerMeter);
    m_levelerGainDb.store(kMeterOffDb, std::memory_order_relaxed);
}

VoiceTxLevels VoiceTxChain::levels() const noexcept
{
    VoiceTxLevels out;
    out.micPeakDb = m_micMeter.peakDb.load(std::memory_order_relaxed);
    out.micAvgDb = m_micMeter.avgDb.load(std::memory_order_relaxed);
    out.eqPeakDb = m_eqMeter.peakDb.load(std::memory_order_relaxed);
    out.eqAvgDb = m_eqMeter.avgDb.load(std::memory_order_relaxed);
    out.levelerPeakDb = m_levelerMeter.peakDb.load(std::memory_order_relaxed);
    out.levelerAvgDb = m_levelerMeter.avgDb.load(std::memory_order_relaxed);
    out.levelerGainDb = m_levelerGainDb.load(std::memory_order_relaxed);
    return out;
}

void VoiceTxChain::applyMicGain(float* mono, float gain) const noexcept
{
    if (gain == 0.0f) {
        std::fill_n(mono, m_blockFrames, 0.0f);
        return;
    }
    if (std::abs(gain - 1.0f) > 1e-4f) {
        for (int i = 0; i < m_blockFrames; ++i) {
            mono[i] *= gain;
        }
    }
    // One bad sample would stay in the EQ and the leveler.
    for (int i = 0; i < m_blockFrames; ++i) {
        if (!std::isfinite(mono[i])) {
            mono[i] = 0.0f;
        }
    }
}

void VoiceTxChain::runEq(float* mono, bool on) noexcept
{
    if (m_eqNext == nullptr && m_eqPending.load(std::memory_order_relaxed) != nullptr) {
        m_eqNext = m_eqPending.exchange(nullptr, std::memory_order_acquire);
        m_eqNextFrames = 0;
    }
    if (m_eqNext != nullptr && m_eqClear) {
        switchToNextEq();
    }
    if (!on) {
        clearEqHistory();
        return;
    }
    if (m_eqActive == nullptr) {
        return;
    }

    m_eqActive->run(mono);
    if (m_eqNext != nullptr) {
        m_eqNext->run(mono);
        m_eqNextFrames += m_blockFrames;
    }
    m_eqClear = false;

    const std::vector<double>& out = m_eqActive->buffer;
    for (int i = 0; i < m_blockFrames; ++i) {
        const float value = static_cast<float>(out[2 * static_cast<std::size_t>(i)]);
        mono[i] = std::isfinite(value) ? value : 0.0f;
    }

    // The new filter takes over once it has heard as much as it can hold, so
    // the change leaves no gap in the voice.
    if (m_eqNext != nullptr && m_eqNextFrames >= m_eqNext->nc) {
        switchToNextEq();
    }
}

void VoiceTxChain::clearEqHistory() noexcept
{
    if (m_eqClear) {
        return;
    }
    if (m_eqNext != nullptr) {
        switchToNextEq();
    }
#ifdef HAVE_WDSP
    flush_eqp(m_eqActive->eqp);
#endif
    m_eqClear = true;
}

void VoiceTxChain::switchToNextEq() noexcept
{
    EqFilter* const old = m_eqActive;
    m_eqActive = m_eqNext;
    m_eqNext = nullptr;
    if (old != nullptr) {
        // The setters only ever take the whole list, so this repeats at most
        // once for each time they do.
        old->nextRetired = m_eqRetired.load(std::memory_order_relaxed);
        while (!m_eqRetired.compare_exchange_weak(old->nextRetired, old, std::memory_order_release,
                                                  std::memory_order_relaxed)) {
        }
    }
}

// The leveler from TxWorkerThread::dispatchOneBlock's RADE path, its
// arithmetic unchanged. Returns the gain it applied.
double VoiceTxChain::runLeveler(float* mono) noexcept
{
    double applied = 1.0;
    // Step B: one-pole peak-tracking AGC.
    // Target peak ~= -9 dBFS = 10^(-9/20) ≈ 0.3548.
    // Attack: instant (peak goes up immediately so transients
    //         don't clip mid-block).
    // Release: per Lev_Decay ms (K1 default 100 ms).
    // Max gain: per Lev_MaxGain dB (K1 default 15 dB).
    constexpr float kTargetPeak = 0.3548f;  // -9 dBFS
    const int decayMs = m_levelerDecayMs.load(std::memory_order_relaxed);
    const float maxGdb = m_levelerMaxGainDb.load(std::memory_order_relaxed);
    const float blockTimeMs =
        1000.0f * m_blockFrames / static_cast<float>(m_sampleRate);  // ~1.33 ms
    const float release = std::exp(
        -blockTimeMs / std::max(1.0f, static_cast<float>(decayMs)));

    float blockPeak = 0.0f;
    for (int i = 0; i < m_blockFrames; ++i) {
        const float a = std::abs(mono[i]);
        if (a > blockPeak) { blockPeak = a; }
    }
    if (blockPeak > m_levelerPeakEnv) {
        m_levelerPeakEnv = blockPeak;  // instant attack
    } else {
        m_levelerPeakEnv =
            m_levelerPeakEnv * release
            + blockPeak * (1.0f - release);
    }
    if (m_levelerPeakEnv > 1e-5f) {
        const float maxGainLin = std::pow(10.0f, maxGdb / 20.0f);
        const float desiredGain = kTargetPeak / m_levelerPeakEnv;
        const float clampedGain = std::min(desiredGain, maxGainLin);
        if (std::abs(clampedGain - 1.0f) > 1e-4f) {
            for (int i = 0; i < m_blockFrames; ++i) {
                mono[i] *= clampedGain;
            }
            applied = static_cast<double>(clampedGain);
        }
    }
    return applied;
}

// From TAPR WDSP meter.c xmeter [@92e842f], on the I leg alone: a voice
// block has no Q leg.
void VoiceTxChain::measure(Meter& meter, const float* mono) const noexcept
{
    double np = 0.0;
    for (int i = 0; i < m_blockFrames; ++i) {
        const double sample = static_cast<double>(mono[i]);
        const double smag = sample * sample;
        // NereusSDR: a non-finite sample decays the average and peak but is not added (see the note at the top).
        // (the note is in third_party/wdsp/src/meter.c)
        if (!std::isfinite(smag)) {
            meter.avg *= m_meterMultAverage;
            meter.peak *= m_meterMultPeak;
            continue;
        }
        meter.avg = meter.avg * m_meterMultAverage + (1.0 - m_meterMultAverage) * smag;
        meter.peak *= m_meterMultPeak;
        if (smag > np) { np = smag; }
    }
    if (np > meter.peak) { meter.peak = np; }
    meter.avgDb.store(10.0 * std::log10(meter.avg + 1.0e-40), std::memory_order_relaxed);
    meter.peakDb.store(10.0 * std::log10(meter.peak + 1.0e-40), std::memory_order_relaxed);
}

// From TAPR WDSP meter.c flush_meter [@92e842f]
void VoiceTxChain::clearMeter(Meter& meter) noexcept
{
    meter.avg = 0.0;
    meter.peak = 0.0;
    meter.avgDb.store(kMeterOffDb, std::memory_order_relaxed);
    meter.peakDb.store(kMeterOffDb, std::memory_order_relaxed);
}

}  // namespace NereusSDR
