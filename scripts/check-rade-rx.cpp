// SPDX-License-Identifier: GPL-3.0-or-later
// NereusSDR offline listening test. J.J. Boyd (KG4VCF) with OpenAI Codex, 2026-12-17.
// no-port-check: original comparison driver for the public RADE API.
#include "CDSPResampler.h"
#include "rade_speech.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

int main(int argc, char** argv)
{
    if (argc != 2) { return 1; }
    const std::string_view option(argv[1]);
    const bool expand = option == "expand";
    if (!expand && option != "normal") { return 1; }
    // FreeDV backend src/pipeline/BandwidthExpandStep.cpp:39-42,100-106
    // [@8fbef7e] and rade_c src/rade_speech.h:89-92,136-149 [@aae32b9].
    constexpr int kInput = RADE_BWE_MAX_FRAME_SAMPLES;
    constexpr int kRatio = RADE_BWE_OUTPUT_PER_INPUT;
    std::unique_ptr<rade_bwe, decltype(&rade_bwe_close)> bwe(
        expand ? rade_bwe_open() : nullptr, rade_bwe_close);
    if (expand && !bwe) { return 2; }
    // RadeChannel.cpp:416 and RxDspWorker.cpp:799-801 use these two
    // r8brain stages. Render mono and drain their lookahead offline.
    r8b::CDSPResampler24 first(RADE_BWE_INPUT_SAMPLE_RATE, 24000, kInput);
    r8b::CDSPResampler24 second(24000, RADE_BWE_OUTPUT_SAMPLE_RATE, kInput);
    std::array<int16_t, kInput> pcm{};
    std::array<int16_t, kInput * kRatio> wide{};
    std::array<double, kInput> data{};
    std::vector<int16_t> rendered;
    size_t wanted = 0;
    for (;;) {
        pcm.fill(0);
        const size_t count = std::fread(pcm.data(), sizeof(int16_t), kInput, stdin);
        if (std::ferror(stdin)) { return 3; }
        wanted += count * kRatio;
        if (!count && rendered.size() >= wanted) { break; }
        if (expand) {
            if (rade_bwe_process(bwe.get(), pcm.data(), kInput, wide.data()) != int(wide.size())) {
                return 4;
            }
            rendered.insert(rendered.end(), wide.begin(), wide.end());
        } else {
            std::copy(pcm.begin(), pcm.end(), data.begin());
            double* intermediate = nullptr;
            const int total = first.process(data.data(), kInput, intermediate);
            for (int i = 0; i < total; i += kInput) {
                double* output = nullptr;
                const int n = second.process(intermediate + i, std::min(kInput, total - i), output);
                for (int j = 0; j < n; ++j) {
                    if (!std::isfinite(output[j])) { return 5; }
                    rendered.push_back(static_cast<int16_t>(
                        std::lround(std::clamp(output[j], -32768.0, 32767.0))));
                }
            }
        }
    }
    return wanted && std::fwrite(rendered.data(), sizeof(int16_t), wanted, stdout) == wanted ? 0 : 6;
}
