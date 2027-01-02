// NereusSDR receive-only RADE selection, J.J. Boyd (KG4VCF), 2026-12-17.
// AI-assisted implementation via OpenAI Codex. GPL-3.0-or-later.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <memory>
#include <vector>
#include <QByteArray>

extern "C" {
#include "rade_api.h"
}

namespace NereusSDR {

// Decoder worker only. The primary modem remains the operator's TX choice.
// Feed independent, correctly oriented, real sidebands at RADE_MODEM_SAMPLE_RATE.
// As in freedv-backend RADEReceiveStep.cpp:198-244,298 [@da56fe3], drain
// variable nin frames and send only valid features to the speech decoder.
// Unlike a single-mode receiver, withhold speech until orientation is credible.
class RadeAutoReceiver {
    // Nereus acquisition policy, measured with real/mirrored V1 and V2
    // speech. A reversed V2 stream can stay synced with excellent SNR.
    // Test the alternate orientation of the SAME passband as a veto.
    // The sign of the BPSK data is arbitrary, its magnitude is useful.
    // rade_c src/rade_api.h:154-208, src/rade_rx_v2.c:405-446 [@aae32b9].
    static constexpr int kLockSamples = RADE_MODEM_SAMPLE_RATE;
    static constexpr float kV1MinSnr = -4.0f;
    static constexpr float kMinSymbol = 0.80f;
    static constexpr float kMargin = 0.10f;
    struct Trial {
        std::unique_ptr<rade, decltype(&rade_close)> modem{nullptr, rade_close};
        std::vector<float> features;
        std::vector<float> bits;
        std::vector<RADE_COMP> samples;
        int locked = 0;
        int outputs = 0;
        double confidence = 0;
        double snr = 0;
        int phase = 0;
        bool v2 = false;

        void open(bool second)
        {
            v2 = second;
            // rade_c src/rade_api.c:58-78 [@aae32b9], built-in weights.
            char model[] = "dummy";
            modem.reset(rade_open(model, RADE_USE_C_ENCODER | RADE_USE_C_DECODER
                                          | RADE_VERBOSE_0 | (v2 ? RADE_MODE_V2 : 0)));
            if (modem) {
                features.resize(rade_n_features_in_out(modem.get()));
                bits.resize(rade_n_eoo_bits(modem.get()));
                samples.reserve(rade_nin_max(modem.get()));
            }
        }

        // Return true when a previously selected modem loses sync or ends.
        bool feed(const float* input, int count, bool invert, QByteArray* speech, QByteArray* text,
                  std::vector<float>* symbols)
        {
            auto* rx = modem.get();
            if (!rx) { return false; }
            // 2*cos(2*pi*3000*n/8000) mirrors the real passband about
            // 1500 Hz (rade_c src/rade_v2_ofdm.c:51-58 [@aae32b9]).
            // The modem input filter rejects the higher mixing product.
            constexpr float kRootTwo = 1.41421356237f;
            constexpr std::array<float, 8> kMirror{2,-kRootTwo,0,kRootTwo,-2,kRootTwo,0,-kRootTwo};
            while (count > 0) {
                const int needed = rade_nin(rx) - int(samples.size());
                if (needed <= 0) { return true; }
                const int take = std::min(count, needed);
                for (int i = 0; i < take; ++i) {
                    samples.push_back({invert ? input[i] * kMirror[phase] : input[i], 0});
                    phase = (phase + 1) % kMirror.size();
                }
                input += take;
                count -= take;
                if (take < needed) { break; }
                int end = 0;
                const int frames = int(samples.size());
                const int n = rade_rx(rx, features.data(), &end, bits.empty() ? nullptr : bits.data(), samples.data());
                samples.clear();
                if (end && text && !bits.empty()) {
                    text->append(reinterpret_cast<const char*>(bits.data()), bits.size() * sizeof(float));
                }
                // The V2 text of the selected modem, for the caller's decoder.
                // From freedv-backend src/pipeline/RADEReceiveStep.cpp:253-267
                // [@0612054]: one symbol for each rade_rx that gave features.
                if (v2 && symbols && n > 0) {
                    symbols->push_back(rade_rx_get_data_symbol(rx));
                }
                const float estimate = rade_snrdB_3k_est(rx);
                if (end || !rade_sync(rx) || rade_mistune(rx) || !std::isfinite(estimate)) {
                    locked = outputs = 0;
                    confidence = snr = 0;
                    if (speech) { return true; }
                    continue;
                }
                if (speech) {
                    if (n > 0) {
                        speech->append(reinterpret_cast<const char*>(features.data()), n * sizeof(float));
                    }
                    continue;
                }
                // Keep roughly one second of evidence, including parity
                // symbols that do not produce a speech frame.
                if (locked >= kLockSamples * 2) {
                    locked /= 2;
                    snr *= 0.5;
                    confidence *= 0.5;
                    outputs /= 2;
                }
                locked += frames;
                snr += estimate * frames;
                if (n > 0) {
                    ++outputs;
                    if (v2) {
                        confidence += std::min(std::abs(rade_rx_get_data_symbol(rx)), 1.0f);
                    }
                }
            }
            return false;
        }
        double quality() const { return outputs ? confidence / outputs : 0; }
    };
    struct Candidate {
        bool upper;
        Trial direct;
        Trial reversed;
        bool credible() const
        {
            if (direct.locked < kLockSamples || direct.outputs < 3) { return false; }
            if (!direct.v2) { return direct.snr / direct.locked >= kV1MinSnr; }
            if (!reversed.modem || direct.quality() < kMinSymbol) { return false; }
            return reversed.outputs < 3 || direct.quality() > reversed.quality() + kMargin;
        }
    };
    std::vector<Candidate> m_candidates;
    Candidate* m_selected{nullptr};
    int m_policy;
    bool m_restart{false};

    void startSearch()
    {
        m_candidates.clear();
        m_selected = nullptr;
        m_restart = false;
        const int version = (m_policy - 1) / 3;
        const int sideband = (m_policy - 1) % 3;
        for (int v : {1, 2}) {
            if (version && version != v) { continue; }
            for (int side : {1, 2}) {
                if (sideband && sideband != side) { continue; }
                auto& candidate = m_candidates.emplace_back();
                candidate.upper = side == 1;
                candidate.direct.open(v == 2);
                if (v == 2) { candidate.reversed.open(true); }
            }
        }
    }

public:
    explicit RadeAutoReceiver(int policy) : m_policy(policy)
    {
        m_candidates.reserve(4);
        startSearch();
    }

    // text: a selected V1 modem's end-of-over bits. symbols: a selected V2
    // modem's data symbols. When version() is no longer 2 afterward, the text
    // those belong to has ended.
    void process(const float* upper, const float* lower, int count, QByteArray& features, QByteArray& text,
                 std::vector<float>& symbols)
    {
        if (m_restart) { startSearch(); }
        if (m_selected) {
            if (m_selected->direct.feed(m_selected->upper ? upper : lower, count, false, &features, &text,
                                          &symbols)) {
                m_selected = nullptr;
                m_restart = true;
            }
            return;
        }
        Candidate* winner = nullptr;
        int matches = 0;
        for (auto& candidate : m_candidates) {
            const auto* input = candidate.upper ? upper : lower;
            candidate.direct.feed(input, count, false, nullptr, nullptr, nullptr);
            candidate.reversed.feed(input, count, true, nullptr, nullptr, nullptr);
            if (candidate.credible()) {
                winner = &candidate;
                ++matches;
            }
        }
        if (matches != 1) { return; }
        // A periodic V2 input can also produce a weak but sustained V1
        // sync. Even when V2 orientation is ambiguous, a stronger V2
        // lock on that passband rules out a confident V1 decision.
        if (!winner->direct.v2) {
            for (const auto& candidate : m_candidates) {
                if (candidate.upper == winner->upper && candidate.direct.v2
                    && candidate.direct.locked >= kLockSamples
                    && candidate.direct.snr / candidate.direct.locked
                        > winner->direct.snr / winner->direct.locked) {
                    return;
                }
            }
        }
        m_selected = winner;
    }
    rade* modem() const { return m_selected ? m_selected->direct.modem.get() : nullptr; }
    int version() const { return m_selected ? (m_selected->direct.v2 ? 2 : 1) : 0; }
    bool upper() const { return m_selected && m_selected->upper; }
};

} // namespace NereusSDR
