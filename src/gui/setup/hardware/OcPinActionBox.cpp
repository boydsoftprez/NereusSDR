// =================================================================
// src/gui/setup/hardware/OcPinActionBox.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/setup.designer.cs:grpTransmitPinActionHF
//
// Moved out of OcOutputsHfTab.cpp, so the HF and Transverters subtabs show the
// same box, each for its own group of bands.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22 - Transverters (VHF0-VHF13): the TX Pin Action box, out of
//                OcOutputsHfTab.cpp, with a group of bands to edit. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
// =================================================================
//
//=================================================================
// setup.designer.cs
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


#include "OcPinActionBox.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QVBoxLayout>

namespace NereusSDR {

namespace {

// Human-readable labels for each TXPinAction value.
// Mirrors Thetis enums.cs:443-457 TXPinActions [@501e3f5].
constexpr std::array<const char*, 7> kActionLabels{
    "MOX",             // TXPinAction::Mox
    "Tune",            // TXPinAction::Tune
    "TwoTone",         // TXPinAction::TwoTone
    "MOX+Tune",        // TXPinAction::MoxTune
    "MOX+TwoTone",     // TXPinAction::MoxTwoTone
    "Tune+TwoTone",    // TXPinAction::TuneTwoTone
    "MOX+Tune+TwoTone" // TXPinAction::MoxTuneTwoTone
};

} // namespace

// Source: Thetis setup.designer.cs grpTransmitPinActionHF [@501e3f5]
// Each of the 7 pins has one action, as Thetis's box allows one per pin.
OcPinActionBox::OcPinActionBox(const QString& title, OcMatrix* matrix, OcGroup group,
                               QWidget* parent)
    : QGroupBox(title, parent)
    , m_matrix(matrix)
    , m_group(group)
{
    auto* grid = new QVBoxLayout(this);
    grid->setSpacing(2);

    // Header row: action column labels
    {
        auto* hdrRow = new QHBoxLayout();
        hdrRow->addWidget(new QLabel(tr("Pin"), this), 1);
        for (const char* const label : kActionLabels) {
            // D25: the header may break after a "+" (a zero-width space), so
            // the group fits a narrow window.
            auto* lbl = new QLabel(QString::fromUtf8(label).replace(QLatin1Char('+'),
                                                                    QStringLiteral("+\u200B")),
                                   this);
            lbl->setAlignment(Qt::AlignCenter);
            lbl->setWordWrap(true);
            hdrRow->addWidget(lbl, 2);
        }
        grid->addLayout(hdrRow);
    }

    // One row per pin
    for (int pin = 0; pin < kPinCount; ++pin) {
        auto* pinRow = new QHBoxLayout();
        pinRow->addWidget(new QLabel(tr("Pin %1").arg(pin + 1), this), 1);

        for (int a = 0; a < kActionCount; ++a) {
            auto* cb = new QCheckBox(this);
            cb->setToolTip(tr("Pin %1: %2").arg(pin + 1).arg(QString::fromUtf8(kActionLabels[a])));
            connect(cb, &QCheckBox::toggled, this, [this, pin, a](bool checked) {
                if (m_syncing || !m_matrix) { return; }
                if (checked) {
                    m_matrix->setPinAction(m_group, pin, static_cast<OcMatrix::TXPinAction>(a));
                }
                // The others on this pin clear; clicking the one in force
                // leaves it in force.
                syncFromMatrix();
            });
            m_checks[pin][a] = cb;
            pinRow->addWidget(cb, 2, Qt::AlignHCenter);
        }
        grid->addLayout(pinRow);
    }

    if (m_matrix) {
        connect(m_matrix, &OcMatrix::changed, this, &OcPinActionBox::syncFromMatrix);
        syncFromMatrix();
    }
}

QCheckBox* OcPinActionBox::checkBoxForTest(int pin, OcMatrix::TXPinAction action) const
{
    return m_checks.at(pin).at(static_cast<int>(action));
}

void OcPinActionBox::syncFromMatrix()
{
    m_syncing = true;
    for (int pin = 0; pin < kPinCount; ++pin) {
        const int active = static_cast<int>(m_matrix->pinAction(m_group, pin));
        for (int a = 0; a < kActionCount; ++a) {
            m_checks[pin][a]->setChecked(a == active);
        }
    }
    m_syncing = false;
}

} // namespace NereusSDR
