#pragma once

// =================================================================
// src/gui/meters/OtherButtonItem.h  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/MeterManager.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/ucOtherButtonsOptionsGrid.cs (button
//     numbers and table sizes), original licence from Thetis source is
//     included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-16 - A Lock button standing alone as a container control draws
//                 the app's padlock: closed and glowing when locked, open when not.
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//   2026-09-24 - R-R3-49 / R-R3-21: VAX 1 / VAX 2 captions, buttons with no
//                 NereusSDR feature hidden through UnbuiltFeatures, lit and
//                 available state per button id. J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-30 - The Power button is removed (maintainer decision): never
//                 drawn, and a saved layout's Power bit is dropped on load.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-25 - Thetis button numbers (bitfield group * 32 + bit), 384
//                 slots in 12 groups, every button's visibility and the
//                 button order saved; earlier records load through the old
//                 numbering. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - Reorder: Alt-drag a button onto another to move it there,
//                 with Shift to swap the two; the order is saved. The
//                 dragged button follows the pointer in NereusSDR colours.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26 - Receive buttons (container item parity Task 60): NR,
//                 NR1-NR4, NB, NB1, NB2, MNF+, RIT, XIT, RIT0, XIT0, Lock,
//                 TS+/TS-, Mute All, Voice SQL, AF+/-, BAL+/- and the AGC
//                 buttons are offered; the NR and NB captions follow the
//                 slice. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-26 - Transmit setting buttons (container item parity Task 61):
//                 COMP, VOX, DEXP, TX EQ, CFC, CFC EQ, Leveler, PhaRot,
//                 MIC+/-, COMP+/-, VOX+/-, DRI+/-, DRI-0, TUN+/- and TUN-0
//                 are named and offered. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-10-26 - Display and window buttons (container item parity Task
//                 62): NF, Peak Blobs, Cur Info, Spots, Fill, ZTB, A-Peak,
//                 MAF+/-, Setup, Diversity and Linearity are named and
//                 offered. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-11-06 - STACK+ and STACK- are named and offered (band stack plan
//                 Task 8). J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-07 - Zero beat (step 4): ZeroBeat, Thetis ZERO_BEAT (group 2, bit
//                 2, ucOtherButtonsOptionsGrid.cs:575 [v2.10.3.15]). Simo
//                 (IU3QEZ), AI-assisted via Anthropic Claude Code.
// =================================================================

// --- From MeterManager.cs ---

/*  MeterManager.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

// --- From ucOtherButtonsOptionsGrid.cs ---

/*  ucOtherButtonsOptionsGrid.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2020-2026 Richard Samphire MW0LGE

This program is free software; you can redistribute it and/or
modify it under the terms of the GNU General Public License
as published by the Free Software Foundation; either version 2
of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with this program; if not, write to the Free Software
Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

The author can be reached by email at

mw0lge@grange-lane.co.uk
*/
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

#include "ButtonBoxItem.h"
#include "core/WdspTypes.h"
#include "gui/NereusGuiExport.h"
#include "gui/UnbuiltFeatures.h"

#include <QPointF>
#include <QUuid>
#include <QVector>

#include <optional>

namespace NereusSDR {

class ContentConfigNotifier;

// Miscellaneous control buttons + 31 macro slots.
// Ported from Thetis clsOtherButtons (MeterManager.cs:8225+).
//
// Button ids are Thetis's: bitfield group * 32 + bit (MeterManager.cs:8908-8916
// [v2.10.3.15]), 12 groups of 32 slots, bit 31 of each group never used
// (MeterManager.cs:8301-8307 [v2.10.3.15]). The grid has one slot per id;
// slot p draws id buttonMap()[p] (MeterManager.cs:39138-39152, :9398-9401
// [v2.10.3.15]).
class NEREUS_GUI_EXPORT OtherButtonItem : public ButtonBoxItem {
    Q_OBJECT

public:
    // Thetis numbers from ucOtherButtonsOptionsGrid.cs:529-755 [v2.10.3.15];
    // only the ids NereusSDR has an action for are named. The catalog
    // (OtherButtonCatalog) maps the earlier NereusSDR numbers to these.
    // Power intentionally omitted in NereusSDR (maintainer decision
    // 2026-09-30): the id keeps its Thetis index (and its saved visibility
    // bit), but the button is never drawn and a saved one is dropped.
    enum class ButtonId {
        Power = 0, Rx2 = 1, Mon = 2, Tun = 3, Mox = 4, TwoTon = 5, Dup = 6, PsA = 7,
        Xpa = 8, Rec = 9, Play = 10,
        Nr = 32, Nr1 = 33, Nr2 = 34, Nr3 = 35, Nr4 = 36,
        Anf = 37, Nb = 38, Nb1 = 39, Nb2 = 40, Snb = 41, Mnf = 42, MnfPlus = 43,
        Nf = 53,
        ZeroBeat = 66, Rit = 70, Rit0 = 71, Xit = 72, Xit0 = 73, LockA = 75,
        TuneStepUp = 77, TuneStepDown = 78, StackUp = 79, StackDown = 80,
        Avg = 96, PeakHold = 97, Ctun = 98,
        Spectrum = 99, Panadapter = 100, Scope = 101, Scope2 = 102, Phase = 103,
        Waterfall = 104, Histogram = 105, Panafall = 106, Panascope = 107,
        Spectrascope = 108, DisplayOff = 109,
        PeakBlobs = 111, CursorInfo = 112, Spots = 113, FillSpectrum = 114, Ztb = 118,
        ActivePeak = 123,
        Vac1 = 128, Vac2 = 129, Mute = 130, MuteAll = 131, Bin = 132, SubRx = 133,
        PanSwap = 134, SqlVsql = 137,
        Comp = 141, Vox = 142, Dexp = 143, TxEq = 145, Cfc = 147, CfcEq = 148,
        MafP5 = 149, MafM5 = 150,
        AfP5 = 151, AfM5 = 152, BalP5 = 153, BalM5 = 154,
        MicP1 = 160, MicM1 = 161, CompP1 = 163, CompM1 = 164, VoxP1 = 165, VoxM1 = 166,
        Leveler = 167, PhaseRot = 168,
        AgcFixed = 192, AgcLong = 193, AgcSlow = 194, AgcMedium = 195, AgcFast = 196,
        AgcCustom = 197, AgcAuto = 198, AgcP5 = 199, AgcM5 = 200,
        DriveP5 = 256, DriveM5 = 257, TuneP5 = 258, TuneM5 = 259, Drive0 = 260, Tun0 = 261,
        FormSetup = 288, FormDiversity = 296, FormLinearity = 297,
        Macro0 = 352
    };

    // From Thetis ucOtherButtonsOptionsGrid.cs:523 [v2.10.3.15] (MAX_BITFIELD_GROUP)
    static constexpr int kGroupCount = 12;
    // From Thetis MeterManager.cs:8301 [v2.10.3.15] (32 * MAX_BITFIELD_GROUP)
    static constexpr int kSlotCount = 32 * kGroupCount;
    // From Thetis ucOtherButtonsOptionsGrid.cs:524 [v2.10.3.15] (MACRO_BUTTONS_PERGROUP)
    static constexpr int kMacroCount = 31;

    enum class MacroType { Off, On, Toggle, Led, ContainerVis, Cat, MeterHold };

    struct MacroSettings {
        MacroType type{MacroType::Toggle};
        QString onText;
        QString offText;
        QString catCommand;
        int containerVisibleId{-1};
        // Thetis's macro action: send a text message to a four-character
        // MMIO endpoint (WaveNode's command port for the amplifier macros).
        bool sendViaMmio{false};
        QString mmioFourChar;
        QString mmioMessageOn;
        QString mmioMessageOff;
        // The external variable (from the same four-character endpoint) whose
        // value mirrors this button's state. Empty when the button is local.
        QString stateVariable;
        // Saved toggle/indicator state from the layout.
        bool onState{false};
    };

    explicit OtherButtonItem(QObject* parent = nullptr);

    void setButtonState(ButtonId id, bool on);
    bool buttonState(ButtonId id) const;

    // R-R3-21: the grid position of a button id, or -1.
    int indexOf(ButtonId id) const;
    // R-R3-21: dimmed, a click changes nothing and says `reason`.
    void setButtonAvailable(ButtonId id, bool available, const QString& reason = QString());
    bool isButtonAvailable(ButtonId id) const;
    // Drawn: saved visible, offered and its feature built.
    bool isButtonShown(ButtonId id) const;

    // The saved visibility of one id (Thetis _visible_bits). Bit 31 of a
    // group is never a button.
    void setButtonVisible(ButtonId id, bool visible);
    bool isButtonVisible(ButtonId id) const;
    // The 12 group bitfields, each non-negative with bit 31 clear.
    QVector<qint32> visibleGroups() const { return m_groups; }
    void setVisibleGroups(const QVector<qint32>& groups);
    // Only this id visible.
    void setOnlyVisible(ButtonId id);

    // The earlier mask: bit n set when the button NereusSDR numbered n
    // (0-31) is visible. Saved in field 8 so an older build loads the same
    // buttons; setting it changes only those buttons.
    void setVisibleBits(uint32_t legacyBits) override;

    // Slot -> id, kSlotCount entries. Setting an empty map, or one that is
    // not an order of every id, restores the identity order.
    QVector<short> buttonMap() const { return m_map; }
    void setButtonMap(const QVector<short>& map);
    void resetButtonMap();

    // True when NereusSDR has an action for this id (a named button other
    // than Power, or a macro). Any other id is never drawn; its saved
    // visibility is kept.
    bool isOffered(ButtonId id) const;

    // Container item parity Task 60: a button's caption now (the NR and NB
    // buttons name the slice's reducer and blanker). Empty restores the
    // button's own caption. The caption moves with its id on a reorder and
    // is never saved.
    void setButtonLabel(ButtonId id, const QString& label);
    QString buttonLabel(ButtonId id) const;
    // The NR button's caption for a slice's reducer: "NR" for off and NR1,
    // "NR2" to "NR4", and a NereusSDR-only reducer's own name.
    static QString nrLabel(NrSlot slot);
    // The NB button's caption for a slice's blanker: "NB" for off and NB1,
    // "NB2" for NB2.
    static QString nbLabel(NbMode mode);

    // R-R3-49: the unbuilt feature a button waits for, or nullopt for a
    // button whose feature NereusSDR has. Such a button is not drawn until
    // the feature is built; its saved visibility is kept.
    static std::optional<UnbuiltFeature> unbuiltFeatureFor(ButtonId id);
    MacroSettings& macroSettings(int macroIndex);

    Layer renderLayer() const override { return Layer::OverlayDynamic; }
    void paint(QPainter& p, int widgetW, int widgetH) override;

    // Reorder (MeterManager.cs:9322-9390 [v2.10.3.15]): Alt held at the
    // press starts a drag and clicks nothing; released over another
    // button, the dragged one moves there (Shift held: the two swap).
    bool handleMousePress(QMouseEvent* event, int widgetW, int widgetH) override;
    bool handleMouseRelease(QMouseEvent* event, int widgetW, int widgetH) override;
    bool handleMouseMove(QMouseEvent* event, int widgetW, int widgetH) override;

    QString serialize() const override;
    bool deserialize(const QString& data) override;

    // The column counts this grid offers (Thetis setup.cs).
    std::pair<int, int> columnRange() const override;

    // A Lock button alone in a container (a single control) is the flag's
    // padlock, larger: "lock" while locked, "unlock" otherwise.
    QString buttonIconName(int index) const override;
    // The padlock glows amber while locked.
    QColor buttonIconGlow(int index) const override;

signals:
    void otherButtonClicked(int buttonId);
    void macroTriggered(int macroIndex);

private:
    void onButtonClicked(int index, Qt::MouseButton button);

    static bool isValidId(int id);
    // Sets slot `index`'s saved and drawn visibility for the id the map
    // puts there (its caption and colours move with the id).
    void applySlot(int index);
    void applyAllSlots();
    // field 8's mask from the current visibility.
    void updateLegacyBits();
    QString labelFor(int id) const;
    // Puts each macro button's on/off caption on its slot.
    void refreshMacroLabels();
    // Runs a macro button: state, caption and its MMIO message.
    void runMacro(int macroIndex);
    // Follows an external variable so a button can be changed from either
    // side (the WaveNode helper's own Hold checkbox, for example).
    void onExternalData(const QUuid& guid);

    QVector<qint32> m_groups;
    QVector<short> m_map;        // slot -> id
    QVector<int> m_slotOfId;     // id -> slot
    QVector<MacroSettings> m_macroSettings;

    // The slot being dragged and the slot under the pointer, or -1
    // (Thetis _dragging_index, _last_draged_to).
    int m_dragIndex{-1};
    int m_dragTarget{-1};
    QPointF m_dragPoint;
    bool m_dragMoved{false};
    // A reorder is saved through this: its container commits the new
    // record to the layout (ContainerContentHost).
    ContentConfigNotifier* m_configNotifier{nullptr};
};

} // namespace NereusSDR
