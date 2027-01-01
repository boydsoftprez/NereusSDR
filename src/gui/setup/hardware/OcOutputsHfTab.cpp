// =================================================================
// src/gui/setup/hardware/OcOutputsHfTab.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis sources:
//   Project Files/Source/Console/setup.designer.cs:tpOCHFControl
//   (~lines 13658-13670 + nested groupboxes for chkPenOC{rcv,xmit}*,
//    grpTransmitPinActionHF, grpUSBBCD, grpExtPAControlHF, etc.)
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-26 - The TX pin actions and Penny Ext Control wait on the air as
//                the transmit pins do. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25 - The reset says it clears the amp pins, and does nothing if
//                the radio went on the air while it asked. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-25 - "Amp pins" in place of the unused External PA control.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25 - DX OUT 7 to 10 beside pins 1 to 7 while an Anvelina PRO III
//                sets them to follow the band. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-04-20 — Reimplemented in C++20/Qt6 for NereusSDR by J.J. Boyd
//                (KG4VCF), with AI-assisted transformation via Anthropic
//                Claude Code. Sub-sub-tab under Hardware → OC Outputs.
//                Persistence via OcMatrix model (Phase 3P-D Task 1).
//                NereusSDR spin: 14 bands (incl. GEN/WWV/XVTR) vs
//                Thetis's 12; GEN/WWV rows greyed by default.
//   2026-09-23 - R-R3-46: TX pins, pin actions, external PA and reset
//                 follow the transmit permission. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-09-23 - R-R3-21: Penny Ext Control reads and saves the radio's
//                 own key through PennyLaneController. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-09-24 - R-R3-46: "Allow hot switching" follows the transmit
//                permission. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.
//   2026-09-24 - R-R3-49: hot switching, USB BCD output and External PA
//                 control are hidden until they are applied
//                 (UnbuiltFeatures).
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-25 - R-R3-46 / R-R3-49 (remote-window parity Task 13): the TX
//                 pins and the reset follow the transmit settings gate and
//                 the radio being on the air; the pin actions follow the
//                 gate alone. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
//   2026-09-28 - 2 m as its own band (R-IOS-26, R-R3-49). J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-09 - The pin matrices are one grid with the P1-P7 headers, each
//                box as wide as its indicator, so every header sits over its
//                column; the N2ADR caption shows on an HL2 only. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-09 - D25: the matrix and bottom rows stack when narrow
//                (SetupFit::FitRow), each matrix shows whole inside the
//                scrolling tab, the pin-action headers may break after a plus
//                sign, the N2ADR caption wraps only when the row is narrow,
//                and leftover height goes to the bottom of the tab instead of
//                a blank band above the TX Pin Action header row. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-24 - The USB BCD lists are filled again only when their rows
//                changed, after a model reset (resetItemsBeforeRowChange), so
//                keying with accessibility on cannot read a deleted cell.
//                J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): the XVTR row is gone; the TX
//                Pin Action box is OcPinActionBox. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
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

#include "OcOutputsHfTab.h"
#include "OcAmpPins.h"
#include "core/accessories/UsbBcdOutput.h"
#include "IndicatorColumn.h"
#include "HardwareTransmitGate.h"
#include "OcPinActionBox.h"
#include "gui/UnbuiltFeatures.h"
#include "gui/setup/SetupFit.h"

#include "core/AppSettings.h"
#include "core/AnvelinaDxOutputs.h"
#include "core/OcMatrix.h"
#include "core/accessories/PennyLaneController.h"
#include "gui/ComboStyle.h"
#include "gui/QtCocoaAccessibleTableCache.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QFrame>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace NereusSDR {

namespace {

using ComboRow = std::pair<QString, QVariant>;  ///< Text and data.

// Shows `rows` in the combo with the one holding `current` chosen. The rows
// are touched only when they differ, without a signal either way.
void showRows(QComboBox* combo, const QList<ComboRow>& rows, const QVariant& current)
{
    const QSignalBlocker blocker(combo);
    bool same = combo->count() == rows.size();
    for (int i = 0; same && i < rows.size(); ++i) {
        same = combo->itemText(i) == rows.at(i).first && combo->itemData(i) == rows.at(i).second;
    }
    if (!same) {
        resetItemsBeforeRowChange(combo);
        combo->clear();
        for (const auto& [text, data] : rows) {
            combo->addItem(text, data);
        }
    }
    const auto chosen = std::find_if(rows.cbegin(), rows.cend(), [&current](const ComboRow& row) {
        return row.second == current;
    });
    combo->setCurrentIndex(chosen == rows.cend() ? 0 : int(chosen - rows.cbegin()));
}

} // namespace

// Returns true if the band should be greyed out (GEN/WWV have no OC sense)
static bool bandIsGrey(Band b)
{
    return b == Band::GEN || b == Band::WWV;
}

// The rows, top to bottom: 160m .. 6m, 2m, GEN, WWV. 2 m has OC
// outputs of its own, as in Thetis (setup.cs:13087-13105 [v2.10.3.15],
// setBandABitMask(Band.B2M, ...)), and sits after 6 m as Thetis orders its
// bands (R-IOS-26). The matrices are indexed by the per-band state slot.
// A transverter's band has no row (its settings are the transverter's), and
// neither has the retired XVTR, so their entries in the arrays stay empty.
static constexpr std::array<Band, 14> kRowOrder{
    Band::Band160m, Band::Band80m, Band::Band60m, Band::Band40m, Band::Band30m,
    Band::Band20m,  Band::Band17m, Band::Band15m, Band::Band12m, Band::Band10m,
    Band::Band6m,   Band::Band2m,  Band::GEN,     Band::WWV,
};

// ── Constructor ──────────────────────────────────────────────────────────────

OcOutputsHfTab::OcOutputsHfTab(RadioModel* model, OcMatrix* ocMatrix,
                                QWidget* parent)
    : QWidget(parent)
    , m_model(model)
    , m_ocMatrix(ocMatrix)
{
    auto* outerLayout = new QVBoxLayout(this);
    outerLayout->setContentsMargins(8, 8, 8, 8);
    outerLayout->setSpacing(6);

    // ── Row 1: Master toggles ───────────────────────────────────────────────
    // Source: Thetis setup.designer.cs tpOCHFControl master checkboxes [@501e3f5]
    //
    // Issue #174 cleanup: removed the redundant "N2ADR Filter (HERCULES)"
    // checkbox.  It wrote to a global key (hardware/oc/n2adrFilter) that
    // had no consumer — the actual N2ADR control lives on the HL2 I/O
    // tab and writes to a per-MAC key (hardware/<mac>/hl2IoBoard/
    // n2adrFilter).  The dual surface confused users into toggling the
    // dead checkbox and concluding N2ADR was broken.  An italic hint
    // pointer is shown in its place to preserve discoverability.
    {
        auto* row = new QHBoxLayout();

        m_pennyExtCtrl = new QCheckBox(tr("Penny Ext Control enabled"), this);
        m_pennyExtCtrl->setToolTip(tr("Off, output pins 1 to 7 stay off on receive and transmit, and so do "
                                      "DX OUT 7 to 10 while they follow the band."));
        row->addWidget(m_pennyExtCtrl);

        auto* n2adrHint = new QLabel(
            tr("N2ADR Filter (HL2): Hardware Config → HL2 I/O"),
            this);
        // The pointer names an HL2 tab, so it shows on an HL2 only
        // (setN2adrHintVisible, from HardwarePage). mi0bot shows its N2ADR
        // Filter control on this tab for the HL2 alone (setup.cs:20191-20238
        // [v2.10.3.13-beta2]); Thetis keeps it hidden (setup.designer.cs:16828
        // [v2.10.3.15]).
        n2adrHint->setObjectName(QStringLiteral("ocN2adrHint"));
        // D25: the pointer wraps rather than widening the tab, and takes
        // the row's spare width (below) so it wraps only when the row is
        // narrow.
        n2adrHint->setWordWrap(true);
        n2adrHint->hide();
        m_n2adrHint = n2adrHint;
        n2adrHint->setStyleSheet(QStringLiteral(
            "QLabel { color: #888; font-style: italic; font-size: 10px; }"));
        n2adrHint->setToolTip(tr(
            "On Hermes Lite 2, N2ADR filter board control is configured "
            "on the HL2 I/O tab."));
        row->addWidget(n2adrHint, 1);

        m_allowHotSwitching = new QCheckBox(tr("Allow hot switching"), this);
        m_allowHotSwitching->setToolTip(tr("Allow OC output lines to switch while transmitting"));
        m_allowHotSwitching->setObjectName(QStringLiteral("ocAllowHotSwitching"));
        row->addWidget(m_allowHotSwitching);
        // R-R3-49: saved but not applied; hidden until it is.
        UnbuiltFeatures::hideUnlessBuilt(m_allowHotSwitching, UnbuiltFeature::OcExtras);
        // R-R3-46: OC lines switching while transmitting is a transmit setting.
        m_transmitWidgets.append(m_allowHotSwitching);

        row->addStretch();

        auto* resetBtn = new QPushButton(tr("Reset OC defaults"), this);
        resetBtn->setToolTip(tr("Clear every pin on this tab and the SWL tab, the amp pins too, "
                                "and set the pin actions to Thetis defaults"));
        row->addWidget(resetBtn);
        connect(resetBtn, &QPushButton::clicked, this, &OcOutputsHfTab::onResetClicked);
        // R-R3-46 / R-R3-49 (parity Task 13): the reset clears the TX pins
        // too, so it follows setTransmitPinsPermitted.
        m_resetButton = resetBtn;

        outerLayout->addLayout(row);
    }

    // ── Row 2: RX/TX matrix side by side ────────────────────────────────────
    // Source: Thetis setup.designer.cs chkPenOCrcv* + chkPenOCxmit* [@501e3f5]
    {
        // D25: the two matrices stack, RX first, when the tab is narrower
        // than the two side by side.
        auto* matrixRow = new SetupFit::FitRow();
        matrixRow->setObjectName(QStringLiteral("ocMatrixRow"));

        auto* rxGroup = new QGroupBox(tr("RX OC Pins per Band"), this);
        rxGroup->setStyleSheet(QStringLiteral(
            "QGroupBox { color: #6699ff; font-weight: bold; }"
        ));
        buildMatrixGrid(rxGroup, /*tx=*/false);
        matrixRow->addWidget(rxGroup, 1);

        auto* txGroup = new QGroupBox(tr("TX OC Pins per Band"), this);
        txGroup->setStyleSheet(QStringLiteral(
            "QGroupBox { color: #ff6655; font-weight: bold; }"
        ));
        buildMatrixGrid(txGroup, /*tx=*/true);
        matrixRow->addWidget(txGroup, 1);
        m_txGroup = txGroup;

        outerLayout->addLayout(matrixRow);
    }

    // ── Row 3: Pin actions + USB BCD + Amp pins + Live OC state ──────────────
    {
        // D25: the groups stack in reading order when they do not fit.
        auto* bottomRow = new SetupFit::FitRow();
        bottomRow->setObjectName(QStringLiteral("ocBottomRow"));

        // ── TX Pin Action mapping ────────────────────────────────────────────
        // Source: Thetis setup.designer.cs grpTransmitPinActionHF [@501e3f5]
        {
            // Human-readable labels for each TXPinAction value.
            // Mirrors Thetis enums.cs:443-457 TXPinActions [@501e3f5].
            static const char* kActionLabels[7] = {
                "MOX",             // TXPinAction::Mox
                "Tune",            // TXPinAction::Tune
                "TwoTone",         // TXPinAction::TwoTone
                "MOX+Tune",        // TXPinAction::MoxTune
                "MOX+TwoTone",     // TXPinAction::MoxTwoTone
                "Tune+TwoTone",    // TXPinAction::TuneTwoTone
                "MOX+Tune+TwoTone" // TXPinAction::MoxTuneTwoTone
            };
            auto* actionGroup = new QGroupBox(tr("TX Pin Action mapping"), this);
            auto* grid = new QVBoxLayout(actionGroup);
            grid->setSpacing(2);

            // Header row: action column labels
            {
                auto* hdrRow = new QHBoxLayout();
                m_actionPinHeader = new QLabel(tr("Pin"), actionGroup);
                hdrRow->addWidget(m_actionPinHeader, 1);
                for (int a = 0; a < kActionCount; ++a) {
                    // D25: the header may break after a "+" (a zero-width
                    // space), so the group fits a narrow window.
                    auto* lbl = new QLabel(QString::fromUtf8(kActionLabels[a])
                                               .replace(QLatin1Char('+'),
                                                        QStringLiteral("+\u200B")),
                                           actionGroup);
                    lbl->setAlignment(Qt::AlignCenter);
                    lbl->setWordWrap(true);
                    hdrRow->addWidget(lbl, 2);
                }
                grid->addLayout(hdrRow);
            }

            // One row per pin
            for (int pin = 0; pin < kAllPins; ++pin) {
                auto* rowWidget = new QWidget(actionGroup);
                auto* pinRow = new QHBoxLayout(rowWidget);
                pinRow->setContentsMargins(0, 0, 0, 0);
                auto* pinLbl = new QLabel(OcMatrix::isDxPin(pin)
                                              ? tr("DX OUT %1").arg(ocDxOutput(pin))
                                              : tr("Pin %1").arg(pin + 1), rowWidget);
                m_actionLabels[pin] = pinLbl;
                pinRow->addWidget(pinLbl, 1);
                if (OcMatrix::isDxPin(pin)) {
                    rowWidget->hide();
                    m_dxActionRows.append(rowWidget);
                }

                for (int a = 0; a < kActionCount; ++a) {
                    auto* cb = new QCheckBox(rowWidget);
                    cb->setToolTip(tr("%1: %2").arg(OcMatrix::isDxPin(pin)
                                                        ? tr("DX OUT %1").arg(ocDxOutput(pin))
                                                        : tr("Pin %1").arg(pin + 1),
                                                    QString::fromUtf8(kActionLabels[a])));
                    // Mutual-exclusion: only one action active per pin
                    connect(cb, &QCheckBox::toggled, this,
                            [this, pin, a](bool checked) {
                                if (m_syncing || !checked) { return; }
                                QSignalBlocker outerBlocker(this);
                                // Uncheck sibling actions on this pin
                                for (int other = 0; other < kActionCount; ++other) {
                                    if (other != a && m_actionChecks[pin][other]) {
                                        QSignalBlocker b(m_actionChecks[pin][other]);
                                        m_actionChecks[pin][other]->setChecked(false);
                                    }
                                }
                                // Write to matrix
                                m_ocMatrix->setPinAction(OcGroup::Hf, pin,
                                    static_cast<OcMatrix::TXPinAction>(a));
                            });
                    m_actionChecks[pin][a] = cb;
                    pinRow->addWidget(cb, 2, Qt::AlignHCenter);
                }
                grid->addWidget(rowWidget);
            }

            bottomRow->addWidget(actionGroup, 3);
            m_actionGroup = actionGroup;
        }

        // ── USB BCD output ───────────────────────────────────────────────────
        // Source: Thetis setup.designer.cs grpUSBBCD [@501e3f5]
        {
            auto* bcdGroup = new QGroupBox(tr("USB BCD output"), this);
            bcdGroup->setObjectName(QStringLiteral("ocUsbBcdGroup"));
            auto* bcdLayout = new QVBoxLayout(bcdGroup);
            auto* enabled = new QCheckBox(tr("Enable BCD"), bcdGroup);
            bcdLayout->addWidget(enabled);

            auto* adapterRow = new QHBoxLayout();
            adapterRow->addWidget(new QLabel(tr("FTDI serial number:"), bcdGroup));
            auto* adapter = new QComboBox(bcdGroup);
            applyComboStyle(adapter);
            adapterRow->addWidget(adapter, 1);
            auto* scan = new QPushButton(tr("Refresh"), bcdGroup);
            adapterRow->addWidget(scan);
            bcdLayout->addLayout(adapterRow);

            auto* status = new QLabel(bcdGroup);
            status->setWordWrap(true);
            bcdLayout->addWidget(status);

            auto* const output = m_model ? m_model->findChild<UsbBcdOutput*>() : nullptr;
            if (output) {
                auto* location = new QComboBox(bcdGroup);
                applyComboStyle(location);
                location->setObjectName(QStringLiteral("usbBcdLocation"));
                location->setAccessibleName(tr("Adapter location"));
                location->addItem(tr("This computer"), false);
                location->addItem(tr("Core"), true);
                location->setToolTip(tr("Choose which adapter to configure. Each has its own enable switch. "
                                        "An adapter on the Core keeps working after this window closes."));
                location->setVisible(output->remoteWindow());
                bcdLayout->insertWidget(0, location);
                enabled->setObjectName(QStringLiteral("usbBcdEnabled"));
                adapter->setObjectName(QStringLiteral("usbBcdSerial"));
                adapter->setAccessibleName(tr("FTDI serial number"));
                status->setTextFormat(Qt::PlainText);
                auto* source = new QComboBox(bcdGroup);
                applyComboStyle(source);
                source->setObjectName(QStringLiteral("usbBcdSource"));
                source->setAccessibleName(tr("BCD band source"));
                bcdLayout->addWidget(source);
                const auto onCore = [location] { return location->currentData().toBool(); };
                const auto render = [=, model = m_model] {
                    const bool core = onCore();
                    const auto& view = output->view(core);
                    const auto& choice = view.selection;
                    const bool busy = core && output->awaitingEdit();
                    const bool editable = output->available(core) && !view.revision.isEmpty()
                        && !busy && !output->held() && (!core || model->isConnected());
                    enabled->setEnabled(editable);
                    adapter->setEnabled(editable && choice.enabled);
                    source->setEnabled(editable && choice.enabled);
                    scan->setEnabled(editable && choice.enabled);
                    status->setText(busy ? tr("Waiting for the Core") : view.status);
                    const QSignalBlocker blocker(enabled);
                    enabled->setChecked(choice.enabled);
                    if (!adapter->view()->isVisible()) {
                        QList<ComboRow> rows{{tr("Select an FTDI adapter"), QString()}};
                        const auto listed = [&rows](const QString& serial) {
                            return std::any_of(rows.cbegin(), rows.cend(), [&serial](const ComboRow& row) {
                                return row.second.toString() == serial;
                            });
                        };
                        for (const auto& serial : view.devices) {
                            if (!listed(serial)) { rows.append({serial, serial}); }
                        }
                        if (!listed(choice.serial)) {
                            rows.append({tr("%1 (saved)").arg(choice.serial), choice.serial});
                        }
                        showRows(adapter, rows, choice.serial);
                    }
                    if (!source->view()->isVisible()) {
                        QList<ComboRow> rows{{tr("Receiver 1"), 0}, {tr("Transmit slice"), -1}};
                        for (const auto* slice : model->slices()) {
                            if (slice->sliceIndex() == 0) { continue; }
                            rows.append({tr("Slice %1").arg(slice->sliceLetter()), slice->sliceIndex()});
                        }
                        const bool listed = std::any_of(rows.cbegin(), rows.cend(), [&choice](const ComboRow& row) {
                            return row.second.toInt() == choice.source;
                        });
                        if (!listed) {
                            rows.append({tr("Selected slice unavailable"), choice.source});
                        }
                        showRows(source, rows, choice.source);
                    }
                };
                connect(output, &UsbBcdOutput::changed, bcdGroup, render);
                connect(m_model, &RadioModel::sliceAdded, bcdGroup, render);
                connect(m_model, &RadioModel::sliceRemoved, bcdGroup, render);
                connect(m_model, &RadioModel::connectionStateChanged, bcdGroup, render);
                connect(location, &QComboBox::currentIndexChanged, bcdGroup, [=] {
                    render();
                    output->query(onCore(), false);
                });
                connect(scan, &QPushButton::clicked, bcdGroup, [=] { output->query(onCore(), true); });
                connect(enabled, &QCheckBox::toggled, bcdGroup, [=](bool active) {
                    auto choice = output->view(onCore()).selection;
                    choice.enabled = active;
                    if (!active) { choice.serial.clear(); }
                    if (!output->configure(onCore(), choice)) { render(); }
                });
                connect(source, &QComboBox::activated, bcdGroup, [=] {
                    auto choice = output->view(onCore()).selection;
                    choice.source = source->currentData().toInt();
                    if (!output->configure(onCore(), choice)) { render(); }
                });
                connect(adapter, &QComboBox::activated, bcdGroup, [=] {
                    auto choice = output->view(onCore()).selection;
                    choice.serial = adapter->currentData().toString();
                    if (!output->configure(onCore(), choice)) { render(); }
                });
                if (output->remoteWindow()) {
                    auto* poll = new QTimer(bcdGroup);
                    connect(poll, &QTimer::timeout, output, [=] {
                        if (bcdGroup->isVisible() && onCore()) { output->query(true, false); }
                    });
                    poll->start(1000);
                }
                render();
                if (output->view(false).selection.enabled) { output->query(false, true); }
            } else {
                bcdGroup->hide();
            }

            bottomRow->addWidget(bcdGroup, 1);
        }

        // ── Amp pins ─────────────────────────────────────────────────────────
        // Thetis's grpExtPAControlHF: which pins its xPA button switches.
        // From Thetis setup.designer.cs:13758 [v2.10.3.15] grpExtPAControlHF
        m_ampPins = new OcAmpPins(m_model, m_ocMatrix, OcMatrix::PinGroup::Hf, this);
        bottomRow->addWidget(m_ampPins, 1);

        // ── Live OC pin state ────────────────────────────────────────────────
        // Phase H wires these to the actual ep6 OC byte from the radio.
        // For now: 7 grey LED stubs, one per pin.
        {
            auto* ledGroup = new QGroupBox(tr("Live OC pin state"), this);
            auto* ledLayout = new QVBoxLayout(ledGroup);

            auto* ledRow = new QHBoxLayout();
            // The Anvelina's four, in a row of their own under pins 1 to 7.
            m_dxLamps = new QWidget(ledGroup);
            auto* dxRow = new QHBoxLayout(m_dxLamps);
            dxRow->setContentsMargins(0, 0, 0, 0);
            for (int pin = 0; pin < kAllPins; ++pin) {
                const bool dx = OcMatrix::isDxPin(pin);
                QWidget* const parent = dx ? m_dxLamps : ledGroup;
                auto* pinCol = new QVBoxLayout();
                auto* led = new QFrame(parent);
                led->setFixedSize(12, 12);
                led->setToolTip(dx ? tr("%1: lit while the radio is told to switch it on")
                                         .arg(ocPinName(m_model, pin))
                                   : tr("OC pin %1: shows the last OC byte sent to the radio").arg(pin + 1));
                m_leds[pin] = led;
                pinCol->addWidget(led, 0, Qt::AlignHCenter);
                auto* number = new QLabel(dx ? ocPinHeader(pin) : tr("%1").arg(pin + 1), parent);
                number->setAlignment(Qt::AlignCenter);
                pinCol->addWidget(number, 0, Qt::AlignHCenter);
                (dx ? dxRow : ledRow)->addLayout(pinCol);
            }
            ledLayout->addLayout(ledRow);
            m_dxLamps->hide();
            ledLayout->addWidget(m_dxLamps);

            auto* noteLbl = new QLabel(
                tr("<i>Reflects the last C&amp;C OC byte sent to the radio</i>"),
                ledGroup);
            noteLbl->setWordWrap(true);
            ledLayout->addWidget(noteLbl);
            ledLayout->addStretch();

            bottomRow->addWidget(ledGroup, 1);
        }

        outerLayout->addLayout(bottomRow);
    }

    // D25: the groups keep their own height; what is left of the tab goes
    // below them (it was spread into the TX Pin Action header row).
    outerLayout->addStretch(1);

    // ── Wire master toggles → AppSettings ────────────────────────────────────
    // Issue #174: removed n2adrFilter writer — see Row 1 cleanup notes.
    // R-R3-21: the checkbox mirrors PennyLaneController, which saves under
    // the radio's own hardware/<mac>/penny/extCtrlEnabled. It used to write
    // a global hardware/oc/pennyExtCtrl that nothing read (the controller
    // adopts that old value once; see PennyLaneController::load).
    if (m_model) {
        PennyLaneController& penny = m_model->pennyLaneControllerMutable();
        {
            QSignalBlocker block(m_pennyExtCtrl);
            m_pennyExtCtrl->setChecked(penny.extCtrlEnabled());
        }
        connect(&penny, &PennyLaneController::extCtrlEnabledChanged,
                m_pennyExtCtrl, [this](bool on) {
            QSignalBlocker block(m_pennyExtCtrl);
            m_pennyExtCtrl->setChecked(on);
        });
        connect(m_pennyExtCtrl, &QCheckBox::toggled, this, [this](bool v) {
            if (m_syncing || !m_model) { return; }
            PennyLaneController& p = m_model->pennyLaneControllerMutable();
            p.setExtCtrlEnabled(v);
            p.save();
        });
    }
    connect(m_allowHotSwitching, &QCheckBox::toggled, this, [this](bool v) {
        if (m_syncing) { return; }
        AppSettings::instance().setValue(
            QStringLiteral("hardware/oc/allowHotSwitching"), v);
    });

    // ── Wire OcMatrix::changed() → UI re-sync ────────────────────────────────
    if (m_ocMatrix) {
        connect(m_ocMatrix, &OcMatrix::changed,
                this, &OcOutputsHfTab::onMatrixChanged);
        syncFromMatrix();
    }

    // ── Phase 3P-H Task 5b: live OC pin state wiring ────────────────────────
    // Plan Task 14 fix wave (R-R3-49): the row shows the byte the connection
    // composed (RadioModel::bandOutputsByte), not one computed here. It was
    // OcMatrix::maskFor(pan 1's band, MOX), which in a cross-band split is
    // the other slice's pins, and ignores the HL2's receive bypass. Thetis
    // shows the bits UpdateExtCtrl returned:
    //   UpdateOCLedStrip(_mox, bits) (console.cs:29106-29107 [v2.10.3.15]).
    // In a remote window the model carries the Core's byte, so the row
    // shows what the radio gets there too.
    if (m_model) {
        connect(m_model, &RadioModel::bandOutputsChanged,
                this, &OcOutputsHfTab::onLiveStateChanged);
        connect(m_model, &RadioModel::connectionStateChanged,
                this, &OcOutputsHfTab::onLiveStateChanged);
        connect(&m_model->anvelinaDxOutputsMutable(), &AnvelinaDxOutputs::changed,
                this, &OcOutputsHfTab::showDxNames);
    }
    // Initial paint.
    onLiveStateChanged();
}

void OcOutputsHfTab::setN2adrHintVisible(bool visible)
{
    if (m_n2adrHint != nullptr) {
        m_n2adrHint->setVisible(visible);
    }
}

// ── buildMatrixGrid ───────────────────────────────────────────────────────────

void OcOutputsHfTab::buildMatrixGrid(QGroupBox* group, bool tx)
{
    auto* scroll = new QScrollArea(group);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);

    auto* inner = new QWidget();
    // One grid for the header and the band rows, so each P1-P7 header sits
    // centred over its column of check boxes (the header used to be its own
    // row of fixed-width labels spread by the layout while the boxes packed
    // at the left).
    auto* grid = new QGridLayout(inner);
    grid->setHorizontalSpacing(0);
    grid->setVerticalSpacing(1);
    grid->setContentsMargins(2, 2, 2, 2);
    grid->setColumnMinimumWidth(0, 52);
    for (int pin = 0; pin < kPinCount; ++pin) {
        grid->setColumnMinimumWidth(pin + 1, 28);
    }
    grid->setColumnStretch(kAllPins + 1, 1);

    // Column header row: "Band" + "P1" … "P7"
    {
        auto* bandHdr = new QLabel(tr("Band"), inner);
        bandHdr->setFixedWidth(52);
        grid->addWidget(bandHdr, 0, 0);
        for (int pin = 0; pin < kAllPins; ++pin) {
            auto* lbl = new QLabel(ocPinHeader(pin), inner);
            lbl->setAlignment(Qt::AlignCenter);
            grid->addWidget(lbl, 0, pin + 1, Qt::AlignHCenter | Qt::AlignBottom);
            if (OcMatrix::isDxPin(pin)) { m_dxColumns.add(grid, pin + 1, lbl); }
        }
    }

    // One row per band
    auto& dest = tx ? m_txPins : m_rxPins;

    int gridRow = 1;
    for (const Band band : kRowOrder) {
        const int bi = perBandStateSlot(band);
        bool grey = bandIsGrey(band);

        auto* bandLbl = new QLabel(bandLabel(band), inner);
        bandLbl->setFixedWidth(52);
        if (grey) {
            bandLbl->setEnabled(false);
        }
        grid->addWidget(bandLbl, gridRow, 0);

        for (int pin = 0; pin < kAllPins; ++pin) {
            auto* cb = new QCheckBox(inner);
            cb->setEnabled(!grey);
            cb->setToolTip(tr("%1 %2, band %3")
                               .arg(tx ? tr("TX") : tr("RX"), ocPinName(m_model, pin),
                                    bandLabel(band)));
            dest[bi][pin] = cb;

            // Capture band/pin/tx for the lambda (by value)
            connect(cb, &QCheckBox::toggled, this,
                    [this, band, pin, tx](bool checked) {
                        if (m_syncing) { return; }
                        if (m_ocMatrix) {
                            m_ocMatrix->setPin(band, pin, tx, checked);
                        }
                    });

            IndicatorColumn::fitToIndicator(cb);
            grid->addWidget(cb, gridRow, pin + 1, Qt::AlignHCenter);
            if (OcMatrix::isDxPin(pin)) { m_dxColumns.add(grid, pin + 1, cb); }
        }
        ++gridRow;
    }

    grid->setRowStretch(gridRow, 1);
    scroll->setWidget(inner);
    // D25: the tab scrolls, so the matrix shows whole inside its group.
    SetupFit::showWhole(scroll);

    auto* groupLayout = new QVBoxLayout(group);
    groupLayout->addWidget(scroll);
}

// ── syncFromMatrix ────────────────────────────────────────────────────────────

void OcOutputsHfTab::syncFromMatrix()
{
    if (!m_ocMatrix) { return; }

    m_syncing = true;

    // Sync RX / TX matrices
    for (int bi = 0; bi < kBandCount; ++bi) {
        auto band = bandFromPerBandStateSlot(bi);
        for (int pin = 0; pin < kAllPins; ++pin) {
            if (m_rxPins[bi][pin]) {
                m_rxPins[bi][pin]->setChecked(m_ocMatrix->pinEnabled(band, pin, false));
            }
            if (m_txPins[bi][pin]) {
                m_txPins[bi][pin]->setChecked(m_ocMatrix->pinEnabled(band, pin, true));
            }
        }
    }

    // Sync pin action checkboxes — one column active per pin row
    for (int pin = 0; pin < kAllPins; ++pin) {
        int activeAction = static_cast<int>(m_ocMatrix->pinAction(OcGroup::Hf, pin));
        for (int a = 0; a < kActionCount; ++a) {
            if (m_actionChecks[pin][a]) {
                m_actionChecks[pin][a]->setChecked(a == activeAction);
            }
        }
    }

    m_syncing = false;
}

// ── onMatrixChanged ───────────────────────────────────────────────────────────

void OcOutputsHfTab::onMatrixChanged()
{
    syncFromMatrix();
    // The live row follows the connection: a pin edit reaches the byte it
    // composes (and, on Protocol 2, is sent at once), which then arrives
    // here through bandOutputsChanged.
}

// ── onLiveStateChanged (Phase 3P-H Task 5b) ──────────────────────────────────

// Shows the OC byte the connection composed. Plan Task 14 fix wave: this
// no longer computes a byte from the matrix, a band and MOX; nothing is lit
// until a byte is known.
void OcOutputsHfTab::onLiveStateChanged()
{
    m_dxByte = m_model && m_model->bandOutputsKnown() ? std::max(0, m_model->dxOutputsByte()) : 0;
    if (!m_model || !m_model->bandOutputsKnown()) { setCurrentOcByte(0); return; }
    setCurrentOcByte(static_cast<quint8>(m_model->bandOutputsByte()));
}

// ── setCurrentOcByte / repaintLiveLeds (Phase 3P-H Task 5b) ──────────────────

void OcOutputsHfTab::setCurrentOcByte(quint8 byte)
{
    m_currentOcByte = byte;
    repaintLiveLeds();
}

bool OcOutputsHfTab::livePinLitForTest(int pin) const
{
    if (pin < 0 || pin >= kAllPins) { return false; }
    // Wire bit 1 is DX OUT 7 (OcMatrix::dxMaskFor).
    return OcMatrix::isDxPin(pin) ? (m_dxByte >> (pin - kPinCount + 1)) & 0x01
                                  : (m_currentOcByte >> pin) & 0x01;
}

void OcOutputsHfTab::repaintLiveLeds()
{
    for (int pin = 0; pin < kAllPins; ++pin) {
        if (!m_leds[pin]) { continue; }
        if (livePinLitForTest(pin)) {
            m_leds[pin]->setStyleSheet(QStringLiteral(
                "background: #00cc44;"
                "border: 1px solid #33dd55;"
                "border-radius: 6px;"));
        } else {
            m_leds[pin]->setStyleSheet(QStringLiteral(
                "background: rgba(255,255,255,0.1);"
                "border: 1px solid rgba(255,255,255,0.2);"
                "border-radius: 6px;"));
        }
    }
}

// ── Anvelina PRO III, DX OUT 7 to 10 ─────────────────────────────────────────

void OcOutputsHfTab::setDxPinsShown(bool shown)
{
    m_dxColumns.setShown(shown);
    for (QWidget* row : std::as_const(m_dxActionRows)) { row->setVisible(shown); }
    if (m_dxLamps) { m_dxLamps->setVisible(shown); }
    m_ampPins->setDxPinsShown(shown);
    showDxNames();
}

void OcOutputsHfTab::showDxNames()
{
    constexpr int kNameWidth = 92;
    int widest = 0;
    for (int pin = 0; pin < kAllPins; ++pin) {
        QLabel* const label = m_actionLabels[pin];
        if (label == nullptr) { continue; }
        if (OcMatrix::isDxPin(pin)) {
            const QString name = ocPinName(m_model, pin);
            const int out = ocDxOutput(pin);
            const QString own = m_model
                ? m_model->anvelinaDxOutputs().label(out).trimmed() : QString();
            const QString first = tr("DX OUT %1").arg(out);
            label->setText(own.isEmpty()
                ? first
                : first + QLatin1Char('\n')
                      + label->fontMetrics().elidedText(own, Qt::ElideRight, kNameWidth));
            label->setToolTip(name);
            if (m_leds[pin]) {
                m_leds[pin]->setToolTip(tr("%1: lit while the radio is told to switch it on").arg(name));
            }
            for (int bi = 0; bi < kBandCount; ++bi) {
                const QString band = bandLabel(bandFromPerBandStateSlot(bi));
                if (m_rxPins[bi][pin]) {
                    m_rxPins[bi][pin]->setToolTip(tr("%1 %2, band %3").arg(tr("RX"), name, band));
                }
                if (m_txPins[bi][pin]) {
                    m_txPins[bi][pin]->setToolTip(tr("%1 %2, band %3").arg(tr("TX"), name, band));
                }
            }
        }
        if (!label->parentWidget()->isHidden()) {
            widest = std::max(widest, label->sizeHint().width());
        }
    }
    // One width down the column, so the action boxes stay in line.
    for (QLabel* label : m_actionLabels) {
        if (label != nullptr) { label->setMinimumWidth(widest); }
    }
    if (m_actionPinHeader) { m_actionPinHeader->setMinimumWidth(widest); }
}

// ── onResetClicked ────────────────────────────────────────────────────────────

void OcOutputsHfTab::onResetClicked()
{
    if (!m_ocMatrix) { return; }

    auto reply = QMessageBox::question(
        this, tr("Reset OC defaults"),
        tr("Reset all OC pin assignments and TX pin actions to Thetis defaults?\n\n"
           "Every pin on this tab and the SWL tab will be cleared, the amp pins too."),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);

    if (reply == QMessageBox::Yes) {
        // The radio may have gone on the air while the question was open.
        if (!m_resetButton->isEnabled()) {
            QMessageBox::information(this, tr("Reset OC defaults"),
                                     tr("%1 Nothing was reset.").arg(m_resetButton->toolTip()));
            return;
        }
        m_ocMatrix->resetDefaults();  // fires changed() → syncFromMatrix()
    }
}

// ── Test seams ───────────────────────────────────────────────────────────────

bool OcOutputsHfTab::rxPinCheckedForTest(int bandIdx, int pin) const
{
    if (bandIdx < 0 || bandIdx >= kBandCount) { return false; }
    if (pin < 0 || pin >= kAllPins) { return false; }
    auto* cb = m_rxPins[bandIdx][pin];
    return cb ? cb->isChecked() : false;
}

bool OcOutputsHfTab::txPinCheckedForTest(int bandIdx, int pin) const
{
    if (bandIdx < 0 || bandIdx >= kBandCount) { return false; }
    if (pin < 0 || pin >= kAllPins) { return false; }
    auto* cb = m_txPins[bandIdx][pin];
    return cb ? cb->isChecked() : false;
}

void OcOutputsHfTab::setTransmitPermitted(bool permitted, const QString& reason)
{
    for (QWidget* w : std::as_const(m_transmitWidgets)) {
        HardwareTransmitGate::apply(w, permitted, reason);
    }
}

void OcOutputsHfTab::setTransmitPinsPermitted(bool permitted, const QString& reason)
{
    HardwareTransmitGate::apply(m_txGroup, permitted, reason);
    m_ampPins->setTransmitPermitted(permitted, reason);
}

void OcOutputsHfTab::setResetPermitted(bool permitted, const QString& reason)
{
    HardwareTransmitGate::apply(m_resetButton, permitted, reason);
}

void OcOutputsHfTab::setPinActionsPermitted(bool permitted, const QString& reason)
{
    HardwareTransmitGate::apply(m_actionGroup, permitted, reason);
}

void OcOutputsHfTab::setPennyExtCtrlPermitted(bool permitted, const QString& reason)
{
    HardwareTransmitGate::apply(m_pennyExtCtrl, permitted, reason);
}

} // namespace NereusSDR
