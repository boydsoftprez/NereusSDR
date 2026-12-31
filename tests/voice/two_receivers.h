// tests/voice/two_receivers.h  (NereusSDR)
//
// Several receivers of the digital voice libraries at once, each on a thread
// of its own (R-DV-02). See two_receivers.cpp.

#pragma once

#include <string>
#include <vector>

namespace voicetest {

enum class Library { Nora, Pace, Mondrian };

struct Files {
    std::string nora;
    std::string pace;
    std::string mondrian;
    std::string speech; // 16 kHz, 16-bit mono WAV
};

struct Receiver {
    Library library;
    std::string callsign; // sent in the over this receiver hears
};

// Makes one over for each receiver, then receives them all at the same time.
// Returns an empty string when every receiver reported its own callsign, no
// other, and gave out speech; otherwise what went wrong.
std::string receiveTogether(const Files& files, const std::vector<Receiver>& receivers);

} // namespace voicetest
