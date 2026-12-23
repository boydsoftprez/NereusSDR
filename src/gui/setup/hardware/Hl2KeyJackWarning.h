#pragma once

// =================================================================
// src/gui/setup/hardware/Hl2KeyJackWarning.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. What Setup's two pages with a
// transverter's output pins say on a Hermes Lite 2.
//
// That radio sends from its key jack whatever the app says
// (Hermes-Lite2 gateware/rtl/control.v, cw_keydown [@7472bd1]), so the app
// cannot switch a pin ahead of it there.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): new. J.J. Boyd (KG4VCF), AI-
//                assisted via Claude Code.
// =================================================================

#include "core/OcMatrix.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/TransverterTable.h"

#include <QCoreApplication>
#include <QString>
#include <QStringList>

namespace NereusSDR::Hl2KeyJackWarning {

/// The transverter in `slot` has a pin that a key on this radio's jack would
/// move too late.
inline bool applies(const RadioModel& model, int slot)
{
    if (slot < 0 || model.boardCapabilities().board != HPSDRHW::HermesLite) {
        return false;
    }
    const Transverter transverter = model.transverterTable().slot(slot);
    if (!transverter.used || transverter.txThrough == TransmitThrough::ReceiveOnly) {
        return false;
    }
    const Band band = bandForTransverterSlot(slot);
    const OcMatrix& pins = model.ocMatrix();
    return pins.maskFor(band, /*tx=*/false) != pins.maskFor(band, /*tx=*/true);
}

/// The warning for those transverters; empty for none.
inline QString text(const QStringList& names)
{
    return names.isEmpty()
        ? QString()
        : QCoreApplication::translate(
              "Hl2KeyJackWarning",
              "The Hermes Lite 2's key jack can transmit before the pins switch for %1. "
              "Unplug the key, or use a sequencer.")
              .arg(names.join(QStringLiteral(", ")));
}

} // namespace NereusSDR::Hl2KeyJackWarning
