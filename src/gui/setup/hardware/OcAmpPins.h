#pragma once
// no-port-check: NereusSDR-original widget. What the boxes do is OcMatrix's,
// ported there with its cites.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/gui/setup/hardware/OcAmpPins.h  (NereusSDR)
// =================================================================
//
// Setup > Hardware > OC Outputs, "Amp pins": the output pins that switch
// only while AMP on the transmit panel is on, for one group of bands and
// separately for receive and transmit.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#include <QGroupBox>

#include <array>

#include "OcDxColumns.h"
#include "core/OcMatrix.h"

class QCheckBox;

namespace NereusSDR {

class RadioModel;

class OcAmpPins : public QGroupBox {
    Q_OBJECT
public:
    OcAmpPins(RadioModel* model, OcMatrix* oc, OcMatrix::PinGroup group, QWidget* parent);

    // DX OUT 7 to 10, while they follow the band (OcOutputsTab).
    void setDxPinsShown(bool shown);
    // An older Core has no amp pins: every box closes with the reason.
    void setAvailable(bool available, const QString& reason);
    // The transmit row waits while the radio is on the air, as the TX pins do.
    void setTransmitPermitted(bool permitted, const QString& reason);

    QCheckBox* boxForTest(int pin, bool tx) const { return m_boxes[tx ? 1 : 0][pin]; }

private:
    void sync();
    void showGates();

    RadioModel* m_model;
    OcMatrix* m_oc;
    OcMatrix::PinGroup m_group;
    std::array<std::array<QCheckBox*, OcMatrix::kAllPinCount>, 2> m_boxes{};
    OcDxColumns m_dxColumns;
    bool m_available{true};
    QString m_unavailableReason;
    bool m_transmitPermitted{true};
    QString m_transmitReason;
};

} // namespace NereusSDR
