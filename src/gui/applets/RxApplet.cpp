// =================================================================
// src/gui/applets/RxApplet.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/console.cs, original licence from Thetis source is included below
//   Project Files/Source/Console/console.resx (upstream has no top-of-file header — project-level LICENSE applies)
//   Project Files/Source/Console/setup.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-13 - Reversible compact dock layout by J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-11-26 - updateAgcAutoVisuals sets the AUTO badge's style sheet only
//                 when it changes, so the auto-AGC timer no longer redraws it.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-05 - Corrections for review findings. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-11-04 - Right-click on the AUTO button, on this panel and on an
//                 RX AGC copy, opens Setup on the AGC/ALC page. The slider
//                 already did. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-10-26 - The dynamic shows and hides of a copy's antenna buttons,
//                 preamp check box and AGC info line go through the copy's
//                 parts, so a container copy that hides one keeps it
//                 hidden. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-24 - A RX Filter copy's passband centre drag goes through
//                 SliceModel::shiftFilter, as the applet's own passband
//                 does. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-10-24 - Review fixes for the container copies: a copy's RX1
//                 preamp, step attenuator and preamp edits go through the
//                 applet's own controls (one state); the filter preset
//                 click and edit/reset menu are one helper for the row and
//                 its copies; a preview copy is inert and never rebuilds
//                 the row; copies leave the copy lists when destroyed; the
//                 moved comments are restored. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-10-23 - RX Filter copies honour hideTop and hideBottom.
//                 Brian Sutton, AI-assisted via xAI Grok.
//   2026-10-23 - The RX applet's jobs as container copies. The applet's
//                 own panel is unchanged; the applet wires each copy.
//                 Brian Sutton, AI-assisted via xAI Grok.
//   2026-10-22 - The passband widget's centre drag moves the filter with
//                SliceModel::shiftFilter, as Thetis's filter shift and
//                width sliders do (console.cs:35202, 35420 [v2.10.3.15]).
//                J.J. Boyd (KG4VCF), with AI-assisted transformation via
//                Claude Code.
//   2026-10-22 - RX-only 4 and 5 are named by the XVTR label. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-14 - Create/hide the existing RX1 preamp toggle on local late
//                 capability changes as well as remote changes. J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex. NereusSDR-original.
//   2026-10-14 - Preserve SKU-specific RX-only selections during antenna
//                 read-back and initial populate (PR #262 review finding).
//                 NereusSDR-original. J.J. Boyd (KG4VCF), AI-assisted via
//                 OpenAI Codex.
//   2026-10-14 - Refuse blocked TX popup choices using the existing local
//                 or mirrored Alex flags (PR #96 review). J.J. Boyd
//                 (KG4VCF), AI-assisted via OpenAI Codex. NereusSDR-original.
//   2026-10-13 — Route operator S-ATT edits to the displayed RX/TX lane.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-12 — J.J. Boyd (KG4VCF), gate experimental RADE V2 opt-in;
//                AI-assisted implementation via OpenAI Codex.
//   2026-10-12 - JJ's option B: fit small workspace text to the approved
//                 11 logical-pixel floor. J.J. Boyd (KG4VCF), AI-assisted
//                 via OpenAI Codex. Classic geometry and colors retained.
//   2026-10-03 — Clear Qt6.11 Cocoa's stale preamp popup cell cache before
//                 rebuilding its items. J.J. Boyd (KG4VCF), AI-assisted
//                 via OpenAI Codex.
//   2026-04-17 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//                 Structural pattern follows AetherSDR (ten9876/AetherSDR,
//                 GPLv3).
//   2026-09-23 - R-R3-21: the ATT/S-ATT row and the RX1 preamp toggle are
//                 disabled with a plain reason on a remote-station model,
//                 where no local step attenuator is wired; the XIT row and
//                 the filter-preset Shift-click TX match follow the
//                 negotiated transmit permission. J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via Anthropic
//                 Claude Code.
//   2026-09-23 - R-R3-46: in a remote window the preamp items and S-ATT
//                 range follow the Core's board. J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-23 - R-R3-46 / R-R3-21: in a remote window the ATT/S-ATT row,
//                 the preamp combo and the RX1 preamp toggle show and write
//                 the Core's `stepAtt` object, enabled while the Core takes
//                 the window's edits and otherwise disabled with its plain
//                 reason. J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-09-23 - R-R3-46: in a remote window the RX1 preamp toggle is
//                 built when the Core's dual-ADC board arrives, and hidden
//                 on a single-ADC board. J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-24 - iPhone app Task 19 (R-IOS-06): the AGC items and the
//                 AGC-T range come from ControlRanges.h, which the Core's
//                 catalogue reads too. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-24 - iPhone app follow-up (R-IOS-06): the SQL slider's range
//                 comes from ControlRanges.h too. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-24 - R-R3-49 (parity Task 1): the filter-preset Shift-click TX
//                 passband match follows setTransmitSettingsPermitted and
//                 says why when it cannot. J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
//   2026-09-25 - R-R3-49, R-R3-21 (parity Task 11): the XIT row writes the
//                 slice in a remote window as the VFO flag's XIT does; it
//                 no longer follows the transmit permission, and
//                 setTransmitPermitted, which gated only it, is gone.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-28 - R-R3-46 / R-R3-11: S-ATT shows and sets the attenuator of
//                 the slice's own ADC (the other ADC's own value for a slice
//                 on it), in a local and a remote window.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-29 - R-R3-46 / R-R3-11: the ATT / S-ATT / A-ATT label and the
//                 control shown follow the slice's own ADC's enable and
//                 auto-attenuate; the preamp choice (slice A's input's) is
//                 disabled with the reason for a slice on the other ADC.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-30 - Level Cal fix wave: a slice on the other ADC shows and
//                 sets RX2's own preamp mode from RX2's list (Thetis
//                 comboRX2Preamp, RX2PreampMode, console.cs:19413-19520,
//                 40883-40889 [v2.10.3.15]), local and remote; a remote
//                 window of an older Core shows it disabled with the reason.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-30 - Level Cal 2 review: a slice on the other ADC's S-ATT box
//                 stops at 31 dB (rx2MaxAttenuation). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-30 - TX rulings (item 3, JJ): on a listened slice the
//                 attenuator and preamp controls (ATT row, S-ATT, the preamp
//                 choice, RX1 preamp) are disabled with the reason naming the
//                 controlling device, and their write sites return early.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-30 - core-slice take-over: the tab menu's Take control is
//                 disabled with the Core's words when it refuses the take.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-30: Fix wave GUI-M5: the step attenuator connections are
//               kept and dropped on each slice change. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-01: Added approved compact STEP units during PR review by
//                 J.J. Boyd (KG4VCF), with AI assistance via OpenAI Codex.
//   2026-10-06 - Radio speaker plan Task 5 (R-SPK-19, D7): the lock button
//                 shows the app's own lock / unlock icons (AppIcon) in place
//                 of colour emoji text. J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2026-10-15  J.J. Boyd (KG4VCF): rows change after a real model reset
//               (resetItemsBeforeRowChange), so accessibility cannot read a
//               deleted cell. AI-assisted via Anthropic Claude Code.
//   2026-10-15  J.J. Boyd (KG4VCF): the mode combo resets too before a
//               RADE v2 mode is added or removed. AI-assisted via Anthropic
//               Claude Code.
//   2026-10-22  J.J. Boyd (KG4VCF): right-click and drop-down menus are
//               no longer built on the stack; ScopedChildWidget (ported
//               from Longpath) frees each once, so a parent that dies
//               while its menu is open no longer frees it twice. With
//               AI-assisted transformation via Claude Code.
// =================================================================

//=================================================================
// console.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems 
// Copyright (C) 2010-2020  Doug Wigley
// Credit is given to Sizenko Alexander of Style-7 (http://www.styleseven.com/) for the Digital-7 font.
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
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Modifications to support the Behringer Midi controllers
// by Chris Codella, W2PA, May 2017.  Indicated by //-W2PA comment lines. 
// Modifications for using the new database import function.  W2PA, 29 May 2017
// Support QSK, possible with Protocol-2 firmware v1.7 (Orion-MkI and Orion-MkII), and later.  W2PA, 5 April 2019 
// Modfied heavily - Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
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

// Migrated to VS2026 - 18/12/25 MW0LGE v2.10.3.12

//
// Upstream source 'Project Files/Source/Console/console.resx' has no top-of-file GPL header —
// project-level Thetis LICENSE applies.

//=================================================================
// setup.cs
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
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//
//=================================================================
// Continual modifications Copyright (C) 2019-2026 Richard Samphire (MW0LGE)
//=================================================================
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

#include "RxApplet.h"
#include "RxEqDialog.h"
#include "AudioChainDialog.h"
#include <QDateTime>
#include "RxControlSections.h"
#include "gui/ScopedChildWidget.h"
#include "gui/styles/RequestedStyleSheet.h"
#include "gui/styles/WorkspacePreview.h"
#include "gui/TuneStepLabel.h"

#include <QFontMetrics>
#include <QEvent>
#include <QMouseEvent>
#include <QGuiApplication>

#include "core/BoardCapabilities.h"
#include "core/AppSettings.h"
#include "core/ControlRanges.h"
#include "core/HpsdrModel.h"
#include "core/RxChannel.h"
#include "core/ParaEqCurve.h"
#include "core/SkuUiProfile.h"
#include "core/P2RadioConnection.h"
#include "gui/AntennaPopupBuilder.h"
#include "core/accessories/AlexAntennaFacade.h"
#include "core/RadioConnection.h"
#include "core/StepAttenuatorController.h"
#include "core/StepAttenuatorFacade.h"
#include "core/accessories/AlexController.h"
#include "core/session/IStationLink.h"
#include "gui/ComboStyle.h"
#include "gui/QtCocoaAccessibleTableCache.h"
#include "gui/StyleConstants.h"
#include "gui/styles/PopupMenuStyle.h"
#include "gui/widgets/AppIcon.h"
#include "gui/widgets/FilterPassbandWidget.h"
#include "gui/widgets/VfoWidget.h"  // VfoWidget::sliceColor — shared slice palette
#include "models/PanadapterModel.h"
#include "models/FilterPresetStore.h"
#include "models/RadioModel.h"
#include "models/RxEqModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "gui/widgets/FilterPresetEditDialog.h"

#include <algorithm>
#include <cmath>

#include <QAction>
#include <QAbstractItemView>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QStyleOptionComboBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSizePolicy>
#include <QTimer>
#include <QMenu>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QToolButton>
#include <QVBoxLayout>

namespace NereusSDR {

namespace {

// Attack preset shared with the TX drive guard. The settings key stores
// "fast", "normal" (default) or "slow"; a step is confirmed by hot polls
// first, then the step interval applies.
struct GuardAttackPreset {
    int confirmPolls = 2;
    qint64 stepMs = 250;
};

GuardAttackPreset guardAttackPreset(const QString& key)
{
    const QString value =
        AppSettings::instance().value(key, QStringLiteral("normal"))
            .toString().trimmed().toLower();
    if (value == QStringLiteral("fast")) { return {1, 100}; }
    if (value == QStringLiteral("slow")) { return {3, 500}; }
    return {2, 250};
}

// Release preset shared with the TX drive guard. The settings key stores
// "fast", "normal" (default), "slow" or "hold".
struct GuardReleasePreset {
    qint64 holdMs = 3000;
    qint64 stepMs = 1000;
    bool enabled = true;
};

GuardReleasePreset guardReleasePreset(const QString& key)
{
    const QString value =
        AppSettings::instance().value(key, QStringLiteral("normal"))
            .toString().trimmed().toLower();
    if (value == QStringLiteral("fast")) { return {1000, 500, true}; }
    if (value == QStringLiteral("slow")) { return {10000, 2000, true}; }
    if (value == QStringLiteral("hold")) { return {0, 0, false}; }
    return {3000, 1000, true};
}

// Fixed controls retain their classic geometry when the look is switched off.
class RxControlFit final : public QObject {
public:
    explicit RxControlFit(QWidget* control, bool combo) : QObject(control), m_combo(combo) {
        control->installEventFilter(this);
        fit(control);
    }
protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::StyleChange || event->type() == QEvent::FontChange
            || event->type() == QEvent::Show || event->type() == QEvent::Polish) {
            fit(static_cast<QWidget*>(watched));
        }
        return false;
    }
private:
    void fit(QWidget* control) const {
        if (!m_combo) {
            control->setFixedHeight(WorkspacePreview::enabled() ? 49 : 48);
            return;
        }
        if (!WorkspacePreview::enabled()) {
            control->setFixedWidth(52);
            return;
        }
        auto* combo = static_cast<QComboBox*>(control);
        const QFontMetrics metrics(WorkspacePreview::readableFont(combo->font(), combo), combo);
        int widest = 0;
        for (int index = 0; index < combo->count(); ++index) {
            widest = std::max(widest, metrics.horizontalAdvance(combo->itemText(index)));
        }
        QStyleOptionComboBox option;
        option.initFrom(combo);
        option.currentText = combo->currentText();
        option.rect.setWidth(54);
        const QRect field = combo->style()->subControlRect(QStyle::CC_ComboBox, &option,
                                                           QStyle::SC_ComboBoxEditField, combo);
        // The resolved style supplies its arrow, frame and horizontal padding.
        const int chrome = option.rect.width() - field.width();
        combo->setFixedWidth(std::max(54, widest + chrome + 2));
    }
    bool m_combo;
};

// JJ's option B, 2026-10-12 (Codex): keep the AUTO badge's original
// palette and classic box, and fit the final workspace font after updates.
class AutoBadgeFit final : public QObject {
public:
    explicit AutoBadgeFit(QPushButton* badge) : QObject(badge) {
        badge->installEventFilter(this);
        fit(badge);
    }
protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() == QEvent::FontChange || event->type() == QEvent::StyleChange
            || event->type() == QEvent::Show || event->type() == QEvent::Polish) {
            fit(static_cast<QPushButton*>(watched));
        }
        return false;
    }
private:
    static void fit(QPushButton* badge) {
        if (!WorkspacePreview::enabled()) {
            badge->setFixedSize(30, 14);
            return;
        }
        const QFontMetrics metrics(WorkspacePreview::readableFont(badge->font(), badge), badge);
        // Three pixels padding and the one-pixel border on each side.
        badge->setFixedSize(std::max(30, metrics.horizontalAdvance(badge->text()) + 8),
                            std::max(14, metrics.height() + 4));
    }
};

// Logical size of the lock button's icon inside its 20 x 20 button.
constexpr int kLockIconPx = 16;
} // namespace

// ─── RxApplet ─────────────────────────────────────────────────────────────────

RxApplet::RxApplet(SliceModel* slice, RadioModel* model, QWidget* parent)
    : AppletWidget(model, parent)
    , m_slice(slice)
{
    buildUi();
    const auto refreshRadeV2Modes = [this] {
        const QSignalBlocker block(m_modeCombo);
        const bool enabled = m_model && m_model->radeV2Enabled();
        for (const QString& name : {QStringLiteral("RADE2-U"), QStringLiteral("RADE2-L")}) {
            const int index = m_modeCombo->findText(name);
            if (enabled && index < 0) {
                resetItemsBeforeRowChange(m_modeCombo);
                m_modeCombo->addItem(name);
                m_modeCombo->setItemData(m_modeCombo->count() - 1,
                    QStringLiteral("Experimental RADE v2 speech mode"), Qt::ToolTipRole);
            } else if (!enabled && index >= 0) {
                resetItemsBeforeRowChange(m_modeCombo);
                m_modeCombo->removeItem(index);
            }
        }
        if (m_slice) {
            const QString name = SliceModel::modeName(m_slice->dspMode());
            m_modeCombo->setPlaceholderText(name);
            m_modeCombo->setCurrentIndex(m_modeCombo->findText(name));
            if (isRade2DspMode(m_slice->dspMode())) { rebuildFilterButtons(m_slice->dspMode()); }
        }
    };
    refreshRadeV2Modes();
    if (m_model) {
        connect(m_model, &RadioModel::radeV2AvailabilityChanged, this, refreshRadeV2Modes);
    }


    // Phase 3P-F Task 4: observe the first panadapter for band changes so the
    // antenna buttons repopulate when the user QSYs across a band boundary.
    // Also do an initial populate at construction time.
    if (m_model && !m_model->panadapters().isEmpty()) {
        m_pan = m_model->panadapters().first();
        connect(m_pan, &PanadapterModel::bandChanged,
                this, &RxApplet::populateAntennaButtons);
        populateAntennaButtons(m_pan->band());
    }

    // Also repopulate when AlexController antennaChanged fires for the current band.
    if (m_model) {
        connect(&m_model->alexControllerMutable(), &AlexController::antennaChanged,
                this, [this](Band band) {
            if (m_pan && band == m_pan->band()) {
                populateAntennaButtons(band);
            }
        });
    }

    // Stage C2: subscribe to FilterPresetStore so user edits/reorders/resets
    // immediately update the filter button grid.
    if (m_model && m_model->filterPresetStore()) {
        connect(m_model->filterPresetStore(), &FilterPresetStore::presetsChanged,
                this, [this](DSPMode mode) {
            // Only rebuild when the changed mode matches the currently-active mode.
            if (m_slice && mode == m_slice->dspMode()) {
                rebuildFilterButtons(mode);
                updateFilterButtons();
            }
        });
    }

    // A slice supplied at construction also needs late updates from the Core.
    connectSlice(m_slice);
    syncFromModel();

    // R-R3-49 (parity Task 1): a remote-station model starts with the
    // transmit settings denied until the handshake grants them. XIT is a
    // slice setting and writes in a remote window (parity Task 11).
    if (m_model && !m_model->ownsLocalDsp()) {
        setTransmitSettingsPermitted(false);
    }

    // R-R3-46 / R-R3-21: a remote window has no attenuator of its own. The
    // row shows and writes the Core's (the mirrored `stepAtt` object), and
    // is usable only while the Core takes its edits; until then it is
    // disabled with the object's plain reason.
    if (m_model && !m_model->ownsLocalDsp()) {
        wireRemoteStepAtt();
    }
}

namespace {

// The ATT/S-ATT/A-ATT label for a remote window: the same labels
// connectSlice() gives a local one (mi0bot-Thetis console.cs:21342-21365
// [v2.10.3.13-beta2] AutoAttRX1 setter, widened to every board there).
QString remoteAttLabelText(bool stepOn, bool autoOn)
{
    if (!stepOn) {
        return QStringLiteral("ATT");
    }
    return autoOn ? QStringLiteral("A-ATT") : QStringLiteral("S-ATT");
}

} // namespace

void RxApplet::wireRemoteStepAtt()
{
    StepAttenuatorFacade* stepAtt = m_model ? m_model->stepAttFacade() : nullptr;
    if (!stepAtt) {
        return;
    }
    // The window's edits: each is a property write the Core applies through
    // its own controller; the value it settles on comes back below.
    // R-R3-46 / R-R3-11: the attenuator of this slice's own ADC.
    connect(m_stepAttSpin, QOverload<int>::of(&QSpinBox::valueChanged),
            this, [this, stepAtt](int dB) {
        if (isListening()) { return; }  // TX rulings (item 3)
        stepAtt->setAttenuationDbForSlice(m_slice ? m_slice->sliceIndex() : 0, dB);
    });
    connect(m_preampCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this, stepAtt](int idx) {
        if (idx < 0) { return; }  // guard during clear/repopulate
        if (isListening()) { return; }  // TX rulings (item 3)
        const int mode = m_preampCombo->itemData(idx).toInt();
        if (m_preampShowsRx2) {
            stepAtt->setRx2PreampMode(mode);
        } else {
            stepAtt->setPreampMode(mode);
        }
    });

    // The Core's values.
    for (auto signal : {&StepAttenuatorFacade::enabledChanged,
                        &StepAttenuatorFacade::autoAttEnabledChanged,
                        &StepAttenuatorFacade::rx1PreampChanged,
                        &StepAttenuatorFacade::rx2StepAttEnabledChanged,
                        &StepAttenuatorFacade::rx2AutoAttEnabledChanged}) {
        connect(stepAtt, signal, this, [this](bool) { showRemoteStepAttValues(); });
    }
    for (auto signal : {&StepAttenuatorFacade::attenuationDbChanged,
                        &StepAttenuatorFacade::preampModeChanged,
                        &StepAttenuatorFacade::minDbChanged,
                        &StepAttenuatorFacade::maxDbChanged,
                        &StepAttenuatorFacade::rx2AttenuationDbChanged,
                        &StepAttenuatorFacade::rx2SliceMaskChanged,
                        &StepAttenuatorFacade::rx2PreampModeChanged}) {
        connect(stepAtt, signal, this, [this](int) { showRemoteStepAttValues(); });
    }
    connect(stepAtt, &StepAttenuatorFacade::windowAvailabilityChanged,
            this, [this](bool) { applyRemoteStepAttAvailability(); });

    showRemoteStepAttValues();
    applyRemoteStepAttAvailability();
}

void RxApplet::showRemoteStepAttValues()
{
    StepAttenuatorFacade* stepAtt = m_model ? m_model->stepAttFacade() : nullptr;
    if (!stepAtt) {
        return;
    }
    // The Core's range is its own radio's; it is shown once the Core offers
    // the attenuator (before that the board table from setBoardCapabilities
    // stands).
    if (stepAtt->windowAvailable() && m_stepAttSpin) {
        QSignalBlocker blk(m_stepAttSpin);
        m_stepAttSpin->setRange(stepAtt->minDb(), stepAtt->maxDb());
    }
    showStepAttValueForSlice();
    showPreampModeForSlice();
    if (m_rx1PreampToggle) {
        QSignalBlocker blk(m_rx1PreampToggle);
        m_rx1PreampToggle->setChecked(stepAtt->rx1Preamp());
    }
    refreshAttForSlice();
}

// R-R3-46 / R-R3-11: the ATT / S-ATT / A-ATT label and the control shown
// follow the step attenuator of the slice's own ADC: slice A's (RX1's)
// enable and auto-attenuate, or for a slice on the other ADC RX2's own
// (Thetis _rx2_step_att_enabled, _auto_att_rx2), local and remote. The
// preamp choice is slice A's input's (RX1's preamp mode); on the other ADC
// it is RX2's own (Thetis comboRX2Preamp and RX2PreampMode), disabled with
// the reason in a remote window whose Core does not carry it.
void RxApplet::refreshAttForSlice()
{
    if (!m_model || !m_attLabel || !m_attStack) {
        return;
    }
    const int sliceId = m_slice ? m_slice->sliceIndex() : 0;
    bool rx2 = false;
    bool stepOn = false;
    bool autoOn = false;
    if (m_model->ownsLocalDsp()) {
        const StepAttenuatorController* c = m_model->stepAttController();
        if (!c) {
            return;
        }
        rx2 = sliceId >= 0 && sliceId < 32 && (c->rx2SliceMask() & (1u << sliceId)) != 0;
        stepOn = rx2 ? c->rx2StepAttEnabled() : c->stepAttEnabled();
        autoOn = rx2 ? c->rx2AutoAttEnabled() : c->autoAttEnabled();
    } else {
        const StepAttenuatorFacade* stepAtt = m_model->stepAttFacade();
        if (!stepAtt) {
            return;
        }
        rx2 = stepAtt->sliceUsesRx2(sliceId);
        stepOn = rx2 ? stepAtt->rx2StepAttEnabled() : stepAtt->enabled();
        autoOn = rx2 ? stepAtt->rx2AutoAttEnabled() : stepAtt->autoAttEnabled();
    }
    m_attLabel->setText(remoteAttLabelText(stepOn, autoOn));
    m_attStack->setCurrentIndex(stepOn ? 1 : 0);
    if (m_preampCombo) {
        if (rx2 != m_preampShowsRx2) {
            fillPreampCombo(rx2);
        }
        showPreampModeForSlice();
        const bool remoteBlocked = !m_model->ownsLocalDsp() && m_model->stepAttFacade()
            && !m_model->stepAttFacade()->windowAvailable();
        if (!remoteBlocked) {
            const bool rx2Unavailable = rx2 && !m_model->rx2PreampModeAvailable();
            setAttControlState(m_preampCombo, !rx2Unavailable,
                               rx2Unavailable ? IStationLink::rx2PreampModeUnavailableReason()
                                              : QString());
        }
    }
    pushStateToCopies();
}

// Level Cal: RX1's list (Thetis SetComboPreampForHPSDR) or RX2's own.
// From Thetis console.cs:40883-40889 [v2.10.3.15] (comboRX2Preamp's list
// by model; BoardCapsTable::rx2PreampItemsForBoard).
//   ... || HardwareSpecific.Model == HPSDRModel.REDPITAYA) //DH1KLM
//       comboRX2Preamp.Items.AddRange(anan100d_preamp_settings);
// [original inline comment from console.cs:40878, RX1's list]
//   // case HPSDRModel.REDPITAYA: // DH1KLM: removed for compatibility reasons
void RxApplet::fillPreampCombo(bool rx2)
{
    if (!m_preampCombo) {
        return;
    }
    // A board rebuild keeps the choice; a switch between the two lists
    // starts from the first item, and the caller shows that list's mode.
    const QVariant current = rx2 == m_preampShowsRx2 ? m_preampCombo->currentData() : QVariant();
    QSignalBlocker blk(m_preampCombo);
    resetItemsBeforeRowChange(m_preampCombo);
    m_preampCombo->clear();
    const auto items = rx2 ? BoardCapsTable::rx2PreampItemsForBoard(m_preampBoard)
                           : BoardCapsTable::preampItemsForBoard(m_preampBoard, m_preampAlex);
    for (const auto& item : items) {
        m_preampCombo->addItem(QString::fromLatin1(item.label), item.modeInt);
    }
    m_preampShowsRx2 = rx2;
    const int keep = current.isValid() ? m_preampCombo->findData(current) : -1;
    m_preampCombo->setCurrentIndex(keep >= 0 ? keep : 0);
    pushStateToCopies();
}

void RxApplet::showPreampModeForSlice()
{
    if (!m_preampCombo || !m_model) {
        return;
    }
    int mode = 0;
    if (m_model->ownsLocalDsp()) {
        const StepAttenuatorController* c = m_model->stepAttController();
        if (!c) {
            return;
        }
        mode = static_cast<int>(m_preampShowsRx2 ? c->rx2PreampMode() : c->preampMode());
    } else {
        const StepAttenuatorFacade* stepAtt = m_model->stepAttFacade();
        if (!stepAtt) {
            return;
        }
        mode = m_preampShowsRx2 ? stepAtt->rx2PreampMode() : stepAtt->preampMode();
    }
    const int at = m_preampCombo->findData(mode);
    if (at >= 0) {
        QSignalBlocker blk(m_preampCombo);
        m_preampCombo->setCurrentIndex(at);
    }
    pushStateToCopies();
}

void RxApplet::showStepAttValueForSlice()
{
    if (!m_stepAttSpin || !m_model) {
        return;
    }
    // R-R3-46 / R-R3-11: a slice on the other ADC shows that ADC's own
    // attenuator (Thetis RX2's), every other slice slice A's.
    const int sliceId = m_slice ? m_slice->sliceIndex() : 0;
    int dB = 0;
    // Level Cal 2 review: a slice on the other ADC stops at RX2's own top,
    // the second ADC's 0-31 dB field (StepAttenuatorController::
    // rx2MaxAttenuation); every other slice at RX1's.
    int maxDb = m_stepAttSpin->maximum();
    if (m_model->ownsLocalDsp()) {
        const StepAttenuatorController* c = m_model->stepAttController();
        if (!c) {
            return;
        }
        const bool rx2 = sliceId >= 0 && sliceId < 32
            && (c->rx2SliceMask() & (1u << sliceId)) != 0;
        dB = rx2 ? c->rx2AttenuatorDb() : c->attenuatorDb();
        maxDb = rx2 ? c->rx2MaxAttenuation() : c->maxAttenuation();
    } else {
        const StepAttenuatorFacade* stepAtt = m_model->stepAttFacade();
        if (!stepAtt) {
            return;
        }
        dB = stepAtt->attenuationDbForSlice(sliceId);
        if (stepAtt->windowAvailable()) {
            maxDb = stepAtt->sliceUsesRx2(sliceId)
                ? std::min(stepAtt->maxDb(), StepAttenuatorController::kRx2StepAttMaxDb)
                : stepAtt->maxDb();
        }
    }
    QSignalBlocker blk(m_stepAttSpin);
    m_stepAttSpin->setMaximum(maxDb);
    m_stepAttSpin->setValue(dB);
    pushStateToCopies();
}

void RxApplet::applyRemoteStepAttAvailability()
{
    StepAttenuatorFacade* stepAtt = m_model ? m_model->stepAttFacade() : nullptr;
    if (!stepAtt) {
        return;
    }
    const bool available = stepAtt->windowAvailable();
    const QString tip = available ? QString() : stepAtt->windowUnavailableReason();
    for (QWidget* w : {static_cast<QWidget*>(m_attStack),
                       static_cast<QWidget*>(m_attLabel),
                       static_cast<QWidget*>(m_rx1PreampToggle)}) {
        if (w) {
            setAttControlState(w, available, tip);
        }
    }
    for (const auto& section : m_attCopies) {
        if (!section) { continue; }
        for (QWidget* w : {static_cast<QWidget*>(section->stack()),
                           static_cast<QWidget*>(section->label()),
                           static_cast<QWidget*>(section->rx1Preamp()),
                           static_cast<QWidget*>(section->preampCombo()),
                           static_cast<QWidget*>(section->stepSpin())}) {
            if (w) { setAttControlState(w, available, tip); }
        }
    }
    showRemoteStepAttValues();
}

// Phase 3P-B Task 10: the RX1 preamp toggle for dual-ADC boards, in the OVL
// row. R-R3-46: built once, from buildUi() for a board known then, or from
// setBoardCapabilities() when a remote window learns the Core's board.
void RxApplet::ensureRx1PreampToggle()
{
    if (m_rx1PreampToggle || !m_ovlRow) {
        return;
    }
    m_rx1PreampToggle = new QCheckBox(QStringLiteral("RX1 preamp"), this);
    m_rx1PreampToggle->setObjectName(QStringLiteral("RxRx1PreampToggle"));
    m_rx1PreampToggle->setStyleSheet(QStringLiteral(
        "QCheckBox { color: %1; font-size: 10px; }"
        "QCheckBox::indicator { width: 12px; height: 12px; }").arg(Style::kTitleText));
    // Phase 3P-B Task 10: RX1 preamp wires to P2RadioConnection::setRx1Preamp
    // which routes to CodecContext.p2Rx1Preamp → byte 1403 bit 1.
    connect(m_rx1PreampToggle, &QCheckBox::toggled, this, [this](bool on) {
        onRx1PreampToggled(on);
        pushStateToCopies();
    });
    m_ovlRow->addWidget(m_rx1PreampToggle);
    // TX rulings (item 3): built while listening, it is held at once.
    holdForListening(m_rx1PreampToggle);
}

void RxApplet::setCompactDock(bool compact)
{
    // Share the antenna row with the mode selector when extra slices
    // and preamp controls need the height of another row.
    m_tuningRows->setDirection(compact ? QBoxLayout::LeftToRight : QBoxLayout::TopToBottom);
}

void RxApplet::buildUi()
{
    // Outer layout: zero margins, zero spacing (title bar flush).
    // Inner body: 4px sides, 2px top/bottom, 2px row spacing.
    // From AetherSDR RxApplet::buildUI() outer/inner layout pattern.
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);

    auto* body = new QWidget(this);
    body->setStyleSheet(QStringLiteral("background: %1;").arg(Style::kPanelBg));
    auto* root = new QVBoxLayout(body);
    root->setContentsMargins(4, 2, 4, 2);
    root->setSpacing(2);
    outer->addWidget(body);

    // ── Phase 3F (Bug 3): per-slice tab row (populated by updateSliceButtons) ──
    // One checkable QToolButton per live slice (A/B/C...). Hidden until there
    // is more than one slice; then it lets the operator pick which slice the
    // RX applet (and active-slice surfaces) follow. Workflow ported from
    // AetherSDR RxApplet buildUI slice-tab row (RxApplet.cpp:347 [@6a142807]).
    {
        m_sliceTabRow = new QWidget(this);
        m_sliceTabRow->setVisible(false);  // shown once >1 slice exists
        m_sliceTabLayout = new QHBoxLayout(m_sliceTabRow);
        m_sliceTabLayout->setContentsMargins(0, 0, 0, 0);
        m_sliceTabLayout->setSpacing(2);
        m_sliceGroup = new QButtonGroup(this);
        m_sliceGroup->setExclusive(true);
        m_sliceTabLayout->addStretch();  // keep tabs left-aligned
        root->addWidget(m_sliceTabRow);

        connect(m_sliceGroup, &QButtonGroup::idClicked, this,
                [this](int sliceIndex) {
            if (sliceIndex >= 0) {
                emit sliceActivationRequested(sliceIndex);
            }
        });
    }

    m_tuningRows = new QVBoxLayout;
    root->addLayout(m_tuningRows);

    // ── Row 1: badge | lock | RX ant | TX ant | stretch | filter label ────
    // From AetherSDR RxApplet.cpp lines 243-336
    {
        auto* row = new QHBoxLayout;
        row->setSpacing(3);

        // Control 1: Slice letter badge (stable slice-ID letter)
        // 20×20, slice-identity background, white text, 3px radius
        m_sliceBadge = new QLabel(QStringLiteral("A"), this);
        m_sliceBadge->setFixedSize(20, 20);
        m_sliceBadge->setAlignment(Qt::AlignCenter);
        m_sliceBadge->setStyleSheet(QStringLiteral(
            "QLabel { background: %1; color: %2;"
            " border-radius: 3px; font-weight: bold; font-size: 11px; }"
        ).arg(VfoWidget::sliceColor(0).name(), Style::kBlueText));
        row->addWidget(m_sliceBadge);
        // Slice control plan Task 15: the badge's menu offers the bound
        // slice's access actions, so Take control is reachable with a
        // single slice (when the tab row is hidden) too.
        m_sliceBadge->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(m_sliceBadge, &QWidget::customContextMenuRequested, this,
                [this](const QPoint& pos) {
            showSliceMenu(m_badgeSliceId, m_sliceBadge, pos);
        });

        // Control 2: Lock button (checkable, 20×20, AppIcon unlock/lock;
        // colour emoji replaced by the app's own icons, R-SPK-19 / D7)
        // Live in S2.9 — wired to SliceModel::setLocked (client-side guard).
        // Checked color: #4488ff.
        // §A2 one-off: #4488ff is NereusSDR-original "live blue" (lock + RX-ant accents).
        // Not the same as kBlueBg (#0070c0) or kAccent (#00b4d8). Flagged for B7/B3 review.
        m_lockBtn = new QPushButton(this);
        m_lockBtn->setObjectName(QStringLiteral("RxLockButton"));
        AppIcon::apply(m_lockBtn, QStringLiteral("unlock"), kLockIconPx);
        m_lockBtn->setCheckable(true);
        m_lockBtn->setFixedSize(20, 20);
        m_lockBtn->setFlat(true);
        m_lockBtn->setStyleSheet(QStringLiteral(
            "QPushButton { font-size: 13px; padding: 0; background: transparent; border: none; }"
            "QPushButton:checked { color: #4488ff; }"  // §A2 one-off "live blue"
        ));
        connect(m_lockBtn, &QPushButton::toggled, this, [this](bool locked) {
            AppIcon::apply(m_lockBtn, locked ? QStringLiteral("lock") : QStringLiteral("unlock"),
                           kLockIconPx);
            if (!m_updatingFromModel && m_slice && !isListening()) {
                m_slice->setLocked(locked);
            }
        });
        row->addWidget(m_lockBtn);
        // Lock is live in S2.9 — no NYI badge.

        // RX equalizer: opens the RX EQ dialog (global curve, applied in
        // WDSP's RXAEQ stage after demodulation). The button mirrors the
        // model: lit while the equalizer is on, dark while it is off - which
        // includes the TX/N check, which disables it for the monitored path.
        m_eqBtn = new QPushButton(QStringLiteral("EQ"), this);
        m_eqBtn->setObjectName(QStringLiteral("RxEqButton"));
        m_eqBtn->setFlat(true);
        m_eqBtn->setCheckable(true);
        m_eqBtn->setStyleSheet(QStringLiteral(
            "QPushButton {"
            "  color: #4488ff; background: transparent; border: none;"
            "  font-size: 10px; font-weight: bold; padding: 0 2px;"
            "}"
            "QPushButton:hover { color: #66aaff; }"
            "QPushButton:checked { color: #00e0ff; }"));
        const auto syncEqButton = [this] {
            if (!m_model || !m_eqBtn) { return; }
            const bool on = m_model->rxEqModel().rxEqEnabled();
            const bool txCheck = m_model->transmitModel().txAudioCheckEnabled();
            {
                const QSignalBlocker block(m_eqBtn);
                m_eqBtn->setChecked(on);
            }
            m_eqBtn->setToolTip(
                txCheck
                    ? tr("Receive equalizer is off while TX audio check (TX/N) is on; "
                         "right-click to adjust")
                    : tr("Click to turn the receive equalizer on or off; "
                         "right-click to adjust (applies to all slices)"));
            refreshRxEqBadges();
        };
        connect(&m_model->rxEqModel(), &RxEqModel::rxEqEnabledChanged, this,
                [syncEqButton](bool) { syncEqButton(); });
        connect(&m_model->transmitModel(), &TransmitModel::txAudioCheckEnabledChanged,
                this, [syncEqButton](bool) { syncEqButton(); });
        connect(&m_model->rxEqModel(), &RxEqModel::rxEqPreampChanged, this,
                [this](int) { refreshRxEqBadges(); });
        connect(&m_model->rxEqModel(), &RxEqModel::rxEqBandChanged, this,
                [this](int, int) { refreshRxEqBadges(); });
        connect(&m_model->rxEqModel(), &RxEqModel::rxEqUseLegacyChanged, this,
                [this](bool) { refreshRxEqBadges(); });
        connect(&m_model->rxEqModel(), &RxEqModel::rxEqParaEqDataChanged, this,
                [this](const QString&) { refreshRxEqBadges(); });
        syncEqButton();
        // Left click toggles the equalizer, exactly like the TX applet's EQ
        // button. The dialog is the adjustment surface, opened by right-click.
        connect(m_eqBtn, &QPushButton::clicked, this, [this, syncEqButton](bool on) {
            if (!m_model) { return; }
            // TX/N holds the RX EQ off for the monitored path; do not let a
            // click re-enable it behind the check.
            if (m_model->transmitModel().txAudioCheckEnabled()) {
                syncEqButton();
                return;
            }
            m_model->rxEqModel().setRxEqEnabled(on);
        });
        m_eqBtn->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(m_eqBtn, &QPushButton::customContextMenuRequested, this,
                [this](const QPoint& /*pos*/) {
            if (!m_model) { return; }
            RxEqDialog* dlg = RxEqDialog::instance(m_model, this);
            dlg->show();
            dlg->raise();
            dlg->activateWindow();
        });
        row->addWidget(m_eqBtn);

        m_rxStagesBtn = new QPushButton(QStringLiteral("STG"), this);
        m_rxStagesBtn->setObjectName(QStringLiteral("RxStagesButton"));
        m_rxStagesBtn->setFlat(true);
        m_rxStagesBtn->setStyleSheet(QStringLiteral(
            "QPushButton {"
            "  color: #4488ff; background: transparent; border: none;"
            "  font-size: 10px; font-weight: bold; padding: 0 2px;"
            "}"
            "QPushButton:hover { color: #66aaff; }"));
        m_rxStagesBtn->setToolTip(tr("Open the RX audio chain: every stage in signal "
                                     "order with a live meter."));
        m_rxStagesBtn->setAccessibleName(tr("RX audio chain stages"));
        connect(m_rxStagesBtn, &QPushButton::clicked, this, [this]() {
            if (!m_model) { return; }
            AudioChainDialog::instance(m_model, AudioChainDialog::Path::Rx, this);
        });
        row->addWidget(m_rxStagesBtn);

        // Control 3: RX antenna button (flat, color #4488ff, transparent bg)
        // From AetherSDR RxApplet.cpp lines 270-289
        // §A2 one-off: #4488ff/"#66aaff" are NereusSDR-original "live blue" accent.
        // Not kAccent (#00b4d8). Flagged for B7/B3 review.
        m_rxAntBtn = new QPushButton(QStringLiteral("ANT1"), this);
        m_rxAntBtn->setObjectName(QStringLiteral("m_rxAntBtn"));
        m_rxAntBtn->setFlat(true);
        m_rxAntBtn->setStyleSheet(QStringLiteral(
            "QPushButton {"
            "  color: #4488ff; background: transparent; border: none;"  // §A2 one-off "live blue"
            "  font-size: 10px; font-weight: bold; padding: 0 2px;"
            "}"
            "QPushButton:hover { color: #66aaff; }"  // §A2 one-off hover derived from #4488ff
        ));
        connect(m_rxAntBtn, &QPushButton::clicked, this, [this] {
            showRxAntennaMenu(m_rxAntBtn);
        });
        row->addWidget(m_rxAntBtn);

        // Control 4: TX antenna button (flat, color #ff4444, transparent bg)
        // From AetherSDR RxApplet.cpp lines 292-311
        // §A2 one-off: #ff4444 used as semantic "TX color" (not error/danger indicator).
        // kRedBorder/kGaugeDanger are also #ff4444 but connote error — using them here
        // would misname the intent. #ff6666 is the hover. Flagged for B3 review.
        m_txAntBtn = new QPushButton(QStringLiteral("ANT1"), this);
        m_txAntBtn->setObjectName(QStringLiteral("m_txAntBtn"));
        m_txAntBtn->setFlat(true);
        m_txAntBtn->setStyleSheet(QStringLiteral(
            "QPushButton {"
            "  color: #ff4444; background: transparent; border: none;"  // §A2 one-off TX color
            "  font-size: 10px; font-weight: bold; padding: 0 2px;"
            "}"
            "QPushButton:hover { color: #ff6666; }"  // §A2 one-off hover derived from #ff4444
        ));
        connect(m_txAntBtn, &QPushButton::clicked, this, [this] {
            showTxAntennaMenu(m_txAntBtn);
        });
        row->addWidget(m_txAntBtn);

        row->addStretch(1);

        // Control 5: Filter width label (color #00c8ff, 11px bold)
        // §A2 one-off: #00c8ff is a lighter cyan than kAccent (#00b4d8); distinct
        // intent (filter display highlight vs interactive accent). Not snapped.
        m_filterWidthLbl = new QLabel(QStringLiteral("2.9K"), this);
        m_filterWidthLbl->setAlignment(Qt::AlignCenter);
        m_filterWidthLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: #00c8ff; font-size: 11px; font-weight: bold; }"  // §A2 one-off filter highlight
        ));
        row->addWidget(m_filterWidthLbl);

        row->addStretch(1);

        m_tuningRows->addLayout(row);
    }

    // ── RX EQ badges: BOOST (curve headroom) and LVL (post-EQ level) ────────
    // Shown only while the receive equalizer is on. BOOST is the largest
    // boost in the curve; LVL is the live peak after the WDSP RX EQ stage.
    // Right-click the EQ button (or click here) to open the editor.
    {
        m_rxEqBadgeRow = new QWidget(this);
        auto* badges = new QHBoxLayout(m_rxEqBadgeRow);
        badges->setContentsMargins(0, 0, 0, 0);
        badges->setSpacing(2);

        const auto makeBadge = [this](const QString& name,
                                      const QString& title,
                                      const QString& tip) {
            auto* badge = new QLabel(QStringLiteral("--"), m_rxEqBadgeRow);
            badge->setObjectName(name);
            badge->setAlignment(Qt::AlignCenter);
            badge->setFixedHeight(15);
            badge->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
            badge->setAccessibleName(title);
            badge->setProperty("baseTip", tip);
            badge->setToolTip(tip);
            badge->setProperty("stageLevel", 0);
            badge->setStyleSheet(QStringLiteral(
                "QLabel { background: #333333; color: #9a9a9a;"
                " border-radius: 3px; font-size: 7.5pt; font-weight: 600;"
                " padding: 0 2px; }"));
            return badge;
        };

        m_rxEqBoostBadge = makeBadge(
            QStringLiteral("RxEqBoostBadge"), tr("RX EQ maximum boost"),
            tr("Largest boost in the RX EQ curve (preamp plus the highest band).\n"
               "Yellow: no boost (flat or cutting).\n"
               "Green: up to +9 dB.\n"
               "Red: above +9 dB (clipping and ringing risk)."));
        m_rxEqLevelBadge = makeBadge(
            QStringLiteral("RxEqLevelBadge"), tr("Post-EQ level"),
            tr("Peak level after the RX EQ stage for this slice, in dBFS.\n"
               "Yellow: below -30 dBFS (low).\n"
               "Green: -30 to -3 dBFS.\n"
               "Red: above -3 dBFS (clipping risk)."));
        m_rxPanelBadge = makeBadge(
            QStringLiteral("RxPanelBadge"), tr("Post-panel level"),
            tr("Peak level after the RX panel/output stage, in dBFS.\n"
               "Yellow: below -30 dBFS (low).\n"
               "Green: -30 to -3 dBFS.\n"
               "Red: above -3 dBFS (clipping risk).\n"
               "A slash adds the panel guard trim, e.g. -18/-2."));
        m_rxGuardBadge = makeBadge(
            QStringLiteral("RxGuardBadge"), tr("RX audio guard"),
            tr("Deepest active RX stage-guard trim.\n"
               "Dim: idle.\nRed: correcting / overdriven.\nGreen: clean and holding.\n"
               "The EQ and panel stages carry their own trim after a slash."));
        m_rxGuardBadge->setFixedWidth(90);
        m_rxGuardBadge->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
        badges->addWidget(m_rxEqBoostBadge, 1);
        badges->addWidget(m_rxEqLevelBadge, 1);
        badges->addWidget(m_rxPanelBadge, 1);
        badges->addWidget(m_rxGuardBadge, 0);
        m_rxEqBadgeRow->setVisible(false);
        root->addWidget(m_rxEqBadgeRow);

        m_rxEqMeterTimer = new QTimer(this);
        m_rxEqMeterTimer->setInterval(100);
        connect(m_rxEqMeterTimer, &QTimer::timeout,
                this, &RxApplet::pollRxEqMeters);
        m_rxEqMeterTimer->start();
        refreshRxEqBadges();
    }

    // ── Control 6: Mode combo ─────────────────────────────────────────────
    // fixedHeight 20, applyComboStyle()
    // From AetherSDR RxApplet.cpp lines 359-381
    {
        m_modeCombo = new QComboBox(this);
        m_modeCombo->setFixedHeight(20);
        // Mode list mirrors the MainWindow Mode menu (MainWindow.cpp
        // 2960) -- the canonical Thetis 11 + NereusSDR-native RADE-U /
        // RADE-L from Phase 3R Task J1.  Both spellings use a hyphen
        // (SliceModel::modeName returns "RADE-U" / "RADE-L"), so combo
        // text must match for modeFromName round-trip to work.
        m_modeCombo->addItems({
            QStringLiteral("USB"), QStringLiteral("LSB"),
            QStringLiteral("CWU"), QStringLiteral("CWL"),
            QStringLiteral("AM"),  QStringLiteral("SAM"),
            QStringLiteral("FM"),  QStringLiteral("DSB"),
            QStringLiteral("DIGU"),QStringLiteral("DIGL"),
            QStringLiteral("DRM"),
            QStringLiteral("RADE-U"), QStringLiteral("RADE-L"),
            QStringLiteral("RADE2-U"), QStringLiteral("RADE2-L")
        });
        for (const QString& name : {QStringLiteral("RADE2-U"), QStringLiteral("RADE2-L")}) {
            m_modeCombo->setItemData(m_modeCombo->findText(name),
                QStringLiteral("Experimental RADE v2 speech mode"), Qt::ToolTipRole);
        }
        applyComboStyle(m_modeCombo);

        // Tier 1 wiring: mode combo → SliceModel::setDspMode()
        connect(m_modeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int) {
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            const QString name = m_modeCombo->currentText();
            m_slice->setDspMode(SliceModel::modeFromName(name));
        });
        m_tuningRows->addWidget(m_modeCombo);
    }

    // ── Two-column area ───────────────────────────────────────────────────
    // From AetherSDR RxApplet.cpp lines 443-878
    // left:right stretch = 2:3 (same as AetherSDR)
    auto* columns = new QHBoxLayout;
    columns->setSpacing(4);

    // ── Left column ───────────────────────────────────────────────────────
    auto* leftCol = new QVBoxLayout;
    leftCol->setSpacing(2);

    // Control 17: Step size row — STEP: [<] [value] [>]
    // Cycles SliceModel::stepHz through kTuneStepList.
    {
        auto* row = new QHBoxLayout;
        row->setSpacing(0);

        auto* lbl = new QLabel(QStringLiteral("STEP:"), this);
        lbl->setFixedWidth(34);
        lbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 11px; }"
        ).arg(Style::kTextSecondary));
        row->addWidget(lbl);

        m_stepDown = new TriBtn(TriBtn::Left, this);
        row->addWidget(m_stepDown);

        m_stepLabel = new QLabel(QStringLiteral("100 Hz"), this);
        m_stepLabel->setAlignment(Qt::AlignCenter);
        m_stepLabel->setStyleSheet(Style::insetValueStyle());
        row->addWidget(m_stepLabel, 1);

        m_stepUp = new TriBtn(TriBtn::Right, this);
        row->addWidget(m_stepUp);

        leftCol->addLayout(row);

        // From Thetis console.cs:30635-30643 [v2.10.3.15]:
        // btnChangeTuneStepSmaller_Click calls ChangeTuneStepDown and
        // btnChangeTuneStepLarger_Click calls ChangeTuneStepUp. Down = previous,
        // Up = next, wrapping at both ends of the list. Issue #69.
        connect(m_stepDown, &QPushButton::clicked, this, [this]() {
            if (!m_slice || isListening()) { return; }
            m_slice->changeTuneStepDown();
        });
        connect(m_stepUp, &QPushButton::clicked, this, [this]() {
            if (!m_slice || isListening()) { return; }
            m_slice->changeTuneStepUp();
        });
    }

    // Control 7: Filter preset buttons — 10 buttons in 2×5 grid
    // Rows 0-1, cols 0-4. Spacing 2px. Blue active state.
    // Tier 1 wired → SliceModel::setFilter()
    // From AetherSDR RxApplet.cpp rebuildFilterButtons()
    {
        m_filterContainer = new QWidget(this);
        m_filterGrid = new QGridLayout(m_filterContainer);
        m_filterGrid->setContentsMargins(0, 0, 0, 0);
        m_filterGrid->setSpacing(2);
        // 2026-05-12 bench fix (PR #238): pin the column count so a
        // single-preset mode (RADE_U / RADE_L: only the 1.7 K
        // preset is valid) doesn't collapse to a 1-column grid
        // and stretch its lone button across the full container
        // width.  QGridLayout infers columns from populated cells,
        // so without these stretches an addWidget(btn, 0, 0)
        // call with nothing in cols 1-2 leaves the grid 1 column
        // wide and the button fills the row.  Setting equal
        // stretch on all three cols keeps each button at ~1/3
        // the container width regardless of how many presets
        // the active mode declares.  Same kCols (3) used by
        // rebuildFilterButtons further down.
        m_filterGrid->setColumnStretch(0, 1);
        m_filterGrid->setColumnStretch(1, 1);
        m_filterGrid->setColumnStretch(2, 1);
        // Seed from the slice's actual mode so a restore-from-AppSettings
        // launch (e.g. LSB / DIGL) shows the correct preset grid before the
        // first dspModeChanged event fires.  Falls back to USB if no slice
        // is bound yet.
        rebuildFilterButtons(m_slice ? m_slice->dspMode() : DSPMode::USB);
        leftCol->addWidget(m_filterContainer);
    }

    // Control 8: FilterPassband — visual filter with drag-to-adjust
    // From AetherSDR RxApplet.cpp lines 504-513
    {
        m_filterPassband = new FilterPassbandWidget(this);
        // 2026-05-12 bench fix (PR #238): pin a fixed height so the
        // passband visualization keeps its aspect when neighboring
        // rows shrink.  Earlier Expanding vertical policy let it
        // absorb the freed-up space when the filter-preset grid
        // shrank from 4 rows (10 SSB presets) to 1 row (RADE's
        // single 1.7K preset), stretching the passband widget to
        // ~4× its intended height.  Fixed vertical avoids that
        // re-flow whiplash.
        m_filterPassband->setFixedHeight(48);
        new RxControlFit(m_filterPassband, false);
        m_filterPassband->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        connect(m_filterPassband, &FilterPassbandWidget::filterChanged,
                this, [this](int lo, int hi) {
            if (m_slice && !isListening()) { m_slice->setFilter(lo, hi); }
        });
        // The centre drag moves the whole passband and changes its width:
        // filterShift true, as Thetis's filter shift slider (console.cs:35202
        // [v2.10.3.15]) and filter width slider (console.cs:35420) call
        // ConstrainFilter before UpdateRX1Filters.
        connect(m_filterPassband, &FilterPassbandWidget::passbandShifted,
                this, [this](int lo, int hi) {
            if (m_slice && !isListening()) { m_slice->shiftFilter(lo, hi); }
        });
        leftCol->addWidget(m_filterPassband);
    }

    columns->addLayout(leftCol, 2);

    // ── Right column ──────────────────────────────────────────────────────
    auto* rightCol = new QVBoxLayout;
    rightCol->setSpacing(2);

    // Mute button removed: VfoWidget + TitleBar are the 2 canonical surfaces.
    // AGC-T container placed here after AGC combo is constructed below.
    // (§B4 ui-polish-cross-surface — bench feedback Plan 3 review)
    // AF gain slider removed: TitleBar master volume + VfoWidget per-slice
    // AF control are the canonical 2 surfaces (§B4 ui-polish-cross-surface).

    // Control 13: Audio pan slider — L ←→ R, center = 50
    // Wired to SliceModel::setAudioPan() — §B4 ui-polish-cross-surface.
    // Slider range 0–100, center 50 → mapped to SliceModel pan range −1.0..+1.0.
    {
        auto* row = new QHBoxLayout;
        row->setSpacing(4);

        auto* lLbl = new QLabel(QStringLiteral("L"), this);
        lLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 11px; }"
        ).arg(Style::kTextSecondary));
        row->addWidget(lLbl);

        m_panSlider = new QSlider(Qt::Horizontal, this);
        m_panSlider->setRange(0, 100);
        m_panSlider->setValue(50);
        m_panSlider->setFixedHeight(18);
        m_panSlider->setStyleSheet(Style::sliderHStyle());
        connect(m_panSlider, &QSlider::valueChanged, this, [this](int val) {
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            m_slice->setAudioPan((val - 50) / 50.0);
        });
        row->addWidget(m_panSlider, 1);

        auto* rLbl = new QLabel(QStringLiteral("R"), this);
        rLbl->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 11px; }"
        ).arg(Style::kTextSecondary));
        row->addWidget(rLbl);

        rightCol->addLayout(row);
    }

    // Control 14: Squelch toggle + slider
    // Wired to SliceModel::setSsqlEnabled() / setSsqlThresh() — §B4.
    // Slider 0–100 maps directly to ssqlThresh double (same units used by
    // SliceModel default of 16.0; VfoWidget uses the same 0–100 range).
    {
        auto* row = new QHBoxLayout;
        row->setSpacing(4);

        m_sqlBtn = greenToggle(QStringLiteral("SQL"), 52, 20);
        connect(m_sqlBtn, &QPushButton::toggled, this, [this](bool on) {
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            m_slice->setSsqlEnabled(on);
        });
        row->addWidget(m_sqlBtn);

        m_sqlSlider = new QSlider(Qt::Horizontal, this);
        m_sqlSlider->setRange(ControlRanges::kSsqlThreshMin, ControlRanges::kSsqlThreshMax);
        m_sqlSlider->setSingleStep(ControlRanges::kSsqlThreshStep);
        m_sqlSlider->setValue(20);
        m_sqlSlider->setFixedHeight(18);
        m_sqlSlider->setStyleSheet(Style::sliderHStyle());
        connect(m_sqlSlider, &QSlider::valueChanged, this, [this](int val) {
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            m_slice->setSsqlThresh(static_cast<double>(val));
        });
        row->addWidget(m_sqlSlider, 1);

        rightCol->addLayout(row);
    }

    // NB controls intentionally absent from RxApplet per strict Thetis parity:
    // Thetis never puts NB controls on a per-slice applet. The valid Thetis
    // surfaces are (1) chkNB tri-state on the VFO flag, (2) Setup → DSP →
    // NB/SNB for tuning, (3) the DSP menu bar. An earlier draft shipped an
    // NB cycling button + Thr + Lag sliders here; removed 2026-04-22 to
    // match Thetis. Per-band NB MODE persistence still lives on SliceModel
    // (not tuning) so different bands can have different NB/NB2/Off states.

    // ATT/S-ATT row — between NB and AGC
    // From Thetis console.cs: comboPreamp / udRX1StepAttData (stacked)
    {
        auto* row = new QHBoxLayout;
        row->setSpacing(4);
        row->setContentsMargins(0, 0, 0, 0);

        m_attLabel = new QLabel(QStringLiteral("ATT"), this);
        m_attLabel->setObjectName(QStringLiteral("RxAttLabel"));
        m_attLabel->setFixedWidth(34);
        m_attLabel->setStyleSheet(QStringLiteral(
            "QLabel { color: %1; font-size: 11px; }").arg(Style::kTitleText));
        row->addWidget(m_attLabel);

        m_attStack = new QStackedWidget(this);
        m_attStack->setObjectName(QStringLiteral("RxAttenuatorStack"));
        m_attStack->setFixedHeight(20);

        // Page 0: Preamp combo (ATT mode — step att disabled).
        // Phase 3P-C Step 3: populate from BoardCapabilities::preampItemsForBoard()
        // at construction, not hardcoded. Matches Thetis SetComboPreampForHPSDR
        // console.cs:40755-40825 [@501e3f5] — per board at init time.
        m_preampCombo = new QComboBox(this);
        m_preampCombo->setObjectName(QStringLiteral("RxPreampCombo"));
        {
            const HPSDRHW initBoard = m_model
                ? m_model->hardwareProfile().effectiveBoard
                : HPSDRHW::Hermes;
            const bool initAlex = m_model
                ? m_model->boardCapabilities().hasAlexFilters
                : false;
            m_preampBoard = initBoard;
            m_preampAlex = initAlex;
            const auto initItems = BoardCapsTable::preampItemsForBoard(initBoard, initAlex);
            for (const auto& item : initItems) {
                m_preampCombo->addItem(QString::fromLatin1(item.label), item.modeInt);
            }
        }
        m_preampCombo->setFixedWidth(70);
        m_preampCombo->setFixedHeight(20);
        applyComboStyle(m_preampCombo);
        m_attStack->addWidget(m_preampCombo);

        // Page 1: Step att spinbox (S-ATT mode — step att enabled)
        // Phase 3P-A Task 15: initialize range from BoardCapabilities so HL2
        // (signed −28..+31 per mi0bot setup.cs:16085-16086 [v2.10.3.13-beta2])
        // is correct at widget creation, not only after connect.
        // From Thetis setup.cs:15765 [v2.10.3.13].
        {
            const bool capsPresent =
                m_model && m_model->boardCapabilities().attenuator.present;
            const int initMin = capsPresent
                ? m_model->boardCapabilities().attenuator.minDb : 0;
            const int initMax = capsPresent
                ? m_model->boardCapabilities().attenuator.maxDb : 31;
            m_stepAttSpin = new QSpinBox(this);
            m_stepAttSpin->setRange(initMin, initMax);
        }
        m_stepAttSpin->setSuffix(QStringLiteral(" dB"));
        m_stepAttSpin->setFixedWidth(70);
        m_stepAttSpin->setFixedHeight(20);
        m_attStack->addWidget(m_stepAttSpin);

        m_attStack->setCurrentIndex(0);  // default to preamp combo
        row->addWidget(m_attStack, 1);

        rightCol->addLayout(row);
    }

    // Controls 9 + 10: AGC combo + AGC threshold slider (Option B layout).
    // From AetherSDR RxApplet.cpp lines 738-768
    // Bench feedback after 39dbdd2: AGC-T slider was still cramped even with
    // its own row because auxiliary widgets (label 40 + value 32 + AUTO 30 =
    // ~102 px fixed) consumed most of the right-column width. Meanwhile the
    // AGC mode combo "Med" sat in its own row with empty space to the right.
    // Option B: combine AGC combo + AGC-T header into one header row; slider
    // gets its own full-container-width row immediately below.
    {
        m_agcTContainer = new QWidget(this);
        auto* containerLayout = new QVBoxLayout(m_agcTContainer);
        containerLayout->setContentsMargins(0, 0, 0, 0);
        containerLayout->setSpacing(2);

        // Header row: AGC mode combo | AGC-T label | stretch | dB value | AUTO
        auto* headerRow = new QHBoxLayout;
        headerRow->setSpacing(4);

        // Control 9: AGC combo (fixedWidth 52), items: Off/Long/Slow/Med/Fast
        // Tier 1 wired → SliceModel::setAgcMode()
        m_agcCombo = new QComboBox(m_agcTContainer);
        // The items come from ControlRanges.h, which the Core's catalogue
        // reads too (iPhone app Task 19).
        for (const ControlRanges::AgcModeItem& item : ControlRanges::kAgcModes) {
            m_agcCombo->addItem(QString::fromLatin1(item.label), item.id);
        }
        m_agcCombo->setFixedWidth(52);
        m_agcCombo->setFixedHeight(20);
        new RxControlFit(m_agcCombo, true);
        applyComboStyle(m_agcCombo);

        // Tier 1 wiring
        connect(m_agcCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this](int idx) {
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            const auto mode = static_cast<AGCMode>(
                m_agcCombo->itemData(idx).toInt());
            m_slice->setAgcMode(mode);
        });
        headerRow->addWidget(m_agcCombo);

        // Control 10 header: "AGC-T" label
        m_agcTLabelWidget = new QLabel(QStringLiteral("AGC-T"), m_agcTContainer);
        m_agcTLabelWidget->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(Style::kLabelMid));
        m_agcTLabelWidget->setFixedWidth(40);
        headerRow->addWidget(m_agcTLabelWidget);

        headerRow->addStretch(1);

        m_agcTLabel = new QLabel(QStringLiteral("-100"), m_agcTContainer);
        m_agcTLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 11px;").arg(Style::kTextPrimary));
        m_agcTLabel->setFixedWidth(32);
        m_agcTLabel->setAlignment(Qt::AlignRight);
        headerRow->addWidget(m_agcTLabel);

        // §A2 one-offs for AUTO badge (inactive state):
        // #1a1a1a = near-black bg (darker than kDisabledBg #1a1a2a — no blue tint).
        // #445 / #556 = very dim purple-gray border/text (3-digit shorthands, off-palette).
        // #adff2f = lime-green hover accent (active-AUTO color, NereusSDR-original).
        // None of these map cleanly to a canonical constant; all kept as one-offs.
        m_agcAutoLabel = new QPushButton(QStringLiteral("AUTO"), m_agcTContainer);
        m_agcAutoLabel->setStyleSheet(
            QStringLiteral("QPushButton { background: #1a1a1a; border: 1px solid #445;"  // §A2 one-off
                            "color: #556; font-size: 7px; padding: 0 3px; border-radius: 2px; }"
                            "QPushButton:hover { border-color: #adff2f; }"));
        m_agcAutoLabel->setFixedHeight(14);
        m_agcAutoLabel->setFixedWidth(30);
        new AutoBadgeFit(m_agcAutoLabel);
        m_agcAutoLabel->setCursor(Qt::PointingHandCursor);
        // From Thetis v2.10.3.13 setup.designer.cs:38679 — chkAutoAGCRX1.ToolTip.
        // The second line is NereusSDR: right-click opens Setup → DSP → AGC/ALC.
        m_agcAutoLabel->setToolTip(QStringLiteral(
            "Automatically adjust AGC based on Noise Floor.\n"
            "Right-click to open the AGC/ALC setup page."));
        connect(m_agcAutoLabel, &QPushButton::clicked, this, [this]() {
            if (isListening()) { return; }  // Task 15: another device controls it
            // The slice the applet shows, as every other control here. The
            // window's active slice can be another one (a remote window
            // that controls Slice B while the Core's active slice is A).
            const bool on = m_slice ? !m_slice->autoAgcEnabled() : !m_autoAgcActive;
            if (m_slice) { m_slice->setAutoAgcEnabled(on); }
            emit autoAgcToggled(on);
        });
        // Right-click opens Setup. QAbstractButton ignores a non-left press,
        // so this does not also toggle AUTO. Same hop as the slider below.
        m_agcAutoLabel->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(m_agcAutoLabel, &QWidget::customContextMenuRequested,
                this, [this](const QPoint&) {
            emit openSetupRequested();
        });
        headerRow->addWidget(m_agcAutoLabel);

        containerLayout->addLayout(headerRow);
        // AUTO info sub-line: above the slider so the applet bottom row is
        // the RF control, which cannot clip text at the container edge.
        m_agcInfoLabel = new QLabel(m_agcTContainer);
        // §A2 one-off: #33aa33 is NereusSDR-original AGC-info green (one location).
        // Not in StyleConstants; distinct from kGreenBg/kGreenText. Kept as one-off.
        m_agcInfoLabel->setStyleSheet(QStringLiteral("color: #33aa33; font-size: 7px; padding: 0 2px;"));
        m_agcInfoLabel->hide();
        // Click the live values to reach the ± Offset in Setup. Right-click
        // follows the same path as the AGC-T slider and the AUTO button.
        m_agcInfoLabel->installEventFilter(this);
        m_agcInfoLabel->setCursor(Qt::PointingHandCursor);
        m_agcInfoLabel->setToolTip(tr("Click to open Setup \u2192 DSP \u2192 AGC/ALC "
                                      "and adjust the \u00b1 Offset."));
        containerLayout->addWidget(m_agcInfoLabel);

        // Slider row: full container width — no sibling widgets.
        // From Thetis Project Files/Source/Console/console.cs:46048-46049 [v2.10.3.15] — agc_thresh_point, -160..+2
        // (MW0LGE_21k9d: values are already offset as part of Display)
        m_agcTSlider = new QSlider(Qt::Horizontal, m_agcTContainer);
        m_agcTSlider->setRange(ControlRanges::kAgcThresholdMinDb,
                               ControlRanges::kAgcThresholdMaxDb);
        m_agcTSlider->setSingleStep(ControlRanges::kAgcThresholdStepDb);
        m_agcTSlider->setValue(-100);
        m_agcTSlider->setFixedHeight(18);
        m_agcTSlider->setStyleSheet(
            QStringLiteral("QSlider::groove:horizontal { background: %1; height: 6px; border-radius: 3px; }"
                            "QSlider::handle:horizontal { background: %2; width: 12px; margin: -3px 0; border-radius: 6px; }")
                .arg(Style::kButtonBg, Style::kAccent));
        // From Thetis console.resx:8397 — ptbRF.ToolTip (ptbRF is the AGC-T slider)
        m_agcTSlider->setToolTip(QStringLiteral("AGC-T threshold in dBm (Thetis range -160..+2). Lower = more gain, higher = less. Right-click AUTO from the noise floor."));

        // The floor calibration shares the AGC-T row so the applet does not
        // grow a row at the bottom, where the container is already tight.
        m_floorCalSpin = new QSpinBox(m_agcTContainer);
        m_floorCalSpin->setRange(-30, 30);
        m_floorCalSpin->setSingleStep(1);
        m_floorCalSpin->setSuffix(QStringLiteral(" dB"));
        m_floorCalSpin->setPrefix(QStringLiteral("CAL "));
        m_floorCalSpin->setValue(7);
        m_floorCalSpin->setFixedHeight(18);
        m_floorCalSpin->setFixedWidth(80);
        m_floorCalSpin->setAccessibleName(tr("AGC floor calibration"));
        m_floorCalSpin->setToolTip(tr("Calibration added to the measured noise "
                                      "floor before the AUTO offset. Nereus's "
                                      "estimator reads low; +7 dB matches the "
                                      "display-referred floor."));
        auto* agcTRow = new QHBoxLayout;
        agcTRow->setSpacing(2);
        agcTRow->addWidget(m_agcTSlider, 1);
        agcTRow->addWidget(m_floorCalSpin);
        containerLayout->addLayout(agcTRow);

        // RF gain / AGC top (Thetis ptbRF). This is the value that moves as
        // the AGC tracks the signal; the AGC-T slider above is the threshold.
        auto* rfRow = new QHBoxLayout;
        rfRow->setSpacing(2);
        auto* rfCaption = new QLabel(QStringLiteral("RF"), m_agcTContainer);
        rfCaption->setStyleSheet(QStringLiteral("color: %1; font-size: 8px;")
                                     .arg(Style::kLabelMid));
        rfCaption->setFixedWidth(14);
        rfRow->addWidget(rfCaption);
        m_rfGainSlider = new QSlider(Qt::Horizontal, m_agcTContainer);
        m_rfGainSlider->setRange(-20, 120);
        m_rfGainSlider->setSingleStep(1);
        m_rfGainSlider->setValue(80);
        m_rfGainSlider->setFixedHeight(12);
        m_rfGainSlider->setStyleSheet(
            QStringLiteral("QSlider::groove:horizontal { background: %1; height: 4px; border-radius: 2px; }"
                            "QSlider::handle:horizontal { background: %2; width: 9px; margin: -3px 0; border-radius: 4px; }")
                .arg(Style::kButtonBg, Style::kLabelMid));
        m_rfGainSlider->setToolTip(QStringLiteral(
            "RF gain / AGC top (Thetis ptbRF). Follows the AGC as it tracks the signal."));
        rfRow->addWidget(m_rfGainSlider, 1);
        m_rfGainLabel = new QLabel(QStringLiteral("80"), m_agcTContainer);
        m_rfGainLabel->setFixedWidth(24);
        m_rfGainLabel->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        m_rfGainLabel->setStyleSheet(
            QStringLiteral("color: #8fa8c0; font-size: 8px; font-family: Consolas;"));
        rfRow->addWidget(m_rfGainLabel);
        containerLayout->addLayout(rfRow);


        connect(m_floorCalSpin, QOverload<int>::of(&QSpinBox::valueChanged),
                this, [this](int v) {
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            m_slice->setAutoAgcFloorCalDb(static_cast<double>(v));
        });

        connect(m_rfGainSlider, &QSlider::valueChanged, this, [this](int v) {
            if (m_rfGainLabel) { m_rfGainLabel->setText(QString::number(v)); }
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            // A manual RF/top move is a manual AGC instruction. Without this,
            // the next AUTO tick pulls the slider back to the computed top.
            if (m_slice->autoAgcEnabled()) {
                m_slice->setAutoAgcEnabled(false);
            }
            m_slice->setRfGain(v);
        });


        connect(m_agcTSlider, &QSlider::valueChanged, this, [this](int v) {
            m_agcTLabel->setText(QString::number(v));
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            // A manual AGC-T move releases AUTO immediately; the radio model
            // also does this, but doing it here keeps the button and the
            // slider consistent even before the model round-trip.
            if (m_slice->autoAgcEnabled()) {
                m_slice->setAutoAgcEnabled(false);
            }
            m_slice->setAgcThreshold(v);
        });

        // Right-click on AGC-T slider → directly open Setup dialog
        m_agcTSlider->setContextMenuPolicy(Qt::CustomContextMenu);
        connect(m_agcTSlider, &QWidget::customContextMenuRequested,
                this, [this](const QPoint& /*pos*/) {
            emit openSetupRequested();
        });

        rightCol->addWidget(m_agcTContainer);
    }

    rightCol->addStretch(1);

    // Control 15: RIT toggle + offset + zero
    // Live-wired in S2.8 — SliceModel::setRitEnabled/setRitHz feed the
    // existing RxChannel::setShiftFrequency path via RadioModel.
    // From AetherSDR RxApplet.cpp lines 773-823
    {
        auto* row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(0);

        m_ritOnBtn = amberToggle(QStringLiteral("RIT"), -1, 20);
        m_ritOnBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        row->addWidget(m_ritOnBtn);

        row->addSpacing(2);

        m_ritZero = styledButton(QStringLiteral("0"), -1, 20);
        m_ritZero->setCheckable(false);
        row->addWidget(m_ritZero);

        row->addSpacing(2);

        m_ritMinus = new TriBtn(TriBtn::Left, this);
        row->addWidget(m_ritMinus);

        m_ritLabel = new QLabel(QStringLiteral("+0 Hz"), this);
        m_ritLabel->setAlignment(Qt::AlignCenter);
        m_ritLabel->setStyleSheet(Style::insetValueStyle());
        row->addWidget(m_ritLabel, 1);

        m_ritPlus = new TriBtn(TriBtn::Right, this);
        row->addWidget(m_ritPlus);

        // Wire RIT controls to SliceModel (live in S2.8).
        // Toggle → enable/disable RIT on the slice.
        connect(m_ritOnBtn, &QPushButton::toggled, this, [this](bool on) {
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            m_slice->setRitEnabled(on);
        });
        // Minus/Plus → decrement/increment by current step, clamped to ±10000 Hz.
        connect(m_ritMinus, &QPushButton::clicked, this, [this]() {
            if (!m_slice || isListening()) { return; }
            int step = m_slice->stepHz();
            m_slice->setRitHz(std::clamp(m_slice->ritHz() - step, -10000, 10000));
        });
        connect(m_ritPlus, &QPushButton::clicked, this, [this]() {
            if (!m_slice || isListening()) { return; }
            int step = m_slice->stepHz();
            m_slice->setRitHz(std::clamp(m_slice->ritHz() + step, -10000, 10000));
        });
        // Zero → reset RIT offset to 0.
        connect(m_ritZero, &QPushButton::clicked, this, [this]() {
            if (!m_slice || isListening()) { return; }
            m_slice->setRitHz(0);
        });

        rightCol->addLayout(row);

        // RIT controls are live — no NYI badge.
    }

    // Control 16: XIT toggle + offset + zero
    // Same structure as RIT. XIT stored for 3M-1 (TX phase); keep NYI badge.
    // From AetherSDR RxApplet.cpp lines 825-876
    {
        auto* row = new QHBoxLayout;
        row->setContentsMargins(0, 0, 0, 0);
        row->setSpacing(0);

        m_xitOnBtn = amberToggle(QStringLiteral("XIT"), -1, 20);
        m_xitOnBtn->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
        row->addWidget(m_xitOnBtn);

        row->addSpacing(2);

        m_xitZero = styledButton(QStringLiteral("0"), -1, 20);
        m_xitZero->setCheckable(false);
        row->addWidget(m_xitZero);

        row->addSpacing(2);

        m_xitMinus = new TriBtn(TriBtn::Left, this);
        row->addWidget(m_xitMinus);

        m_xitLabel = new QLabel(QStringLiteral("+0 Hz"), this);
        m_xitLabel->setAlignment(Qt::AlignCenter);
        m_xitLabel->setStyleSheet(Style::insetValueStyle());
        row->addWidget(m_xitLabel, 1);

        m_xitPlus = new TriBtn(TriBtn::Right, this);
        row->addWidget(m_xitPlus);

        rightCol->addLayout(row);

        // Wire XIT controls to SliceModel (B6).
        // Toggle → enable/disable XIT on the slice.
        connect(m_xitOnBtn, &QPushButton::toggled, this, [this](bool on) {
            if (m_updatingFromModel || !m_slice || isListening()) { return; }
            m_slice->setXitEnabled(on);
        });
        // Minus/Plus → decrement/increment by current step, clamped to ±10000 Hz.
        connect(m_xitMinus, &QPushButton::clicked, this, [this]() {
            if (!m_slice || isListening()) { return; }
            int step = m_slice->stepHz();
            m_slice->setXitHz(std::clamp(m_slice->xitHz() - step, -10000, 10000));
        });
        connect(m_xitPlus, &QPushButton::clicked, this, [this]() {
            if (!m_slice || isListening()) { return; }
            int step = m_slice->stepHz();
            m_slice->setXitHz(std::clamp(m_slice->xitHz() + step, -10000, 10000));
        });
        // Zero → reset XIT offset to 0.
        connect(m_xitZero, &QPushButton::clicked, this, [this]() {
            if (!m_slice || isListening()) { return; }
            m_slice->setXitHz(0);
        });
    }

    columns->addLayout(rightCol, 3);
    root->addLayout(columns);

    // Phase 3P-B Task 10: ADC OVL badge row + RX1 preamp toggle.
    //
    // Number of badges depends on BoardCapabilities::adcCount.  We gate on
    // p2PreampPerAdc (added Task 6) as the "dual-ADC board" proxy — it's
    // true for OrionMKII family (ANAN-7000DLE / 8000DLE / AnvelinaPro3) and
    // false for Saturn (single-ADC at the wire layer) and all P1 boards.
    {
        const bool dualAdc = m_model
            && m_model->boardCapabilities().p2PreampPerAdc;
        const int  adcCount = dualAdc ? 2 : 1;

        // OVL badge row ────────────────────────────────────────────────────
        m_ovlRow = new QHBoxLayout;
        m_ovlRow->setSpacing(4);
        m_ovlRow->setContentsMargins(0, 2, 0, 0);

        static const char* kOvlStyleNormal =
            "QLabel { background: rgba(255,255,255,0.06);"
            " color: rgba(255,255,255,0.45);"
            " border: 1px solid rgba(255,255,255,0.12);"
            " border-radius: 3px; font-size: 9px; font-weight: bold;"
            " padding: 1px 4px; }";

        // 2026-04-21: OVL badges are retained as backing state for the
        // StepAttenuatorController signal target and for
        // tst_rxapplet_adc_ovl's visibleOvlBadgeCountForTest() (which
        // only checks badge existence, not layout visibility). They are
        // NOT added to the visible row — the authoritative ADC-overload
        // indicator now lives on the MainWindow status bar, left of
        // STATION, mirroring Thetis's ucInfoBar Warning() placement.
        for (int i = 0; i < adcCount; ++i) {
            QString label = (adcCount == 1)
                ? QStringLiteral("OVL")
                : QStringLiteral("OVL") + QString(i == 0 ? "\u2080" : "\u2081");
            m_ovlBadges[i] = new QLabel(label, this);
            m_ovlBadges[i]->setStyleSheet(QString::fromLatin1(kOvlStyleNormal));
            m_ovlBadges[i]->setAlignment(Qt::AlignCenter);
            m_ovlBadges[i]->hide();  // not added to m_ovlRow; hidden
        }

        m_ovlRow->addStretch(1);

        // RX1 preamp toggle (dual-ADC boards only) ────────────────────────
        if (dualAdc) {
            ensureRx1PreampToggle();
        }

        root->addLayout(m_ovlRow);
    }

    // ── Tooltips ──────────────────────────────────────────────────────────
    // NereusSDR native — no Thetis per-slice badge equivalent
    m_sliceBadge->setToolTip(QStringLiteral("Slice identifier"));
    // From Thetis console.resx:5787 — chkVFOLock.ToolTip
    m_lockBtn->setToolTip(QStringLiteral("Keeps the VFO from changing while in the middle of a QSO."));
    // From Thetis console.resx:8277 — chkRxAnt.ToolTip
    m_rxAntBtn->setToolTip(QStringLiteral("Toggles receive antenna between RX and TX antennas for RX1"));
    // NereusSDR native — no single Thetis TX-antenna tooltip
    m_txAntBtn->setToolTip(QStringLiteral("Select the transmit antenna port"));
    // NereusSDR native — filter width label, no Thetis equivalent control
    m_filterWidthLbl->setToolTip(QStringLiteral("Current filter passband width"));
    // NereusSDR native — Thetis uses discrete radio buttons per mode
    m_modeCombo->setToolTip(QStringLiteral("Select operating mode"));
    // m_muteBtn removed §B4 bench review — VfoWidget + TitleBar are the 2 surfaces.
    // m_afSlider removed in §B4 — TitleBar master + VfoWidget AF are the 2 surfaces.
    // From Thetis console.resx:4554 — comboAGC.ToolTip
    m_agcCombo->setToolTip(QStringLiteral("Automatic Gain Control Mode Setting"));
    // From Thetis console.resx:8397 — ptbRF.ToolTip (ptbRF is the AGC-T slider)
    m_agcTSlider->setToolTip(QStringLiteral("AGC Max Gain - Operates similarly to traditional RF Gain. Right click AUTO based on noise floor."));
    // From Thetis console.resx:4335 — chkRIT.ToolTip
    m_ritOnBtn->setToolTip(QStringLiteral("Receive Incremental Tuning - offset RX frequency by value below in Hz."));
    // From Thetis console.resx:4416 — chkXIT.ToolTip (TX gated by Phase 3M-1)
    m_xitOnBtn->setToolTip(QStringLiteral("Transmit Incremental Tuning - offset TX frequency by the value below in Hz."));
}

namespace {

// A filter preset's button text and tooltip, for the applet's own row and
// its container copies alike.
QString filterPresetLabel(int low, int high)
{
    const int widthHz = qAbs(high - low);
    if (widthHz >= 1000) {
        return QStringLiteral("%1K").arg(widthHz / 1000.0, 0, 'g', 2);
    }
    return QStringLiteral("%1").arg(widthHz);
}

QString filterPresetToolTip(const QString& name, int slot, int low, int high)
{
    return QStringLiteral("%1: %2 Hz to %3 Hz")
        .arg(name.isEmpty() ? QStringLiteral("F%1").arg(slot + 1) : name)
        .arg(low).arg(high);
}

} // namespace

void RxApplet::rebuildFilterButtons(DSPMode mode)
{
    // Remove all existing buttons from grid
    for (QPushButton* btn : m_filterBtns) {
        m_filterGrid->removeWidget(btn);
        btn->deleteLater();
    }
    m_filterBtns.clear();
    m_filterPresetsMode = mode;

    // Stage C2: prefer FilterPresetStore (user overrides over Thetis defaults).
    // Fall back to SliceModel::presetsForMode if no store is available.
    // InitFilterPresets source: Thetis console.cs:5180-5575 [v2.10.3.13].
    // Up to 10 presets in 3-column grid.
    // Tier 1 wired → SliceModel::setFilter() via applyFilterPreset(low, high).
    FilterPresetStore* store = m_model ? m_model->filterPresetStore() : nullptr;

    QList<FilterPreset> storePresets;
    const bool offered = !isRade2DspMode(mode) || (m_model && m_model->radeV2Enabled());
    m_filterPresets.clear();
    if (store && offered) {
        storePresets = store->presetsForMode(mode);
        // Mirror as pairs for m_filterPresets (needed by updateFilterButtons).
        m_filterPresets.clear();
        for (const FilterPreset& fp : storePresets) {
            m_filterPresets.append({fp.low, fp.high});
        }
    } else if (offered) {
        m_filterPresets = SliceModel::presetsForMode(mode);
        for (const auto& [low, high] : m_filterPresets) {
            FilterPreset fp;
            fp.name = QString();
            fp.low  = low;
            fp.high = high;
            storePresets.append(fp);
        }
    }

    static constexpr int kCols = 3;
    const int count = qMin(storePresets.size(), 10);

    for (int i = 0; i < count; ++i) {
        const FilterPreset& fp = storePresets[i];
        auto* btn = blueToggle(filterPresetLabel(fp.low, fp.high), -1, 20);
        btn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        btn->setCheckable(true);
        // Smaller padding than base style to fit narrow column
        // (matches AetherSDR kButtonBase: padding 1px 2px)
        btn->setStyleSheet(btn->styleSheet() + QStringLiteral(
            "QPushButton { padding: 1px 2px; }"));
        // Tooltip: show name + filter edges
        btn->setToolTip(filterPresetToolTip(fp.name, i, fp.low, fp.high));

        const int low  = fp.low;
        const int high = fp.high;
        wireFilterPresetButton(btn, i, low, high, mode);

        m_filterBtns.append(btn);
        m_filterGrid->addWidget(btn, i / kCols, i % kCols);
        // Task 15: a rebuild while listening (the controlling device changed
        // the mode) holds the new buttons like the rest.
        holdForListening(btn);
    }

    for (const auto& section : m_filterCopies) {
        if (section) { fillWorkspaceFilterButtons(section, mode); }
    }

    // 2026-05-12 bench fix (PR #238): force the grid to re-resolve
    // its size hints after the rebuild.  Without this, transitioning
    // RADE -> SSB (1 button cleared, 10 added) left the button row
    // squished until the user collapsed + reopened the flag — the
    // container was still sized for the 1-button layout when the
    // 10 new buttons were inserted.  invalidate() marks the layout
    // dirty; updateGeometry() propagates the new size hint up the
    // parent chain so the flag's QVBoxLayout reflows.
    if (m_filterGrid) m_filterGrid->invalidate();
    if (m_filterContainer) m_filterContainer->updateGeometry();
}

void RxApplet::applyFilterPreset(int low, int high)
{
    if (!m_slice || isListening()
        || (isRade2DspMode(m_slice->dspMode()) && (!m_model || !m_model->radeV2Enabled()))) { return; }
    // low/high come directly from SliceModel::presetsForMode() — no mode-switching needed.
    m_slice->setFilter(low, high);
}

void RxApplet::updateFilterButtons()
{
    if (!m_slice) { return; }

    const int curLow  = m_slice->filterLow();
    const int curHigh = m_slice->filterHigh();

    // Highlight the button matching current (low, high) within ±50 Hz tolerance per edge.
    for (int i = 0; i < m_filterBtns.size(); ++i) {
        QPushButton* btn = m_filterBtns[i];
        if (i >= m_filterPresets.size()) {
            QSignalBlocker blocker(btn);
            btn->setChecked(false);
            continue;
        }
        const auto [pLow, pHigh] = m_filterPresets[i];
        const bool match = (qAbs(curLow - pLow) <= 50) && (qAbs(curHigh - pHigh) <= 50);
        // Suppress toggled signal to avoid echo loop
        QSignalBlocker blocker(btn);
        btn->setChecked(match);
    }
    pushStateToCopies();
}

void RxApplet::updateFilterLabel()
{
    if (!m_slice) {
        m_filterWidthLbl->setText(QStringLiteral("---"));
        pushStateToCopies();
        return;
    }
    m_filterWidthLbl->setText(
        formatFilterWidth(m_slice->filterLow(), m_slice->filterHigh()));
    pushStateToCopies();
}

QString RxApplet::formatFilterWidth(int low, int high)
{
    const int width = qAbs(high - low);
    if (width >= 1000) {
        return QStringLiteral("%1K").arg(width / 1000.0, 0, 'g', 3);
    }
    return QStringLiteral("%1").arg(width);
}

void RxApplet::setSlice(SliceModel* slice)
{
    if (m_slice == slice) { return; }
    // 2026.11.29: release the guards that belonged to the outgoing slice, so
    // its temporary trims cannot outlive the applet's view of it.
    if (m_model && m_slice) {
        const int oldIndex = m_slice->sliceIndex();
        if (RxChannel* old = m_model->rxChannelForSlice(oldIndex)) {
            old->setEqPreampTrimDb(0.0);
        }
        m_model->setRxPanelGuardTrimDb(oldIndex, 0.0);
    }
    m_rxEqGuard.reset();
    m_rxPanelGuard.reset();
    m_rxGuardTrimDb = 0.0;
    m_rxGuardHot = false;
    m_rxPanelTrimDb = 0.0;
    m_rxPanelHot = false;
    disconnectSlice(m_slice);
    m_slice = slice;
    connectSlice(m_slice);
    syncFromModel();
    // R-R3-46 / R-R3-11: this slice's own ADC's attenuator, enable and
    // auto-attenuate.
    showStepAttValueForSlice();
    refreshAttForSlice();
    // AUTO and its noise floor line follow the slice shown. The floor comes
    // from the window (MainWindow::refreshAutoAgcVisuals), which listens for
    // sliceChanged; with no slice there is nothing to light.
    if (!m_slice) { updateAgcAutoVisuals(false, m_noiseFloorDbm, 7.0, 0.0, false); }
    emit sliceChanged();
}

void RxApplet::setSliceIndex(int idx)
{
    if (idx >= 0) {
        m_badgeSliceId = idx;
        m_sliceBadge->setText(QString(QChar(QLatin1Char(static_cast<char>('A' + idx)))));
        m_sliceBadge->setStyleSheet(QStringLiteral(
            "QLabel { background: %1; color: %2;"
            " border-radius: 3px; font-weight: bold; font-size: 11px; }"
        ).arg(VfoWidget::sliceColor(idx).name(), Style::kBlueText));
    }
}

// ── Slice control plan Task 15: listening on a slice another device controls ──
//
// Mirrors VfoWidget's slice access (Task 14a): on a listened slice every
// shared tuning and DSP control is disabled with the reason naming the
// controlling device, and each write site also returns early, so no path
// through the applet writes the slice. TX rulings (JJ, 2026-09-30, item 3):
// the attenuator and preamp controls are held the same way, with the same
// reason, though they are the radio's input rather than the slice's.
namespace {
constexpr const char* kSavedTip     = "RxSavedAccessTooltip";
constexpr const char* kSavedDesc    = "RxSavedAccessDescription";
constexpr const char* kSavedEnabled = "RxSavedAccessEnabled";
} // namespace

void RxApplet::setSliceAccess(const VfoWidget::SliceAccess& access)
{
    if (access == m_sliceAccess) { return; }
    m_sliceAccess = access;
    applySliceAccess();
}

void RxApplet::setSliceTabAccess(const QHash<int, VfoWidget::SliceAccess>& access)
{
    m_tabAccess = access;
}

void RxApplet::setSliceAccessPending(const QString& pending)
{
    m_accessPending = pending;
}

QList<QWidget*> RxApplet::listeningHeldControls() const
{
    QList<QWidget*> held{
        m_lockBtn, m_rxAntBtn, m_txAntBtn, m_modeCombo, m_stepDown, m_stepUp,
        m_filterPassband, m_panSlider, m_sqlBtn, m_sqlSlider,
        m_agcCombo, m_agcTSlider, m_agcAutoLabel,
        m_ritOnBtn, m_ritZero, m_ritMinus, m_ritPlus,
        m_xitOnBtn, m_xitZero, m_xitMinus, m_xitPlus,
        // TX rulings (item 3).
        m_attLabel, m_attStack, m_preampCombo, m_stepAttSpin, m_rx1PreampToggle,
    };
    for (QPushButton* btn : m_filterBtns) {
        held.append(btn);
    }
    for (const auto& section : m_antennaCopies) {
        if (section) {
            held.append(section->rxButton());
            held.append(section->txButton());
        }
    }
    for (const auto& section : m_modeCopies) {
        if (section) { held.append(section->combo()); }
    }
    for (const auto& section : m_stepCopies) {
        if (section) {
            held.append(section->down());
            held.append(section->up());
        }
    }
    for (const auto& section : m_filterCopies) {
        if (!section) { continue; }
        held.append(section->passband());
        for (QPushButton* btn : section->buttons()) { held.append(btn); }
    }
    for (const auto& section : m_panCopies) {
        if (section) { held.append(section->slider()); }
    }
    for (const auto& section : m_squelchCopies) {
        if (section) {
            held.append(section->button());
            held.append(section->slider());
        }
    }
    for (const auto& section : m_attCopies) {
        if (section) {
            held.append(section->label());
            held.append(section->stack());
            held.append(section->preampCombo());
            held.append(section->stepSpin());
            held.append(section->rx1Preamp());
        }
    }
    for (const auto& section : m_agcCopies) {
        if (section) {
            held.append(section->combo());
            held.append(section->slider());
            held.append(section->autoButton());
        }
    }
    for (const auto& section : m_ritCopies) {
        if (section) {
            held.append(section->onButton());
            held.append(section->zeroButton());
            held.append(section->minus());
            held.append(section->plus());
        }
    }
    for (const auto& section : m_xitCopies) {
        if (section) {
            held.append(section->onButton());
            held.append(section->zeroButton());
            held.append(section->minus());
            held.append(section->plus());
        }
    }
    held.removeAll(nullptr);
    return held;
}

void RxApplet::holdForListening(QWidget* control)
{
    if (!control) { return; }
    if (isListening()) {
        if (!control->property(kSavedEnabled).isValid()) {
            control->setProperty(kSavedTip, control->toolTip());
            control->setProperty(kSavedDesc, control->accessibleDescription());
            // The control's own flag, not isEnabled(): a control inside a
            // disabled parent (the attenuator stack while the Core offers
            // none) must come back enabled when its parent does.
            control->setProperty(kSavedEnabled,
                                 !control->testAttribute(Qt::WA_ForceDisabled));
        }
        control->setEnabled(false);
        control->setToolTip(m_sliceAccess.heldReason);
        control->setAccessibleDescription(m_sliceAccess.heldReason);
        return;
    }
    if (!control->property(kSavedEnabled).isValid()) { return; }
    control->setToolTip(control->property(kSavedTip).toString());
    control->setAccessibleDescription(control->property(kSavedDesc).toString());
    control->setEnabled(control->property(kSavedEnabled).toBool());
    control->setProperty(kSavedTip, QVariant());
    control->setProperty(kSavedDesc, QVariant());
    control->setProperty(kSavedEnabled, QVariant());
}

void RxApplet::setAttControlState(QWidget* control, bool enabled, const QString& tip)
{
    if (!control) { return; }
    // TX rulings (item 3): held for listening, the state is what the
    // restore brings back; the control stays held.
    if (control->property(kSavedEnabled).isValid()) {
        control->setProperty(kSavedEnabled, enabled);
        control->setProperty(kSavedTip, tip);
        return;
    }
    control->setEnabled(enabled);
    control->setToolTip(tip);
}

void RxApplet::applySliceAccess()
{
    for (QWidget* control : listeningHeldControls()) {
        holdForListening(control);
    }
}

void RxApplet::populateSliceMenu(QMenu& menu, int sliceId)
{
    VfoWidget::SliceAccess access = m_tabAccess.value(sliceId);
    if (!m_tabAccess.contains(sliceId) && m_slice && m_slice->sliceIndex() == sliceId) {
        access = m_sliceAccess;
    }
    const auto addAccessAction = [this, &menu, sliceId](const QString& text,
                                                       void (RxApplet::*signal)(int)) {
        QAction* act = menu.addAction(text);
        if (!m_accessPending.isEmpty()) {
            act->setEnabled(false);
            act->setToolTip(m_accessPending);
        }
        connect(act, &QAction::triggered, this, [this, signal, sliceId]() {
            if (!m_accessPending.isEmpty()) { return; }
            emit (this->*signal)(sliceId);
        });
    };
    switch (access.state) {
    case VfoWidget::SliceAccess::State::Listening:
        addAccessAction(tr("Take control"), &RxApplet::takeControlRequested);
        // Core-slice take-over: off with the Core's words when it refuses.
        if (!access.takeHeldReason.isEmpty() && m_accessPending.isEmpty()) {
            QAction* take = menu.actions().constLast();
            take->setEnabled(false);
            take->setToolTip(access.takeHeldReason);
        }
        addAccessAction(tr("Stop listening"), &RxApplet::stopListeningRequested);
        break;
    case VfoWidget::SliceAccess::State::Controlled:
        addAccessAction(tr("Release"), &RxApplet::releaseRequested);
        break;
    case VfoWidget::SliceAccess::State::Unshared:
        break;
    }
}

void RxApplet::showSliceMenu(int sliceId, QWidget* anchor, const QPoint& pos)
{
    if (sliceId < 0 || !anchor) { return; }
    // From Longpath src/gui/ConnectionPanel.cpp:1536-1570 [@383f058]
    ScopedChildWidget<QMenu> menuOwner(this);   // stirbt nicht mit dem Rahmen, siehe ScopedChildWidget.h
    QMenu& menu = *menuOwner.get();
    menu.setStyleSheet(QString::fromLatin1(kPopupMenu));
    populateSliceMenu(menu, sliceId);
    if (menu.actions().isEmpty()) { return; }
    menu.exec(anchor->mapToGlobal(pos));
}

// Phase 3F (Bug 3): rebuild the per-slice tab row to mirror the live slice
// list. Workflow ported from AetherSDR RxApplet::updateSliceButtons
// (RxApplet.cpp:1434 [@6a142807]); NereusSDR drops the Multi-Flex
// foreign/empty slot model (we own the radio directly) and renders one tab
// per existing slice, the active one checked. The tab's button-group id is
// the slice's actual sliceIndex() (NOT the list position), because
// RadioModel::removeSlice does not reindex survivors — activation must target
// the slice the operator clicked.
void RxApplet::updateSliceButtons(const QVector<SliceModel*>& slices,
                                  int activeSliceIndex)
{
    if (!m_sliceTabRow || !m_sliceGroup || !m_sliceTabLayout) {
        return;
    }

    // <= 1 slice: the static letter badge in Row 1 is enough; hide the tabs.
    if (slices.size() <= 1) {
        m_sliceTabRow->setVisible(false);
        return;
    }

    // Rebuild the button set when the count changes. The set is tiny
    // (<= maxSlices), so a full rebuild on count change is cheap and keeps
    // the id<->slice mapping correct after a mid-list removal.
    if (m_sliceBtns.size() != slices.size()) {
        QSignalBlocker blocker(m_sliceGroup);
        while (!m_sliceBtns.isEmpty()) {
            QToolButton* btn = m_sliceBtns.takeLast();
            m_sliceGroup->removeButton(btn);
            delete btn;
        }
        // Insert tabs before the trailing stretch (index count() - 1) so they
        // stay left-aligned.
        for (int i = 0; i < slices.size(); ++i) {
            auto* btn = new QToolButton(m_sliceTabRow);
            btn->setCheckable(true);
            btn->setFixedSize(22, 20);
            // Task 15: a tab's menu offers that slice's access actions.
            btn->setContextMenuPolicy(Qt::CustomContextMenu);
            connect(btn, &QWidget::customContextMenuRequested, this,
                    [this, btn](const QPoint& pos) {
                showSliceMenu(m_sliceGroup->id(btn), btn, pos);
            });
            m_sliceBtns.append(btn);
            const int insertAt = m_sliceTabLayout->count() - 1;
            m_sliceTabLayout->insertWidget(insertAt < 0 ? 0 : insertAt, btn);
        }
    }

    // Apply per-slice label / colour / id / checked state.
    QSignalBlocker blocker(m_sliceGroup);
    for (int i = 0; i < slices.size(); ++i) {
        SliceModel* s = slices.at(i);
        QToolButton* btn = m_sliceBtns.at(i);
        if (!s || !btn) { continue; }

        const int sliceIdx = s->sliceIndex();
        // sliceLetter() derives from the slice id. The guard that used to sit
        // here -- isNull() ? QChar('A' + sliceIdx) : sliceLetter() -- never took
        // its fallback, because the stored letter defaulted to 'A' and a
        // defaulted QChar is not null. That is why the slice buttons read
        // A, A, A instead of A, B, C.
        btn->setText(QString(s->sliceLetter()));
        // Re-key the button-group id to this slice's index on every refresh
        // (a mid-list removal can shift which slice sits at position i).
        m_sliceGroup->removeButton(btn);
        m_sliceGroup->addButton(btn, sliceIdx);

        const QColor c = VfoWidget::sliceColor(sliceIdx);
        btn->setStyleSheet(QStringLiteral(
            "QToolButton { background: #2a2a2a; color: %1; border: 1px solid %1;"
            " border-radius: 3px; font-weight: bold; font-size: 10px; padding: 0; }"
            "QToolButton:checked { background: %1; color: #000000; }")
            .arg(c.name()));
        // Task 15: a shared slice's tab says who controls it.
        const auto access = m_tabAccess.constFind(sliceIdx);
        if (access != m_tabAccess.constEnd()
            && access->state != VfoWidget::SliceAccess::State::Unshared
            && !access->line.isEmpty()) {
            btn->setToolTip(QStringLiteral("Slice %1: %2")
                                .arg(s->sliceLetter()).arg(access->line));
        } else {
            btn->setToolTip(QStringLiteral("Slice %1").arg(s->sliceLetter()));
        }
        btn->setChecked(sliceIdx == activeSliceIndex);
    }

    m_sliceTabRow->setVisible(true);
}

void RxApplet::setAntennaList(const QStringList& ants)
{
    m_antList = ants;
    // Update button labels to show current selection if changed
    if (m_slice) {
        m_rxAntBtn->setText(m_slice->rxAntenna());
        m_txAntBtn->setText(m_slice->txAntenna());
    }
    pushStateToCopies();
}

// R-R3-49 (parity Task 1): the transmit settings gate. Only the
// Shift-click TX passband match reads it; no control is disabled, because
// the preset buttons are receive controls.
void RxApplet::setTransmitSettingsPermitted(bool permitted, const QString& reason)
{
    m_transmitSettingsPermitted = permitted;
    m_transmitSettingsReason = reason.isEmpty()
        ? IStationLink::transmitSettingsUnavailableReason()
        : reason;
}

// Phase 3P-I-a T16: hide antenna buttons on boards without Alex.
// HL2 / Atlas / bare-ADC SKUs have no antenna relay; the buttons
// would be zombie controls (visible but no-op) and would mislead users.
// Matches VfoWidget::setBoardCapabilities (T15) one-for-one so the whole
// header row stays in sync.
void RxApplet::setBoardCapabilities(const BoardCapabilities& caps)
{
    const bool showAnt = caps.hasAlex && caps.antennaInputCount >= 3;
    if (m_rxAntBtn) { m_rxAntBtn->setVisible(showAnt); }
    if (m_txAntBtn) { m_txAntBtn->setVisible(showAnt); }
    for (const auto& section : m_antennaCopies) {
        if (!section) { continue; }
        // Through the parts: a copy that hides a button keeps it hidden.
        section->parts().setDynamicVisible(section->rxButton(), showAnt);
        section->parts().setDynamicVisible(section->txButton(), showAnt);
    }

    // hermes-filter-debug Bug 1: re-range the S-ATT spinbox from caps on
    // every board change.  The construction-time setRange (line 599) runs
    // before any radio is identified and may pick up the default 0..31 if
    // boardCapabilities() is uninitialised; the post-connect block in
    // connectSlice() only fires when the slice happens to be re-set after
    // the radio is up.  This hook is the canonical board-driven path: it
    // runs on every currentRadioChanged emission (MainWindow.cpp:1400-1403)
    // so HL2's signed -28..+31 range (mi0bot setup.cs:16085-16086
    // [v2.10.3.13-beta2]) takes effect as soon as caps are known.
    if (m_stepAttSpin && caps.attenuator.present) {
        m_stepAttSpin->setRange(caps.attenuator.minDb, caps.attenuator.maxDb);
        for (const auto& section : m_attCopies) {
            if (!section || !section->stepSpin()) { continue; }
            QSignalBlocker block(section->stepSpin());
            section->stepSpin()->setRange(caps.attenuator.minDb, caps.attenuator.maxDb);
        }
    }

    // B3: store caps for AntennaPopupBuilder (popup lambdas read this).
    m_popupCaps = caps;

    // The same late-capability lifecycle also applies to local windows.
    // R-R3-46: the RX1 preamp toggle belongs to dual-ADC boards; the
    // applet was usually built before the Core's board was known.
    if (caps.p2PreampPerAdc) {
        ensureRx1PreampToggle();
    }
    if (m_rx1PreampToggle) {
        m_rx1PreampToggle->setVisible(caps.p2PreampPerAdc);
    }
    for (const auto& section : m_attCopies) {
        if (section && section->rx1Preamp()) {
            section->parts().setDynamicVisible(section->rx1Preamp(), caps.p2PreampPerAdc);
        }
    }

    // R-R3-46: a remote window has no radio connection of its own, so
    // connectSlice()'s per-board rebuild below never runs there; the Core's
    // radio arrives through here instead. Same tables as that rebuild
    // (Thetis console.cs:40755 SetComboPreampForHPSDR, setup.cs:15765
    // [v2.10.3.13]), keyed by the Core's board. Local mode is unchanged:
    // its rebuild stays with the connection.
    if (m_model && !m_model->ownsLocalDsp()) {
        rebuildPreampAndAttRangeForBoard(caps.board, caps.hasAlexFilters,
                                         caps.attenuator.minDb);
        // R-R3-46 / R-R3-21: then the Core's own range and values, once it
        // offers its attenuator (the rebuild may have reset the combo), and
        // whether the row (the toggle too) takes edits now.
        applyRemoteStepAttAvailability();
    }
    pushStateToCopies();
}

// R-R3-46: the preamp items and the S-ATT range for one board, keeping the
// current preamp choice when the new board offers it.
void RxApplet::rebuildPreampAndAttRangeForBoard(HPSDRHW board, bool alexFilters, int minDb)
{
    m_preampBoard = board;
    m_preampAlex = alexFilters;
    fillPreampCombo(m_preampShowsRx2);
    if (m_stepAttSpin) {
        QSignalBlocker blk(m_stepAttSpin);
        m_stepAttSpin->setRange(minDb, BoardCapsTable::stepAttMaxDb(board, alexFilters));
    }
}

// B3: per-SKU UI overlay for antenna popup — mirrors VfoWidget::setHpsdrSku.
// Called by MainWindow on currentRadioChanged after setBoardCapabilities.
void RxApplet::setHpsdrSku(HPSDRModel sku)
{
    m_popupSku = skuUiProfileFor(sku);
}

// ── Model → UI sync ───────────────────────────────────────────────────────────

void RxApplet::syncFromModel()
{
    if (!m_slice) { return; }

    m_updatingFromModel = true;

    // Mode combo
    {
        const QString name = SliceModel::modeName(m_slice->dspMode());
        const int idx = m_modeCombo->findText(name);
        m_modeCombo->setPlaceholderText(name);
        m_modeCombo->setCurrentIndex(idx);
    }

    // AGC combo
    {
        const int modeVal = static_cast<int>(m_slice->agcMode());
        for (int i = 0; i < m_agcCombo->count(); ++i) {
            if (m_agcCombo->itemData(i).toInt() == modeVal) {
                m_agcCombo->setCurrentIndex(i);
                break;
            }
        }
    }

    // AF gain slider removed — see §B4.

    // Mute removed from RxApplet (§B4 bench review) — VfoWidget is the surface.
    // Pan / SQL — wired in §B4
    {
        QSignalBlocker bl(m_panSlider);
        // SliceModel pan: −1.0..+1.0 → slider 0..100 (center = 50)
        m_panSlider->setValue(qRound(m_slice->audioPan() * 50.0 + 50.0));
    }
    {
        QSignalBlocker bl(m_sqlBtn);
        m_sqlBtn->setChecked(m_slice->ssqlEnabled());
    }
    {
        QSignalBlocker bl(m_sqlSlider);
        m_sqlSlider->setValue(qRound(m_slice->ssqlThresh()));
    }

    // AGC-T slider initial pull (§B1 fix-up).
    if (m_agcTSlider) {
        QSignalBlocker bl(m_agcTSlider);
        const int t = m_slice->agcThreshold();
        m_agcTSlider->setValue(t);
        if (m_agcTLabel) {
            m_agcTLabel->setText(QString::number(t));
        }
    }

    // Antenna buttons
    m_rxAntBtn->setText(m_slice->rxAntenna());
    m_txAntBtn->setText(m_slice->txAntenna());

    // Filter label + preset buttons + passband widget
    updateFilterLabel();
    updateFilterButtons();
    m_filterPassband->setFilter(m_slice->filterLow(), m_slice->filterHigh());
    m_filterPassband->setMode(SliceModel::modeName(m_slice->dspMode()));

    // Lock state (S2.9)
    m_lockBtn->setChecked(m_slice->locked());
    AppIcon::apply(m_lockBtn, m_slice->locked() ? QStringLiteral("lock") : QStringLiteral("unlock"),
                   kLockIconPx);

    // RIT state (S2.8)
    m_ritOnBtn->setChecked(m_slice->ritEnabled());
    {
        const int hz = m_slice->ritHz();
        m_ritLabel->setText(QStringLiteral("%1%2 Hz")
            .arg(hz >= 0 ? QStringLiteral("+") : QString{})
            .arg(hz));
    }

    // XIT state (B6)
    {
        QSignalBlocker bl(m_xitOnBtn);
        m_xitOnBtn->setChecked(m_slice->xitEnabled());
    }
    {
        const int hz = m_slice->xitHz();
        m_xitLabel->setText(QStringLiteral("%1%2 Hz")
            .arg(hz >= 0 ? QStringLiteral("+") : QString{})
            .arg(hz));
    }

    // Step size label (Issue #69)
    m_stepLabel->setText(formatTuneStepLabel(m_slice->stepHz()));

    // NB button + NB1 tuning sliders removed from RxApplet per strict Thetis
    // parity. NB state lives on VFO flag, Setup → DSP → NB/SNB, and menu bar.

    pushStateToCopies();
    m_updatingFromModel = false;
}

void RxApplet::connectSlice(SliceModel* s)
{
    if (!s) { return; }

    // Mode change → update combo + filter grid + passband widget
    connect(s, &SliceModel::dspModeChanged, this, [this](DSPMode mode) {
        m_updatingFromModel = true;
        const QString name = SliceModel::modeName(mode);
        const int idx = m_modeCombo->findText(name);
        m_modeCombo->setPlaceholderText(name);
        m_modeCombo->setCurrentIndex(idx);
        m_updatingFromModel = false;
        // Rebuild filter buttons for the new mode (canonical preset list from SliceModel)
        rebuildFilterButtons(mode);
        updateFilterLabel();
        updateFilterButtons();
        m_filterPassband->setMode(name);
        pushStateToCopies();
    });

    // AGC change → update combo
    connect(s, &SliceModel::agcModeChanged, this, [this](AGCMode mode) {
        m_updatingFromModel = true;
        const int modeVal = static_cast<int>(mode);
        for (int i = 0; i < m_agcCombo->count(); ++i) {
            if (m_agcCombo->itemData(i).toInt() == modeVal) {
                m_agcCombo->setCurrentIndex(i);
                break;
            }
        }
        m_updatingFromModel = false;
        pushStateToCopies();
    });

    // AF gain slider removed from RxApplet (§B4) — signal handled by VfoWidget.

    // mutedChanged removed from RxApplet (§B4 bench review) — VfoWidget is the surface.
    // Pan / SQL model → UI sync (§B4)
    connect(s, &SliceModel::audioPanChanged, this, [this](double pan) {
        QSignalBlocker bl(m_panSlider);
        m_panSlider->setValue(qRound(pan * 50.0 + 50.0));
        pushStateToCopies();
    });
    connect(s, &SliceModel::ssqlEnabledChanged, this, [this](bool on) {
        QSignalBlocker bl(m_sqlBtn);
        m_sqlBtn->setChecked(on);
        pushStateToCopies();
    });
    connect(s, &SliceModel::ssqlThreshChanged, this, [this](double thresh) {
        QSignalBlocker bl(m_sqlSlider);
        m_sqlSlider->setValue(qRound(thresh));
        pushStateToCopies();
    });

    // AGC-T slider model→UI sync (§B1 fix-up).
    // The B1 alignment commits added AGC-T writing (m_slice->setAgcThreshold)
    // but omitted the reverse direction, leaving VfoWidget and RxApplet sliders
    // decoupled. Use QSignalBlocker to avoid the echo loop identical to the
    // muted/audioPan/ssqlThresh connects above.
    connect(s, &SliceModel::agcThresholdChanged, this, [this](int v) {
        if (m_agcTSlider) {
            QSignalBlocker bl(m_agcTSlider);
            m_agcTSlider->setValue(v);
            if (m_agcTLabel) {
                m_agcTLabel->setText(QString::number(v));
            }
        }
        pushStateToCopies();
    });

    // RF gain / AGC top → the slim RF slider (Thetis ptbRF). Wired from the
    // slice so the lane readback that follows SetRXAAGCThresh moves it.
    if (m_rfGainSlider) {
        QSignalBlocker block(m_rfGainSlider);
        m_rfGainSlider->setValue(s->rfGain());
        if (m_rfGainLabel) { m_rfGainLabel->setText(QString::number(s->rfGain())); }
    }
    connect(s, &SliceModel::rfGainChanged, this, [this](int v) {
        if (m_rfGainSlider) {
            QSignalBlocker block(m_rfGainSlider);
            m_rfGainSlider->setValue(v);
        }
        if (m_rfGainLabel) { m_rfGainLabel->setText(QString::number(v)); }
        pushStateToCopies();
    });

    if (m_floorCalSpin) {
        QSignalBlocker block(m_floorCalSpin);
        m_floorCalSpin->setValue(static_cast<int>(s->autoAgcFloorCalDb()));
    }
    connect(s, &SliceModel::autoAgcFloorCalDbChanged, this, [this](double db) {
        if (!m_floorCalSpin) { return; }
        QSignalBlocker block(m_floorCalSpin);
        m_floorCalSpin->setValue(static_cast<int>(db));
    });

    // Filter change → update label + buttons + passband widget
    connect(s, &SliceModel::filterChanged, this, [this](int lo, int hi) {
        updateFilterLabel();
        updateFilterButtons();
        m_filterPassband->setFilter(lo, hi);
        pushStateToCopies();
    });

    // Antenna changes → update button labels
    connect(s, &SliceModel::rxAntennaChanged, this, [this](const QString& ant) {
        m_rxAntBtn->setText(ant);
        pushStateToCopies();
    });
    connect(s, &SliceModel::txAntennaChanged, this, [this](const QString& ant) {
        m_txAntBtn->setText(ant);
        pushStateToCopies();
    });

    // Lock model → UI sync (S2.9)
    connect(s, &SliceModel::lockedChanged, this, [this](bool locked) {
        m_updatingFromModel = true;
        m_lockBtn->setChecked(locked);
        AppIcon::apply(m_lockBtn, locked ? QStringLiteral("lock") : QStringLiteral("unlock"),
                       kLockIconPx);
        m_updatingFromModel = false;
    });

    // RIT model → UI sync (S2.8)
    connect(s, &SliceModel::ritEnabledChanged, this, [this](bool on) {
        m_updatingFromModel = true;
        m_ritOnBtn->setChecked(on);
        m_updatingFromModel = false;
        pushStateToCopies();
    });
    connect(s, &SliceModel::ritHzChanged, this, [this](int hz) {
        m_ritLabel->setText(QStringLiteral("%1%2 Hz")
            .arg(hz >= 0 ? QStringLiteral("+") : QString{})
            .arg(hz));
        pushStateToCopies();
    });

    // XIT model → UI sync (B6)
    connect(s, &SliceModel::xitEnabledChanged, this, [this](bool on) {
        m_updatingFromModel = true;
        QSignalBlocker bl(m_xitOnBtn);
        m_xitOnBtn->setChecked(on);
        m_updatingFromModel = false;
        pushStateToCopies();
    });
    connect(s, &SliceModel::xitHzChanged, this, [this](int hz) {
        m_xitLabel->setText(QStringLiteral("%1%2 Hz")
            .arg(hz >= 0 ? QStringLiteral("+") : QString{})
            .arg(hz));
        pushStateToCopies();
    });

    // Step size model → label sync (Issue #69)
    connect(s, &SliceModel::stepHzChanged, this, [this](int hz) {
        m_stepLabel->setText(formatTuneStepLabel(hz));
        pushStateToCopies();
    });

    // NB controls (button + tuning sliders) removed from RxApplet per strict
    // Thetis parity (2026-04-22). NB state is managed via VFO flag chkNB,
    // Setup → DSP → NB/SNB, and the DSP menu bar — not here.

    // ATT/S-ATT: wire to StepAttenuatorController if available.
    // R-R3-46: a remote window's row follows the Core's `stepAtt` object
    // instead (wireRemoteStepAtt); its own controller has no radio.
    // GUI-M5 (fix wave): this block runs on every slice change; the
    // previous slice's attenuator connections go first so they never
    // pile up (each would otherwise set the attenuator again per edit).
    for (const QMetaObject::Connection& c : std::as_const(m_stepAttConnections)) {
        disconnect(c);
    }
    m_stepAttConnections.clear();
    auto* attCtrl = m_model && m_model->ownsLocalDsp() ? m_model->stepAttController() : nullptr;
    if (attCtrl) {
        // Populate preamp combo from board capabilities when radio is connected.
        // From Thetis console.cs:40755 SetComboPreampForHPSDR().
        if (m_model->connection() && m_model->connection()->isConnected()) {
            const auto& info = m_model->connection()->radioInfo();
            const auto& caps = BoardCapsTable::forBoard(info.boardType);
            // Level Cal: RX1's list, or RX2's own for a slice on the
            // other ADC (fillPreampCombo).
            m_preampBoard = info.boardType;
            m_preampAlex = caps.hasAlexFilters;
            fillPreampCombo(m_preampShowsRx2);

            // Set step att spinbox range from board capabilities.
            // From Thetis setup.cs:15765 udHermesStepAttenuatorData max.
            // HL2 uses signed range (mi0bot setup.cs:16085-16086
            // [v2.10.3.13-beta2] Maximum=32, Minimum=-28); pull both bounds.
            const int maxDb = BoardCapsTable::stepAttMaxDb(
                info.boardType, caps.hasAlexFilters);
            const int minDb = caps.attenuator.minDb;
            m_stepAttSpin->setRange(minDb, maxDb);
            attCtrl->setMinAttenuation(minDb);
            attCtrl->setMaxAttenuation(maxDb);
        }

        // R-R3-46 / R-R3-11: the attenuator of this slice's own ADC.
        m_stepAttConnections << connect(m_stepAttSpin, QOverload<int>::of(&QSpinBox::valueChanged),
                this, [this, attCtrl](int val) {
            if (isListening()) { return; }  // TX rulings (item 3)
            const int sliceId = m_slice ? m_slice->sliceIndex() : 0;
            if (sliceId >= 0 && sliceId < 32
                && (attCtrl->rx2SliceMask() & (1u << sliceId)) != 0) {
                attCtrl->setRx2Attenuation(val);
            } else {
                attCtrl->setDisplayedAttenuation(val);
            }
        });

        m_stepAttConnections << connect(m_preampCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
                this, [this, attCtrl](int idx) {
            if (idx < 0) { return; }  // guard during clear/repopulate
            if (isListening()) { return; }  // TX rulings (item 3)
            int modeInt = m_preampCombo->itemData(idx).toInt();
            // Level Cal: a slice on the other ADC sets RX2's own mode
            // (Thetis comboRX2Preamp_SelectedIndexChanged, RX2PreampMode).
            if (m_preampShowsRx2) {
                attCtrl->setRx2PreampMode(static_cast<PreampMode>(modeInt));
            } else {
                attCtrl->setPreampMode(static_cast<PreampMode>(modeInt));
            }
        });

        m_stepAttConnections << connect(attCtrl, &StepAttenuatorController::attenuationChanged,
                this, [this](int) { showStepAttValueForSlice(); });
        m_stepAttConnections << connect(attCtrl, &StepAttenuatorController::rx2AttenuationChanged,
                this, [this](int) { showStepAttValueForSlice(); });
        m_stepAttConnections << connect(attCtrl, &StepAttenuatorController::adcRoutingChanged,
                this, [this]() { showStepAttValueForSlice(); });

        m_stepAttConnections << connect(attCtrl, &StepAttenuatorController::preampModeChanged,
                this, [this](PreampMode) { showPreampModeForSlice(); });
        m_stepAttConnections << connect(attCtrl, &StepAttenuatorController::rx2PreampModeChanged,
                this, [this](PreampMode) { showPreampModeForSlice(); });

        // Helper: pick label text for the current (stepOn, autoOn) tuple.
        //
        // Inspired by mi0bot-Thetis console.cs:21342-21365 [v2.10.3.13-beta2]
        // AutoAttRX1 setter (HL2-only A-ATT label).  NereusSDR widens the
        // flip to all boards because StepAttenuatorController auto-att is
        // universal (not HL2-gated like mi0bot's is).  Without the widen,
        // non-HL2 users with auto-att enabled would have the same blind
        // spot issue #174 reported on HL2.
        //
        // Preserves "ATT" for preamp-combo mode (stepOn=false), which is
        // the existing NereusSDR convention across all boards.  mi0bot
        // pins HL2 into the step-att label family even in preamp mode,
        // but in NereusSDR HL2 users can flip to preamp mode via the
        // step-att toggle, so we keep "ATT" reachable on every board.
        auto attLabelText = [](bool stepOn, bool autoOn) {
            if (!stepOn) {
                return QStringLiteral("ATT");
            }
            return autoOn ? QStringLiteral("A-ATT")
                          : QStringLiteral("S-ATT");
        };

        // R-R3-46 / R-R3-11: the enable and auto-attenuate of the slice's
        // own ADC (refreshAttForSlice).
        Q_UNUSED(attLabelText);
        auto refreshAttLabel = [this]() { refreshAttForSlice(); };
        for (auto signal : {&StepAttenuatorController::rx2StepAttEnabledChanged,
                            &StepAttenuatorController::rx2AutoAttEnabledChanged}) {
            m_stepAttConnections << connect(attCtrl, signal, this, [refreshAttLabel](bool) { refreshAttLabel(); });
        }
        m_stepAttConnections << connect(attCtrl, &StepAttenuatorController::adcRoutingChanged,
                this, [refreshAttLabel]() { refreshAttLabel(); });

        // React to step-att-enabled changes (ATT ↔ S-ATT/A-ATT mode switch)
        m_stepAttConnections << connect(attCtrl, &StepAttenuatorController::stepAttEnabledChanged,
                this, [refreshAttLabel](bool) { refreshAttLabel(); });

        // React to auto-att enable toggles — drives S-ATT ↔ A-ATT on HL2.
        // From mi0bot-Thetis console.cs:21342-21365 [v2.10.3.13-beta2].
        m_stepAttConnections << connect(attCtrl, &StepAttenuatorController::autoAttEnabledChanged,
                this, [refreshAttLabel](bool) { refreshAttLabel(); });

        // Sync initial state from controller
        refreshAttLabel();
        showStepAttValueForSlice();
        showPreampModeForSlice();

        // Phase 3P-B Task 10: wire per-ADC OVL badges to overloadStatusChanged.
        // The signal is already per-ADC (index 0..2); we drive each badge
        // independently so dual-ADC boards show two discrete indicators.
        m_stepAttConnections << connect(attCtrl, &StepAttenuatorController::overloadStatusChanged,
                this, [this](int adcIndex, OverloadLevel level) {
            if (adcIndex < 0 || adcIndex >= 3) { return; }
            QLabel* badge = m_ovlBadges[adcIndex];
            if (!badge) { return; }  // not populated on single-ADC boards
            if (level == OverloadLevel::None) {
                badge->setStyleSheet(QStringLiteral(
                    "QLabel { background: rgba(255,255,255,0.06);"
                    " color: rgba(255,255,255,0.45);"
                    " border: 1px solid rgba(255,255,255,0.12);"
                    " border-radius: 3px; font-size: 9px; font-weight: bold;"
                    " padding: 1px 4px; }"));
            } else if (level == OverloadLevel::Yellow) {
                // §A2 one-off: #FFD700 is standard gold/yellow for ADC overload warning badge.
                // kAmberWarn (#ddbb00) is darker; these are distinct intents.
                badge->setStyleSheet(QStringLiteral(
                    "QLabel { background: rgba(255,200,0,0.20);"
                    " color: #FFD700;"  // §A2 one-off overload warning gold
                    " border: 1px solid rgba(255,200,0,0.40);"
                    " border-radius: 3px; font-size: 9px; font-weight: bold;"
                    " padding: 1px 4px; }"));
            } else {  // Red
                // §A2 one-off: #FF6868 is a soft red for ADC overload critical badge.
                // kGaugeDanger (#ff4444) is more saturated; distinct intent.
                badge->setStyleSheet(QStringLiteral(
                    "QLabel { background: rgba(255,90,90,0.25);"
                    " color: #FF6868;"  // §A2 one-off overload critical soft-red
                    " border: 1px solid rgba(255,90,90,0.50);"
                    " border-radius: 3px; font-size: 9px; font-weight: bold;"
                    " padding: 1px 4px; }"));
            }
        });
    }
}

void RxApplet::disconnectSlice(SliceModel* s)
{
    if (!s) { return; }
    s->disconnect(this);
}

// --- Auto AGC-T visual update (Task 7 — exact match of VfoWidget) ---
void RxApplet::updateAgcAutoVisuals(bool autoOn, float noiseFloorDbm, double floorCalDb,
                                   double offset, bool noiseFloorValid)
{
    m_autoAgcActive = autoOn;
    m_noiseFloorDbm = noiseFloorDbm;

    if (!m_agcTSlider || !m_agcTContainer) {
        return;
    }

    if (autoOn) {
        // AUTO badge → bright green (active) — only the button illuminates
        // §A2 one-offs: #1a2a1a (dark green bg), #adff2f (lime border+text), #2a3a2a (hover).
        // NereusSDR-original active-AUTO palette; not in StyleConstants.
        if (m_agcAutoLabel) {
            const QString style =
                QStringLiteral("QPushButton { background: #1a2a1a; border: 1px solid #adff2f;"  // §A2 one-off
                                "color: #adff2f; font-size: 7px; padding: 0 3px; border-radius: 2px; }"
                                "QPushButton:hover { background: #2a3a2a; }");
            setStyleSheetIfChanged(m_agcAutoLabel, style);
        }
        // AUTO drives these; disable them so a brush cannot switch AUTO off.
        // The values still follow the model (setValue works while disabled).
        if (m_agcTSlider) { m_agcTSlider->setEnabled(false); }
        if (m_rfGainSlider) { m_rfGainSlider->setEnabled(false); }

        // Show info sub-line
        if (m_agcInfoLabel) {
            const int cal = static_cast<int>(floorCalDb);
            const int off = static_cast<int>(offset);
            m_agcInfoLabel->setText(
                noiseFloorValid
                    ? QStringLiteral("NF %1 dB \u00b7 cal %2%3 \u00b7 offset %4%5")
                          .arg(static_cast<int>(noiseFloorDbm))
                          .arg(cal >= 0 ? QStringLiteral("+") : QString())
                          .arg(cal)
                          .arg(off >= 0 ? QStringLiteral("+") : QString())
                          .arg(off)
                    : QStringLiteral("NF awaiting measurement"));
            m_agcInfoLabel->show();
        }
    } else {
        // AUTO badge → dim gray (inactive)
        // §A2 one-offs: same #1a1a1a/#445/#556/#adff2f as construction-time style; see above.
        if (m_agcAutoLabel) {
            const QString style =
                QStringLiteral("QPushButton { background: #1a1a1a; border: 1px solid #445;"  // §A2 one-off
                                "color: #556; font-size: 7px; padding: 0 3px; border-radius: 2px; }"
                                "QPushButton:hover { border-color: #adff2f; }");
            setStyleSheetIfChanged(m_agcAutoLabel, style);
        }
        if (m_agcInfoLabel) {
            m_agcInfoLabel->hide();
        }
        if (m_agcTSlider) { m_agcTSlider->setEnabled(true); }
        if (m_rfGainSlider) { m_rfGainSlider->setEnabled(true); }
    }
    pushStateToCopies();
}

// Phase 3P-F Task 4: Per-band antenna populate from AlexController.
//
// Reads the per-band RX and TX antenna assignments from AlexController and
// pushes them into SliceModel so the applet buttons reflect the active band.
// Called at construction and on every PanadapterModel::bandChanged() crossing.
//
// We update the button text directly (in addition to the SliceModel setter)
// because connectSlice() may not have been called yet at construction time —
// the ctor wires the panadapter and populates before setSlice() is called by
// the host widget (which is what drives connectSlice / signal subscriptions).
void RxApplet::populateAntennaButtons(Band band)
{
    if (!m_model || !m_slice) { return; }

    const AlexController& alex = m_model->alexController();

    // RX antenna: AlexController stores 1/2/3; map to "ANT1"/"ANT2"/"ANT3".
    const int rxNum = alex.rxAnt(band);
    QString rxLabel = QStringLiteral("ANT") + QString::number(rxNum);
    // Match SliceModel::refreshAntennasFromAlex's RX-only resolution while
    // leaving TX intent below with the slice. An ANT-only echo would clear
    // the RX-only mux through RadioModel's rxAntennaChanged handler.
    // 4 and 5 (XVTR with an input) are named by the XVTR box.
    const int rxOnlySlot = AlexController::rxOnlyLabelSlot(alex.rxOnlyAnt(band));
    if (rxOnlySlot >= 0) {
        const SkuUiProfile sku = skuUiProfileFor(m_model->hardwareProfile().model);
        const QString& label = sku.rxOnlyLabels[static_cast<size_t>(rxOnlySlot)];
        if (!label.isEmpty()) {
            rxLabel = label;
        }
    }

    // TX antenna is bound-slice intent, not an AlexController read-back.
    // RadioModel reconciles that intent into Alex on a bound-slice edit,
    // TX handoff, and pre-MOX. Reading stale per-band Alex state here would
    // overwrite the newly bound slice during applet construction.
    const QString txLabel = m_slice->txAntenna();

    // Update button text directly — bypasses the connectSlice() signal chain
    // so the change is immediate regardless of whether the slice is "connected".
    // Task 15: on a slice another device controls, the band's antenna is
    // that device's to apply; show the slice's own antenna and never write.
    if (isListening()) {
        m_rxAntBtn->setText(m_slice->rxAntenna());
        m_txAntBtn->setText(txLabel);
        pushStateToCopies();
        return;
    }

    m_rxAntBtn->setText(rxLabel);
    m_txAntBtn->setText(txLabel);

    // RX remains a per-band Alex read-back. TX already came from SliceModel
    // above, so the UI must not write controller state back into its authority.
    if (m_slice->rxAntenna() != rxLabel) {
        m_slice->setRxAntenna(rxLabel);
    }
    pushStateToCopies();
}

void RxApplet::showRxAntennaMenu(QPushButton* anchor)
{
    if (!anchor || isListening()) { return; }  // Task 15: another device controls it
    // B3: AntennaPopupBuilder — capability-gated popup (Phase 3P-I-a T22).
    // From Longpath src/gui/ConnectionPanel.cpp:1536-1570 [@383f058]
    ScopedChildWidget<QMenu> menuOwner(this);   // stirbt nicht mit dem Rahmen, siehe ScopedChildWidget.h
    QMenu& menu = *menuOwner.get();
    // Dark popup palette — without this, Ubuntu's default theme renders
    // items as dark-on-dark (only visible on hover). Issue #98.
    menu.setStyleSheet(QStringLiteral(
        "QMenu { background: #1a2a3a; color: #e0e8f0;"
        "        border: 1px solid #304050; }"
        "QMenu::item { padding: 4px 20px; }"
        "QMenu::item:selected { background: #2a5a8a; color: #ffffff; }"));
    const QString cur = m_slice ? m_slice->rxAntenna() : QString{};
    if (m_popupCaps && m_popupSku) {
        AntennaPopupBuilder::populate(&menu, *m_popupCaps, *m_popupSku,
            AntennaPopupBuilder::Mode::RX, cur);
    } else {
        for (const QString& ant : m_antList) {
            QAction* act = menu.addAction(ant);
            act->setCheckable(true);
            act->setChecked(ant == cur);
        }
    }
    menu.setStyleSheet(QString::fromLatin1(kPopupMenu));  // Phase 3P-I-a T22 — issue #98
    const QAction* sel = menu.exec(anchor->mapToGlobal(QPoint(0, anchor->height())));
    // Das Elternteil kann waehrend exec() gestorben sein — dann ist
    // auch das Menue weg und `this` eine Leiche. Siehe ScopedChildWidget.h.
    if (!menuOwner) { return; }
    if (sel && m_slice) {
        const QString text = sel->data().isValid() ? sel->data().toString() : sel->text();
        m_slice->setRxAntenna(text);
    }
}

void RxApplet::showTxAntennaMenu(QPushButton* anchor)
{
    if (!anchor || isListening()) { return; }  // Task 15: another device controls it
    // Follow the Setup grid's blocked-port refusal, using the facade
    // for both local controller state and the remote Core's mirror.
    auto isBlocked = [this](const QString& ant) {
        const AlexAntennaFacade* const alex = m_model ? m_model->alexAntennaFacade() : nullptr;
        return alex && ((ant == QStringLiteral("ANT2") && alex->blockTxAnt2())
                     || (ant == QStringLiteral("ANT3") && alex->blockTxAnt3()));
    };
    // B3: AntennaPopupBuilder TX mode — only main ANT1-3 (Phase 3P-I-a T22).
    // From Longpath src/gui/ConnectionPanel.cpp:1536-1570 [@383f058]
    ScopedChildWidget<QMenu> menuOwner(this);   // stirbt nicht mit dem Rahmen, siehe ScopedChildWidget.h
    QMenu& menu = *menuOwner.get();
    // Dark popup palette — see RX button above. Issue #98.
    menu.setStyleSheet(QStringLiteral(
        "QMenu { background: #1a2a3a; color: #e0e8f0;"
        "        border: 1px solid #304050; }"
        "QMenu::item { padding: 4px 20px; }"
        "QMenu::item:selected { background: #2a5a8a; color: #ffffff; }"));
    const QString cur = m_slice ? m_slice->txAntenna() : QString{};
    if (m_popupCaps && m_popupSku) {
        AntennaPopupBuilder::populate(&menu, *m_popupCaps, *m_popupSku,
            AntennaPopupBuilder::Mode::TX, cur);
    } else {
        for (const QString& ant : m_antList) {
            QAction* act = menu.addAction(ant);
            act->setCheckable(true);
            act->setChecked(ant == cur);
        }
    }
    for (QAction* action : menu.actions()) {
        const QString ant = action->data().isValid() ? action->data().toString() : action->text();
        if (isBlocked(ant)) { action->setEnabled(false); }
    }
    menu.setStyleSheet(QString::fromLatin1(kPopupMenu));  // Phase 3P-I-a T22 — issue #98
    const QAction* sel = menu.exec(anchor->mapToGlobal(QPoint(0, anchor->height())));
    // Das Elternteil kann waehrend exec() gestorben sein — dann ist
    // auch das Menue weg und `this` eine Leiche. Siehe ScopedChildWidget.h.
    if (!menuOwner) { return; }
    if (sel && m_slice) {
        const QString text = sel->data().isValid() ? sel->data().toString() : sel->text();
        // Block flags can change while the popup's event loop runs.
        if (!isBlocked(text)) { m_slice->setTxAntenna(text); }
    }
}

void RxApplet::onRx1PreampToggled(bool on)
{
    if (m_updatingFromModel || !m_model) { return; }
    if (isListening()) { return; }  // TX rulings (item 3)
    // R-R3-46: a remote window has no connection of its own;
    // the toggle writes the Core's `stepAtt` object instead.
    if (!m_model->ownsLocalDsp()) {
        if (StepAttenuatorFacade* stepAtt = m_model->stepAttFacade()) {
            stepAtt->setRx1Preamp(on);
        }
        return;
    }
    auto* conn = qobject_cast<P2RadioConnection*>(m_model->connection());
    if (!conn) { return; }
    // P2RadioConnection lives on m_connThread.  Dispatch onto its
    // event loop so the m_rx[1].preamp mutation and the resulting
    // sendCmdHighPriority() run on the connection thread, not the
    // GUI thread.  (Codex PR #94 review.)
    QMetaObject::invokeMethod(conn, [conn, on] { conn->setRx1Preamp(on); },
                              Qt::QueuedConnection);
}

void RxApplet::wireAntennasSection(RxAntennasSection* section)
{
    connect(section->rxButton(), &QPushButton::clicked, this, [this, section] {
        showRxAntennaMenu(section->rxButton());
    });
    connect(section->txButton(), &QPushButton::clicked, this, [this, section] {
        showTxAntennaMenu(section->txButton());
    });
}

void RxApplet::wireModeSection(RxModeSection* section)
{
    connect(section->combo(), QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this, section](int) {
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->setDspMode(SliceModel::modeFromName(section->combo()->currentText()));
    });
}

void RxApplet::wireStepSection(RxStepSection* section)
{
    connect(section->down(), &QPushButton::clicked, this, [this] {
        if (!m_slice || isListening()) { return; }
        m_slice->changeTuneStepDown();
    });
    connect(section->up(), &QPushButton::clicked, this, [this] {
        if (!m_slice || isListening()) { return; }
        m_slice->changeTuneStepUp();
    });
}

void RxApplet::wireFilterSection(RxFilterSection* section)
{
    connect(section->passband(), &FilterPassbandWidget::filterChanged,
            this, [this](int lo, int hi) {
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->setFilter(lo, hi);
    });
    // A copy's centre drag moves the passband as the applet's own does:
    // shiftFilter, filterShift true (console.cs:35202, 35420 [v2.10.3.15]).
    connect(section->passband(), &FilterPassbandWidget::passbandShifted,
            this, [this](int lo, int hi) {
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->shiftFilter(lo, hi);
    });
}

void RxApplet::wirePanSection(RxPanSection* section)
{
    connect(section->slider(), &QSlider::valueChanged, this, [this](int val) {
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->setAudioPan((val - 50) / 50.0);
    });
}

void RxApplet::wireSquelchSection(RxSquelchSection* section)
{
    connect(section->button(), &QPushButton::toggled, this, [this](bool on) {
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->setSsqlEnabled(on);
    });
    connect(section->slider(), &QSlider::valueChanged, this, [this](int val) {
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->setSsqlThresh(static_cast<double>(val));
    });
}

// A copy's attenuator row hands each edit to the applet's own control, so
// the applet's handlers (local controller or the Core's `stepAtt` object)
// apply it and the applet and every copy keep one state.
void RxApplet::wireAttenuatorSection(RxAttenuatorSection* section)
{
    connect(section->stepSpin(), QOverload<int>::of(&QSpinBox::valueChanged),
            this, [this](int val) {
        if (m_updatingFromModel || isListening() || !m_stepAttSpin) { return; }
        m_stepAttSpin->setValue(val);
    });
    connect(section->preampCombo(), QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int idx) {
        if (idx < 0 || m_updatingFromModel || isListening() || !m_preampCombo) { return; }
        m_preampCombo->setCurrentIndex(idx);
    });
    connect(section->rx1Preamp(), &QCheckBox::toggled, this, [this](bool on) {
        if (m_updatingFromModel || isListening() || !m_rx1PreampToggle) { return; }
        m_rx1PreampToggle->setChecked(on);
    });
}

void RxApplet::wireAgcSection(RxAgcSection* section)
{
    connect(section->combo(), QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this, section](int idx) {
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->setAgcMode(static_cast<AGCMode>(section->combo()->itemData(idx).toInt()));
    });
    connect(section->slider(), &QSlider::valueChanged, this, [this, section](int value) {
        if (section->valueLabel()) { section->valueLabel()->setText(QString::number(value)); }
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->setAgcThreshold(value);
    });
    connect(section->autoButton(), &QPushButton::toggled, this, [this](bool on) {
        if (m_updatingFromModel || isListening()) { return; }
        if (m_slice) { m_slice->setAutoAgcEnabled(on); }
        emit autoAgcToggled(on);
    });
    // Right-click the threshold or AUTO. A non-left press does not toggle
    // the checkable AUTO button (QAbstractButton ignores it).
    const auto openAgcSetup = [this](const QPoint&) { emit openSetupRequested(); };
    section->slider()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(section->slider(), &QWidget::customContextMenuRequested, this, openAgcSetup);
    section->autoButton()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(section->autoButton(), &QWidget::customContextMenuRequested, this, openAgcSetup);
}

void RxApplet::wireRitSection(RxRitSection* section)
{
    connect(section->onButton(), &QPushButton::toggled, this, [this](bool on) {
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->setRitEnabled(on);
    });
    connect(section->minus(), &QPushButton::clicked, this, [this] {
        if (!m_slice || isListening()) { return; }
        const int step = m_slice->stepHz();
        m_slice->setRitHz(std::clamp(m_slice->ritHz() - step, -10000, 10000));
    });
    connect(section->plus(), &QPushButton::clicked, this, [this] {
        if (!m_slice || isListening()) { return; }
        const int step = m_slice->stepHz();
        m_slice->setRitHz(std::clamp(m_slice->ritHz() + step, -10000, 10000));
    });
    connect(section->zeroButton(), &QPushButton::clicked, this, [this] {
        if (!m_slice || isListening()) { return; }
        m_slice->setRitHz(0);
    });
}

void RxApplet::wireXitSection(RxXitSection* section)
{
    connect(section->onButton(), &QPushButton::toggled, this, [this](bool on) {
        if (m_updatingFromModel || !m_slice || isListening()) { return; }
        m_slice->setXitEnabled(on);
    });
    connect(section->minus(), &QPushButton::clicked, this, [this] {
        if (!m_slice || isListening()) { return; }
        const int step = m_slice->stepHz();
        m_slice->setXitHz(std::clamp(m_slice->xitHz() - step, -10000, 10000));
    });
    connect(section->plus(), &QPushButton::clicked, this, [this] {
        if (!m_slice || isListening()) { return; }
        const int step = m_slice->stepHz();
        m_slice->setXitHz(std::clamp(m_slice->xitHz() + step, -10000, 10000));
    });
    connect(section->zeroButton(), &QPushButton::clicked, this, [this] {
        if (!m_slice || isListening()) { return; }
        m_slice->setXitHz(0);
    });
}

namespace {

// A preview of a job (ContentRenderMode::Preview) shows it but can change
// nothing: disabled, so neither a click nor a key reaches it, and no child
// takes focus. The same rule as the TX applet's previews.
void makeCopyInert(QWidget* copy)
{
    copy->setEnabled(false);
    copy->setFocusPolicy(Qt::NoFocus);
    for (QWidget* child : copy->findChildren<QWidget*>()) {
        child->setFocusPolicy(Qt::NoFocus);
    }
}

} // namespace

template <typename Section>
void RxApplet::trackCopy(QList<QPointer<Section>>& copies, Section* section)
{
    copies.append(section);
    // The copy belongs to the container, which may destroy it when the
    // operator closes the container or removes the item. The QPointer
    // drops it on its own; this keeps the list from growing as copies
    // come and go.
    const QPointer<Section> guard(section);
    connect(section, &QObject::destroyed, this, [&copies, guard] {
        copies.removeAll(guard);
    });
}

template <typename Section>
void RxApplet::showStateOn(Section* section)
{
    if (!section || m_pushingCopies) { return; }
    m_pushingCopies = true;
    const bool savedGuard = m_updatingFromModel;
    m_updatingFromModel = true;
    syncCopy(section);
    m_updatingFromModel = savedGuard;
    m_pushingCopies = false;
}

// Each factory: a live copy joins the applet's copies and is wired; a
// preview shows the applet's state once and is inert (it is not one of
// the copies, follows no slice and changes nothing).
template <typename Section>
Section* RxApplet::finishCopy(Section* section, QList<QPointer<Section>>& copies, bool preview)
{
    showStateOn(section);
    if (preview) {
        makeCopyInert(section);
        return section;
    }
    trackCopy(copies, section);
    wireCopy(section);
    applySliceAccess();
    return section;
}

QWidget* RxApplet::createAntennasSection(QWidget* parent, bool preview)
{
    return finishCopy(new RxAntennasSection(parent), m_antennaCopies, preview);
}

QWidget* RxApplet::createModeSection(QWidget* parent, bool preview)
{
    return finishCopy(new RxModeSection(parent), m_modeCopies, preview);
}

QWidget* RxApplet::createStepSection(QWidget* parent, bool preview)
{
    return finishCopy(new RxStepSection(parent), m_stepCopies, preview);
}

QWidget* RxApplet::createFilterSection(QWidget* parent, const QJsonObject& config, bool preview)
{
    auto* section = new RxFilterSection(parent);
    section->applyConfig(config);
    // The copy's buttons are the applet's current presets; the applet's
    // own row is not rebuilt for it.
    fillWorkspaceFilterButtons(section, m_filterPresetsMode, !preview);
    return finishCopy(section, m_filterCopies, preview);
}

QWidget* RxApplet::createPanSection(QWidget* parent, bool preview)
{
    return finishCopy(new RxPanSection(parent), m_panCopies, preview);
}

QWidget* RxApplet::createSquelchSection(QWidget* parent, bool preview)
{
    return finishCopy(new RxSquelchSection(parent), m_squelchCopies, preview);
}

QWidget* RxApplet::createAttenuatorSection(QWidget* parent, bool preview)
{
    return finishCopy(new RxAttenuatorSection(parent), m_attCopies, preview);
}

QWidget* RxApplet::createAgcSection(QWidget* parent, bool preview)
{
    return finishCopy(new RxAgcSection(parent), m_agcCopies, preview);
}

QWidget* RxApplet::createRitSection(QWidget* parent, bool preview)
{
    return finishCopy(new RxRitSection(parent), m_ritCopies, preview);
}

QWidget* RxApplet::createXitSection(QWidget* parent, bool preview)
{
    return finishCopy(new RxXitSection(parent), m_xitCopies, preview);
}

// The preset click (with the RADE v2 gate and Shift-click TX match) and
// the edit/reset menu, for the applet's own filter row and its copies.
void RxApplet::wireFilterPresetButton(QPushButton* btn, int slot, int low, int high, DSPMode mode)
{
    connect(btn, &QPushButton::clicked, this, [this, low, high, mode] {
        if (isRade2DspMode(mode) && (!m_model || !m_model->radeV2Enabled())) { return; }
        // Task 15: another device controls this slice; neither the RX
        // preset nor the Shift-click TX match applies.
        if (isListening()) { return; }
        applyFilterPreset(low, high);
        // Shift+click — also snap the TX passband to match the RX preset
        // (Thetis-style alignment shortcut).  Convert IQ-space preset
        // values to TX audio Hz: LSB family flips magnitude order, USB
        // family is identity, symmetric uses (0, |high|).
        if (QGuiApplication::keyboardModifiers() & Qt::ShiftModifier) {
            // R-R3-49 (parity Task 1): the TX passband match is a
            // transmit setting; when it cannot be made, say why.
            if (!m_model) { return; }
            if (!m_transmitSettingsPermitted) {
                emit transmitSettingRefused(m_transmitSettingsReason);
                return;
            }
            const bool isSymmetric =
                mode == DSPMode::AM || mode == DSPMode::SAM
             || mode == DSPMode::DSB || mode == DSPMode::FM
             || mode == DSPMode::DRM;
            int audioLow, audioHigh;
            if (isSymmetric) {
                audioLow  = 0;
                audioHigh = qAbs(high);
            } else {
                const int aLow  = qAbs(low);
                const int aHigh = qAbs(high);
                audioLow  = qMin(aLow, aHigh);
                audioHigh = qMax(aLow, aHigh);
            }
            m_model->transmitModel().setFilterLow(audioLow);
            m_model->transmitModel().setFilterHigh(audioHigh);
        }
    });

    // Stage C2: right-click context menu → edit / reset this preset.
    btn->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(btn, &QPushButton::customContextMenuRequested, this,
            [this, slot, mode](const QPoint& pos) {
        if (!m_model || !m_model->filterPresetStore()) { return; }
        FilterPresetStore* store = m_model->filterPresetStore();
        // From Longpath src/gui/ConnectionPanel.cpp:1536-1570 [@383f058]
        ScopedChildWidget<QMenu> menuOwner(this);   // stirbt nicht mit dem Rahmen, siehe ScopedChildWidget.h
        QMenu& menu = *menuOwner.get();
        menu.setStyleSheet(QString::fromLatin1(kPopupMenu));  // Stage C2 — issue #98 parity
        QAction* editAct = menu.addAction(QStringLiteral("Edit this preset…"));
        QAction* resetAct = menu.addAction(QStringLiteral("Reset this preset"));
        QAction* chosen = menu.exec(qobject_cast<QWidget*>(sender())->mapToGlobal(pos));
        // Das Elternteil kann waehrend exec() gestorben sein — dann ist
        // auch das Menue weg und `this` eine Leiche. Siehe ScopedChildWidget.h.
        if (!menuOwner) { return; }
        if (chosen == editAct) {
            auto* dlg = new FilterPresetEditDialog(store, mode, slot, this);
            dlg->setAttribute(Qt::WA_DeleteOnClose);
            dlg->exec();
        } else if (chosen == resetAct) {
            store->resetPreset(mode, slot);
        }
    });
}

void RxApplet::fillWorkspaceFilterButtons(RxFilterSection* section, DSPMode mode, bool wire)
{
    if (!section || !section->grid()) { return; }
    QGridLayout* grid = section->grid();
    QVector<QPushButton*>& buttons = section->buttons();
    for (QPushButton* btn : buttons) {
        grid->removeWidget(btn);
        btn->deleteLater();
    }
    buttons.clear();

    const int columns = qMax(1, section->columns());
    const int count = qMin(m_filterPresets.size(), 10);
    FilterPresetStore* store = m_model ? m_model->filterPresetStore() : nullptr;
    const QList<FilterPreset> named = store ? store->presetsForMode(mode) : QList<FilterPreset>{};
    for (int i = 0; i < count; ++i) {
        const auto [low, high] = m_filterPresets.at(i);
        auto* btn = new QPushButton(filterPresetLabel(low, high), section);
        btn->setCheckable(true);
        btn->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
        btn->setMinimumHeight(28);
        btn->setStyleSheet(section->presetButtonStyle());
        btn->setToolTip(filterPresetToolTip(i < named.size() ? named.at(i).name : QString(),
                                            i, low, high));
        buttons.append(btn);
        grid->addWidget(btn, i / columns, i % columns);
        if (wire) {
            wireFilterPresetButton(btn, i, low, high, mode);
            holdForListening(btn);
        }
    }
    grid->invalidate();
    if (QWidget* host = grid->parentWidget()) { host->updateGeometry(); }
}

void RxApplet::wireCopy(RxAntennasSection* section) { wireAntennasSection(section); }
void RxApplet::wireCopy(RxModeSection* section) { wireModeSection(section); }
void RxApplet::wireCopy(RxStepSection* section) { wireStepSection(section); }
void RxApplet::wireCopy(RxFilterSection* section) { wireFilterSection(section); }
void RxApplet::wireCopy(RxPanSection* section) { wirePanSection(section); }
void RxApplet::wireCopy(RxSquelchSection* section) { wireSquelchSection(section); }
void RxApplet::wireCopy(RxAttenuatorSection* section) { wireAttenuatorSection(section); }
void RxApplet::wireCopy(RxAgcSection* section) { wireAgcSection(section); }
void RxApplet::wireCopy(RxRitSection* section) { wireRitSection(section); }
void RxApplet::wireCopy(RxXitSection* section) { wireXitSection(section); }

namespace {

void syncCombo(const QComboBox* from, QComboBox* to)
{
    if (!from || !to) { return; }
    QSignalBlocker block(to);
    bool same = to->count() == from->count();
    for (int i = 0; same && i < from->count(); ++i) {
        if (to->itemText(i) != from->itemText(i) || to->itemData(i) != from->itemData(i)) {
            same = false;
        }
    }
    if (!same) {
        to->clear();
        for (int i = 0; i < from->count(); ++i) {
            to->addItem(from->itemText(i), from->itemData(i));
            to->setItemData(i, from->itemData(i, Qt::ToolTipRole), Qt::ToolTipRole);
        }
    }
    to->setCurrentIndex(from->currentIndex());
    to->setPlaceholderText(from->placeholderText());
}

} // namespace

void RxApplet::syncCopy(RxAntennasSection* section)
{
    if (!m_rxAntBtn || !m_txAntBtn) { return; }
    section->rxButton()->setText(m_rxAntBtn->text());
    section->txButton()->setText(m_txAntBtn->text());
    // Through the parts: a copy that hides a button keeps it hidden.
    // A different applet tab may hide the source. Independent copies
    // follow capability visibility inside RX, regardless of its ancestors.
    section->parts().setDynamicVisible(section->rxButton(), m_rxAntBtn->isVisibleTo(this));
    section->parts().setDynamicVisible(section->txButton(), m_txAntBtn->isVisibleTo(this));
}

void RxApplet::syncCopy(RxModeSection* section)
{
    syncCombo(m_modeCombo, section->combo());
}

void RxApplet::syncCopy(RxStepSection* section)
{
    if (m_stepLabel) { section->label()->setText(m_stepLabel->text()); }
}

void RxApplet::syncCopy(RxFilterSection* section)
{
    if (m_filterWidthLbl) { section->widthLabel()->setText(m_filterWidthLbl->text()); }
    if (m_slice && section->passband()) {
        QSignalBlocker block(section->passband());
        section->passband()->setFilter(m_slice->filterLow(), m_slice->filterHigh());
        section->passband()->setMode(SliceModel::modeName(m_slice->dspMode()));
    }
    const int n = qMin(m_filterBtns.size(), section->buttons().size());
    for (int i = 0; i < n; ++i) {
        QSignalBlocker block(section->buttons().at(i));
        section->buttons().at(i)->setChecked(m_filterBtns.at(i)->isChecked());
    }
}

void RxApplet::syncCopy(RxPanSection* section)
{
    if (!m_panSlider) { return; }
    QSignalBlocker block(section->slider());
    section->slider()->setValue(m_panSlider->value());
}

void RxApplet::syncCopy(RxSquelchSection* section)
{
    if (m_sqlBtn) {
        QSignalBlocker block(section->button());
        section->button()->setChecked(m_sqlBtn->isChecked());
    }
    if (m_sqlSlider) {
        QSignalBlocker block(section->slider());
        section->slider()->setValue(m_sqlSlider->value());
    }
}

void RxApplet::syncCopy(RxAttenuatorSection* section)
{
    if (m_attLabel) { section->label()->setText(m_attLabel->text()); }
    if (m_attStack) { section->stack()->setCurrentIndex(m_attStack->currentIndex()); }
    syncCombo(m_preampCombo, section->preampCombo());
    if (m_stepAttSpin && section->stepSpin()) {
        QSignalBlocker block(section->stepSpin());
        section->stepSpin()->setRange(m_stepAttSpin->minimum(), m_stepAttSpin->maximum());
        section->stepSpin()->setValue(m_stepAttSpin->value());
    }
    if (section->rx1Preamp()) {
        const bool show = m_rx1PreampToggle && m_rx1PreampToggle->isVisibleTo(this);
        section->parts().setDynamicVisible(section->rx1Preamp(), show);
        if (m_rx1PreampToggle) {
            QSignalBlocker block(section->rx1Preamp());
            section->rx1Preamp()->setChecked(m_rx1PreampToggle->isChecked());
        }
    }
}

void RxApplet::syncCopy(RxAgcSection* section)
{
    syncCombo(m_agcCombo, section->combo());
    if (m_agcTSlider && section->slider()) {
        QSignalBlocker block(section->slider());
        section->slider()->setValue(m_agcTSlider->value());
    }
    if (m_agcTLabel && section->valueLabel()) {
        section->valueLabel()->setText(m_agcTLabel->text());
    }
    if (section->autoButton()) {
        QSignalBlocker block(section->autoButton());
        section->autoButton()->setChecked(m_autoAgcActive);
    }
    if (m_agcInfoLabel && section->infoLabel()) {
        section->infoLabel()->setText(m_agcInfoLabel->text());
        section->parts().setDynamicVisible(section->infoLabel(), m_agcInfoLabel->isVisibleTo(this));
    }
}

void RxApplet::syncCopy(RxRitSection* section)
{
    if (m_ritOnBtn) {
        QSignalBlocker block(section->onButton());
        section->onButton()->setChecked(m_ritOnBtn->isChecked());
    }
    if (m_ritLabel) { section->label()->setText(m_ritLabel->text()); }
}

void RxApplet::syncCopy(RxXitSection* section)
{
    if (m_xitOnBtn) {
        QSignalBlocker block(section->onButton());
        section->onButton()->setChecked(m_xitOnBtn->isChecked());
    }
    if (m_xitLabel) { section->label()->setText(m_xitLabel->text()); }
}

void RxApplet::pushStateToCopies()
{
    if (m_pushingCopies) { return; }
    m_pushingCopies = true;
    const bool savedGuard = m_updatingFromModel;
    m_updatingFromModel = true;

    const auto each = [this](const auto& copies) {
        for (const auto& section : copies) {
            if (section) { syncCopy(section.data()); }
        }
    };
    each(m_antennaCopies);
    each(m_modeCopies);
    each(m_stepCopies);
    each(m_filterCopies);
    each(m_panCopies);
    each(m_squelchCopies);
    each(m_attCopies);
    each(m_agcCopies);
    each(m_ritCopies);
    each(m_xitCopies);

    m_updatingFromModel = savedGuard;
    m_pushingCopies = false;
}

#ifdef NEREUS_BUILD_TESTS
QString RxApplet::sliceTabToolTipForTest(int sliceId) const
{
    for (QToolButton* btn : m_sliceBtns) {
        if (btn && m_sliceGroup && m_sliceGroup->id(btn) == sliceId) {
            return btn->toolTip();
        }
    }
    return QString();
}

int RxApplet::stepAttMaxForTest() const
{
    return m_stepAttSpin ? m_stepAttSpin->maximum() : -1;
}

int RxApplet::visibleOvlBadgeCountForTest() const
{
    int count = 0;
    for (int i = 0; i < 3; ++i) {
        if (m_ovlBadges[i]) { ++count; }
    }
    return count;
}

int RxApplet::preampComboItemCountForTest() const
{
    return m_preampCombo ? m_preampCombo->count() : -1;
}

QStringList RxApplet::preampComboLabelsForTest() const
{
    QStringList labels;
    for (int i = 0; m_preampCombo && i < m_preampCombo->count(); ++i) {
        labels.append(m_preampCombo->itemText(i));
    }
    return labels;
}

int RxApplet::stepAttMinForTest() const
{
    return m_stepAttSpin ? m_stepAttSpin->minimum() : -1;
}

// Phase 3P-F Task 4: parse ANT<n> label from the button text and return n.
// Returns -1 if the button is null or the label does not match "ANT[123]".
int RxApplet::activeRxAntennaForTest() const
{
    if (!m_rxAntBtn) { return -1; }
    const QString text = m_rxAntBtn->text();
    if (text == QStringLiteral("ANT1")) { return 1; }
    if (text == QStringLiteral("ANT2")) { return 2; }
    if (text == QStringLiteral("ANT3")) { return 3; }
    return -1;
}

int RxApplet::activeTxAntennaForTest() const
{
    if (!m_txAntBtn) { return -1; }
    const QString text = m_txAntBtn->text();
    if (text == QStringLiteral("ANT1")) { return 1; }
    if (text == QStringLiteral("ANT2")) { return 2; }
    if (text == QStringLiteral("ANT3")) { return 3; }
    return -1;
}

QString RxApplet::attLabelTextForTest() const
{
    return m_attLabel ? m_attLabel->text() : QString();
}
#endif

// ---------------------------------------------------------------------------
// RX EQ badges
//
// BOOST is the largest boost in the current curve (preamp plus the highest
// band), the headroom guide: a big boost is what makes an RX EQ clip or ring.
// LVL is the peak of this slice's receive audio after the WDSP RX EQ stage,
// read from the engine's block tap at 10 Hz with a slow peak-hold. Both are
// hidden while the equalizer is off (or held off by TX/N).
// ---------------------------------------------------------------------------
namespace {

enum class RxGuardOutline { None, Holding, Correcting };

void paintRxEqBadge(QLabel* badge, const QString& prefix, const QString& value,
                    int level,
                    RxGuardOutline guardOutline = RxGuardOutline::None)
{
    if (badge == nullptr) {
        return;
    }
    const QString text = value.isEmpty() ? prefix
                                         : prefix + QLatin1Char(' ') + value;
    if (badge->text() != text) {
        badge->setText(text);
    }
    const int outlineCode = static_cast<int>(guardOutline);
    if (badge->property("stageLevel").toInt() == level
        && badge->property("stageText").toString() == text
        && badge->property("stageGuardOutline").toInt() == outlineCode) {
        return;
    }
    badge->setProperty("stageLevel", level);
    badge->setProperty("stageText", text);
    badge->setProperty("stageGuardOutline", outlineCode);
    QString background;
    QString foreground;
    switch (level) {
    case 1:  background = QStringLiteral("#8a6d00"); foreground = QStringLiteral("#ffffff"); break;
    case 2:  background = QStringLiteral("#1f7a34"); foreground = QStringLiteral("#ffffff"); break;
    case 3:  background = QStringLiteral("#b3261e"); foreground = QStringLiteral("#ffffff"); break;
    default: background = QStringLiteral("#333333"); foreground = QStringLiteral("#9a9a9a"); break;
    }
    QString border = QStringLiteral(" border: none;");
    if (guardOutline == RxGuardOutline::Correcting) {
        border = QStringLiteral(" border: 1px solid #ff7777;");
    } else if (guardOutline == RxGuardOutline::Holding) {
        border = QStringLiteral(" border: 1px solid #66cc77;");
    }
    badge->setStyleSheet(QStringLiteral(
        "QLabel { background: %1; color: %2; border-radius: 3px;"
        " font-size: 7.5pt; font-weight: 600; padding: 0 2px;%3 }")
        .arg(background, foreground, border));
}

} // namespace

double RxApplet::rxEqMaxBoostDb() const
{
    if (!m_model) {
        return 0.0;
    }
    const RxEqModel& eq = m_model->rxEqModel();
    const double preamp = eq.rxEqPreamp();
    if (eq.rxEqUseLegacy()) {
        int maxBand = RxEqModel::kBandDbMin;
        for (int i = 0; i < RxEqModel::kBandCount; ++i) {
            maxBand = std::max(maxBand, eq.rxEqBand(i));
        }
        return preamp + maxBand;
    }
    const ParaEqCurve::TxEqPoints points =
        ParaEqCurve::txEqPointsFromParaEqData(eq.rxEqParaEqData());
    double maxBand = 0.0;
    for (double gain : points.g) {
        maxBand = std::max(maxBand, gain);
    }
    return points.preampDb + maxBand;
}

void RxApplet::refreshRxEqBadges()
{
    if (!m_model || m_rxEqBadgeRow == nullptr) {
        return;
    }
    const bool eqOn = m_model->rxEqModel().rxEqEnabled()
                      && !m_model->transmitModel().txAudioCheckEnabled();
    const bool eqGuardOn =
        AppSettings::instance().value(QStringLiteral("rx/audioGuard"),
                                      QStringLiteral("False")).toString()
        != QStringLiteral("False");
    const bool panelGuardOn =
        AppSettings::instance().value(QStringLiteral("rx/stageGuard/panel/enabled"),
                                      QStringLiteral("True")).toString()
        != QStringLiteral("False");
    // The badge row and the PNL reading stay visible even when a guard is
    // off, just like the TX stage badges. The reading is the post-panel
    // level; a guard only adds the "/trim" after it.
    m_rxEqBadgeRow->setVisible(true);
    if (m_rxEqBoostBadge) { m_rxEqBoostBadge->setVisible(eqOn); }
    if (m_rxEqLevelBadge) { m_rxEqLevelBadge->setVisible(eqOn); }
    if (m_rxPanelBadge) { m_rxPanelBadge->setVisible(true); }
    if (m_rxGuardBadge) {
        m_rxGuardBadge->setVisible(eqGuardOn || panelGuardOn);
    }

    RxChannel* channel = m_slice
        ? m_model->rxChannelForSlice(m_slice->sliceIndex()) : nullptr;

    if (!eqOn || !eqGuardOn) {
        m_rxEqGuard.reset();
        m_rxGuardTrimDb = 0.0;
        m_rxGuardHot = false;
        m_rxEqGuardHotUntilMs = 0;
        if (channel) { channel->setEqPreampTrimDb(0.0); }
    }
    if (!panelGuardOn) {
        m_rxPanelGuard.reset();
        m_rxPanelTrimDb = 0.0;
        m_rxPanelHot = false;
        m_rxPanelHotUntilMs = 0;
        if (m_slice) {
            m_model->setRxPanelGuardTrimDb(m_slice->sliceIndex(), 0.0);
        }
    }

    if (eqOn) {
        const double boost = rxEqMaxBoostDb();
        const int level = boost > 9.0 ? 3 : (boost <= 0.0 ? 1 : 2);
        paintRxEqBadge(m_rxEqBoostBadge, QStringLiteral("BOOST"),
                       QString::number(qRound(boost)), level);
    }
}

void RxApplet::pollRxEqMeters()
{
    if (!m_model || !m_slice || m_rxEqBadgeRow == nullptr) {
        return;
    }
    // Keep the row's visibility in step with the guard settings, including a
    // panel-only configuration where the RX EQ itself is off.
    refreshRxEqBadges();
    // WD5Y overlay: the guards must keep trimming while the RX applet is not
    // on screen (hidden behind another applet tab, collapsed or in a hidden
    // container): the RX audio still flows. isHidden() checks the row's own
    // explicit visibility only; isVisible() was false whenever an ancestor
    // hid the applet, which stopped the RX stage guards silently.
    if (m_rxEqBadgeRow->isHidden()) {
        return;
    }

    const double peak =
        static_cast<double>(m_model->sliceRxAudioPeak(m_slice->sliceIndex()));
    const double levelDb =
        peak > 1.0e-7 ? 20.0 * std::log10(peak) : -120.0;
    const double panelPeak =
        static_cast<double>(m_model->sliceRxPanelPeak(m_slice->sliceIndex()));
    const double panelDb =
        panelPeak > 1.0e-7 ? 20.0 * std::log10(panelPeak) : -120.0;

    // Peak hold: the loudest of the last second, falling 15 dB/s.
    m_rxEqLevelHoldDb = std::max(levelDb, m_rxEqLevelHoldDb - 1.5);
    m_rxPanelMeterDb = std::max(panelDb, m_rxPanelMeterDb - 1.5);

    const bool eqOn = m_model->rxEqModel().rxEqEnabled()
                      && !m_model->transmitModel().txAudioCheckEnabled();
    const bool eqGuardOn =
        AppSettings::instance().value(QStringLiteral("rx/audioGuard"),
                                      QStringLiteral("False")).toString()
        != QStringLiteral("False");
    const bool panelGuardOn =
        AppSettings::instance().value(QStringLiteral("rx/stageGuard/panel/enabled"),
                                      QStringLiteral("True")).toString()
        != QStringLiteral("False");

    RxChannel* channel = m_model->rxChannelForSlice(m_slice->sliceIndex());
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const GuardAttackPreset attack =
        guardAttackPreset(QStringLiteral("rx/guardAttack"));
    const GuardReleasePreset release =
        guardReleasePreset(QStringLiteral("rx/guardRelease"));

    StageGuard::Policy policy;
    policy.attackConfirmPolls = attack.confirmPolls;
    policy.attackStepMs = attack.stepMs;
    policy.releaseStepMs = release.stepMs;
    policy.releaseHoldMs = release.holdMs;
    policy.releaseHysteresisDb = 3.0;
    policy.maxTrimDb = -12.0;
    if (!release.enabled) {
        // "Hold" means Reset only: make the release hold effectively infinite.
        policy.releaseHoldMs = 24LL * 60 * 60 * 1000;
        policy.releaseStepMs = policy.releaseHoldMs;
    }

    // EQ stage: its meter is the post-EQ peak. Only its own preamp trim moves.
    if (channel && eqOn && eqGuardOn) {
        policy.ceilingDb = std::clamp(
            AppSettings::instance()
                .value(QStringLiteral("rx/stageGuard/eq/ceilingDb"), -3.0)
                .toDouble(), -24.0, 0.0);
        m_rxEqGuard.setPolicy(policy);
        // Adopt a Test/Reset or a rebuilt channel's trim before stepping, so
        // the guard does not fight an externally applied value.
        const double actualTrim = channel->eqPreampTrimDb();
        if (!qFuzzyCompare(actualTrim + 1.0, m_rxEqGuard.trimDb() + 1.0)) {
            m_rxEqGuard.adoptTrimDb(actualTrim, now);
        }
        const double before = m_rxEqGuard.trimDb();
        if (m_rxEqGuard.step(m_rxEqLevelHoldDb, now)) {
            channel->setEqPreampTrimDb(m_rxEqGuard.trimDb());
        }
        if (m_rxEqGuard.trimDb() < before - 0.01 || m_rxEqGuard.hot()) {
            m_rxEqGuardHotUntilMs = now + 1500;
        }
        m_rxGuardTrimDb = m_rxEqGuard.trimDb();
        m_rxGuardHot = m_rxEqGuard.hot() || now < m_rxEqGuardHotUntilMs;
    } else {
        m_rxEqGuard.reset();
        m_rxGuardTrimDb = 0.0;
        m_rxGuardHot = false;
        if (channel) { channel->setEqPreampTrimDb(0.0); }
    }

    // Panel/output stage: AudioEngine applies the temporary gain after the
    // post-EQ tap. Its own peak is measured after that gain, so the guard
    // sees the effect of its correction.
    if (panelGuardOn) {
        policy.ceilingDb = std::clamp(
            AppSettings::instance()
                .value(QStringLiteral("rx/stageGuard/panel/ceilingDb"), -3.0)
                .toDouble(), -24.0, 0.0);
        m_rxPanelGuard.setPolicy(policy);
        const double actualTrim =
            m_model->rxPanelGuardTrimDb(m_slice->sliceIndex());
        if (!qFuzzyCompare(actualTrim + 1.0, m_rxPanelGuard.trimDb() + 1.0)) {
            m_rxPanelGuard.adoptTrimDb(actualTrim, now);
        }
        const double before = m_rxPanelGuard.trimDb();
        if (m_rxPanelGuard.step(panelDb, now)) {
            m_model->setRxPanelGuardTrimDb(m_slice->sliceIndex(),
                                           m_rxPanelGuard.trimDb());
        }
        if (m_rxPanelGuard.trimDb() < before - 0.01 || m_rxPanelGuard.hot()) {
            m_rxPanelHotUntilMs = now + 1500;
        }
        m_rxPanelTrimDb = m_rxPanelGuard.trimDb();
        m_rxPanelHot = m_rxPanelGuard.hot() || now < m_rxPanelHotUntilMs;
    } else {
        m_rxPanelGuard.reset();
        m_rxPanelTrimDb = 0.0;
        m_rxPanelHot = false;
        m_model->setRxPanelGuardTrimDb(m_slice->sliceIndex(), 0.0);
    }

    const auto whole = [](double value) {
        return QString::number(qRound(value));
    };
    const auto withGuard = [&whole](QString value, double trim, bool hot) {
        if (value.isEmpty()) { return value; }
        if (trim < -0.5) {
            value += QLatin1Char('/') + whole(trim);
        } else if (hot) {
            value += QLatin1Char('!');
        }
        return value;
    };
    const auto outlineFor = [](double trim, bool hot) {
        if (trim < -0.5) {
            return hot ? RxGuardOutline::Correcting : RxGuardOutline::Holding;
        }
        return hot ? RxGuardOutline::Correcting : RxGuardOutline::None;
    };
    const auto setGuardTip = [this, &whole](QLabel* badge, double trim,
                                            bool hot) {
        if (badge == nullptr) { return; }
        const QString base = badge->property("baseTip").toString();
        if (base.isEmpty()) { return; }
        QString tip = base;
        if (trim < -0.5) {
            tip += tr("\n\nGuard: %1 dB (%2).")
                       .arg(whole(trim),
                            hot ? tr("correcting") : tr("holding"));
        } else if (hot) {
            tip += tr("\n\nGuard: over the ceiling, correcting.");
        } else {
            tip += tr("\n\nGuard: idle.");
        }
        if (badge->toolTip() != tip) { badge->setToolTip(tip); }
    };

    if (eqOn) {
        QString value = QStringLiteral("--");
        int level = 0;
        if (m_rxEqLevelHoldDb > -60.0) {
            value = whole(m_rxEqLevelHoldDb);
            level = m_rxEqLevelHoldDb < -30.0 ? 1
                  : m_rxEqLevelHoldDb > -3.0  ? 3
                                              : 2;
        }
        value = withGuard(value, m_rxGuardTrimDb, m_rxGuardHot);
        paintRxEqBadge(m_rxEqLevelBadge, QStringLiteral("LVL"), value, level,
                       outlineFor(m_rxGuardTrimDb, m_rxGuardHot));
        setGuardTip(m_rxEqLevelBadge, m_rxGuardTrimDb, m_rxGuardHot);
    }

    {
        // Always read the post-panel level. When the DAC-protection guard is
        // off, m_rxPanelTrimDb is 0 and the badge shows the level alone.
        QString value = QStringLiteral("--");
        int level = 0;
        if (m_rxPanelMeterDb > -60.0) {
            value = whole(m_rxPanelMeterDb);
            level = m_rxPanelMeterDb < -30.0 ? 1
                  : m_rxPanelMeterDb > -3.0  ? 3
                                             : 2;
        }
        value = withGuard(value, m_rxPanelTrimDb, m_rxPanelHot);
        paintRxEqBadge(m_rxPanelBadge, QStringLiteral("PNL"), value, level,
                       outlineFor(m_rxPanelTrimDb, m_rxPanelHot));
        setGuardTip(m_rxPanelBadge, m_rxPanelTrimDb, m_rxPanelHot);
    }

    // One summary pill, matching TX's GUARD: deepest trim, red correcting,
    // green holding, with the per-stage values in the tooltip.
    const double deepest = std::min({0.0, m_rxGuardTrimDb, m_rxPanelTrimDb});
    const bool anyHot = m_rxGuardHot || m_rxPanelHot;
    QStringList parts;
    if (m_rxGuardTrimDb < -0.5) {
        parts << tr("EQ %1").arg(whole(m_rxGuardTrimDb));
    }
    if (m_rxPanelTrimDb < -0.5) {
        parts << tr("Panel %1").arg(whole(m_rxPanelTrimDb));
    }
    QString guardValue;
    int guardLevel = 0;
    if (deepest < -0.5) {
        guardValue = whole(deepest);
        guardLevel = anyHot ? 3 : 2;
    } else if (anyHot) {
        guardValue = QStringLiteral("!");
        guardLevel = 3;
    }
    paintRxEqBadge(m_rxGuardBadge, QStringLiteral("GUARD"), guardValue,
                   guardLevel,
                   deepest < -0.5
                       ? (anyHot ? RxGuardOutline::Correcting
                                 : RxGuardOutline::Holding)
                       : (anyHot ? RxGuardOutline::Correcting
                                 : RxGuardOutline::None));
    if (m_rxGuardBadge) {
        m_rxGuardBadge->setToolTip(
            parts.isEmpty()
                ? tr("Guard summary: no RX stage is trimming.")
                : tr("Guard summary (deepest trim shown): %1")
                      .arg(parts.join(QStringLiteral(", "))));
    }

    m_rxGuardTrimDb = deepest;
    m_rxGuardHot = anyHot;
    updateRxGuardIndication();
}

void RxApplet::updateRxGuardIndication()
{
    if (!m_rxStagesBtn) { return; }
    const bool trimming = m_rxGuardTrimDb < -0.5 || m_rxGuardHot;
    const QString color = trimming
        ? (m_rxGuardHot ? QStringLiteral("#b3261e") : QStringLiteral("#1f7a34"))
        : QString();
    if (m_rxStagesBtn->property("guardColor").toString() == color) {
        return;
    }
    m_rxStagesBtn->setProperty("guardColor", color);
    m_rxStagesBtn->setStyleSheet(QStringLiteral(
        "QPushButton { color: %1; background: transparent; border: %2;"
        " border-radius: 2px; font-size: 10px; font-weight: bold;"
        " padding: 0 2px; }"
        "QPushButton:hover { color: #66aaff; }")
        .arg(color.isEmpty() ? QStringLiteral("#4488ff") : color,
             color.isEmpty() ? QStringLiteral("none")
                             : QStringLiteral("1px solid ") + color));
    m_rxStagesBtn->setToolTip(
        trimming
            ? tr("RX audio chain - guard %1 dB (%2)")
                  .arg(QString::number(qRound(m_rxGuardTrimDb)),
                       m_rxGuardHot ? tr("correcting") : tr("holding"))
            : tr("Open the RX audio chain: every stage in signal order "
                 "with a live meter."));
}

bool RxApplet::eventFilter(QObject* watched, QEvent* event)
{
    // The live NF / CAL / offset line is the natural shortcut to the Setup
    // page that holds the ± Offset. Both left and right click go there; the
    // AGC-T slider and AUTO button already use the same signal.
    if (watched == m_agcInfoLabel && event->type() == QEvent::MouseButtonRelease) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton || mouse->button() == Qt::RightButton) {
            emit openSetupRequested();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace NereusSDR
