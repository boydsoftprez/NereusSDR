// no-port-check: NereusSDR-original automatic dial range selection.
// Modification history (NereusSDR):
// 2026-12-16: J.J. Boyd (KG4VCF) with OpenAI Codex. Keep the Red Pitaya
// dial reference from DH1KLM #893 independent of the station PA rating.
#pragma once
#include "core/HpsdrModel.h"

namespace NereusSDR {
constexpr int meterReferenceWattsFor(HPSDRModel model) noexcept
{
    // Display preference from #893 (009893b3a), not a device capability.
    constexpr int kRedPitayaDialWatts = 200;
    return model == HPSDRModel::REDPITAYA ? kRedPitayaDialWatts : paMaxWattsFor(model);
}
} // namespace NereusSDR
