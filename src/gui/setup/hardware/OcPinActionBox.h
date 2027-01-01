#pragma once

// =================================================================
// src/gui/setup/hardware/OcPinActionBox.h  (NereusSDR)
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


#include "core/OcMatrix.h"

#include <QGroupBox>

#include <array>

class QCheckBox;

namespace NereusSDR {

/// When each of the seven transmit pins is on, for one group of bands: one
/// choice per pin. It follows the matrix and writes to it.
class OcPinActionBox : public QGroupBox {
    Q_OBJECT

public:
    OcPinActionBox(const QString& title, OcMatrix* matrix, OcGroup group,
                   QWidget* parent = nullptr);

    QCheckBox* checkBoxForTest(int pin, OcMatrix::TXPinAction action) const;

private:
    void syncFromMatrix();

    static constexpr int kPinCount    = 7;
    static constexpr int kActionCount = 7;

    OcMatrix* m_matrix{nullptr};
    OcGroup m_group;
    std::array<std::array<QCheckBox*, kActionCount>, kPinCount> m_checks{};
    bool m_syncing{false};
};

} // namespace NereusSDR
