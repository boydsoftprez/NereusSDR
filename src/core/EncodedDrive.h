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

constexpr float encodedDrive(DSPMode mode)
{
    if (isRade2DspMode(mode)) {
        return kEncodedPeakTarget / kRadeV2EnvelopePeak;
    }
    if (isRadeDspMode(mode)) {
        return kEncodedPeakTarget / kRadeV1EnvelopePeak;
    }
    return 1.0f;
}

}  // namespace NereusSDR
