#pragma once

// =================================================================
// src/gui/setup/hardware/OcOutputsTransvertersTab.h  (NereusSDR)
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


#include "models/Band.h"

#include <QWidget>

#include <array>

class QCheckBox;
class QGroupBox;
class QLabel;
class QPushButton;

namespace NereusSDR {

class OcMatrix;
class OcPinActionBox;
class RadioModel;

/// OC Outputs > Transverters: which pins each transverter switches on receive
/// and on transmit, and when the transmit pins are on. The pins are the ones
/// the Transverters tab shows for the transverter selected there.
class OcOutputsTransvertersTab : public QWidget {
    Q_OBJECT

public:
    OcOutputsTransvertersTab(RadioModel* model, OcMatrix* ocMatrix, QWidget* parent = nullptr);

    /// The TX pins and the reset, which clears them too. HardwarePage decides,
    /// as for the HF and SWL subtabs.
    void setTransmitPinsPermitted(bool permitted, const QString& reason);
    void setPinActionsPermitted(bool permitted, const QString& reason);

    QCheckBox* pinForTest(int slot, int pin, bool tx) const;
    QLabel* nameForTest(int slot, bool tx) const;
    QPushButton* resetForTest() const { return m_resetButton; }
    OcPinActionBox* actionsForTest() const { return m_actions; }

private:
    static constexpr int kPinCount = 7;
    struct Row {
        QLabel* name{nullptr};
        std::array<QCheckBox*, kPinCount> pins{};
    };
    using Rows = std::array<Row, kTransverterCount>;

    void buildMatrixGrid(QGroupBox* group, bool tx);
    // The rows: the transverters the radio has, their names, off ones dimmed.
    void syncRows();
    void syncPins();
    void syncKeyWarning();

    RadioModel* m_model{nullptr};
    OcMatrix* m_ocMatrix{nullptr};
    Rows m_rxRows;
    Rows m_txRows;
    QGroupBox* m_txGroup{nullptr};
    QPushButton* m_resetButton{nullptr};
    QLabel* m_keyWarning{nullptr};
    OcPinActionBox* m_actions{nullptr};
    bool m_syncing{false};
};

} // namespace NereusSDR
