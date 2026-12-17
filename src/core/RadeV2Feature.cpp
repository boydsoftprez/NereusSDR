// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 J.J. Boyd (KG4VCF)
// Modification history (NereusSDR):
//   2026-10-12 — J.J. Boyd (KG4VCF), experimental V2 opt-in gate.
//                AI-assisted implementation via OpenAI Codex.
// no-port-check: NereusSDR-original process feature switch.
#include "core/RadeV2Feature.h"

namespace NereusSDR::RadeV2Feature {
bool enabled()
{
    // A Core offers both waveforms unless explicitly configured. Retain the
    // existing integer override and the same result across DLL boundaries.
    static const bool kEnabled = !qEnvironmentVariableIsSet("NEREUS_ENABLE_RADE_V2")
            || qEnvironmentVariableIntValue("NEREUS_ENABLE_RADE_V2") == 1;
    return kEnabled;
}
} // namespace NereusSDR::RadeV2Feature
