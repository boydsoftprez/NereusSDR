// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
#pragma once

// =================================================================
// src/core/EncodedDrive.h  (NereusSDR)
// =================================================================
//
// The gain that brings a digital voice encoder's signal just under the
// transmitter's limiter: its highest envelope peak at 0.95 of the ALC's
// limit, so the radio is driven fully and the ALC never touches the signal.
//
// Modification history (NereusSDR):
//   2026-12-31 - NORA V2, PACE V1 and MONDRIAN, and endOfOverLimitMs. J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-31 - Created by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include "WdspTypes.h"

namespace NereusSDR {

inline constexpr float kEncodedPeakTarget = 0.95f;

// The highest envelope at the ALC with a gain of 1.0, the ALC's limit being
// 1.0. Measured 2026-12-31 on the transmitter's I/Q over one minute of speech
// (third_party/rade/wav/long_qso.wav) and the end of the over, through the
// real encoder and transmitter, with the drive low enough that the ALC never
// acted: V1 0.69197 and V2 0.500748 at a gain of 0.475.
// tst_encoded_signal_untouched holds the result between 0.93 and 0.97.
inline constexpr float kRadeV1EnvelopePeak = 1.457f;
inline constexpr float kRadeV2EnvelopePeak = 1.054f;

// The same for the other three: NORA V2 0.425125 at a gain of 0.5, PACE V1
// 0.690979 at 0.95 and MONDRIAN 0.454370 at 0.558824, its end included.
inline constexpr float kNora2EnvelopePeak = 0.850f;
inline constexpr float kPaceEnvelopePeak = 0.727f;
inline constexpr float kMondrianEnvelopePeak = 0.813f;

constexpr float encodedDrive(DSPMode mode)
{
    if (isRade2DspMode(mode)) {
        return kEncodedPeakTarget / kRadeV2EnvelopePeak;
    }
    if (isRadeDspMode(mode)) {
        return kEncodedPeakTarget / kRadeV1EnvelopePeak;
    }
    switch (mode) {
    case DSPMode::NORA2:    return kEncodedPeakTarget / kNora2EnvelopePeak;
    case DSPMode::PACE:     return kEncodedPeakTarget / kPaceEnvelopePeak;
    case DSPMode::MONDRIAN: return kEncodedPeakTarget / kMondrianEnvelopePeak;
    default:                return 1.0f;
    }
}

// The longest the radio stays keyed after the operator lets go, while the last
// of the voice and the end of the over go out. PACE V1's end is longer than
// the others'. It unkeys as soon as they have gone.
constexpr int endOfOverLimitMs(DSPMode mode)
{
    return mode == DSPMode::PACE ? 2000 : 1000;
}

}  // namespace NereusSDR
