// SPDX-License-Identifier: GPL-3.0-or-later
// NereusSDR offline TX comparison, 2026-12-17, J.J. Boyd with OpenAI Codex.
// no-port-check: Original driver for the public RADE API and an unmodified,
// external FreeDV backend. Run via check-rade-narrowband.py.
#include "rade_api.h"
#include "rade_speech.h"
#include "RADEFeatureExpander.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string_view>
#include <vector>

namespace {
// Test the same real float signal as RadeChannel::encodeSpeechLocked,
// without a sound device, quantization, WDSP or radio resampling.
bool appendSignal(std::vector<RADE_COMP>& air, const std::vector<RADE_COMP>& signal, int count)
{
    if (count <= 0 || static_cast<size_t>(count) > signal.size()) {
        return false;
    }
    for (int i = 0; i < count; ++i) {
        if (!std::isfinite(signal[i].real)) {
            return false;
        }
        air.push_back({signal[i].real, 0.0f});
    }
    return true;
}

// Use separate TX and RX contexts. From rade_c src/rade_api.h:133-162 and
// src/rade_speech.h:116-132 [@aae32b9], consume variable-length modem input
// and send decoded speech to the measurement script before playback gain.
bool receive(std::vector<RADE_COMP>& air, int flags)
{
    char weights[] = "built-in";
    std::unique_ptr<rade, decltype(&rade_close)> rx(rade_open(weights, flags), rade_close);
    std::unique_ptr<rade_speech_dec, decltype(&rade_speech_dec_close)> decoder(
        rade_speech_dec_open(), rade_speech_dec_close);
    if (!rx || !decoder) {
        return false;
    }
    std::fprintf(stderr, "air %zu\n", air.size());
    air.resize(air.size() + RADE_MODEM_SAMPLE_RATE); // one quiet second to drain
    std::vector<float> features(rade_n_features_in_out(rx.get()));
    std::vector<float> bits(rade_n_eoo_bits(rx.get()));
    bool locked = false;
    int lastParity = -1;
    int changes = 0;
    int symbol = 0;
    size_t cursor = 0;
    while (cursor < air.size()) {
        const int need = rade_nin(rx.get());
        if (need <= 0 || need > rade_nin_max(rx.get())) {
            return false;
        }
        if (static_cast<size_t>(need) > air.size() - cursor) {
            break;
        }
        int end = 0;
        const int count = rade_rx(rx.get(), features.data(), &end,
                                  bits.empty() ? nullptr : bits.data(), air.data() + cursor);
        if (count < 0 || static_cast<size_t>(count) > features.size()
            || count % RADE_SPEECH_NB_FEATURES != 0) {
            return false;
        }
        if (end) {
            std::fprintf(stderr, "end %d\n", symbol);
        }
        const bool sync = rade_sync(rx.get()) != 0;
        if (sync && !locked) {
            lastParity = -1;
            std::fprintf(stderr, "lock %d\n", symbol);
        }
        locked = sync;
        // rade_c src/rade_rx_v2.c:408-423 [@aae32b9] selects the stronger
        // odd/even frame alignment. Count changes within a lock interval.
        if (count > 0 && locked && (flags & RADE_MODE_V2) != 0) {
            const int parity = symbol % 2;
            if (lastParity >= 0 && lastParity != parity) {
                ++changes;
            }
            lastParity = parity;
        }
        for (int i = 0; i < count; i += RADE_SPEECH_NB_FEATURES) {
            std::array<float, RADE_SPEECH_FRAME_SAMPLES> pcm{};
            rade_speech_dec_frame(decoder.get(), features.data() + i, pcm.data());
            if (std::fwrite(pcm.data(), sizeof(float), pcm.size(), stdout) != pcm.size()) {
                return false;
            }
        }
        cursor += need;
        ++symbol;
    }
    std::fprintf(stderr, "parity %d\n", changes);
    return true;
}
} // namespace

int main(int argc, char** argv)
{
    if (argc != 3) {
        return 1;
    }
    const std::string_view mode(argv[1]);
    const std::string_view condition(argv[2]);
    if ((mode != "V1" && mode != "V2") || (condition != "plain" && condition != "predict")) {
        return 1;
    }

    // Same feature boundary as RadeChannel::encodeSpeechLocked on the Core. The speech
    // frames and the modem frame size come from rade_c src/rade_speech.h:80-86,
    // src/rade_api.h:102-107,124-149 [@aae32b9].
    char weights[] = "built-in";
    const int flags = mode == "V2" ? RADE_MODE_V2 : 0;
    std::vector<RADE_COMP> air;
    std::unique_ptr<rade, decltype(&rade_close)> modem(
        rade_open(weights, flags), rade_close);
    std::unique_ptr<rade_speech_enc, decltype(&rade_speech_enc_close)> encoder(
        rade_speech_enc_open(), rade_speech_enc_close);
    if (!modem || !encoder) {
        return 1;
    }
    const int features = rade_n_features_in_out(modem.get());
    if (features <= 0 || features % RADE_SPEECH_NB_FEATURES != 0) {
        return 1;
    }
    std::vector<float> block(features);
    std::vector<RADE_COMP> signal(std::max(rade_n_tx_out(modem.get()),
                                           rade_n_tx_eoo_out(modem.get())));
    std::array<int16_t, RADE_SPEECH_FRAME_SAMPLES> pcm{};
    RADEFeatureExpander predictor;
    int pending = 0;
    while (std::fread(pcm.data(), sizeof(pcm[0]), pcm.size(), stdin) == pcm.size()) {
        float* frame = block.data() + pending;
        rade_speech_enc_frame(encoder.get(), pcm.data(), frame);
        // FreeDV backend src/pipeline/RADETransmitStep.cpp:195-212 [@8fbef7e]
        // places prediction after speech analysis. Each run is a fresh over.
        if (condition == "predict") {
            predictor.process(frame);
        }
        pending += RADE_SPEECH_NB_FEATURES;
        if (pending == features) {
            if (!appendSignal(air, signal, rade_tx(modem.get(), signal.data(), block.data()))) {
                return 1;
            }
            pending = 0;
        }
    }
    if (std::ferror(stdin) || pending != 0) {
        return 1;
    }
    if (!appendSignal(air, signal, rade_tx_eoo(modem.get(), signal.data()))) {
        return 1;
    }
    modem.reset();
    return receive(air, flags) ? 0 : 1;
}
