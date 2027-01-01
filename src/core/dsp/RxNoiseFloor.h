// no-port-check: NereusSDR-original receive noise-floor gate and display shaper.
#pragma once

// =================================================================
// src/core/dsp/RxNoiseFloor.h  (NereusSDR)
// =================================================================
//
// WD5Y receive-only RX Noise Floor contribution (2026-12-29), offered
// upstream for review by J.J. Boyd and NereusSDR contributors. The
// receive-leveler and station-gate patterns it cooperates with are the
// existing NereusSDR originals by Brian Sutton (W4KZO), J.J. Boyd (KG4VCF)
// and contributors.
//
// Receive-only noise-floor mode. Two cooperating parts:
//   * a look-ahead downward expander runs on the local RX audio after
//     RX Leveler and before the speaker/remote mix. The receiver taps
//     (VAX, TCI, decoders) still receive the plain block, so audio
//     detection is never disabled. While the audio is at or near the
//     learned noise floor the gain is pulled down by `depthDb`; when a
//     signal arrives the gain returns to 0 dB and stays there through
//     the pauses in speech/CW.
//   * `shapedDisplayDbm` is the same presentation rule for the
//     panadapter and S-meter: readings at the noise floor are shown
//     `depthDb` lower, rising smoothly to the true value once a signal
//     is above the floor + threshold.
//
// The expander delays its output by the look-ahead window (10 ms at
// 48 kHz). The detector reads the incoming (future) audio, so the gate
// is already open before the first sample of a signal reaches the
// output; no syllable or CW element is clipped. Hold and release are
// smooth, and attenuation is capped by `depthDb` so a weak signal is
// never fully removed.
// =================================================================

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace NereusSDR {

struct RxNoiseFloorParams {
    bool on{false};
    // RF-aware keep-open: the panadapter/passband station check sees a
    // station above the noise, so the audio returns to unity even if its
    // own audio detector has not crossed the threshold yet.
    bool stationPresent{false};
    int  depthDb{18};
    int  thresholdDb{6};
    int  resetCount{0};
    // Ham/WWL band id (models/Band.h Band enum, 0..27). The gate keeps a
    // separate learned quiet floor per band so a band change starts from that
    // band's baseline instead of the previous band's noise.
    int  band{0};
    static constexpr int kResetCountMask = 0x1F;

    bool operator==(const RxNoiseFloorParams&) const = default;

    std::uint64_t pack() const noexcept;
    static RxNoiseFloorParams unpack(std::uint64_t word) noexcept;
};

class RxNoiseFloor {
public:
    static constexpr int kDepthMinDb = 0;
    static constexpr int kDepthMaxDb = 40;
    static constexpr int kDefaultDepthDb = 18;
    static constexpr int kThresholdMinDb = 2;
    static constexpr int kThresholdMaxDb = 20;
    static constexpr int kDefaultThresholdDb = 6;
    static constexpr int kBandMin = 0;
    static constexpr int kBandMax = 27;
    static constexpr int kBandCount = kBandMax - kBandMin + 1;
    // After a band or receiver reset, allow the restored floor to adapt to
    // the current noise (band opening, time of day, filter width) faster
    // while no station is present.
    static constexpr double kBandRelearnSec = 2.5;
    static constexpr double kBandRelearnRiseDbPerSec = 8.0;

    // Look-ahead and envelope constants. 10 ms is long enough to open a
    // 1 ms attack fully before the first sample of a signal leaves the
    // delay line, and short enough to be inaudible as latency.
    static constexpr double kLookaheadSec = 0.010;
    static constexpr int    kMaxLookaheadFrames = 1024;
    static constexpr double kAttackMs = 1.0;
    static constexpr double kReleaseMs = 120.0;
    static constexpr double kDetectorAttackMs = 2.0;
    static constexpr double kDetectorReleaseMs = 80.0;
    static constexpr double kHoldMs = 250.0;
    static constexpr double kHysteresisDb = 2.0;
    static constexpr double kNoiseFallTauSec = 0.03;
    static constexpr double kNoiseRiseDbPerSec = 1.5;
    static constexpr double kKneeDb = 3.0;

    // Display shaping for panadapter pixels and S-meter readings.
    static double shapedDisplayDbm(double dbm, double floorDbm,
                                   int thresholdDb, int depthDb) noexcept;
    // Maps noise at `floorDbm` to `targetFloorDbm` and returns smoothly to
    // the true dBm above floor + threshold. Used to align every S-meter
    // source's quiet floor with the displayed panadapter noise floor while
    // signals above the threshold stay calibrated.
    static double shapedDisplayDbmToFloor(double dbm, double floorDbm,
                                          int thresholdDb,
                                          double targetFloorDbm) noexcept;

    void reset();
    void resetForTransmit();

    // In place, interleaved stereo float32. With params.on false the
    // block is left untouched and the state is reset.
    void process(float* interleaved, int frames, double sampleRate,
                 const RxNoiseFloorParams& params);

    // Current expander gain, dB (0 when off/open).
    double gainDb() const noexcept
    {
        return static_cast<double>(m_publishedGain.load(std::memory_order_relaxed));
    }

    // Main-thread access to the per-band learned floors (atomics): seed one
    // from persisted settings before the receiver starts, and read back the
    // current learned floor for persistence.
    bool savedBandFloorDb(int band, double& floorDb) const noexcept;
    void seedBandFloorDb(int band, double floorDb) noexcept;

private:
    static constexpr int kRingFrames = 2048;
    static constexpr int kChunkFrames = 256;

    void clearAudioState();
    void rememberBandFloor();
    void restoreBandFloor(int band);

    std::array<std::atomic<double>, kBandCount> m_bandFloorDb{};
    std::array<std::atomic<bool>, kBandCount> m_bandFloorSet{};
    int    m_band{0};
    double m_relearnLeft{0.0};

    std::array<float, kRingFrames * 2> m_ring{};
    int    m_writeFrame{0};
    int    m_seenReset{-1};
    double m_env{0.0};
    double m_warmupLeft{0.0};
    double m_floorDb{-200.0};
    double m_gainDb{0.0};
    double m_holdLeft{0.0};
    bool   m_open{false};
    bool   m_active{false};
    std::atomic<float> m_publishedGain{0.0f};
};

}  // namespace NereusSDR
