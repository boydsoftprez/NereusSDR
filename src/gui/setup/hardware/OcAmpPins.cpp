// no-port-check: NereusSDR-original widget. What the boxes do is OcMatrix's,
// ported there with its cites.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/gui/setup/hardware/OcAmpPins.cpp  (NereusSDR)
// =================================================================
//
// See OcAmpPins.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================

#include "OcAmpPins.h"

#include "IndicatorColumn.h"
#include "core/AnvelinaDxOutputs.h"
#include "models/RadioModel.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace NereusSDR {

OcAmpPins::OcAmpPins(RadioModel* model, OcMatrix* oc, OcMatrix::PinGroup group, QWidget* parent)
    : QGroupBox(group == OcMatrix::PinGroup::Swl ? tr("Amp pins, SWL bands")
                                                 : tr("Amp pins, HF bands"), parent)
    , m_model(model)
    , m_oc(oc)
    , m_group(group)
{
    setObjectName(QStringLiteral("ocAmpPins"));
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(4, 4, 4, 4);
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(0);
    grid->setVerticalSpacing(1);
    column->addLayout(grid);
    for (int pin = 0; pin < OcMatrix::kAllPinCount; ++pin) {
        auto* header = new QLabel(ocPinHeader(pin), this);
        header->setAlignment(Qt::AlignCenter);
        grid->addWidget(header, 0, pin + 1, Qt::AlignHCenter | Qt::AlignBottom);
        if (OcMatrix::isDxPin(pin)) {
            m_dxColumns.add(grid, pin + 1, header);
        } else {
            grid->setColumnMinimumWidth(pin + 1, 28);
        }
    }
    grid->setColumnStretch(OcMatrix::kAllPinCount + 1, 1);
    for (const bool tx : {false, true}) {
        grid->addWidget(new QLabel(tx ? tr("Transmit") : tr("Receive"), this), tx ? 2 : 1, 0);
        for (int pin = 0; pin < OcMatrix::kAllPinCount; ++pin) {
            auto* box = new QCheckBox(this);
            m_boxes[tx ? 1 : 0][pin] = box;
            IndicatorColumn::fitToIndicator(box);
            grid->addWidget(box, tx ? 2 : 1, pin + 1, Qt::AlignHCenter);
            if (OcMatrix::isDxPin(pin)) { m_dxColumns.add(grid, pin + 1, box); }
            connect(box, &QCheckBox::toggled, this, [this, pin, tx](bool on) {
                if (m_oc) { m_oc->setAmpPin(m_group, pin, tx, on); }
            });
        }
    }
    auto* note = new QLabel(
        tr("A ticked pin switches only while AMP on the transmit panel is on. "
           "Tick its bands above as well."), this);
    note->setWordWrap(true);
    column->addWidget(note);
    column->addStretch();

    if (m_oc) { connect(m_oc, &OcMatrix::changed, this, &OcAmpPins::sync); }
    if (m_model) {
        connect(&m_model->anvelinaDxOutputsMutable(), &AnvelinaDxOutputs::changed,
                this, &OcAmpPins::showGates);
    }
    sync();
    showGates();
}

void OcAmpPins::setDxPinsShown(bool shown)
{
    m_dxColumns.setShown(shown);
}

void OcAmpPins::setAvailable(bool available, const QString& reason)
{
    m_available = available;
    m_unavailableReason = reason;
    showGates();
}

void OcAmpPins::setTransmitPermitted(bool permitted, const QString& reason)
{
    m_transmitPermitted = permitted;
    m_transmitReason = reason;
    showGates();
}

void OcAmpPins::sync()
{
    if (!m_oc) { return; }
    for (int tx = 0; tx < 2; ++tx) {
        for (int pin = 0; pin < OcMatrix::kAllPinCount; ++pin) {
            const QSignalBlocker blocker(m_boxes[tx][pin]);
            m_boxes[tx][pin]->setChecked(m_oc->ampPin(m_group, pin, tx != 0));
        }
    }
}

void OcAmpPins::showGates()
{
    for (int tx = 0; tx < 2; ++tx) {
        const bool open = m_available && (tx == 0 || m_transmitPermitted);
        const QString closed = m_available ? m_transmitReason : m_unavailableReason;
        for (int pin = 0; pin < OcMatrix::kAllPinCount; ++pin) {
            QCheckBox* const box = m_boxes[tx][pin];
            const QString name = ocPinName(m_model, pin);
            box->setEnabled(open);
            box->setToolTip(!open ? closed
                : tx ? tr("%1 switches on transmit only while AMP is on").arg(name)
                     : tr("%1 switches on receive only while AMP is on").arg(name));
        }
    }
}

} // namespace NereusSDR
