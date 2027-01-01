// =================================================================
// src/models/FirstReceiverArbiter.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See FirstReceiverArbiter.h for the
// rationale and Modification history block.
//
// =================================================================

#include "models/FirstReceiverArbiter.h"

namespace NereusSDR {

int firstReceiverOwner(const QVector<ArbiterSlice>& slices, std::optional<RxJack> keptJack)
{
    int owner = -1;
    for (const ArbiterSlice& slice : slices) {
        if (!slice.bound || !slice.usesRelays || (keptJack && slice.jack != *keptJack)) {
            continue;
        }
        if (slice.isTx) {
            return slice.sliceIndex;
        }
        if (owner < 0 || slice.sliceIndex < owner) {
            owner = slice.sliceIndex;
        }
    }
    return owner;
}

} // namespace NereusSDR
