// =================================================================
// src/gui/setup/hardware/Hl2IoBoardTab.cpp  (NereusSDR)
// =================================================================
//
// Ported from mi0bot-Thetis sources:
//   Project Files/Source/Console/setup.cs (~lines 20234-20238 chkHERCULES
//     N2ADR Filter toggle + surrounding HL2 I/O UI)
//   Project Files/Source/Console/console.cs:25781-25945 (UpdateIOBoard
//     state machine driving register state; subscribed via IoBoardHl2 model)
//   Project Files/Source/Console/ucBandwidthView.cs (toDisplayUnits and
//     formatOverlayLine: the bandwidth monitor's Mbit/s unit and one decimal)
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-28 - Transverters (VHF0-VHF13): the band outputs name the
//                transverter. J.J. Boyd (KG4VCF), AI-assisted via Claude
//                Code.
//   2026-04-17 — Phase 3I placeholder (GPIO combos only).
//   2026-04-20 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                (KG4VCF), with AI-assisted transformation via Anthropic
//                Claude Code. Replaces Phase 3I empty placeholder; surfaces
//                IoBoardHl2 + HermesLiteBandwidthMonitor state for HL2
//                diagnostics. NereusSDR spin: register state table + I2C
//                transaction log + state-machine viz + bandwidth mini are
//                pure NereusSDR diagnostic surfaces (mi0bot doesn't expose
//                them in the Thetis UI).
//   2026-09-23 - R-R3-46: a remote restore leaves the Core's matrix;
//                 Probe goes through RadioModel (the Core's verb remotely). J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-24 - R-R3-46: the N2ADR switch applies only its receive half
//                without the transmit permission, and its tooltip says so.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-26 - R-R3-46 / R-R3-49 (remote-window parity Task 13): no
//                 receive-only note when the window's Core applies the whole
//                 preset (transmitSettingsVersion 8). J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-26 - R-R3-32 (remote-window parity Task 14): the bandwidth
//                 monitor reads RadioModel::hl2LinkFigures(), so a remote
//                 window shows the Core's HL2 link ("From the Core").
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-26 - Parity Task 14 follow-up (R-R3-32): the bandwidth monitor
//                 shows mi0bot's unit, Mbit/s (bytes a second x 8 / 1e6,
//                 rounded up to one decimal), from ucBandwidthView.cs
//                 [@c26a8a4]; it showed bytes a second / 1e6 labelled as
//                 megabits. The bars fill at 10 Mbit/s. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-28 - 2 m as its own band (R-IOS-26, R-R3-49). J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-28 - R-IOS-18: the N2ADR switch carries its Setup description
//                 id. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
//   2026-09-30: Fix round 1: the I/O board tooltip, the state machine
//               title and the detected log line use plain punctuation,
//               not em dashes. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-10-08  J.J. Boyd (KG4VCF): Qt 6.11.0 Cocoa accessibility cache
//               repair on a live item view (QtCocoaAccessibleTableCache).
//               AI-assisted via Anthropic Claude Code.
//   2026-10-09 - D25: the status, configuration and I2C rows stack when
//               narrow (SetupFit::FitRow), and the twelve-step state-machine
//               strip, too wide for the window, scrolls sideways inside its
//               own frame (SetupFit::SidewaysFrame); the register table is
//               as wide as its columns, so its decoded values are never cut
//               short. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//               Code.
//   2026-10-09 - Workspace preview only: the status bar, the state-machine
//               steps and the Reset outline take the workspace colour for
//               their meaning (the lit step and an active board are the
//               decided ok, Reset is danger, the rest the surface and its
//               edge). J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//               Code.
//   2026-10-10 - Workspace look only: "throttled" is the decided danger
//               (status lights by meaning, D21); "not throttled" and the
//               LEDs take ok and off through the colour table. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-15  J.J. Boyd (KG4VCF): rows change after a real model reset
//               (resetItemsBeforeRowChange), so accessibility cannot read a
//               deleted cell. AI-assisted via Anthropic Claude Code.
//   2026-12-25 - Opening Setup no longer clears output pins: the matrix is
//                 touched only on a radio with the HL2 I/O board, and only the
//                 switch itself clears the preset. Found by Joe Torrey (WD5Y).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================
//
// --- From Console/setup.cs ---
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
// =================================================================
//
// --- From Console/console.cs ---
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
// =================================================================
//
// --- From Console/ucBandwidthView.cs ---
/*  frmBandwidth.cs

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
// =================================================================

#include "Hl2IoBoardTab.h"
#include "gui/QtCocoaAccessibleTableCache.h"
#include "gui/setup/SetupFit.h"
#include "gui/styles/WorkspacePreview.h"

#include "core/BoardCapabilities.h"
#include "core/HermesLiteBandwidthMonitor.h"
#include "core/HpsdrModel.h"
#include "core/OcMatrix.h"
#include "core/P1RadioConnection.h"
#include "core/RadioDiscovery.h"
#include "core/accessories/N2adrPreset.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/TransverterTable.h"

#include <QCheckBox>
#include <QDateTime>
#include <QFont>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QProgressBar>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

namespace NereusSDR {

// ── Register display table rows ───────────────────────────────────────────────
// 8 principal registers per spec §10 mockup.
// I2C addresses: general registers at 0x1D (IoBoardHl2.cs:139 [@c26a8a4]),
// hardware version at 0x41 (IoBoardHl2.cs:140 [@c26a8a4]).
const Hl2IoBoardTab::RegRow Hl2IoBoardTab::kRegRows[Hl2IoBoardTab::kRegRowCount] = {
    { IoBoardHl2::Register::HardwareVersion,   "HardwareVersion",  0x41 },
    { IoBoardHl2::Register::REG_CONTROL,       "REG_CONTROL",      0x1D },
    { IoBoardHl2::Register::REG_OP_MODE,       "REG_OP_MODE",      0x1D },
    { IoBoardHl2::Register::REG_ANTENNA,       "REG_ANTENNA",      0x1D },
    { IoBoardHl2::Register::REG_RF_INPUTS,     "REG_RF_INPUTS",    0x1D },
    { IoBoardHl2::Register::REG_INPUT_PINS,    "REG_INPUT_PINS",   0x1D },
    { IoBoardHl2::Register::REG_ANTENNA_TUNER, "REG_ANTENNA_TUNER",0x1D },
    { IoBoardHl2::Register::REG_FAULT,         "REG_FAULT",        0x1D },
};

// D25: the register table is never narrower than its columns' contents, so
// the row it sits in stacks instead of cutting the decoded values short.
// The decoded text changes with the values, so this runs on every refresh.
static void keepColumnsWhole(QTableWidget* table)
{
    const int grid = table->showGrid() ? 1 : 0;
    int width = 2 * table->frameWidth() + table->verticalScrollBar()->sizeHint().width();
    for (int c = 0; c < table->columnCount(); ++c) {
        int column = table->horizontalHeader()->sectionSizeHint(c);
        for (int r = 0; r < table->rowCount(); ++r) {
            column = std::max(column, table->sizeHintForIndex(table->model()->index(r, c)).width() + grid);
        }
        width += column;
    }
    table->setMinimumWidth(width);
}

// ── LED helper ────────────────────────────────────────────────────────────────
static QFrame* makeLed(QWidget* parent)
{
    auto* led = new QFrame(parent);
    led->setFixedSize(12, 12);
    led->setFrameShape(QFrame::NoFrame);
    led->setStyleSheet(QStringLiteral(
        "QFrame { background: #606060; border-radius: 6px; }"));
    return led;
}

static void setLedColor(QFrame* led, bool active)
{
    if (active) {
        led->setStyleSheet(QStringLiteral(
            "QFrame { background: #22cc44; border-radius: 6px; }"));
    } else {
        led->setStyleSheet(QStringLiteral(
            "QFrame { background: #606060; border-radius: 6px; }"));
    }
}

// ── Workspace colours by meaning ─────────────────────────────────────────────
// With the workspace preview off each sheet is byte for byte the original
// literal sheet; with it on the colours are the roles of their meaning.

// The status bar: an active board is the ok state, otherwise the surface.
static QString statusFrameSheet(bool detected)
{
    using WorkspacePreview::roleColourName;
    if (detected) {
        return QStringLiteral(
            "QFrame { background: %1; border: 1px solid %2; border-radius: 4px; }")
            .arg(roleColourName("#1a2f1a", "ok-bg"), roleColourName("#2a5a2a", "ok-border"));
    }
    return QStringLiteral(
        "QFrame { background: %1; border: 1px solid %2; border-radius: 4px; }")
        .arg(roleColourName("#2a2a2a", "panel"), roleColourName("#444", "border"));
}

// One step of the state machine: the step the machine is on is a live
// status (the decided ok), the others the surface and its edge.
static QString stepFrameSheet(bool lit)
{
    using WorkspacePreview::roleColourName;
    if (lit) {
        return QStringLiteral(
            "QFrame { border: 2px solid %1; border-radius: 4px; "
            "background: %2; padding: 2px; }")
            .arg(WorkspacePreview::statusColourName("#22cc44", "ok"),
                 roleColourName("#1a2f1a", "ok-bg"));
    }
    return QStringLiteral(
        "QFrame { border: 1px solid %1; border-radius: 4px; "
        "background: %2; padding: 2px; }")
        .arg(roleColourName("#444", "border"), roleColourName("#222", "panel"));
}

static QString stepNumberSheet(bool lit)
{
    if (lit) {
        return QStringLiteral(
            "QLabel { background: %1; border-radius: 8px; "
            "font-weight: bold; font-size: 10px; color: #000; min-width: 16px; "
            "max-width: 16px; min-height: 16px; max-height: 16px; }")
            .arg(WorkspacePreview::statusColourName("#22cc44", "ok"));
    }
    return QStringLiteral(
        "QLabel { background: %1; border-radius: 8px; "
        "font-weight: bold; font-size: 10px; min-width: 16px; "
        "max-width: 16px; min-height: 16px; max-height: 16px; }")
        .arg(WorkspacePreview::roleColourName("#444", "button"));
}

// ── Constructor ───────────────────────────────────────────────────────────────

Hl2IoBoardTab::Hl2IoBoardTab(RadioModel* model, QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_ioBoard(&model->ioBoardMutable())
    , m_bwMonitor(&model->bwMonitorMutable())
{
    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(8, 8, 8, 8);
    outerLayout->setSpacing(6);

    buildStatusBar(outerLayout);
    buildConfigAndRegisterRow(outerLayout);
    buildStateMachineRow(outerLayout);
    buildI2cAndBandwidthRow(outerLayout);
    outerLayout->addStretch();

    // ── Signal wiring ─────────────────────────────────────────────────────────
    connect(m_ioBoard, &IoBoardHl2::detectedChanged,
            this, &Hl2IoBoardTab::onDetectedChanged);
    connect(m_ioBoard, &IoBoardHl2::registerChanged,
            this, &Hl2IoBoardTab::onRegisterChanged);
    connect(m_ioBoard, &IoBoardHl2::stepAdvanced,
            this, &Hl2IoBoardTab::onStepAdvanced);
    connect(m_ioBoard, &IoBoardHl2::i2cQueueChanged,
            this, &Hl2IoBoardTab::onI2cQueueChanged);
    // Raw wire-byte taps — log every composed (OUT) and every parsed (IN) frame
    // so a wire-format mismatch is visible side-by-side.
    connect(m_ioBoard, &IoBoardHl2::i2cTxComposed,
            this, [this](quint8 c0, quint8 c1, quint8 c2, quint8 c3, quint8 c4) {
                appendI2cLogEntry(
                    QStringLiteral("[%1] OUT C0=%2 C1=%3 C2=%4 C3=%5 C4=%6")
                        .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss.zzz")))
                        .arg(c0, 2, 16, QLatin1Char('0'))
                        .arg(c1, 2, 16, QLatin1Char('0'))
                        .arg(c2, 2, 16, QLatin1Char('0'))
                        .arg(c3, 2, 16, QLatin1Char('0'))
                        .arg(c4, 2, 16, QLatin1Char('0'))
                        .toUpper());
            });
    connect(m_ioBoard, &IoBoardHl2::i2cReadResponseReceived,
            this, [this](quint8 retAddr, quint8 retSubAddr,
                         quint8 b0, quint8 b1, quint8 b2, quint8 b3) {
                appendI2cLogEntry(
                    QStringLiteral("[%1]  IN ret=%2 sub=%3 C1=%4 C2=%5 C3=%6 C4=%7")
                        .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss.zzz")))
                        .arg(retAddr,    2, 16, QLatin1Char('0'))
                        .arg(retSubAddr, 2, 16, QLatin1Char('0'))
                        .arg(b0, 2, 16, QLatin1Char('0'))
                        .arg(b1, 2, 16, QLatin1Char('0'))
                        .arg(b2, 2, 16, QLatin1Char('0'))
                        .arg(b3, 2, 16, QLatin1Char('0'))
                        .toUpper());
            });
    // Plan Task 14 fix wave (R-R3-49): the strip shows the byte the
    // connection composed, from the model, so a remote window shows the
    // Core's. It no longer listens to IoBoardHl2::currentOcByteChanged, which
    // only the Core's own connection emits.
    connect(m_model, &RadioModel::bandOutputsChanged,
            this, &Hl2IoBoardTab::refreshOcIndicator);
    connect(m_model, &RadioModel::connectionStateChanged,
            this, &Hl2IoBoardTab::refreshOcIndicator);
    // The band is named as the operator named the transverter.
    connect(&m_model->transverterTable(), &TransverterTable::slotChanged,
            this, &Hl2IoBoardTab::refreshOcIndicator);
    refreshOcIndicator();
    connect(m_bwMonitor, &HermesLiteBandwidthMonitor::throttledChanged,
            this, &Hl2IoBoardTab::onThrottledChanged);

    // 250 ms timer for live bandwidth rate readouts
    m_bwTimer = new QTimer(this);
    m_bwTimer->setInterval(250);
    connect(m_bwTimer, &QTimer::timeout, this, &Hl2IoBoardTab::onBwTimerTick);
    m_bwTimer->start();

    // Phase 3P-H Task 5c — 40 ms register-table poller.
    // Matches the group-box title "Register state  (polled @ 40 ms)" and
    // supplements push-based IoBoardHl2::registerChanged so a coalesced
    // write still surfaces within one frame.
    m_regPollTimer = new QTimer(this);
    m_regPollTimer->setInterval(kRegisterPollMs);
    connect(m_regPollTimer, &QTimer::timeout,
            this, &Hl2IoBoardTab::onRegisterPollTick);
    m_regPollTimer->start();

    // ── Auto-hide for non-HL2 boards ──────────────────────────────────────────
    // From mi0bot setup.cs:20234 chkHERCULES — only visible for HermesLite [@c26a8a4]
    const bool isHl2 =
        (m_model->hardwareProfile().model == HPSDRModel::HERMESLITE);
    setVisible(isHl2);

    // Populate initial state
    updateStatusBar(m_ioBoard->isDetected());
    refreshAllRegisters();
    highlightStep(m_ioBoard->currentStep());
    updateBwDisplay();
}

Hl2IoBoardTab::~Hl2IoBoardTab() = default;

// ── buildStatusBar ────────────────────────────────────────────────────────────

void Hl2IoBoardTab::buildStatusBar(QVBoxLayout* outer)
{
    m_statusFrame = new QFrame(this);
    m_statusFrame->setFrameShape(QFrame::StyledPanel);
    m_statusFrame->setStyleSheet(statusFrameSheet(false));

    // D25: the bar holds three parts (the board, the live OC byte, the
    // probe) that stack in that order when the tab is too narrow for them.
    auto* bar = new SetupFit::FitRow(m_statusFrame);
    bar->setObjectName(QStringLiteral("hl2IoStatusRow"));
    bar->setContentsMargins(8, 4, 8, 4);
    bar->setSpacing(8);
    auto* row = new QHBoxLayout;
    row->setSpacing(8);
    bar->addLayout(row);

    m_statusLed = makeLed(m_statusFrame);
    row->addWidget(m_statusLed);

    m_statusLabel = new QLabel(
        tr("mi0bot custom I/O board (0x41): Not detected"), m_statusFrame);
    m_statusLabel->setToolTip(tr(
        "Detection of mi0bot's custom HL2 daughterboard at I2C address 0x41.\n"
        "If you only have the N2ADR Filter and/or smallio companion boards,\n"
        "this will (correctly) say Not detected: those boards don't speak\n"
        "this I2C protocol.  The N2ADR is driven by OC pins (see Live OC pin\n"
        "state below + Setup → Hardware Config → Hermes Lite Control → HF for the matrix)."));
    QFont bold = m_statusLabel->font();
    bold.setBold(true);
    m_statusLabel->setFont(bold);
    row->addWidget(m_statusLabel);

    // Live OC byte indicator — band, hex, MOX, and 7 pin LEDs.
    row = new QHBoxLayout;
    row->setSpacing(8);
    row->setContentsMargins(16, 0, 0, 0);
    bar->addLayout(row, 1);
    row->addWidget(new QLabel(tr("OC bank 0:"), m_statusFrame));
    m_ocBandLabel = new QLabel(QStringLiteral("–"), m_statusFrame);
    m_ocBandLabel->setStyleSheet(QStringLiteral("color: #aaa; font-size: 10px;"));
    row->addWidget(m_ocBandLabel);
    m_ocByteLabel = new QLabel(QStringLiteral("0x00"), m_statusFrame);
    m_ocByteLabel->setStyleSheet(QStringLiteral(
        "color: #ddd; font-family: monospace; font-weight: bold;"));
    row->addWidget(m_ocByteLabel);
    m_ocMoxLabel = new QLabel(QStringLiteral("RX"), m_statusFrame);
    m_ocMoxLabel->setStyleSheet(QStringLiteral(
        "color: #6699ff; font-weight: bold;"));
    row->addWidget(m_ocMoxLabel);
    for (int i = 0; i < 7; ++i) {
        auto* led = new QFrame(m_statusFrame);
        led->setFixedSize(10, 10);
        led->setFrameShape(QFrame::StyledPanel);
        led->setStyleSheet(QStringLiteral(
            "QFrame { background: #222; border: 1px solid #555; border-radius: 5px; }"));
        led->setToolTip(tr("OC pin %1").arg(i + 1));
        m_ocPinLeds[i] = led;
        row->addWidget(led);
    }

    row->addStretch();

    row = new QHBoxLayout;
    row->setSpacing(8);
    bar->addLayout(row);

    // I2C address (static — 0x1D per mi0bot IoBoardHl2.cs:139 [@c26a8a4])
    m_i2cAddrLabel = new QLabel(
        QStringLiteral("I2C addr: 0x%1")
            .arg(IoBoardHl2::kI2cAddrGeneral, 2, 16, QLatin1Char('0')).toUpper(),
        m_statusFrame);
    m_i2cAddrLabel->setStyleSheet(QStringLiteral("color: #aaa; font-size: 10px;"));
    row->addWidget(m_i2cAddrLabel);

    m_lastProbeLabel = new QLabel(tr("Last probe: –"), m_statusFrame);
    m_lastProbeLabel->setStyleSheet(QStringLiteral("color: #aaa; font-size: 10px;"));
    row->addWidget(m_lastProbeLabel);

    outer->addWidget(m_statusFrame);
}

// ── buildConfigAndRegisterRow ─────────────────────────────────────────────────

void Hl2IoBoardTab::buildConfigAndRegisterRow(QVBoxLayout* outer)
{
    // D25: Configuration stacks above the register table when they do not
    // fit side by side.
    auto* row = new SetupFit::FitRow;
    row->setObjectName(QStringLiteral("hl2IoConfigRow"));
    row->setSpacing(8);

    // ── Left: Configuration ───────────────────────────────────────────────────
    auto* configGroup = new QGroupBox(tr("Configuration"), this);
    auto* configLayout = new QVBoxLayout(configGroup);
    configLayout->setSpacing(6);

    // N2ADR Filter enable — ports mi0bot setup.cs chkHERCULES [@c26a8a4]
    // chkHERCULES: "Enable N2ADR Filter board" toggle in setup.cs:20234-20238
    m_n2adrFilter = new QCheckBox(tr("Enable N2ADR Filter board"), configGroup);
    m_n2adrFilter->setProperty("nereusSetupId", "hardware.hl2Io.n2adrFilter");
    configLayout->addWidget(m_n2adrFilter);

    auto* noteLabel = new QLabel(
        tr("<i>Auto-switch LPFs based on TX frequency.\n"
           "Disable for manual OC pin control.</i>"),
        configGroup);
    noteLabel->setWordWrap(true);
    noteLabel->setStyleSheet(QStringLiteral("color: #aaa; font-size: 10px;"));
    configLayout->addWidget(noteLabel);

    // Decoded register quick-view (read-only form rows)
    auto* formWidget = new QWidget(configGroup);
    auto* form = new QVBoxLayout(formWidget);
    form->setSpacing(2);
    form->setContentsMargins(0, 4, 0, 0);

    auto makeRow = [&](const QString& label, QLabel*& valueLabel) {
        auto* rowW = new QWidget(formWidget);
        auto* rowL = new QHBoxLayout(rowW);
        rowL->setContentsMargins(0, 0, 0, 0);
        rowL->setSpacing(4);
        auto* lbl = new QLabel(label, rowW);
        lbl->setStyleSheet(QStringLiteral("color: #aaa; font-size: 10px;"));
        // Workspace fonts need one more pixel for the longest register name;
        // leave a small fixed allowance so the label is never clipped.
        lbl->setFixedWidth(164);
        valueLabel = new QLabel(QStringLiteral("–"), rowW);
        valueLabel->setStyleSheet(QStringLiteral("font-size: 10px; font-family: monospace;"));
        rowL->addWidget(lbl);
        rowL->addWidget(valueLabel);
        rowL->addStretch();
        form->addWidget(rowW);
    };

    makeRow(tr("Op mode (REG_OP_MODE):"),    m_opModeValue);
    makeRow(tr("Antenna (REG_ANTENNA):"),    m_antennaValue);
    makeRow(tr("RX2 input (REG_RF_INPUTS):"),m_rfInputsValue);
    makeRow(tr("Antenna tuner:"),            m_antTunerValue);
    configLayout->addWidget(formWidget);

    configLayout->addStretch();

    // Buttons
    auto* btnRow = new QHBoxLayout;
    m_probeButton = new QPushButton(tr("Probe board"), configGroup);
    m_resetButton = new QPushButton(tr("Reset I/O board"), configGroup);
    // Reset clears the board: a destructive action, the decided danger.
    m_resetButton->setStyleSheet(QStringLiteral(
        "QPushButton { color: %1; border: 1px solid %1; "
        "border-radius: 3px; padding: 2px 6px; }")
        .arg(WorkspacePreview::statusColourName("#ff6666", "danger")));
    btnRow->addWidget(m_probeButton);
    btnRow->addWidget(m_resetButton);
    configLayout->addLayout(btnRow);

    row->addWidget(configGroup, 1);

    // ── Right: Register state table ───────────────────────────────────────────
    auto* regGroup = new QGroupBox(tr("Register state  (polled @ 40 ms)"), this);
    auto* regLayout = new QVBoxLayout(regGroup);

    m_registerTable = new QTableWidget(kRegRowCount, 4, regGroup);
    m_registerTable->setHorizontalHeaderLabels(
        { tr("Register"), tr("Addr"), tr("Value (hex)"), tr("Decoded") });
    m_registerTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_registerTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_registerTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_registerTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    m_registerTable->verticalHeader()->setVisible(false);
    m_registerTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_registerTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_registerTable->setAlternatingRowColors(true);

    // Populate static columns (name + addr); value + decoded filled by refreshAllRegisters()
    for (int i = 0; i < kRegRowCount; ++i) {
        m_registerTable->setItem(i, 0,
            new QTableWidgetItem(QString::fromLatin1(kRegRows[i].name)));
        m_registerTable->setItem(i, 1,
            new QTableWidgetItem(
                QStringLiteral("0x%1").arg(kRegRows[i].displayAddr, 2, 16,
                                            QLatin1Char('0')).toUpper()));
        m_registerTable->setItem(i, 2, new QTableWidgetItem(QStringLiteral("0x00")));
        m_registerTable->setItem(i, 3, new QTableWidgetItem(QStringLiteral("–")));
    }

    regLayout->addWidget(m_registerTable);
    row->addWidget(regGroup, 2);

    outer->addLayout(row);

    // ── Connections ───────────────────────────────────────────────────────────
    // N2ADR Filter checkbox — saved to AppSettings
    // From mi0bot setup.cs:20234-20238 chkHERCULES [@c26a8a4]
    connect(m_n2adrFilter, &QCheckBox::toggled,
            this, &Hl2IoBoardTab::onN2adrToggled);

    connect(m_probeButton, &QPushButton::clicked,
            this, &Hl2IoBoardTab::onProbeClicked);
    connect(m_resetButton, &QPushButton::clicked,
            this, &Hl2IoBoardTab::onResetClicked);
}

// ── buildStateMachineRow ──────────────────────────────────────────────────────

void Hl2IoBoardTab::buildStateMachineRow(QVBoxLayout* outer)
{
    // 12-step UpdateIOBoard state machine per mi0bot console.cs:25844-25928 [@c26a8a4]
    auto* smGroup = new QGroupBox(tr("State machine  (UpdateIOBoard, 12 steps)"), this);
    // D25: the twelve steps stay in one line, so where the window is too
    // narrow for them the strip scrolls sideways inside its own frame.
    auto* smGroupLayout = new QVBoxLayout(smGroup);
    auto* smFrame = new SetupFit::SidewaysFrame(smGroup);
    smFrame->setObjectName(QStringLiteral("hl2IoStateMachineFrame"));
    auto* smCells = new QWidget(smFrame);
    auto* smLayout = new QHBoxLayout(smCells);
    smLayout->setContentsMargins(0, 0, 0, 0);
    smLayout->setSpacing(4);

    for (int i = 0; i < kSteps; ++i) {
        // Each cell: vertical layout — numbered circle + descriptor
        auto* cell = new QFrame(smCells);
        cell->setFrameShape(QFrame::StyledPanel);
        cell->setStyleSheet(stepFrameSheet(false));
        auto* cellLayout = new QVBoxLayout(cell);
        cellLayout->setSpacing(2);
        cellLayout->setContentsMargins(4, 2, 4, 2);

        // Step number circle (label styled as circle)
        auto* numLabel = new QLabel(QString::number(i), cell);
        numLabel->setAlignment(Qt::AlignCenter);
        numLabel->setStyleSheet(stepNumberSheet(false));
        cellLayout->addWidget(numLabel, 0, Qt::AlignHCenter);

        // Step descriptor
        auto* descLabel = new QLabel(m_ioBoard->stepDescriptor(i), cell);
        descLabel->setAlignment(Qt::AlignCenter);
        descLabel->setWordWrap(true);
        descLabel->setStyleSheet(QStringLiteral(
            "QLabel { font-size: 9px; color: #aaa; }"));
        cellLayout->addWidget(descLabel);

        m_stepFrames[i]     = cell;
        m_stepNumLabels[i]  = numLabel;
        m_stepDescLabels[i] = descLabel;

        smLayout->addWidget(cell, 1);
    }

    smFrame->setWidget(smCells);
    smCells->setAutoFillBackground(false);
    smGroupLayout->addWidget(smFrame);
    outer->addWidget(smGroup);
}

// ── buildI2cAndBandwidthRow ───────────────────────────────────────────────────

void Hl2IoBoardTab::buildI2cAndBandwidthRow(QVBoxLayout* outer)
{
    // D25: the I2C log stacks above the bandwidth monitor when they do not
    // fit side by side.
    auto* row = new SetupFit::FitRow;
    row->setObjectName(QStringLiteral("hl2IoI2cRow"));
    row->setSpacing(8);

    // ── Left: I2C transaction log ─────────────────────────────────────────────
    auto* i2cGroup = new QGroupBox(
        QStringLiteral("I2C transaction log  (queue depth: 0 / %1)")
            .arg(IoBoardHl2::kMaxI2cQueue),
        this);
    auto* i2cLayout = new QVBoxLayout(i2cGroup);

    m_i2cLog = new QListWidget(i2cGroup);
    QFont mono;
    mono.setFamily(QStringLiteral("Monospace"));
    mono.setStyleHint(QFont::TypeWriter);
    mono.setPointSize(9);
    m_i2cLog->setFont(mono);
    m_i2cLog->setAlternatingRowColors(true);
    m_i2cLog->setSelectionMode(QAbstractItemView::NoSelection);
    m_i2cLog->setEditTriggers(QAbstractItemView::NoEditTriggers);

    // Store pointer to group box for title updates in onI2cQueueChanged
    m_queueDepthLabel = new QLabel(i2cGroup);  // hidden, used for group title update
    m_queueDepthLabel->hide();

    i2cLayout->addWidget(m_i2cLog);
    row->addWidget(i2cGroup, 3);

    // ── Right: Bandwidth monitor mini ─────────────────────────────────────────
    auto* bwGroup = new QGroupBox(tr("Bandwidth monitor"), this);
    m_bwGroup = bwGroup;
    auto* bwLayout = new QVBoxLayout(bwGroup);
    bwLayout->setSpacing(4);

    // EP6 ingress bar
    auto* ep6Row = new QHBoxLayout;
    auto* ep6Lbl = new QLabel(tr("EP6 ingress (RX I/Q):"), bwGroup);
    ep6Lbl->setFixedWidth(180);
    ep6Lbl->setStyleSheet(QStringLiteral("font-size: 10px;"));
    m_ep6Bar = new QProgressBar(bwGroup);
    m_ep6Bar->setRange(0, 100);
    m_ep6Bar->setValue(0);
    m_ep6Bar->setTextVisible(false);
    m_ep6Bar->setFixedHeight(14);
    m_ep6RateLabel = new QLabel(QStringLiteral("0.0 Mbit/s"), bwGroup);
    m_ep6RateLabel->setStyleSheet(QStringLiteral("font-size: 10px; font-family: monospace;"));
    m_ep6RateLabel->setFixedWidth(70);
    ep6Row->addWidget(ep6Lbl);
    ep6Row->addWidget(m_ep6Bar, 1);
    ep6Row->addWidget(m_ep6RateLabel);
    bwLayout->addLayout(ep6Row);

    // EP2 egress bar
    auto* ep2Row = new QHBoxLayout;
    auto* ep2Lbl = new QLabel(tr("EP2 egress (audio + C&C):"), bwGroup);
    ep2Lbl->setFixedWidth(180);
    ep2Lbl->setStyleSheet(QStringLiteral("font-size: 10px;"));
    m_ep2Bar = new QProgressBar(bwGroup);
    m_ep2Bar->setRange(0, 100);
    m_ep2Bar->setValue(0);
    m_ep2Bar->setTextVisible(false);
    m_ep2Bar->setFixedHeight(14);
    m_ep2RateLabel = new QLabel(QStringLiteral("0.0 Mbit/s"), bwGroup);
    m_ep2RateLabel->setStyleSheet(QStringLiteral("font-size: 10px; font-family: monospace;"));
    m_ep2RateLabel->setFixedWidth(70);
    ep2Row->addWidget(ep2Lbl);
    ep2Row->addWidget(m_ep2Bar, 1);
    ep2Row->addWidget(m_ep2RateLabel);
    bwLayout->addLayout(ep2Row);

    bwLayout->addSpacing(6);

    // Throttle status
    auto* throttleRow = new QHBoxLayout;
    auto* throttleLbl = new QLabel(tr("LAN PHY throttle:"), bwGroup);
    throttleLbl->setStyleSheet(QStringLiteral("font-size: 10px;"));
    m_throttleStatusLabel = new QLabel(tr("○ not throttled"), bwGroup);
    m_throttleStatusLabel->setStyleSheet(
        QStringLiteral("font-size: 10px; color: #22cc44;"));
    throttleRow->addWidget(throttleLbl);
    throttleRow->addWidget(m_throttleStatusLabel);
    throttleRow->addStretch();
    bwLayout->addLayout(throttleRow);

    // Dropped frames (throttle event count proxy)
    auto* droppedRow = new QHBoxLayout;
    auto* droppedLbl = new QLabel(tr("Dropped frames:"), bwGroup);
    droppedLbl->setStyleSheet(QStringLiteral("font-size: 10px;"));
    m_throttleEventLabel = new QLabel(QStringLiteral("0"), bwGroup);
    m_throttleEventLabel->setStyleSheet(
        QStringLiteral("font-size: 10px; font-family: monospace;"));
    droppedRow->addWidget(droppedLbl);
    droppedRow->addWidget(m_throttleEventLabel);
    droppedRow->addStretch();
    bwLayout->addLayout(droppedRow);

    bwLayout->addStretch();
    row->addWidget(bwGroup, 2);

    outer->addLayout(row);
}

// ── updateStatusBar ───────────────────────────────────────────────────────────

void Hl2IoBoardTab::updateStatusBar(bool detected)
{
    setLedColor(m_statusLed, detected);

    if (detected) {
        m_statusLabel->setText(tr("mi0bot custom I/O board (0x41): Active"));
        m_statusFrame->setStyleSheet(statusFrameSheet(true));
        m_lastProbeLabel->setText(
            QStringLiteral("Last probe: %1")
                .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss"))));
    } else {
        m_statusLabel->setText(tr("mi0bot custom I/O board (0x41): Not detected"));
        m_statusFrame->setStyleSheet(statusFrameSheet(false));
    }
}

// ── refreshOcIndicator / updateOcIndicator ───────────────────────────────────

void Hl2IoBoardTab::refreshOcIndicator()
{
    if (!m_model->bandOutputsKnown()) {
        m_ocShownByte = -1;
        if (m_ocBandLabel) { m_ocBandLabel->setText(QStringLiteral("band=--")); }
        if (m_ocByteLabel) { m_ocByteLabel->setText(QStringLiteral("--")); }
        if (m_ocMoxLabel) {
            m_ocMoxLabel->setText(QStringLiteral("--"));
            m_ocMoxLabel->setStyleSheet(QStringLiteral("color: #888888; font-weight: bold;"));
        }
        for (QFrame* led : m_ocPinLeds) {
            if (led) {
                led->setStyleSheet(QStringLiteral(
                    "QFrame { background: #222; border: 1px solid #555; border-radius: 5px; }"));
            }
        }
        return;
    }
    updateOcIndicator(static_cast<quint8>(m_model->bandOutputsByte()),
                      m_model->bandOutputsBand(), m_model->bandOutputsKeyed());
}

QString Hl2IoBoardTab::ocByteTextForTest() const
{
    return m_ocByteLabel ? m_ocByteLabel->text() : QString();
}

QString Hl2IoBoardTab::ocBandTextForTest() const
{
    return m_ocBandLabel ? m_ocBandLabel->text() : QString();
}

QString Hl2IoBoardTab::ocKeyedTextForTest() const
{
    return m_ocMoxLabel ? m_ocMoxLabel->text() : QString();
}

void Hl2IoBoardTab::updateOcIndicator(quint8 ocByte, int bandIdx, bool mox)
{
    m_ocShownByte = int(ocByte);
    // bandIdx is a Band number (2 m is 27, R-IOS-26).
    if (m_ocBandLabel) {
        const QString name = (bandIdx >= 0 && bandIdx < int(Band::Count))
                             ? m_model->transverterTable().bandName(static_cast<Band>(bandIdx))
                             : QString::number(bandIdx);
        m_ocBandLabel->setText(QStringLiteral("band=%1").arg(name));
    }
    if (m_ocByteLabel) {
        m_ocByteLabel->setText(
            QStringLiteral("0x%1").arg(ocByte, 2, 16, QLatin1Char('0')).toUpper());
    }
    if (m_ocMoxLabel) {
        m_ocMoxLabel->setText(mox ? QStringLiteral("TX") : QStringLiteral("RX"));
        m_ocMoxLabel->setStyleSheet(
            mox ? QStringLiteral("color: #ff6655; font-weight: bold;")
                : QStringLiteral("color: #6699ff; font-weight: bold;"));
    }
    for (int i = 0; i < 7; ++i) {
        if (!m_ocPinLeds[i]) { continue; }
        const bool on = (ocByte & (1u << i)) != 0;
        m_ocPinLeds[i]->setStyleSheet(
            on ? QStringLiteral("QFrame { background: #44ff44; border: 1px solid #88ff88; border-radius: 5px; }")
               : QStringLiteral("QFrame { background: #222; border: 1px solid #555; border-radius: 5px; }"));
    }
}

// ── refreshAllRegisters ───────────────────────────────────────────────────────

void Hl2IoBoardTab::refreshAllRegisters()
{
    for (int i = 0; i < kRegRowCount; ++i) {
        const quint8 val = m_ioBoard->registerValue(kRegRows[i].reg);

        if (auto* item = m_registerTable->item(i, 2)) {
            item->setText(QStringLiteral("0x%1").arg(val, 2, 16, QLatin1Char('0')).toUpper());
        }
        if (auto* item = m_registerTable->item(i, 3)) {
            item->setText(decodeRegister(kRegRows[i].reg, val));
        }
    }
    keepColumnsWhole(m_registerTable);

    // Refresh quick-view labels
    m_opModeValue->setText(
        QStringLiteral("0x%1")
            .arg(m_ioBoard->registerValue(IoBoardHl2::Register::REG_OP_MODE),
                 2, 16, QLatin1Char('0')).toUpper());
    m_antennaValue->setText(
        QStringLiteral("0x%1")
            .arg(m_ioBoard->registerValue(IoBoardHl2::Register::REG_ANTENNA),
                 2, 16, QLatin1Char('0')).toUpper());
    m_rfInputsValue->setText(
        QStringLiteral("0x%1")
            .arg(m_ioBoard->registerValue(IoBoardHl2::Register::REG_RF_INPUTS),
                 2, 16, QLatin1Char('0')).toUpper());
    m_antTunerValue->setText(
        QStringLiteral("0x%1")
            .arg(m_ioBoard->registerValue(IoBoardHl2::Register::REG_ANTENNA_TUNER),
                 2, 16, QLatin1Char('0')).toUpper());
}

// ── highlightStep ─────────────────────────────────────────────────────────────

void Hl2IoBoardTab::highlightStep(int step)
{
    // Clear previous highlight
    if (m_currentHighlightedStep >= 0 && m_currentHighlightedStep < kSteps) {
        m_stepFrames[m_currentHighlightedStep]->setStyleSheet(stepFrameSheet(false));
        m_stepNumLabels[m_currentHighlightedStep]->setStyleSheet(stepNumberSheet(false));
    }

    m_currentHighlightedStep = step;

    if (step >= 0 && step < kSteps) {
        m_stepFrames[step]->setStyleSheet(stepFrameSheet(true));
        m_stepNumLabels[step]->setStyleSheet(stepNumberSheet(true));
    }
}

// ── appendI2cLogEntry ─────────────────────────────────────────────────────────

void Hl2IoBoardTab::appendI2cLogEntry(const QString& text)
{
    resetItemsBeforeRowChange(m_i2cLog);
    m_i2cLog->addItem(text);
    // Trim to max lines
    while (m_i2cLog->count() > kMaxLogLines) {
        delete m_i2cLog->takeItem(0);
    }
    m_i2cLog->scrollToBottom();
}

// ── updateBwDisplay ───────────────────────────────────────────────────────────

namespace {

// From mi0bot ucBandwidthView.cs:464-470 [@c26a8a4] toDisplayUnits, the
// Mbitps branch (the frmBandwidth designer's DisplayUnits):
//   return bytes_per_second * 8.0 / 1_000_000.0;
double megabitsPerSecond(double bytesPerSecond)
{
    return bytesPerSecond * 8.0 / 1000000.0;
}

// From mi0bot ucBandwidthView.cs:440-450 [@c26a8a4] formatOverlayLine:
//   double v1 = Math.Ceiling(value_display * 10.0) / 10.0;
//   ... v1.ToString("F1") + " " + unit;   with unit "Mbit/s" (line 421)
QString formatMegabitsPerSecond(double megabits)
{
    const double rounded = std::ceil(megabits * 10.0) / 10.0;
    return QStringLiteral("%1 Mbit/s").arg(rounded, 0, 'f', 1);
}

}  // namespace

void Hl2IoBoardTab::updateBwDisplay()
{
    // EP6 ingress: scale to 100% at 10 Mbit/s
    // 192k×24bit×2ch = ~9.2 Mbit/s; round to 10 Mbit/s as display ceiling.
    // NereusSDR bar, no upstream equivalent (mi0bot's view autoscales).
    static constexpr double kMaxMbps = 10.0;

    // R-R3-32 (parity Task 14): this window's monitor, or in a remote
    // window the Core's figures; one the Core has not sent shows as
    // unavailable, never 0.
    const RadioModel::Hl2LinkFigures figures = m_model->hl2LinkFigures();
    const bool fromCore = m_model->hl2LinkFiguresFromCore();
    const QString source = fromCore ? tr("From the Core") : QString();
    const auto showRate = [&](std::optional<double> bps, QProgressBar* bar, QLabel* label) {
        if (!bps) {
            bar->setValue(0);
            label->setText(tr("Unavailable"));
        } else {
            const double megabits = megabitsPerSecond(*bps);
            bar->setValue(qBound(0, static_cast<int>(megabits / kMaxMbps * 100.0), 100));
            label->setText(formatMegabitsPerSecond(megabits));
        }
        label->setToolTip(source);
    };
    showRate(figures.rxBytesPerSecond, m_ep6Bar, m_ep6RateLabel);
    showRate(figures.txBytesPerSecond, m_ep2Bar, m_ep2RateLabel);
    showThrottleState(figures.throttled);
    m_throttleStatusLabel->setToolTip(source);

    m_throttleEventLabel->setText(figures.throttleEvents
                                      ? QString::number(*figures.throttleEvents)
                                      : tr("Unavailable"));
    m_throttleEventLabel->setToolTip(fromCore ? tr("The Core does not send this count.")
                                              : QString());
    if (m_bwGroup) {
        m_bwGroup->setTitle(fromCore ? tr("Bandwidth monitor, from the Core")
                                     : tr("Bandwidth monitor"));
    }
}

void Hl2IoBoardTab::showThrottleState(std::optional<bool> throttled)
{
    if (!throttled) {
        m_throttleStatusLabel->setText(tr("Unavailable"));
        m_throttleStatusLabel->setStyleSheet(QStringLiteral("font-size: 10px;"));
    } else if (*throttled) {
        m_throttleStatusLabel->setText(tr("● throttled"));
        // Workspace look (D21, settled 2026-10-10): a throttled link is a
        // fault, the decided danger.
        m_throttleStatusLabel->setStyleSheet(
            QStringLiteral("font-size: 10px; color: %1;")
                .arg(WorkspacePreview::statusColourName("#ff4444", "danger")));
    } else {
        m_throttleStatusLabel->setText(tr("○ not throttled"));
        m_throttleStatusLabel->setStyleSheet(
            QStringLiteral("font-size: 10px; color: #22cc44;"));
    }
}

// ── decodeRegister ────────────────────────────────────────────────────────────

QString Hl2IoBoardTab::decodeRegister(IoBoardHl2::Register reg, quint8 value) const
{
    // Human-readable decoding for the principal registers.
    // NereusSDR diagnostic surface — no upstream UI equivalent.
    switch (reg) {
    case IoBoardHl2::Register::HardwareVersion:
        if (value == IoBoardHl2::kHardwareVersion1) {
            return QStringLiteral("Version 1 (0xF1)");
        }
        return value == 0 ? QStringLiteral("Not read") : QStringLiteral("Unknown");

    case IoBoardHl2::Register::REG_CONTROL:
        return QStringLiteral("ctrl=0x%1").arg(value, 2, 16, QLatin1Char('0')).toUpper();

    case IoBoardHl2::Register::REG_OP_MODE:
        return QStringLiteral("mode=%1").arg(value);

    case IoBoardHl2::Register::REG_ANTENNA:
        return QStringLiteral("ant=%1").arg(value);

    case IoBoardHl2::Register::REG_RF_INPUTS:
        return QStringLiteral("rf_in=0x%1").arg(value, 2, 16, QLatin1Char('0')).toUpper();

    case IoBoardHl2::Register::REG_INPUT_PINS:
        return QStringLiteral("pins=0b%1").arg(value, 8, 2, QLatin1Char('0'));

    case IoBoardHl2::Register::REG_ANTENNA_TUNER:
        return value ? QStringLiteral("enabled") : QStringLiteral("disabled");

    case IoBoardHl2::Register::REG_FAULT:
        return value == 0 ? QStringLiteral("no fault")
                          : QStringLiteral("FAULT 0x%1")
                                .arg(value, 2, 16, QLatin1Char('0')).toUpper();

    default:
        return QStringLiteral("–");
    }
}

// ── Slots ─────────────────────────────────────────────────────────────────────

void Hl2IoBoardTab::onDetectedChanged(bool detected)
{
    updateStatusBar(detected);
    if (detected) {
        refreshAllRegisters();
        appendI2cLogEntry(
            QStringLiteral("[%1] Board detected, hardware version 0x%2")
                .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss.zzz")))
                .arg(m_ioBoard->hardwareVersion(), 2, 16, QLatin1Char('0')).toUpper());
    }
}

void Hl2IoBoardTab::onRegisterChanged(IoBoardHl2::Register reg, quint8 value)
{
    // Update table row for the changed register
    for (int i = 0; i < kRegRowCount; ++i) {
        if (kRegRows[i].reg == reg) {
            if (auto* item = m_registerTable->item(i, 2)) {
                item->setText(
                    QStringLiteral("0x%1").arg(value, 2, 16, QLatin1Char('0')).toUpper());
            }
            if (auto* item = m_registerTable->item(i, 3)) {
                item->setText(decodeRegister(reg, value));
            }
            break;
        }
    }

    // Update quick-view labels for the four registers shown there
    switch (reg) {
    case IoBoardHl2::Register::REG_OP_MODE:
        m_opModeValue->setText(
            QStringLiteral("0x%1").arg(value, 2, 16, QLatin1Char('0')).toUpper());
        break;
    case IoBoardHl2::Register::REG_ANTENNA:
        m_antennaValue->setText(
            QStringLiteral("0x%1").arg(value, 2, 16, QLatin1Char('0')).toUpper());
        break;
    case IoBoardHl2::Register::REG_RF_INPUTS:
        m_rfInputsValue->setText(
            QStringLiteral("0x%1").arg(value, 2, 16, QLatin1Char('0')).toUpper());
        break;
    case IoBoardHl2::Register::REG_ANTENNA_TUNER:
        m_antTunerValue->setText(
            QStringLiteral("0x%1").arg(value, 2, 16, QLatin1Char('0')).toUpper());
        break;
    default:
        break;
    }
}

void Hl2IoBoardTab::onStepAdvanced(int newStep)
{
    highlightStep(newStep);
}

void Hl2IoBoardTab::onI2cQueueChanged()
{
    const int depth = m_ioBoard->i2cQueueDepth();
    const QString title =
        QStringLiteral("I2C transaction log  (queue depth: %1 / %2)")
            .arg(depth).arg(IoBoardHl2::kMaxI2cQueue);

    // Update the group box title to show current depth
    if (auto* gb = qobject_cast<QGroupBox*>(m_i2cLog->parentWidget())) {
        gb->setTitle(title);
    }

    // Log the queue change
    appendI2cLogEntry(
        QStringLiteral("[%1] I2C queue depth: %2 / %3")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss.zzz")))
            .arg(depth)
            .arg(IoBoardHl2::kMaxI2cQueue));
}

void Hl2IoBoardTab::onThrottledChanged(bool throttled)
{
    // This window's own monitor (a remote window's never changes; the
    // Core's throttle reaches it through updateBwDisplay).
    if (m_model->hl2LinkFiguresFromCore()) {
        return;
    }
    showThrottleState(throttled);
    m_throttleEventLabel->setText(
        QString::number(m_bwMonitor->throttleEventCount()));

    appendI2cLogEntry(
        QStringLiteral("[%1] LAN PHY throttle: %2")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss.zzz")))
            .arg(throttled ? QStringLiteral("ASSERTED") : QStringLiteral("cleared")));
}

void Hl2IoBoardTab::onBwTimerTick()
{
    updateBwDisplay();
}

// Phase 3P-H Task 5c — 40 ms register-table poll.
// Reads every principal register via IoBoardHl2::registerValue(reg) and
// writes the hex + decoded strings into the table cells. Cheap enough
// to run every 40 ms (8 register reads + 8 cell updates per tick).
void Hl2IoBoardTab::onRegisterPollTick()
{
    refreshAllRegisters();
}

// N2ADR Filter board toggle — sole control surface for N2ADR on HL2.
//
// Source: mi0bot setup.cs:14311-14424 chkHERCULES_CheckedChanged [@c26a8a4]
// (HERMESLITE branch lines 14324-14368).  mi0bot's chkHERCULES is BOTH the
// enable AND the preset trigger:
//   case true:  clear all chkPenOC* checkboxes, then set the per-band cells
//               that match the N2ADR filter wiring (10 ham + 13 SWL).
//   case false: clear all chkPenOC* checkboxes.
//
// NereusSDR mirrors that exactly: this checkbox is the single source of
// truth for N2ADR.  Toggling on populates the shared OcMatrix with the
// per-band pattern; toggling off wipes it.  No separate "apply preset"
// step.  The per-band write table lives in N2adrPreset so that this
// handler and RadioModel's app-launch reconcile share one source of
// truth (Phase 3L extraction — was duplicated until 2026-04-30).
//
// hermes-filter-debug Bug 2: emit settingChanged() instead of writing
// AppSettings directly.  HardwarePage's wire() lambda routes the signal
// through onTabSettingChanged() → setHardwareValue(mac, ...) so the value
// lands at hardware/<mac>/hl2IoBoard/n2adrFilter.  Mirrors Thetis's
// effective per-radio semantic (each Thetis DB file ≈ one radio,
// database.cs:64 [@c26a8a4]) within NereusSDR's multi-radio settings model.
void Hl2IoBoardTab::onN2adrToggled(bool checked)
{
    emit settingChanged(QStringLiteral("n2adrFilter"),
                        checked ? QStringLiteral("True")
                                : QStringLiteral("False"));
    applyN2adrMatrix(checked);
}

// Matrix-only side of the N2ADR toggle.  Extracted from onN2adrToggled so
// restoreSettings() can reapply persisted state without echoing a redundant
// write back through the wire() persistence path.
void Hl2IoBoardTab::applyN2adrMatrix(bool checked)
{
    // The preset wipes every pin, so no other radio's matrix may reach it
    // (the connect path has the same gate).
    if (!m_model || !m_model->boardCapabilities().hasIoBoardHl2) { return; }
    OcMatrix& oc = m_model->ocMatrixMutable();
    // R-R3-46: without the transmit permission (a remote window) only the
    // receive half applies, as the Core applies it; the transmit pins stay
    // the Core's and none is saved from here.
    if (m_transmitPermitted) {
        applyN2adrPreset(oc, checked);
    } else {
        applyN2adrPresetReceiveOnly(oc, checked);
    }
    // Persist whichever state we just composed (cleared or populated).
    oc.save();
    // An unticked Penny Ext Control counts only without the filter board.
    m_model->syncOutputPinsOff();
}

void Hl2IoBoardTab::setTransmitPermitted(bool permitted, const QString& reason)
{
    Q_UNUSED(reason);  // the switch stays usable: its receive half applies
    m_transmitPermitted = permitted;
    refreshN2adrToolTip();
}

void Hl2IoBoardTab::setCoreAppliesWholeN2adrPreset(bool whole)
{
    m_coreAppliesWholePreset = whole;
    refreshN2adrToolTip();
}

void Hl2IoBoardTab::refreshN2adrToolTip()
{
    // Say so on the switch when it moves only the receive filters: without
    // transmit (applyN2adrMatrix) and with a Core that applies only that
    // half. A Core at transmitSettingsVersion 8 applies the whole preset
    // from the switch itself (RadioModel::flushRemoteHardwareApply).
    if (m_n2adrFilter) {
        static const char* const kOwnTip = "nereusN2adrOwnToolTip";
        if (!m_n2adrFilter->property(kOwnTip).isValid()) {
            m_n2adrFilter->setProperty(kOwnTip, m_n2adrFilter->toolTip());
        }
        const QString own = m_n2adrFilter->property(kOwnTip).toString();
        const QString note = receiveOnlyN2adrNote();
        const bool receiveOnly = !m_transmitPermitted && !m_coreAppliesWholePreset;
        m_n2adrFilter->setToolTip(!receiveOnly ? own
                                               : (own.isEmpty() ? note : own + QLatin1Char('\n') + note));
    }
}

QString Hl2IoBoardTab::receiveOnlyN2adrNote()
{
    return tr("In a remote window this switches the receive filters only; the transmit "
              "filters follow once remote transmit is available.");
}

QString Hl2IoBoardTab::n2adrToolTipForTest() const
{
    return m_n2adrFilter ? m_n2adrFilter->toolTip() : QString();
}

void Hl2IoBoardTab::onProbeClicked()
{
    // Trigger a real probe — enqueues 3 I2C reads (HW version + FW major +
    // FW minor) on the IoBoardHl2 queue.  Wire encoder drains them on the
    // next ep2 frames; responses populate IoBoardHl2 register state and
    // setDetected.  Noop on non-HL2 boards or before connect.
    //
    // R-R3-46: RadioModel makes the same P1 call locally; in a remote
    // window it asks the Core, whose radio the board is on.
    const bool remote = m_model && !m_model->ownsLocalDsp();
    const RadioModel::IoBoardProbeOutcome outcome =
        m_model ? m_model->requestIoBoardProbe() : RadioModel::IoBoardProbeOutcome{};
    const bool issued = outcome.sent;

    QString result;
    if (!remote) {
        result = issued ? QStringLiteral("(3 reads enqueued)")
                        : QStringLiteral("(not sent: no Protocol 1 connection)");
    } else {
        result = issued ? QStringLiteral("(asked the Core)")
                        : QStringLiteral("(not sent: %1)").arg(outcome.reason);
    }
    appendI2cLogEntry(
        QStringLiteral("[%1] *** User-initiated probe %2 ***")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss.zzz")))
            .arg(result));
    m_lastProbeLabel->setText(
        QStringLiteral("Last probe: %1")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss"))));
}

void Hl2IoBoardTab::onResetClicked()
{
    // Reset local UI state and I2C log.
    m_i2cLog->clear();
    m_ioBoard->setDetected(false);
    m_ioBoard->clearI2cQueue();
    updateStatusBar(false);
    refreshAllRegisters();
    highlightStep(0);
    appendI2cLogEntry(
        QStringLiteral("[%1] *** I/O board reset (UI) ***")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("hh:mm:ss.zzz"))));
}

// ── HardwarePage compatibility hooks ─────────────────────────────────────────
// populate() is a no-op here — board detection and register state arrive via
// RadioModel/IoBoardHl2 signals.  restoreSettings() reapplies the persisted
// N2ADR filter state from the per-MAC store HardwarePage feeds in.
// settingChanged() emissions originate from onN2adrToggled() and are routed
// through HardwarePage::wire() → onTabSettingChanged() →
// setHardwareValue(mac, ...).

void Hl2IoBoardTab::populate(const RadioInfo& /*info*/, const BoardCapabilities& /*caps*/)
{
    // No-op: board detection and register state come from IoBoardHl2 signals.
    // Auto-hide is already set in the constructor based on hardwareProfile().
}

void Hl2IoBoardTab::restoreSettings(const QMap<QString, QVariant>& settings)
{
    // Restore the N2ADR filter checkbox and, when it is on, the preset in
    // the OcMatrix.  When it is off the matrix holds the operator's own
    // pins, so opening Setup leaves it alone; the switch cleared the preset
    // when it was turned off.
    //
    // hermes-filter-debug Bug 2: only reconcile the OcMatrix when the
    // persisted key is ACTUALLY present.  A missing key means "this radio
    // has never had N2ADR explicitly set" — leave the matrix alone rather
    // than wiping back to False (which previously turned every Setup-tab
    // open on a fresh launch into a destructive reset).  Apply via
    // applyN2adrMatrix (matrix-only) so we don't echo settingChanged back
    // through HardwarePage::onTabSettingChanged immediately after reading.
    //
    // Codex P2 (PR #160 review): always reset the CHECKBOX state too —
    // this Hl2IoBoardTab instance is reused across currentRadioChanged
    // events, so leaving m_n2adrFilter at its previous value would show
    // stale state from the previously selected radio (e.g. checked from
    // HL2-A while connected to HL2-B that never had N2ADR set).  We
    // touch only the checkbox here, not the matrix — connect-time
    // (RadioModel::connectToRadio) has already reconciled the matrix to
    // the per-MAC value before this hook runs.
    //
    // Issue #174: default to True when the key is absent — strict
    // mi0bot port from setup.designer.cs:17466-17467 [v2.10.3.13-beta2]
    // (chkHERCULES.Checked = true).  Must match the connect-time default
    // in RadioModel.cpp; otherwise the checkbox would render unchecked
    // while the OcMatrix is already populated with the N2ADR preset.
    const auto it = settings.constFind(QStringLiteral("n2adrFilter"));
    const bool keyPresent = (it != settings.constEnd());
    const bool checked = keyPresent
                       ? it.value().toString() == QStringLiteral("True")
                       : true;
    {
        QSignalBlocker blocker(m_n2adrFilter);
        m_n2adrFilter->setChecked(checked);
    }
    if (!keyPresent) {
        return;  // matrix already reconciled at connect-time; do not wipe.
    }
    // R-R3-46: a remote window shows the Core's matrix, which the Core
    // reconciled at its own connect. Rewriting it here would send the
    // Core a write just for opening Setup.
    if (m_model && !m_model->ownsLocalDsp()) {
        return;
    }
    if (checked) {
        applyN2adrMatrix(true);
    }
}

// ── Phase 3P-H Task 5c test seams ────────────────────────────────────────────

int Hl2IoBoardTab::registerPollIntervalMsForTest() const
{
    return m_regPollTimer ? m_regPollTimer->interval() : -1;
}

void Hl2IoBoardTab::pollRegistersNowForTest()
{
    refreshAllRegisters();
}

QString Hl2IoBoardTab::registerCellTextForTest(int row) const
{
    if (!m_registerTable || row < 0 || row >= kRegRowCount) { return {}; }
    auto* item = m_registerTable->item(row, 2);
    return item ? item->text() : QString();
}

int Hl2IoBoardTab::bandwidthPollIntervalMsForTest() const
{
    return m_bwTimer ? m_bwTimer->interval() : -1;
}

QString Hl2IoBoardTab::ep6RateTextForTest() const
{
    return m_ep6RateLabel ? m_ep6RateLabel->text() : QString();
}

QString Hl2IoBoardTab::ep2RateTextForTest() const
{
    return m_ep2RateLabel ? m_ep2RateLabel->text() : QString();
}

int Hl2IoBoardTab::ep6BarPercentForTest() const
{
    return m_ep6Bar ? m_ep6Bar->value() : -1;
}

int Hl2IoBoardTab::ep2BarPercentForTest() const
{
    return m_ep2Bar ? m_ep2Bar->value() : -1;
}

QString Hl2IoBoardTab::throttleStatusTextForTest() const
{
    return m_throttleStatusLabel ? m_throttleStatusLabel->text() : QString();
}

QString Hl2IoBoardTab::throttleStatusSheetForTest() const
{
    return m_throttleStatusLabel ? m_throttleStatusLabel->styleSheet() : QString();
}

QString Hl2IoBoardTab::throttleEventTextForTest() const
{
    return m_throttleEventLabel ? m_throttleEventLabel->text() : QString();
}

void Hl2IoBoardTab::pollBandwidthNowForTest()
{
    updateBwDisplay();
}

// PR #160 Codex P2 test seams (hermes-filter-debug): expose checkbox state
// so tests can verify restoreSettings resets the box when the key is absent.

bool Hl2IoBoardTab::n2adrCheckboxStateForTest() const
{
    return m_n2adrFilter && m_n2adrFilter->isChecked();
}

void Hl2IoBoardTab::setN2adrCheckboxStateForTest(bool checked)
{
    if (m_n2adrFilter) {
        QSignalBlocker blocker(m_n2adrFilter);
        m_n2adrFilter->setChecked(checked);
    }
}

} // namespace NereusSDR
