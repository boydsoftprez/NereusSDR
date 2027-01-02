// tests/voice/VoiceWav.h  (NereusSDR)
//
// Reads a 16-bit mono WAV file into samples of +-1. Plain C++, no Qt, so that
// two_receivers.cpp also builds by hand. An empty result means the file could
// not be used.

#pragma once

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

namespace voicetest {

inline std::uint32_t littleEndian(const unsigned char* p, int bytes)
{
    std::uint32_t v = 0;
    for (int i = 0; i < bytes; ++i) {
        v |= std::uint32_t(p[i]) << (8 * i);
    }
    return v;
}

inline std::vector<float> readWav(const std::string& path, unsigned wantedRate)
{
    const std::unique_ptr<std::FILE, int (*)(std::FILE*)> file(std::fopen(path.c_str(), "rb"),
                                                               &std::fclose);
    unsigned char riff[12];
    if (!file || std::fread(riff, 1, sizeof riff, file.get()) != sizeof riff
        || std::memcmp(riff, "RIFF", 4) != 0 || std::memcmp(riff + 8, "WAVE", 4) != 0) {
        return {};
    }
    bool formatIsRight = false;
    unsigned char chunk[8];
    while (std::fread(chunk, 1, sizeof chunk, file.get()) == sizeof chunk) {
        const std::uint32_t size = littleEndian(chunk + 4, 4);
        std::vector<unsigned char> body(size + (size & 1u));
        const std::size_t got = std::fread(body.data(), 1, body.size(), file.get());
        if (got < size) {
            return {};
        }
        if (std::memcmp(chunk, "fmt ", 4) == 0 && size >= 16) {
            formatIsRight = littleEndian(body.data(), 2) == 1 && littleEndian(body.data() + 2, 2) == 1
                && littleEndian(body.data() + 4, 4) == wantedRate
                && littleEndian(body.data() + 14, 2) == 16;
        } else if (std::memcmp(chunk, "data", 4) == 0) {
            if (!formatIsRight) {
                return {};
            }
            std::vector<float> samples(size / 2);
            for (std::size_t i = 0; i < samples.size(); ++i) {
                samples[i] = float(std::int16_t(littleEndian(body.data() + 2 * i, 2))) / 32768.0f;
            }
            return samples;
        }
    }
    return {};
}

} // namespace voicetest
