// no-port-check: NereusSDR-original receive noise-floor gate and display shaper.
// WD5Y receive-only RX Noise Floor contribution (2026-12-29).
#include "RxNoiseFloor.h"

#include <algorithm>

namespace NereusSDR {

namespace {

constexpr double kPowerFloor = 1e-20;

double toDb(double power)
{
    return 10.0 * std::log10(std::max(power, kPowerFloor));
}

double step(double dt, double tau)
{
    if (tau <= 0.0) {
        return 1.0;
    }
    return 1.0 - std::exp(-dt / tau);
}

std::uint64_t field(int value, int lo, int hi)
{
    return static_cast<std::uint64_t>(std::clamp(value, lo, hi) - lo);
}

}  // namespace

std::uint64_t RxNoiseFloorParams::pack() const noexcept
{
    std::uint64_t w = 0;
    w |= on ? 1u : 0u;
    w |= stationPresent ? 2u : 0u;
    w |= static_cast<std::uint64_t>(resetCount & kResetCountMask) << 3;
    w |= field(depthDb, RxNoiseFloor::kDepthMinDb, RxNoiseFloor::kDepthMaxDb) << 8;
    w |= field(thresholdDb, RxNoiseFloor::kThresholdMinDb,
               RxNoiseFloor::kThresholdMaxDb) << 16;
    w |= field(band, RxNoiseFloor::kBandMin, RxNoiseFloor::kBandMax) << 24;
    return w;
}

RxNoiseFloorParams RxNoiseFloorParams::unpack(std::uint64_t w) noexcept
{
    RxNoiseFloorParams p;
    p.on = (w & 1u) != 0;
    p.stationPresent = (w & 2u) != 0;
    p.resetCount = static_cast<int>((w >> 3) & static_cast<std::uint64_t>(kResetCountMask));
    p.depthDb = static_cast<int>((w >> 8) & 0xFFu) + RxNoiseFloor::kDepthMinDb;
    p.thresholdDb = static_cast<int>((w >> 16) & 0xFFu)
        + RxNoiseFloor::kThresholdMinDb;
    p.band = static_cast<int>((w >> 24) & 0x1Fu) + RxNoiseFloor::kBandMin;
    return p;
}

namespace {

double shapedWithOffset(double dbm, double floorDbm, int thresholdDb,
                        double offsetDb) noexcept
{
    if (!std::isfinite(dbm) || dbm <= -300.0) {
        return dbm;
    }
    if (!std::isfinite(floorDbm) || floorDbm <= -300.0) {
        return dbm;
    }
    const int threshold = std::clamp(thresholdDb, RxNoiseFloor::kThresholdMinDb,
                                     RxNoiseFloor::kThresholdMaxDb);
    // Below the threshold the full chosen offset is shown; across the
    // knee it lifts smoothly to the true reading so a real signal is
    // never scaled.
    const double above = (dbm - floorDbm - static_cast<double>(threshold))
        / RxNoiseFloor::kKneeDb;
    const double t = std::clamp(above, 0.0, 1.0);
    return dbm - offsetDb * (1.0 - t);
}

}  // namespace

double RxNoiseFloor::shapedDisplayDbm(double dbm, double floorDbm,
                                      int thresholdDb, int depthDb) noexcept
{
    if (!std::isfinite(dbm) || dbm <= -300.0) {
        return dbm;
    }
    if (!std::isfinite(floorDbm) || floorDbm <= -300.0) {
        return dbm;
    }
    const int depth = std::clamp(depthDb, kDepthMinDb, kDepthMaxDb);
    if (depth <= 0) {
        return dbm;
    }
    return shapedWithOffset(dbm, floorDbm, thresholdDb,
                            static_cast<double>(depth));
}

double RxNoiseFloor::shapedDisplayDbmToFloor(double dbm, double floorDbm,
                                             int thresholdDb,
                                             double targetFloorDbm) noexcept
{
    if (!std::isfinite(dbm) || dbm <= -300.0) {
        return dbm;
    }
    if (!std::isfinite(floorDbm) || floorDbm <= -300.0) {
        return dbm;
    }
    if (!std::isfinite(targetFloorDbm)) {
        return dbm;
    }
    return shapedWithOffset(dbm, floorDbm, thresholdDb,
                            floorDbm - targetFloorDbm);
}

void RxNoiseFloor::clearAudioState()
{
    m_ring.fill(0.0f);
    m_writeFrame = 0;
    m_env = 0.0;
    m_warmupLeft = 0.020;
    m_floorDb = -200.0;
    m_gainDb = 0.0;
    m_holdLeft = 0.0;
    m_open = false;
    m_relearnLeft = 0.0;
    m_publishedGain.store(0.0f, std::memory_order_relaxed);
}

bool RxNoiseFloor::savedBandFloorDb(int band, double& floorDb) const noexcept
{
    if (band < kBandMin || band > kBandMax) {
        return false;
    }
    const size_t i = static_cast<size_t>(band - kBandMin);
    if (!m_bandFloorSet[i].load(std::memory_order_acquire)) {
        return false;
    }
    const double value = m_bandFloorDb[i].load(std::memory_order_acquire);
    if (!std::isfinite(value) || value <= -190.0) {
        return false;
    }
    floorDb = value;
    return true;
}

void RxNoiseFloor::seedBandFloorDb(int band, double floorDb) noexcept
{
    if (band < kBandMin || band > kBandMax
        || !std::isfinite(floorDb) || floorDb <= -190.0 || floorDb >= -10.0) {
        return;
    }
    const size_t i = static_cast<size_t>(band - kBandMin);
    m_bandFloorDb[i].store(floorDb, std::memory_order_release);
    m_bandFloorSet[i].store(true, std::memory_order_release);
}

void RxNoiseFloor::rememberBandFloor()
{
    if (m_band >= kBandMin && m_band <= kBandMax
        && std::isfinite(m_floorDb) && m_floorDb > -190.0) {
        const size_t i = static_cast<size_t>(m_band - kBandMin);
        m_bandFloorDb[i].store(m_floorDb, std::memory_order_release);
        m_bandFloorSet[i].store(true, std::memory_order_release);
    }
}

void RxNoiseFloor::restoreBandFloor(int band)
{
    m_band = std::clamp(band, kBandMin, kBandMax);
    double saved = 0.0;
    if (savedBandFloorDb(m_band, saved)) {
        m_floorDb = saved;
        m_warmupLeft = 0.0;
        m_relearnLeft = kBandRelearnSec;
    }
}

void RxNoiseFloor::reset()
{
    clearAudioState();
    m_active = false;
}

void RxNoiseFloor::resetForTransmit()
{
    // Drop any delayed samples so nothing from before the over leaks out
    // after it; the next RX block starts with a fresh floor.
    reset();
}

void RxNoiseFloor::process(float* x, int frames, double sampleRate,
                           const RxNoiseFloorParams& params)
{
    const int depth = std::clamp(params.depthDb, kDepthMinDb, kDepthMaxDb);
    if (!params.on || depth <= 0) {
        if (m_active || m_seenReset >= 0) {
            reset();
        }
        m_seenReset = -1;
        return;
    }
    if (x == nullptr || frames <= 0 || sampleRate <= 0.0) {
        return;
    }
    if (!m_active || params.resetCount != m_seenReset) {
        if (m_active) {
            rememberBandFloor();
        }
        clearAudioState();
        m_seenReset = params.resetCount & RxNoiseFloorParams::kResetCountMask;
        m_active = true;
        restoreBandFloor(params.band);
    } else if (params.band != m_band) {
        rememberBandFloor();
        clearAudioState();
        restoreBandFloor(params.band);
    }

    const double sr = sampleRate;
    const double dt = 1.0 / sr;
    const int look = std::clamp(static_cast<int>(std::lround(kLookaheadSec * sr)),
                                1, kMaxLookaheadFrames);
    const int threshold = std::clamp(params.thresholdDb, kThresholdMinDb,
                                      kThresholdMaxDb);
    const double attackDet = step(dt, kDetectorAttackMs / 1000.0);
    const double releaseDet = step(dt, kDetectorReleaseMs / 1000.0);
    const double noiseFall = step(dt, kNoiseFallTauSec);
    const double gainAttack = step(dt, kAttackMs / 1000.0);
    const double gainRelease = step(dt, kReleaseMs / 1000.0);
    const double holdSec = kHoldMs / 1000.0;

    for (int done = 0; done < frames;) {
        const int n = std::min(kChunkFrames, frames - done);
        for (int i = 0; i < n; ++i) {
            const int idx = (done + i) * 2;
            double inL = static_cast<double>(x[idx]);
            double inR = static_cast<double>(x[idx + 1]);
            if (!std::isfinite(inL)) { inL = 0.0; }
            if (!std::isfinite(inR)) { inR = 0.0; }

            // Detector reads the incoming (future) audio.
            const double power = std::max(inL * inL, inR * inR);
            if (power > m_env) {
                m_env += attackDet * (power - m_env);
            } else {
                m_env += releaseDet * (power - m_env);
            }
            const double detDb = toDb(m_env);
            if (m_warmupLeft > 0.0) {
                m_warmupLeft = std::max(0.0, m_warmupLeft - dt);
            }
            // Ignore digital silence while learning the floor: a zero at
            // start-up must not pin the floor at -200 dBFS and hold the
            // gate open forever. Wait for the detector envelope to settle
            // first, and do not learn a loud signal as the noise floor.
            const bool audible = detDb > -110.0;
            if (m_floorDb < -190.0) {
                if (audible && m_warmupLeft <= 0.0 && detDb <= -35.0) {
                    m_floorDb = detDb;
                    m_open = false;
                    m_holdLeft = 0.0;
                }
            } else if (audible) {
                if (detDb < m_floorDb) {
                    m_floorDb += noiseFall * (detDb - m_floorDb);
                } else {
                    const bool nearFloor = detDb
                        < m_floorDb + static_cast<double>(threshold) + 3.0;
                    // With no station present, keep following a slow noise
                    // rise (band opening, time of day). A detected station
                    // holds the floor so a carrier is never learned as noise.
                    const bool canRise = nearFloor || !params.stationPresent;
                    if (canRise) {
                        const double rise = (m_relearnLeft > 0.0 && !params.stationPresent)
                            ? kBandRelearnRiseDbPerSec : kNoiseRiseDbPerSec;
                        m_floorDb = std::min(detDb, m_floorDb + rise * dt);
                    }
                }
            }
            if (m_relearnLeft > 0.0) {
                m_relearnLeft = std::max(0.0, m_relearnLeft - dt);
            }

            const double openThreshold = m_floorDb + static_cast<double>(threshold);
            const double closeThreshold = openThreshold - kHysteresisDb;
            if (m_floorDb < -190.0) {
                // No floor learned yet: pass audio while the detector
                // settles (the look-ahead still covers the first signal).
                m_open = true;
                m_holdLeft = holdSec;
            } else if (params.stationPresent || detDb >= openThreshold) {
                m_open = true;
                m_holdLeft = holdSec;
            } else if (m_open) {
                if (detDb >= closeThreshold) {
                    m_holdLeft = holdSec;
                } else {
                    m_holdLeft -= dt;
                    if (m_holdLeft <= 0.0) {
                        m_holdLeft = 0.0;
                        m_open = false;
                    }
                }
            }

            const double targetDb = m_open ? 0.0 : -static_cast<double>(depth);
            const double coeff = targetDb > m_gainDb ? gainAttack : gainRelease;
            m_gainDb += coeff * (targetDb - m_gainDb);

            // Delay line: write the current sample, read the sample from
            // `look` frames ago, and apply the gain already decided for it.
            const int w = m_writeFrame;
            m_ring[2 * w] = static_cast<float>(inL);
            m_ring[2 * w + 1] = static_cast<float>(inR);
            int r = w - look;
            if (r < 0) {
                r += kRingFrames;
            }
            const double gain = std::pow(10.0, m_gainDb / 20.0);
            x[idx] = static_cast<float>(static_cast<double>(m_ring[2 * r]) * gain);
            x[idx + 1] = static_cast<float>(
                static_cast<double>(m_ring[2 * r + 1]) * gain);
            m_writeFrame = (w + 1) % kRingFrames;
        }
        done += n;
    }
    rememberBandFloor();
    m_publishedGain.store(static_cast<float>(m_gainDb), std::memory_order_relaxed);
}

}  // namespace NereusSDR
