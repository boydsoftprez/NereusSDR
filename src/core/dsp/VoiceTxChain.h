// no-port-check: NereusSDR-original declarations. The meter arithmetic ported
// from WDSP is in VoiceTxChain.cpp, under its upstream header.
#pragma once

// =================================================================
// src/core/dsp/VoiceTxChain.h  (NereusSDR)
// =================================================================
//
// The operator's voice on its way to a digital voice encoder: microphone
// gain, then the EQ, then the leveler, as the microphone profile sets them.
// It works on the voice before the encoder, so nothing here reshapes the
// encoded signal.
//
// The EQ is WDSP's own (third_party/wdsp/src/eq.h), one of our own beside
// the transmitter's. The leveler is the one RADE has used before its
// encoder.
//
// Threads: the setters and the destructor belong to one thread (the main
// thread). process() and reset() belong to one other (the transmit worker).
// levels() may be called from any thread. process() never allocates, never
// frees and never waits: a changed EQ is built whole on the setters' thread
// and handed over through an atomic pointer, and the old one goes back the
// same way to be built again for a later change. Planning a filter's FFTs is
// most of the work of making one, so prepareEq() makes all that a change can
// need when the radio's transmitter is opened. WDSP's filter does take a
// lock of its own as it runs; no other thread ever holds that lock, because
// a filter that has been handed over is not touched again by the setters.
//
// Modification history (NereusSDR):
//   2026-12-31 - Created by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include <atomic>
#include <memory>
#include <vector>

namespace NereusSDR {

// The level after each stage, in dB relative to full scale, with the meaning
// of WDSP's microphone, EQ and leveler meters: -400 for a stage that is off
// or has not run, and a leveler gain of 0 dB while the leveler is off.
struct VoiceTxLevels {
    double micPeakDb{-400.0};
    double micAvgDb{-400.0};
    double eqPeakDb{-400.0};
    double eqAvgDb{-400.0};
    double levelerPeakDb{-400.0};
    double levelerAvgDb{-400.0};
    double levelerGainDb{-400.0};
};

class VoiceTxChain {
public:
    // blockFrames is the size of every block process() gets, a power of two.
    VoiceTxChain(int blockFrames, int sampleRate);
    ~VoiceTxChain();

    VoiceTxChain(const VoiceTxChain&) = delete;
    VoiceTxChain& operator=(const VoiceTxChain&) = delete;

    // 0.0 is a muted microphone: the next block is silence, with no tail
    // from the EQ.
    void setMicGain(double linear);

    void setEqRunning(bool on);
    // The arrays as WDSP and TxChannel::setTxEqProfile take them: f[0] is
    // unused, g[0] is the preamp in dB, and the points follow from [1]. q is
    // the same size (q[0] unused), or empty for a curve without Q. Until a
    // profile is set, the EQ passes the voice unchanged.
    void setEqProfile(const std::vector<double>& f, const std::vector<double>& g,
                      const std::vector<double>& q);
    // The transmitter's filter length. The transmitter runs its EQ at 96 kHz
    // and this one runs at 48 kHz, so half that length has the same detail.
    void setEqNc(int transmitterNc);
    void setEqMp(bool minimumPhase);
    void setEqCtfmode(int mode);
    void setEqWintype(int wintype);
    // Plans the EQ's filters ahead of the first change (see above).
    void prepareEq();

    void setLevelerOn(bool on);
    void setLevelerMaxGainDb(double dB);
    void setLevelerDecayMs(int ms);

    // One block in place. A block of any other size than blockFrames comes
    // back silent.
    void process(float* mono, int frames) noexcept;
    // Start of an over: no tail, leveler state or reading from the last one.
    void reset() noexcept;

    VoiceTxLevels levels() const noexcept;

private:
    struct EqFilter;

    // One stage's running average and peak (power), as WDSP's METER.
    struct Meter {
        double avg{0.0};
        double peak{0.0};
        std::atomic<double> avgDb{-400.0};
        std::atomic<double> peakDb{-400.0};
    };

    // Setters' thread.
    void eqSettingChanged();
    void rebuildEq();
    bool canRunEq() const noexcept;
    std::unique_ptr<EqFilter> makeEq() const;
    void collectRetiredEqs();

    // process() thread.
    void applyMicGain(float* mono, float gain) const noexcept;
    void runEq(float* mono, bool on) noexcept;
    void clearEqHistory() noexcept;
    void switchToNextEq() noexcept;
    double runLeveler(float* mono) noexcept;
    void measure(Meter& meter, const float* mono) const noexcept;
    static void clearMeter(Meter& meter) noexcept;

    const int m_blockFrames;
    const int m_sampleRate;

    // Written by the setters, read by process().
    std::atomic<float> m_micGain{1.0f};
    std::atomic<bool> m_eqRunning{false};
    std::atomic<bool> m_levelerOn{true};
    std::atomic<float> m_levelerMaxGainDb{15.0f};
    std::atomic<int> m_levelerDecayMs{100};

    // Setters' thread only. The defaults are the transmitter's own EQ
    // (third_party/wdsp/src/TXA.c create_eqp: 16384 at 96 kHz, minimum
    // phase, cutoff mode 0, window 2).
    std::vector<double> m_eqF;
    std::vector<double> m_eqG;
    std::vector<double> m_eqQ;
    int m_eqNc{8192};
    bool m_eqMp{true};
    int m_eqCtfmode{0};
    int m_eqWintype{2};
    bool m_eqStale{true};  // the settings changed since the last build
    std::vector<std::unique_ptr<EqFilter>> m_eqSpare;  // in nobody's use

    // The handover. m_eqPending: setters to process(). m_eqRetired: a list
    // of finished filters, process() to setters.
    std::atomic<EqFilter*> m_eqPending{nullptr};
    std::atomic<EqFilter*> m_eqRetired{nullptr};

    // process() thread only.
    EqFilter* m_eqActive{nullptr};
    EqFilter* m_eqNext{nullptr};  // fed beside the active one until it is full
    int m_eqNextFrames{0};
    bool m_eqClear{true};         // the active filter holds no past audio
    float m_levelerPeakEnv{0.0f};
    double m_meterMultAverage{0.0};
    double m_meterMultPeak{0.0};
    Meter m_micMeter;
    Meter m_eqMeter;
    Meter m_levelerMeter;
    std::atomic<double> m_levelerGainDb{-400.0};
};

}  // namespace NereusSDR
