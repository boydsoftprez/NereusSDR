// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// no-port-check: NereusSDR-original offline mic replay driver.
// Modification history (NereusSDR):
//   2026-12-17 — J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "core/RadeTxConditioner.h"
#include "core/audio/RadeTxFilters.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <string_view>

namespace {
// Mirror TxWorkerThread::dispatchOneBlock's existing K1 profile defaults
// before its 80 Hz high pass. TxWorkerThread.h sets mic gain to 0 dB.
constexpr int kBlock = 64;
using Block = std::array<float, kBlock>;

void applyK1(Block& pcm, float& envelope)
{
    constexpr float kTargetPeak = 0.3548f;
    constexpr float kDecayMs = 100.0f;
    constexpr float kMaxGainDb = 15.0f;
    const float release = std::exp(-(1000.0f * kBlock / 48000.0f) / kDecayMs);
    float peak = 0;
    for (float x : pcm) {
        peak = std::max(peak, std::abs(x));
    }
    envelope = peak > envelope ? peak : envelope * release + peak * (1.0f - release);
    if (envelope > 1e-5f) {
        const float gain = std::min(kTargetPeak / envelope, std::pow(10.0f, kMaxGainDb / 20.0f));
        if (std::abs(gain - 1.0f) > 1e-4f) {
            for (float& x : pcm) {
                x *= gain;
            }
        }
    }
}

// Characterize the input filter only. The markers simulate continuous
// capture across PTT. This does not test the radio or the MOX state machine.
int probeEdges()
{
    NereusSDR::RadeTxHpf80 hpf;
    NereusSDR::RadeTx48to16 resampler;
    constexpr int kPress = 48000;
    constexpr int kRelease = 2 * kPress;
    constexpr int kMarkers[] = {kPress - 2400, kPress, kRelease - 3};
    constexpr const char* kNames[] = {"50 ms before press", "at press", "last keyed block"};
    int found = 0;
    int produced = 0;
    Block down{};
    for (int frame = 0; frame < 3 * kPress; frame += kBlock) {
        Block input{};
        for (int marker : kMarkers) {
            if (marker >= frame && marker < frame + kBlock) {
                input[marker - frame] = 0.5f;
            }
        }
        hpf.process(input.data(), kBlock);
        const int n = resampler.process(input.data(), kBlock, down.data(), kBlock);
        for (int j = 0; j < n; ++j) {
            if (std::abs(down[j]) > 0.1f) {
                if (found >= 3) {
                    return 1;
                }
                std::cout << "Impulse " << kNames[found] << " emerged "
                          << (frame + kBlock - kMarkers[found]) / 48.0
                          << " ms later, in " << (frame >= kPress && frame < kRelease
                                                  ? "keyed" : "unkeyed") << " block\n";
                ++found;
            }
        }
        produced += n;
        if (frame + kBlock == kRelease) {
            std::cout << "At release, " << (kRelease / 3 - produced)
                      << " nominal 16 kHz samples still buffered\n";
        }
    }
    return found == 3 ? 0 : 1;
}
} // namespace

int main(int argc, char** argv)
{
    using namespace NereusSDR;
    if (argc != 2) {
        return 1;
    }
    const std::string_view mode(argv[1]);
    if (mode == "edges") {
        return probeEdges();
    }
    if (mode != "k1" && mode != "limiter" && mode != "leveler") {
        return 1;
    }
    RadeTxConditioner conditioner;
    RadeTxHpf80 hpf;
    RadeTx48to16 resampler;
    float envelope = 0;
    Block pcm{};
    Block down{};
    int clipped = 0;
    while (std::cin.read(reinterpret_cast<char*>(pcm.data()), sizeof(pcm))) {
        if (mode == "k1") {
            applyK1(pcm, envelope);
        } else {
            conditioner.process(pcm.data(), kBlock, mode == "leveler", true);
        }
        hpf.process(pcm.data(), kBlock);
        const int count = resampler.process(pcm.data(), kBlock, down.data(), kBlock);
        std::array<std::int16_t, kBlock> out{};
        for (int i = 0; i < count; ++i) {
            const int code = int(std::round(down[i] * 32767.0f));
            out[i] = std::int16_t(std::clamp(code, -32768, 32767));
            if (out[i] != code) {
                ++clipped;
            }
        }
        std::cout.write(reinterpret_cast<const char*>(out.data()), count * sizeof(std::int16_t));
    }
    std::cerr << "clipped samples " << clipped;
    if (mode == "leveler") {
        std::cerr << ", final gain " << conditioner.gainDb() << " dB";
    }
    std::cerr << '\n';
    return std::cin.eof() && std::cin.gcount() == 0 && std::cout ? 0 : 1;
}
