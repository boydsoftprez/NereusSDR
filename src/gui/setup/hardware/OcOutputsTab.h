#pragma once

// =================================================================
// src/gui/setup/hardware/OcOutputsTab.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/setup.designer.cs:tpOCHFControl,
//   tpOCSWLControl (tcOCOutputs container tab pages)
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-26 - The TX pin actions and Penny Ext Control wait on the air as
//                the transmit pins do. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25 - "Switch by hand" or "Follow the band" for the Anvelina's DX
//                outputs. Idea by Joe Torrey (WD5Y). J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): showTransverters,
//                 and the Transverters sub-tab. J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-04-17 — Initial placeholder stub. J.J. Boyd (KG4VCF).
//   2026-04-20 — Refactored into parent QTabWidget hosting two sub-sub-tabs:
//                HF (OcOutputsHfTab — full RX/TX matrix + actions + USB BCD
//                + Ext PA + live OC state) and SWL (placeholder for a
//                follow-up commit). Phase 3P-D Task 2. J.J. Boyd (KG4VCF).
//   2026-05-02 — P1 full-parity §4.3: User Dig Out group with 4 bit-toggle
//                checkboxes wired to TransmitModel::userDigOut, gated on
//                BoardCapabilities::hasPennyLane. J.J. Boyd (KG4VCF), with
//                AI-assisted transformation via Anthropic Claude Code.
//   2026-09-23 - R-R3-46: transmit permission. J.J. Boyd (KG4VCF), AI-
//                 assisted via Anthropic Claude Code.
//   2026-09-25 - R-R3-46 / R-R3-49 (remote-window parity Task 13): User
//                 Dig Out follows the transmit settings gate; the TX pins,
//                 pin actions and resets follow their own gates.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-09 - setN2adrHintVisible. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-10-26 - Anvelina DX Outputs group (DX OUT 7..10, names, All on /
//                All off) under User Dig Out, on an ANVELINAPRO3 only
//                (J.J. Boyd KG4VCF, AI-assisted: Claude Code).
//   2026-10-26 - setDxOutputsAvailable: a remote window's DX group on a Core
//                below radioHardwareVersion 14 is disabled with its reason
//                (J.J. Boyd KG4VCF, AI-assisted: Claude Code).
// =================================================================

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

#include <QVariant>
#include <QWidget>
#include <array>

class QCheckBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;
class QTabWidget;

namespace NereusSDR {

class RadioModel;
class OcMatrix;
class OcOutputsHfTab;
class OcOutputsSwlTab;
class OcOutputsTransvertersTab;
struct RadioInfo;
struct BoardCapabilities;

// OcOutputsTab — parent "OC Outputs" tab in Hardware Config.
//
// Hosts two sub-sub-tabs that mirror Thetis tcOCOutputs:
//   0. HF  — OcOutputsHfTab (full RX/TX matrix + pin actions + USB BCD
//             + Ext PA + live OC pin state) — Phase 3P-D Task 2
//   1. SWL — placeholder; same matrix shape with SWL band plan — follow-up
//
// State is backed by an OcMatrix instance (Phase 3P-D Task 1) which handles
// per-MAC AppSettings persistence under hardware/<mac>/oc/...
//
// Source: Thetis tcOCOutputs (setup.designer.cs tpOCHFControl + tpOCSWLControl)
// [@501e3f5]
class OcOutputsTab : public QWidget {
    Q_OBJECT
public:
    explicit OcOutputsTab(RadioModel* model, QWidget* parent = nullptr);

    // Called by HardwarePage when a radio connects. Extracts the MAC address
    // and triggers OcMatrix::load() to hydrate per-MAC state.
    void populate(const RadioInfo& info, const BoardCapabilities& caps);

    // Called by HardwarePage on app restore. State is owned by OcMatrix
    // (AppSettings under hardware/<mac>/oc/...) — this is a no-op stub so
    // the HardwarePage API contract is met without extra coupling.
    void restoreSettings(const QMap<QString, QVariant>& settings);

    // R-R3-46: the HF tab's hidden extras (hot switching, external PA)
    // follow the transmit permission with its reason. Always permitted
    // locally.
    void setTransmitPermitted(bool permitted, const QString& reason);
    // R-R3-49 (parity Task 1 / Task 13): User Dig Out writes the mirrored
    // `transmit.userDigOut`, a transmit setting the Core takes off the air
    // (transmitSettingsVersion 1), so it follows that gate, not the
    // transmit permission.
    void setUserDigOutPermitted(bool permitted, const QString& reason);
    // R-R3-46 / R-R3-49 (parity Task 13): the HF and SWL TX pin matrices
    // and resets, and the HF TX pin actions (OcOutputsHfTab /
    // OcOutputsSwlTab), each with its own gate and reason.
    void setTransmitPinsPermitted(bool permitted, const QString& reason);
    void setResetsPermitted(bool permitted, const QString& reason);
    void setPinActionsPermitted(bool permitted, const QString& reason);
    void setPennyExtCtrlPermitted(bool permitted, const QString& reason);
    // Selects the Transverters subtab, if there is one.
    void showTransverters();
    // The HF tab's "N2ADR Filter (HL2)" pointer, shown on an HL2 only
    // (HardwarePage passes caps.hasIoBoardHl2).
    void setN2adrHintVisible(bool visible);
    // radioHardwareVersion 14: a remote window switches and names the
    // Anvelina DX outputs only on a Core that applies them; otherwise the
    // boxes, names and buttons are disabled with `reason` (which wins over
    // the stopped reason). Always available locally.
    void setDxOutputsAvailable(bool available, const QString& reason);
    // Why the boxes, All on and All off wait (a PA gain calibration holds the
    // amp pins off); empty when they need not. The names stay open.
    void setDxSwitchesHeld(const QString& reason);
    // outputPinsVersion 1: likewise the choice between switching them by hand
    // and following the band, which also waits while the radio is on the air
    // (it can switch an amplifier), as the TX pins do.
    void setDxModePermitted(bool permitted, const QString& reason);
    // outputPinsVersion 1: the amp pins, on this radio or a Core that has
    // them.
    void setAmpPinsAvailable(bool available, const QString& reason);

    // ── Test seams (P1 full-parity §4.3 — User Dig Out) ──────────────────
    // Exposed for tst_board_capability_flag_wiring; not part of the
    // HardwarePage API contract.

    // Returns true iff the User Dig Out QGroupBox is currently visible
    // (uses isHidden() rather than isVisibleTo() to avoid the shown-
    // ancestor requirement that would force the test to show() the
    // widget).
    bool userDigOutGroupVisibleForTest() const;

    // Returns the checked state of the i'th User Dig Out checkbox
    // (i ∈ [0..3], i.e. bit 0 = Pin 1, ..., bit 3 = Pin 4).
    bool userDigOutCheckboxCheckedForTest(int bit) const;

    // Toggles the i'th checkbox programmatically (drives the checkbox's
    // setChecked which fires the same signal path as a user click).
    void toggleUserDigOutCheckboxForTest(int bit, bool checked);

    // ── Test seams (Anvelina DX Outputs) ─────────────────────────────────
    // out is 7..10. !isHidden(), as userDigOutGroupVisibleForTest.
    bool dxGroupVisibleForTest() const;
    QCheckBox* dxCheckboxForTest(int out) const;
    QLineEdit* dxNameFieldForTest(int out) const;
    QPushButton* dxAllOnButtonForTest() const { return m_dxAllOn; }
    QPushButton* dxAllOffButtonForTest() const { return m_dxAllOff; }
    bool dxReasonVisibleForTest() const;
    QRadioButton* dxByHandForTest() const { return m_dxByHand; }
    QRadioButton* dxFollowBandForTest() const { return m_dxFollowBand; }
    OcOutputsHfTab* hfTabForTest() const { return m_hfTab; }
    OcOutputsSwlTab* swlTabForTest() const { return m_swlTab; }

signals:
    // Present for HardwarePage API compatibility. OcOutputsTab routes all
    // state through OcMatrix (AppSettings), so this signal is never emitted
    // from this tab — the write-through path used by other tabs does not
    // apply here. HardwarePage connects to it but will never receive a firing.
    void settingChanged(const QString& key, const QVariant& value);

private:
    // ── User Dig Out helpers (P1 full-parity §4.3) ─────────────────────────
    void buildUserDigOutGroup();
    // Recompute the 4-bit nibble from checkbox states and push it into
    // TransmitModel.  Guarded by m_syncingFromModel to avoid feedback.
    void onCheckboxToggled();
    // Mirror TransmitModel::userDigOut into the four checkboxes.  Sets
    // m_syncingFromModel for the duration so the resulting toggled()
    // signals don't write back to the model.
    void onModelUserDigOutChanged(int nibble);

    // ── Anvelina DX Outputs ────────────────────────────────────────────────
    void buildDxGroup();
    // Mirror AnvelinaDxOutputs into the boxes and name fields, signals
    // blocked (QSignalBlocker) so nothing writes back.
    void syncDxFromModel();
    // Running (connected and streaming) or stopped: the gateware holds the
    // outputs low while the radio is stopped (Orion.v:920-923 [@8e86a61]).
    void applyDxRunning();
    void applyDxNameToolTip(int column);
    // Shown on an Anvelina PRO III only (the model, not the board: the
    // Anvelina's board is OrionMKII).
    void applyDxVisibility();
    // Which of the two the outputs do now, here and on the HF and SWL pages.
    void applyDxMode();

    RadioModel*      m_model{nullptr};
    OcMatrix*        m_ocMatrix{nullptr};   // non-owning — owned by RadioModel (Phase 3P-D Task 3)
    QTabWidget*      m_subTabs{nullptr};
    OcOutputsHfTab*  m_hfTab{nullptr};
    OcOutputsSwlTab* m_swlTab{nullptr};
    OcOutputsTransvertersTab* m_transvertersTab{nullptr};
    QWidget*         m_vhfTab{nullptr};     // placeholder for tab-count parity

    // ── User Dig Out (P1 full-parity §4.3) ─────────────────────────────────
    // 4 bit-toggle checkboxes wired to TransmitModel::userDigOut.
    // bit 0 = Pin 1, bit 1 = Pin 2, bit 2 = Pin 3, bit 3 = Pin 4.
    // Group is visibility-gated on caps.hasPennyLane (set in populate()).
    static constexpr int kUserDigOutBits = 4;
    QGroupBox*                                       m_userDigOutGroup{nullptr};
    std::array<QCheckBox*, kUserDigOutBits>          m_userDigOutChecks{};

    // ── Anvelina DX Outputs (DX OUT 7..10) ─────────────────────────────────
    // The section holds the group and the italic reason line under it; all
    // state lives in RadioModel's AnvelinaDxOutputs.
    static constexpr int kDxOutputs = 4;
    QWidget*                                   m_dxSection{nullptr};
    QGroupBox*                                 m_dxGroup{nullptr};
    std::array<QCheckBox*, kDxOutputs>         m_dxChecks{};
    std::array<QLineEdit*, kDxOutputs>         m_dxNames{};
    QPushButton*                               m_dxAllOn{nullptr};
    QPushButton*                               m_dxAllOff{nullptr};
    QLabel*                                    m_dxReason{nullptr};
    QRadioButton*                              m_dxByHand{nullptr};
    QRadioButton*                              m_dxFollowBand{nullptr};
    bool                                       m_dxModePermitted{true};
    QString                                    m_dxModeReason;
    // setDxOutputsAvailable: false only in a remote window on an older Core.
    bool                                       m_dxAvailable{true};
    QString                                    m_dxUnavailableReason;
    // setDxSwitchesHeld.
    QString                                    m_dxHeldReason;

    // Echo-loop guard: when set, checkbox toggled() handlers skip the
    // write-back to TransmitModel.  Used during onModelUserDigOutChanged.
    bool m_syncingFromModel{false};
};

} // namespace NereusSDR
