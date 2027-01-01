// src/gui/DiversityDialog.h
#pragma once

// =================================================================
// src/gui/DiversityDialog.h  (NereusSDR)
// =================================================================
//
//  Copyright (C) 2026 J.J. Boyd (KG4VCF)
//
//  This program is free software; you can redistribute it and/or
//  modify it under the terms of the GNU General Public License
//  as published by the Free Software Foundation; either version 2
//  of the License, or (at your option) any later version.
//
//  This program is distributed in the hope that it will be useful,
//  but WITHOUT ANY WARRANTY; without even the implied warranty of
//  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
//  GNU General Public License for more details.
//
//  You should have received a copy of the GNU General Public License
//  along with this program; if not, write to the Free Software
//  Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA 02111-1307, USA.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): why a slice on the
//                RX2 jack cannot use diversity. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-05-27 — Created for Phase 3F Sub-Epic G Task 4 (simplified,
//                bench-minimum). NereusSDR-original code (no Thetis
//                port; no upstream attribution required). The full
//                Thetis Diversity UI (DiversityRadarWidget polar plot,
//                8-memory slots, direction finding, auto-find-null,
//                PS-pause UX) is explicitly deferred to a post-bench
//                polish iteration; this dialog ships only the operator
//                surface needed to engage diversity at the bench.
//                J.J. Boyd (KG4VCF), with AI-assisted implementation
//                via Anthropic Claude Code.
//   2026-05-27 — Sub-Epic G Task 12: embed DiversityRadarWidget
//                (polar lobe).  Sub-Epic G Task 3: 8 per-band memory
//                slot row M1-M8 with AppSettings persistence.
//                Sub-Epic G Task 21: MOX-active PS-HOLD overlay.
//                Still NereusSDR-original in structure (Qt6 dialog
//                vs C# WinForms).
//   2026-10-01 - Diversity lane: the dialog edits RadioModel's diversity
//                owner (slice A by id, diversityTargetSlice), follows it
//                as slices open and close, and disables its controls with
//                a reason while slice A is closed. J.J. Boyd (KG4VCF), with
//                AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include <QDialog>
#include <QPointer>

#include <array>

class QButtonGroup;
class QCheckBox;
class QResizeEvent;
class QSlider;
class QLabel;
class QWidget;

namespace NereusSDR {

class DiversityRadarWidget;
class RadioModel;
class SliceModel;

// DiversityDialog — bench-minimum Diversity surface (Phase 3F Sub-Epic G T4).
//
// Modeless singleton dialog opened from Tools > Diversity Dialog...
// (Ctrl+Shift+D). Operates on Slice A only (single-diversity bench path);
// per-slice and per-pan diversity expansion lands when the WDSP pdiv[]
// DivId allocator follow-up ships (see RadioModel T13 wire-up note).
//
// Controls:
//   - Enable checkbox (Slice A diversity engage)
//   - Phase slider (0..360 deg, 0.1-deg precision)
//   - Gain slider (-20..+20 dB, 0.1-dB precision)
//   - Status label
//
// State flows two-way:
//   user -> dialog -> SliceModel setters -> persistence (T2) AND
//                                           WDSP wrappers (T13)
//   external SliceModel change (e.g. persistence load) -> dialog refresh
//   via QSignalBlocker-guarded refreshFromSlice() to avoid echo loops.
class DiversityDialog : public QDialog {
    Q_OBJECT
public:
    explicit DiversityDialog(RadioModel* radioModel, QWidget* parent = nullptr);
    ~DiversityDialog() override;

protected:
    // Phase 3F Sub-Epic G Task 21: keep the PS HOLD overlay sized to
    // the dialog client area on resize.
    void resizeEvent(QResizeEvent* event) override;

private slots:
    void onEnableToggled(bool on);
    void onPhaseChanged(int sliderValue);
    void onGainChanged(int sliderValue);
    void refreshFromSlice();
    // Phase 3F Sub-Epic G Task 21: PS HOLD overlay state.
    void refreshPauseState();

private:
    // RadioModel's diversity owner (diversityTargetSlice: slice A by id,
    // never by list position), nullptr while it is closed.
    SliceModel* sliceA() const;
    // Follows the owner as slices open and close: moves the slice
    // connections to it and enables the controls, or disables them with a
    // reason when there is none.
    void bindSlice();
    void applyOwnerPresence();
    // "144V already uses the RX2 jack": diversity adds that jack as its second
    // signal, so there is nothing to combine. Empty when it can be used.
    QString rx2JackReason() const;

    // Phase 3F Sub-Epic G Task 3: 8 per-band memory slots.
    // Left-click recalls slot N into Slice A; right-click stores
    // Slice A's current phase/gain into slot N.  Slots persist per-
    // band via AppSettings under
    //   Slice0/Band<key>/DiversityMemory<N>/{Phase, Gain, Populated}.
    struct MemorySlot {
        double phaseDeg{0.0};
        double gainDb{0.0};
        bool   populated{false};
    };
    void storeMemory(int slot);
    void recallMemory(int slot);
    void refreshMemoryLabels();
    void loadMemoryFromSettings();

    RadioModel* m_radioModel{nullptr};
    // The slice the connections in bindSlice are made to.
    QPointer<SliceModel> m_boundSlice;

    QCheckBox*            m_enableBox{nullptr};
    QCheckBox*            m_autoNullBox{nullptr};
    QSlider*              m_phaseSlider{nullptr};
    QSlider*              m_gainSlider{nullptr};
    QLabel*               m_phaseLabel{nullptr};
    QLabel*               m_gainLabel{nullptr};
    QLabel*               m_statusLabel{nullptr};
    // Phase 3F Sub-Epic G Task 12: polar sensitivity radar embed.
    DiversityRadarWidget* m_radar{nullptr};
    // Phase 3F Sub-Epic G Task 3: 8 per-band memory slots.
    QButtonGroup*              m_memButtons{nullptr};
    std::array<MemorySlot, 8>  m_memorySlots{};
    // Phase 3F Sub-Epic G Task 21: translucent PS HOLD overlay shown
    // when MOX is active and Slice A diversity is engaged.  Real
    // PsccPump pause integration lands when the PS-during-MOX state
    // machine is fleshed out post-bench.
    QWidget*                   m_pauseOverlay{nullptr};
};

} // namespace NereusSDR
