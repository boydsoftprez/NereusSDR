#pragma once

// =================================================================
// src/models/FirstReceiverArbiter.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. The radio has one set of receive
// antenna relays, whatever number of slices it has. This decides which
// slice they serve. Thetis switches them for RX1's band and has no
// per-slice jack.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: Transverters (VHF0-VHF13): the slice the receive antenna
//               relays serve; ReceiveConflict says which devices listening
//               keep the antenna. J.J. Boyd (KG4VCF), AI-assisted via Claude
//               Code.
// =================================================================

#include "core/RxJack.h"

#include <QStringList>
#include <QVector>

#include <optional>

namespace NereusSDR {

/// One slice, as the arbiter sees it.
struct ArbiterSlice {
    int    sliceIndex{-1};
    RxJack jack{RxJack::Ant1};
    bool   usesRelays{false};  ///< The jack goes through the antenna relays.
    bool   isTx{false};
    bool   bound{false};       ///< The slice has a receiver.
};

/// The slice the receive antenna relays serve: the transmit slice, else the
/// lowest slice index, among bound slices whose jack goes through them. -1
/// when there is none. With `keptJack` (the jack held for another device
/// listening on it) only slices on that jack count.
int firstReceiverOwner(const QVector<ArbiterSlice>& slices, std::optional<RxJack> keptJack);

/// Why a slice does not hear its own jack: the relays are on another.
struct ReceiveConflict {
    bool   blocked{false};
    RxJack wanted{RxJack::Ant1};
    RxJack held{RxJack::Ant1};
    int    holderSliceIndex{-1};
    bool   holderIsTx{false};
    /// The relays stay on `held` for other devices listening on it, whoever
    /// else holds it.
    bool        keptForListeners{false};
    QStringList listenerNames;  ///< Those devices, as a sentence names them.
    bool operator==(const ReceiveConflict&) const = default;
};

} // namespace NereusSDR
