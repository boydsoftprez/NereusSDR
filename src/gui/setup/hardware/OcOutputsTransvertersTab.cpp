// =================================================================
// src/gui/setup/hardware/OcOutputsTransvertersTab.cpp  (NereusSDR)
// =================================================================
//
// Ported from mi0bot-Thetis source:
//   Project Files/Source/Console/setup.designer.cs:tbOCVHFControl,
//                                                  grpPennyExtCtrlVHF,
//                                                  grpTransmitPinActionVHF,
//                                                  btnPennyCtrlVHFReset
//   (mi0bot v2.10.3.13-beta2 / @c26a8a4)
//
// The transverters' OC pins, laid out as OcOutputsSwlTab lays out the SWL
// bands': a row for each transverter the radio has, named as the operator
// named it, then the TX pin actions the transverters share.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23 - The warning about a Hermes Lite 2's key jack. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): new. J.J. Boyd (KG4VCF), AI-
//                assisted via Claude Code.
// =================================================================
//
//=================================================================
// setup.designer.cs (mi0bot fork)
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2020  Doug Wigley
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
//=================================================================
// Continual modifications Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
//=================================================================
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves his       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//


#include "OcOutputsTransvertersTab.h"
#include "HardwareTransmitGate.h"
#include "Hl2KeyJackWarning.h"
#include "IndicatorColumn.h"
#include "OcPinActionBox.h"
#include "gui/StyleConstants.h"
#include "gui/setup/SetupFit.h"

#include "core/OcMatrix.h"
#include "models/RadioModel.h"

#include <QCheckBox>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

namespace NereusSDR {

OcOutputsTransvertersTab::OcOutputsTransvertersTab(RadioModel* model, OcMatrix* ocMatrix,
                                                   QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_ocMatrix(ocMatrix)
{
    auto* outer = new QVBoxLayout(this);
    outer->setSpacing(8);
    outer->setContentsMargins(8, 8, 8, 8);

    // The matrices stack, RX first, when they do not fit side by side.
    auto* matrixRow = new SetupFit::FitRow();
    matrixRow->setObjectName(QStringLiteral("transverterMatrixRow"));
    matrixRow->setSpacing(10);
    auto* rxGroup = new QGroupBox(tr("Transverters: RX OC matrix"), this);
    buildMatrixGrid(rxGroup, /*tx=*/false);
    matrixRow->addWidget(rxGroup, /*stretch=*/1);
    m_txGroup = new QGroupBox(tr("Transverters: TX OC matrix"), this);
    buildMatrixGrid(m_txGroup, /*tx=*/true);
    matrixRow->addWidget(m_txGroup, /*stretch=*/1);
    outer->addLayout(matrixRow);

    m_keyWarning = new QLabel(this);
    m_keyWarning->setObjectName(QStringLiteral("transverterKeyWarning"));
    m_keyWarning->setWordWrap(true);
    m_keyWarning->setStyleSheet(
        QStringLiteral("QLabel { color: %1; }").arg(QLatin1String(Style::kAmberText)));
    outer->addWidget(m_keyWarning);

    auto* btnRow = new QHBoxLayout();
    btnRow->addStretch();
    m_resetButton = new QPushButton(tr("Reset transverter OC pins"), this);
    m_resetButton->setToolTip(tr("Clear every transverter's receive and transmit pins, and put "
                                 "their TX pin actions back to MOX+Tune+TwoTone. The HF and SWL "
                                 "bands keep theirs."));
    btnRow->addWidget(m_resetButton);
    outer->addLayout(btnRow);

    // As wide beside the empty quarter as the HF subtab's is beside its live
    // pin row.
    auto* actionRow = new QHBoxLayout();
    m_actions = new OcPinActionBox(tr("Transverters: TX pin actions"), m_ocMatrix,
                                   OcGroup::Transverter, this);
    actionRow->addWidget(m_actions, 3);
    actionRow->addStretch(1);
    outer->addLayout(actionRow);
    outer->addStretch(1);

    if (m_ocMatrix) {
        connect(m_resetButton, &QPushButton::clicked, m_ocMatrix, &OcMatrix::resetTransverters);
        connect(m_ocMatrix, &OcMatrix::changed, this, &OcOutputsTransvertersTab::syncPins);
        syncPins();
    }
    if (m_model) {
        const TransverterTable& table = m_model->transverterTable();
        connect(&table, &TransverterTable::slotChanged, this, &OcOutputsTransvertersTab::syncRows);
        connect(&table, &TransverterTable::slotRemoved, this, &OcOutputsTransvertersTab::syncRows);
        connect(m_model, &RadioModel::currentRadioChanged, this,
                &OcOutputsTransvertersTab::syncKeyWarning);
    }
    syncRows();
}

// The SWL subtab's grid (OcOutputsSwlTab::buildMatrixGrid), a row for every
// slot; the free ones are hidden.
void OcOutputsTransvertersTab::buildMatrixGrid(QGroupBox* group, bool tx)
{
    auto* grid = new QGridLayout(group);
    grid->setHorizontalSpacing(0);
    grid->setVerticalSpacing(1);
    grid->setContentsMargins(4, 4, 4, 4);
    grid->setColumnMinimumWidth(0, 52);
    grid->setColumnStretch(kPinCount + 1, 1);

    grid->addWidget(new QLabel(tr("Band"), group), 0, 0);
    for (int pin = 0; pin < kPinCount; ++pin) {
        grid->setColumnMinimumWidth(pin + 1, 28);
        auto* lbl = new QLabel(tr("P%1").arg(pin + 1), group);
        lbl->setAlignment(Qt::AlignCenter);
        grid->addWidget(lbl, 0, pin + 1, Qt::AlignHCenter);
    }

    Rows& rows = tx ? m_txRows : m_rxRows;
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        Row& row = rows[slot];
        row.name = new QLabel(group);
        row.name->setMinimumWidth(52);
        grid->addWidget(row.name, slot + 1, 0);
        for (int pin = 0; pin < kPinCount; ++pin) {
            auto* cb = new QCheckBox(group);
            row.pins[pin] = cb;
            connect(cb, &QCheckBox::toggled, this, [this, slot, pin, tx](bool checked) {
                if (!m_syncing && m_ocMatrix) {
                    m_ocMatrix->setPin(bandForTransverterSlot(slot), pin, tx, checked);
                }
            });
            IndicatorColumn::fitToIndicator(cb);
            grid->addWidget(cb, slot + 1, pin + 1, Qt::AlignHCenter);
        }
    }
    grid->setRowStretch(kTransverterCount + 1, 1);
}

void OcOutputsTransvertersTab::syncRows()
{
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        const Transverter transverter =
            m_model ? m_model->transverterTable().slot(slot) : Transverter{};
        for (const bool tx : {false, true}) {
            const Row& row = (tx ? m_txRows : m_rxRows)[slot];
            row.name->setText(transverter.name);
            row.name->setEnabled(transverter.enabled);
            row.name->setVisible(transverter.used);
            for (int pin = 0; pin < kPinCount; ++pin) {
                row.pins[pin]->setVisible(transverter.used);
                row.pins[pin]->setToolTip(tr("%1 OC pin %2, transverter %3")
                                              .arg(tx ? tr("TX") : tr("RX"))
                                              .arg(pin + 1)
                                              .arg(transverter.name));
            }
        }
    }
    syncKeyWarning();
}

void OcOutputsTransvertersTab::syncKeyWarning()
{
    QStringList names;
    for (int slot = 0; m_model && slot < kTransverterCount; ++slot) {
        if (Hl2KeyJackWarning::applies(*m_model, slot)) {
            names << m_model->transverterTable().slot(slot).name;
        }
    }
    m_keyWarning->setText(Hl2KeyJackWarning::text(names));
    m_keyWarning->setVisible(!names.isEmpty());
}

void OcOutputsTransvertersTab::syncPins()
{
    m_syncing = true;
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        const Band band = bandForTransverterSlot(slot);
        for (int pin = 0; pin < kPinCount; ++pin) {
            m_rxRows[slot].pins[pin]->setChecked(m_ocMatrix->pinEnabled(band, pin, false));
            m_txRows[slot].pins[pin]->setChecked(m_ocMatrix->pinEnabled(band, pin, true));
        }
    }
    m_syncing = false;
    syncKeyWarning();
}

void OcOutputsTransvertersTab::setTransmitPinsPermitted(bool permitted, const QString& reason)
{
    HardwareTransmitGate::apply(m_txGroup, permitted, reason);
    HardwareTransmitGate::apply(m_resetButton, permitted, reason);
}

void OcOutputsTransvertersTab::setPinActionsPermitted(bool permitted, const QString& reason)
{
    HardwareTransmitGate::apply(m_actions, permitted, reason);
}

QCheckBox* OcOutputsTransvertersTab::pinForTest(int slot, int pin, bool tx) const
{
    return (tx ? m_txRows : m_rxRows).at(slot).pins.at(pin);
}

QLabel* OcOutputsTransvertersTab::nameForTest(int slot, bool tx) const
{
    return (tx ? m_txRows : m_rxRows).at(slot).name;
}

} // namespace NereusSDR
