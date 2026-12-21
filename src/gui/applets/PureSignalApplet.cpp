// =================================================================
// src/gui/applets/PureSignalApplet.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/PSForm.cs, original licence from Thetis source is included below
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-13 - Reversible compact dock layout by J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-10-13 — Compact sourced feedback/correction instruments, preserving
//                 facade actions; J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-10-04 - Include the coordinator type for Qt 6.4 typed connections;
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-04 — Live Core status and passive numeric correction readouts,
//                 by J.J. Boyd (KG4VCF), with OpenAI Codex assistance.
//   2026-10-11 — A status update restyles a light only when it changes
//                 state; J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.

//   2026-04-18 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted transformation via Anthropic
//                 Claude Code.
//                 Layout ports Thetis PSForm.cs (PureSignal feedback/correction controls). All controls NYI — wired in later phase (3M-4).
//   2026-05-06 — Phase 3M-4 Task 13: replaced NyiOverlay::markNyi calls with
//                 live wiring to the PureSignal coordinator (Task 7).  Save /
//                 Restore use QFileDialog with default folder
//                 ~/.config/NereusSDR/PureSignal/.  Right-click on every
//                 control emits openPureSignalDialogRequested.  J.J. Boyd
//                 (KG4VCF), with AI-assisted source-first protocol via
//                 Anthropic Claude Code.
//   2026-09-22 — Migrated actions, status, and correction assets to the
//                 shared PureSignalSessionFacade boundary.
//   2026-09-25 - R-R3-49 (parity Task 7): Calibrate and Auto-Cal follow the
//                 facade's canArm (a remote window arms PureSignal on a Core
//                 at transmitSettingsVersion 7 off the air), greyed with the
//                 reason while the Core's radio is on the air; 2-Tone stays
//                 on canActuate. J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
//   2026-09-30 - Fix wave GUI-I7: Calibrate, Auto-Cal and 2-Tone grey
//                 with the facade's reason whenever they cannot run.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

/*  PSForm.cs

This file is part of a program that implements a Software-Defined Radio.

This code/file can be found on GitHub : https://github.com/ramdor/Thetis

Copyright (C) 2000-2025 Original authors
Copyright (C) 2020-2025 Richard Samphire MW0LGE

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

#include "PureSignalApplet.h"

#include "core/PureSignal.h"
#include "core/AppSettings.h"
#include "core/session/PureSignalSessionFacade.h"
#include "gui/DspAssetDialog.h"
#include "gui/PureSignalInstruments.h"
#include "gui/StyleConstants.h"
#include "models/PureSignalSettings.h"
#include "models/RadioModel.h"

#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include <algorithm>

namespace NereusSDR {

namespace {

// R-R3-49 (parity Task 7): grey `control` with `reason` as its tooltip,
// remembering its own tooltip, or put it back and apply `enabled`. An empty
// reason means no gate.
void gateWithReason(QWidget* control, bool enabled, const QString& reason)
{
    if (!control) {
        return;
    }
    static constexpr auto kSavedTooltip = "PureSignalAppletSavedTooltip";
    if (!reason.isEmpty()) {
        if (!control->property(kSavedTooltip).isValid()) {
            control->setProperty(kSavedTooltip, control->toolTip());
        }
        control->setEnabled(false);
        control->setToolTip(reason);
        return;
    }
    if (control->property(kSavedTooltip).isValid()) {
        control->setToolTip(control->property(kSavedTooltip).toString());
        control->setProperty(kSavedTooltip, QVariant());
    }
    control->setEnabled(enabled);
}

} // namespace

PureSignalApplet::PureSignalApplet(RadioModel* model, QWidget* parent)
    : AppletWidget(model, parent)
{
    buildUI();
    wireRightClicks();

    if (m_model) {
        m_facade = m_model->pureSignalFacade();
        wireFacade();
        connect(m_model, &RadioModel::pureSignalCoordinatorReady, this,
                &PureSignalApplet::setPureSignal);
    }
    refreshFromFacade();
}

void PureSignalApplet::setPureSignal(PureSignal* coordinator)
{
    m_coordinator = coordinator;
    if (m_facade) {
        m_facade->setCoordinator(coordinator);
    }
    refreshFromFacade();
}

void PureSignalApplet::setCompactDock(bool compact)
{
    layout()->setContentsMargins(compact ? QMargins(4, 2, 4, 2) : QMargins(12, 12, 12, 10));
    layout()->setSpacing(compact ? 2 : 10);
    m_instruments->setCompactDock(compact);
}

void PureSignalApplet::buildUI()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 12, 12, 10);
    root->setSpacing(10);
    // Phase 3M-4 bench-fix: AppletPanelWidget::wrapWithTitleBar (AppletPanelWidget.cpp:155)
    // already prepends a host-side title bar from appletTitle().  Adding our own
    // appletTitleBar() here resulted in a double header.  Same-shape bug exists
    // in DiversityApplet / DigitalApplet / TunerApplet / CwxApplet / CatApplet /
    // DvkApplet — fix here is PureSignal-scoped; flag for follow-up sweep.
    QFont readable = PureSignalViewStyle::font(font());
    readable.setPixelSize(12);
    setFont(readable);
    m_instruments = new PureSignalInstruments(QStringLiteral("PsApplet"), true, this);
    root->addWidget(m_instruments);
    // Workspace look: the pallet shows the correction-feedback threshold and
    // readouts, and the rest is one Settings call-up. The classic dock keeps
    // the inline action buttons.
    const bool compact = WorkspacePreview::enabled();
    auto* actionsHost = new QWidget(this);
    auto* actions = new QHBoxLayout(actionsHost);
    actions->setSpacing(5);
    m_autoCalBtn = greenToggle(QStringLiteral("Auto"));
    m_calibrateBtn = styledButton(QStringLiteral("Calibrate"));
    // Single calibration is a command. A local toggle would stay checked
    // after the Core completes, refuses or cancels the request.
    m_calibrateBtn->setCheckable(false);
    m_twoToneBtn = greenToggle(QStringLiteral("2-Tone"));
    m_imd3Btn = greenToggle(QStringLiteral("IMD3"));
    m_autoCalBtn->setObjectName(QStringLiteral("PsAppletAutoCalBtn"));
    m_calibrateBtn->setObjectName(QStringLiteral("PsAppletCalibrateBtn"));
    m_twoToneBtn->setObjectName(QStringLiteral("PsAppletTwoToneBtn"));
    m_imd3Btn->setObjectName(QStringLiteral("PsAppletImd3Btn"));
    m_autoCalBtn->setCheckable(true);
    m_twoToneBtn->setCheckable(true);
    m_imd3Btn->setCheckable(true);
    m_calibrateBtn->setToolTip(tr("Run a single PureSignal calibration sweep. Right-click for the Bench."));
    m_autoCalBtn->setToolTip(tr("Toggle continuous PureSignal auto-calibration. Right-click for the Bench."));
    m_twoToneBtn->setToolTip(tr("Inject a two-tone test signal for calibration. Right-click for the Bench."));
    m_imd3Btn->setToolTip(tr("Show two-tone IMD3/IMD5 on the RF spectrum.\n"
                             "Enable DUP if the measurement view does not appear."));
    for (QPushButton* button : {m_autoCalBtn, m_calibrateBtn, m_twoToneBtn, m_imd3Btn}) {
        actions->addWidget(button);
    }
    root->addWidget(actionsHost);
    auto* filesHost = new QWidget(this);
    auto* files = new QHBoxLayout(filesHost);
    files->setSpacing(5);
    m_saveBtn = styledButton(QStringLiteral("Save"));
    m_restoreBtn = styledButton(QStringLiteral("Restore…"));
    m_saveBtn->setObjectName(QStringLiteral("PsAppletSaveBtn"));
    m_restoreBtn->setObjectName(QStringLiteral("PsAppletRestoreBtn"));
    m_saveBtn->setEnabled(false); // Actual corrections-applied state gates Save.
    m_saveBtn->setToolTip(tr("Save the current correction on the Core."));
    m_restoreBtn->setToolTip(tr("Open the Core's saved PureSignal corrections."));
    files->addWidget(m_saveBtn);
    files->addWidget(m_restoreBtn);
    auto* details = styledButton(QStringLiteral("Details →"));
    details->setObjectName(QStringLiteral("PsAppletDetailsBtn"));
    connect(details, &QPushButton::clicked, this, &PureSignalApplet::openPureSignalDialogRequested);
    files->addWidget(details);
    root->addWidget(filesHost);
    if (compact) {
        actionsHost->hide();
        filesHost->hide();
        m_settingsBtn = styledButton(tr("Settings…"));
        m_settingsBtn->setObjectName(QStringLiteral("PsAppletSettingsBtn"));
        m_settingsBtn->setToolTip(tr("Open the PureSignal settings, calibration and save/restore controls."));
        connect(m_settingsBtn, &QPushButton::clicked, this,
                &PureSignalApplet::openPureSignalDialogRequested);
        root->addWidget(m_settingsBtn);
    }
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("PsAppletStatusLabel"));
    m_status->setWordWrap(true);
    root->addWidget(m_status);
    // The applet factories use legacy small fonts. The scoped presentation
    // floor applies to all controls after their creation, with classic fallback.
    for (QPushButton* button : findChildren<QPushButton*>()) {
        button->setMinimumHeight(28);
        button->setStyleSheet(button->styleSheet() + QStringLiteral("QPushButton { font-size: 12px; padding: 4px 5px; }"));
    }
    root->setAlignment(Qt::AlignTop);
    WorkspacePreview::themeOnShow(this);
}

void PureSignalApplet::setupRightClick(QWidget* widget)
{
    if (!widget) {
        return;
    }
    widget->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(widget, &QWidget::customContextMenuRequested, this,
            [this](const QPoint&) {
        emit openPureSignalDialogRequested();
    });
}

void PureSignalApplet::wireRightClicks()
{
    // Opening the full dialog is presentation-only and never submits an action.
    setupRightClick(m_calibrateBtn);
    setupRightClick(m_autoCalBtn);
    setupRightClick(m_saveBtn);
    setupRightClick(m_restoreBtn);
    setupRightClick(m_twoToneBtn);
    setupRightClick(m_imd3Btn);
    setupRightClick(m_instruments);
    for (QWidget* widget : m_instruments->findChildren<QWidget*>()) {
        setupRightClick(widget);
    }

    connect(m_calibrateBtn, &QPushButton::clicked, this, [this]() {
        requestAction(Ps3Action::Single);
    });
    connect(m_autoCalBtn, &QPushButton::toggled, this, [this](bool on) {
        requestAction(on ? Ps3Action::StartAutomatic : Ps3Action::OffReset);
    });
    connect(m_twoToneBtn, &QPushButton::toggled, this, [this](bool on) {
        requestAction(Ps3Action::SetTwoTone,
                      {{QStringLiteral("enabled"), on}});
    });
    connect(m_imd3Btn, &QPushButton::toggled, this, [this](bool on) {
        if (!m_coordinator) {
            const QSignalBlocker block(m_imd3Btn);
            m_imd3Btn->setChecked(false);
            return;
        }
        m_coordinator->setShow2ToneMeasurements(on);
        emit imdMeasurementsRequested(on);
        AppSettings::instance().setValue(
            QStringLiteral("puresignal/showTwoToneMeasurements"),
            on ? QStringLiteral("True") : QStringLiteral("False"));
    });
    connect(m_saveBtn, &QPushButton::clicked, this, [this]() {
        if (!m_facade) {
            return;
        }
        bool accepted = false;
        const QString label = QInputDialog::getText(
            this, tr("Save PureSignal correction"),
            tr("Correction label:"), QLineEdit::Normal, {}, &accepted).trimmed();
        if (accepted && !label.isEmpty()) {
            requestAction(Ps3Action::SaveCorrection,
                          {{QStringLiteral("label"), label}});
        }
    });
    connect(m_restoreBtn, &QPushButton::clicked,
            this, &PureSignalApplet::showRestoreDialog);
}

void PureSignalApplet::wireFacade()
{
    if (!m_facade) {
        return;
    }
    connect(m_facade, &PureSignalSessionFacade::statusChanged,
            this, &PureSignalApplet::refreshFromFacade);
    connect(m_facade, &PureSignalSessionFacade::actionResult, this,
            [this](quint32, Ps3ActionPhase phase, const QString&, const QVariantMap&) {
        if (phase == Ps3ActionPhase::Completed || phase == Ps3ActionPhase::Failed) {
            refreshFromFacade();
        }
    });
    if (PureSignalSettings* settings = m_facade->settings()) {
        connect(settings, &PureSignalSettings::autoCalEnabledChanged,
                this, &PureSignalApplet::refreshFromFacade);
    }
}

void PureSignalApplet::requestAction(Ps3Action action,
                                     const QVariantMap& arguments)
{
    if (!m_facade || m_facade->requestAction(action, arguments) == 0) {
        refreshFromFacade();
    }
}

void PureSignalApplet::showRestoreDialog()
{
    if (!m_model || !m_facade) {
        return;
    }
    if (!m_restoreDialog) {
        m_restoreDialog = new DspAssetDialog(
            m_model, DspAssetKind::Ps3Correction, this);
        m_restoreDialog->setAttribute(Qt::WA_DeleteOnClose);
        connect(m_restoreDialog, &DspAssetDialog::restoreCorrectionRequested,
                this, [this](const QString& assetId) {
            requestAction(Ps3Action::RestoreCorrection,
                          {{QStringLiteral("assetId"), assetId}});
        });
    }
    m_restoreDialog->show();
    m_restoreDialog->raise();
    m_restoreDialog->activateWindow();
}

void PureSignalApplet::refreshFromFacade()
{
    const bool available = m_facade && m_facade->available();
    const bool canActuate = available && m_facade->canActuate();
    const Ps3StatusSnapshot status = m_facade
        ? m_facade->statusSnapshot() : Ps3StatusSnapshot{};
    const bool automaticIntent = m_facade && m_facade->settings()
        ? m_facade->settings()->autoCalEnabled() : false;

    {
        const QSignalBlocker blocker(m_autoCalBtn);
        m_autoCalBtn->setChecked(automaticIntent);
    }
    {
        const QSignalBlocker blocker(m_twoToneBtn);
        m_twoToneBtn->setChecked(m_facade && m_facade->twoToneOn());
    }
    if (m_imd3Btn) {
        const QSignalBlocker blocker(m_imd3Btn);
        m_imd3Btn->setEnabled(true);
        m_imd3Btn->setChecked(m_coordinator && m_coordinator->show2ToneMeasurements());
    }

    // R-R3-49 (parity Task 7): arming keys nothing and follows canArm; the
    // two-tone test keys the radio and stays on canActuate.
    const bool canArm = available && m_facade->canArm();
    const QString armingRefusal = m_facade ? m_facade->armingRefusal()
                                           : PureSignalSessionFacade::needsRadioReason();
    gateWithReason(m_calibrateBtn, canArm, armingRefusal);
    gateWithReason(m_autoCalBtn, canArm, armingRefusal);
    // Fix wave GUI-I7: the two-tone test greys with its reason too.
    gateWithReason(m_twoToneBtn, canActuate,
                   m_facade ? m_facade->twoToneRefusal()
                            : PureSignalSessionFacade::needsRadioReason());
    // Opening the station asset manager is read-only. The dialog and facade
    // gate the actual restore action on transmit permission.
    m_restoreBtn->setEnabled(available && !status.restorePending && !status.savePending);
    m_saveBtn->setEnabled(available && status.correctionsApplied
                          && !status.savePending && !status.restorePending);

    m_instruments->setStatus(status, available);
    m_status->setText(m_facade && !m_facade->lastActionError().isEmpty()
        ? m_facade->lastActionError() : QString());
    m_status->setVisible(!m_status->text().isEmpty());

}

void PureSignalApplet::syncFromModel()
{
    refreshFromFacade();
}

} // namespace NereusSDR
