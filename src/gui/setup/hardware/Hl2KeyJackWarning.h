#pragma once

// =================================================================
// src/gui/setup/hardware/Hl2KeyJackWarning.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. What Setup's two pages with a
// transverter's output pins say about the key jack on a Hermes Lite 2.
//
// That radio sends from its key jack whatever the app says
// (Hermes-Lite2 gateware/rtl/control.v, cw_keydown [@7472bd1]), so the app
// cannot switch a pin ahead of it there, nor keep it from transmitting on a
// receive-only transverter.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): new. J.J. Boyd (KG4VCF), AI-
//                assisted via Claude Code.
//   2026-12-23 - Receive-only transverters, which the key jack transmits on
//                all the same. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include "core/OcMatrix.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/TransverterTable.h"

#include <QCoreApplication>
#include <QList>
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

/// The transverter in `slot` is receive only, which a key on this radio's jack
/// does not follow.
inline bool appliesToReceiveOnly(const RadioModel& model, int slot)
{
    if (slot < 0 || model.boardCapabilities().board != HPSDRHW::HermesLite) {
        return false;
    }
    const Transverter transverter = model.transverterTable().slot(slot);
    return transverter.used && transverter.txThrough == TransmitThrough::ReceiveOnly;
}

/// The warning for the transverters whose pins would switch late; empty for none.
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

/// The warning for the receive-only transverters; empty for none.
inline QString receiveOnlyText(const QStringList& names)
{
    if (names.isEmpty()) {
        return {};
    }
    const char* const words = names.size() == 1
        ? "The Hermes Lite 2's key jack can transmit on %1 even though it is receive only. "
          "Unplug the key."
        : "The Hermes Lite 2's key jack can transmit on %1 even though they are receive only. "
          "Unplug the key.";
    return QCoreApplication::translate("Hl2KeyJackWarning", words)
        .arg(names.join(QStringLiteral(", ")));
}

/// Everything to say for the transverters in `slotList`, a line for each warning;
/// empty for none.
inline QString textFor(const RadioModel& model, const QList<int>& slotList)
{
    QStringList late;
    QStringList receiveOnly;
    for (int slot : slotList) {
        if (applies(model, slot)) {
            late << model.transverterTable().slot(slot).name;
        }
        if (appliesToReceiveOnly(model, slot)) {
            receiveOnly << model.transverterTable().slot(slot).name;
        }
    }
    QStringList lines{text(late), receiveOnlyText(receiveOnly)};
    lines.removeAll(QString());
    return lines.join(QLatin1Char('\n'));
}

} // namespace NereusSDR::Hl2KeyJackWarning
