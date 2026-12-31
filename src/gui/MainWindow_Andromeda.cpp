// SPDX-License-Identifier: GPL-3.0-or-later
// Ported from Thetis source:
//   Project Files/Source/Console/Andromeda/Andromeda.cs [v2.10.3.15]
//   Rev 5F assignments and softkey order. Routing and ownership are NereusSDR's.
// Modification history (NereusSDR):
//   2026-12-17 - Andromeda button mapping by Sigi (DH1KLM).
//   2026-12-18 - Preserve assigned gestures, guard dial and drive changes and
//                 mark unsupported keys. J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-26 - MOX and TUNE end a PA gain calibration. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
// --- From Andromeda.cs ---
//=================================================================
// Andromeda.cs
//=================================================================
// Thetis is a C# implementation of a Software Defined Radio.
// Copyright (C) 2019-2026  Laurence Barker, G8NJJ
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
// The author can be reached by email at  
//
// laurence@nicklebyhouse.co.uk
//=================================================================

#include "MainWindow.h"
#include "SpectrumWidget.h"
#include "gui/hotkeys/HotKeyDispatcher.h"
#include "gui/hotkeys/MainWindowHotKeyTargets.h"
#include "gui/hotkeys/devices/AndromedaPanel.h"
#include "core/LogCategories.h"
#include "core/ControlRanges.h"
#include "core/StepAttenuatorFacade.h"
#include "core/hotkeys/HotKeyActionList.h"
#include "core/P2RadioConnection.h"
#include "gui/widgets/StatusToast.h"
#include "gui/containers/ContainerButtonDispatcher.h"
#include "gui/containers/ContainerWidget.h"
#include <QActionGroup>
#include <QMenu>
#include <QCursor>
#include "gui/multidevice/TakeTransmitDialog.h"
#include "models/FilterPresetStore.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <QHash>
#include <QSet>
#include <QTimer>
#include <algorithm>
#include <array>
#include <memory>

namespace NereusSDR {
namespace {
const HotKeySource kAndromedaSource{HotKeySourceKind::Knob, QStringLiteral("Andromeda")};

// Match the offset limits in RxApplet's RIT and XIT controls.
constexpr int kRitXitLimitHz = 10'000;
constexpr int kRitXitStepHz = 10;

int adjustedRitXitHz(int hz, int steps)
{
    const qint64 proposedHz = qint64(hz) + qint64(steps) * kRitXitStepHz;
    return static_cast<int>(std::clamp<qint64>(proposedHz, -kRitXitLimitHz, kRitXitLimitHz));
}

struct PanelState {
    bool shift{};
    bool tuneOwned{};
    int menu{};
    int multifunction{};
    bool selectingMultifunction{};
    QSet<int> down;
};

// From Thetis Andromeda.cs:1775-1854 [v2.10.3.15]
// create the menus, in groups of 8
// "" reserves a physical key whose action NereusSDR does not provide.
// numerical parameter only for "menu" entries - points to next
const std::array<QStringList, 8> kSoftKeys{{
    // menu 1 - quick access
    {"Quick Menu", "Noise reduction", "Noise blanker", "Spectral noise blanker", "Auto notch", "AGC step", "Atten step", ""},
    // menu 2 - RX
    {"RX Menu", "Diversity", "Diversity form", "", "Filter form", "Mute", "", ""},
    // menu 3 - VFO
    {"VFO Menu", "Band form", "Mode form", "Bandstack form", "Swap VFO", "Tune step form", "Band stack", ""},
    // menu 4 - TX
    {"TX Menu", "TX setup", "PureSignal form", "PureSignal", "MOX", "TUNE", "PS two tone", ""},
    // menu 5 - display
    {"Display Menu", "", "", "", "Center", "Display setup", "Zoom", ""},
    // menu 6 - audio
    {"Audio Menu", "", "", "", "Audio setup", "VAC1", "VAC2", ""},
    // menu 7 - setup
    {"Setup Menu", "Duplex", "TX monitor", "", "", "", "Setup", "Extended Menu"},
    // menu 8 - extended / test
    {"Test Menu", "", "", "Filter next", "Filter previous", "Band next", "Band previous", ""}
}};

QString menuLegend(int menu)
{
    QStringList keys = kSoftKeys.at(menu);
    for (QString& key : keys) {
        if (key.isEmpty()) { key = QStringLiteral("–"); }
    }
    return keys.join(QStringLiteral(" | "));
}
}

void MainWindow::setupAndromedaPanel()
{
    if (m_andromedaPanel) { return; }
    m_andromedaPanel = std::make_unique<AndromedaPanel>(this);
    auto* panel = m_andromedaPanel.get();
    auto state = std::make_shared<PanelState>();
    // Keep connection work queued on older Qt 6 builds too. Copy the
    // current port here so the worker never reads a GUI-owned panel.
    const auto queuePanelPort = [this](quint16 port) {
        if (auto* p2 = qobject_cast<P2RadioConnection*>(m_radioModel->connection())) {
            QMetaObject::invokeMethod(p2, [p2, port] {
                p2->setFrontPanelCatPort(port);
            }, Qt::QueuedConnection);
        }
    };
    connect(panel, &AndromedaPanel::tcpListeningPortChanged, this, queuePanelPort);
    const auto followRadio = [this, panel, queuePanelPort] {
        const bool connected = m_radioModel->isConnected();
        panel->setRadioAddress(connected ? m_radioModel->currentRadioInfo().address : QHostAddress{});
        if (connected) {
            queuePanelPort(panel->tcpListeningPort());
        }
    };
    connect(m_radioModel, &RadioModel::connectionStateChanged, panel, followRadio);
    connect(m_radioModel, &RadioModel::currentRadioChanged, panel, followRadio);
    followRadio();
    const auto releaseHostedTune = [this] {
        const QPointer<DesktopStationController> controller(m_desktopStationController);
        if (!controller) { return; }
        QPointer<TakeTransmitDialog> question;
        if (controller->panelTunePending()) { question = m_desktopTakeDialog; }
        controller->releasePanelTune();
        if (question) { question->close(); }
    };
    const auto releasePanel = [this, state, releaseHostedTune] {
        const QPointer<MainWindow> self(this);
        const bool localTune = state->tuneOwned;
        *state = PanelState{};
        releaseHostedTune();
        if (!self) { return; }
        m_hotKeyDispatcher->releaseAll(kAndromedaSource);
        if (self && localTune && m_radioModel->transmitModel().isTune()) {
            m_radioModel->setTune(false);
        }
    };
    connect(panel, &AndromedaPanel::panelLost, this, releasePanel);
    connect(m_radioModel, &RadioModel::connectionStateChanged, panel, [this, releasePanel] {
        if (!m_radioModel->isConnected()) { releasePanel(); }
    });
    connect(&m_radioModel->transmitModel(), &TransmitModel::tuneChanged, panel, [state](bool on) {
        if (!on) { state->tuneOwned = false; }
    });

    auto* indicators = new QTimer(panel);
    indicators->setInterval(200);
    connect(indicators, &QTimer::timeout, panel, [this, panel, state] {
        const auto* slice = m_hotKeyTargets->windowSlice();
        const auto* pan = activeSpectrumWidget();
        panel->setIndicator(1, m_radioModel->transmitModel().isMox());
        panel->setIndicator(3, m_radioModel->transmitModel().isTune());
        panel->setIndicator(6, state->shift);
        panel->setIndicator(7, pan && pan->ctunEnabled());
        panel->setIndicator(8, slice && slice->ritEnabled());
        panel->setIndicator(9, slice && slice->xitEnabled());
        panel->setIndicator(10, slice && slice->sliceIndex() == 1);
        panel->setIndicator(11, slice && slice->locked());
    });
    indicators->start();

    const auto press = [this](const QString& action, QChar target = {}) {
        m_hotKeyDispatcher->press(action, kAndromedaSource, target);
    };
    const auto turn = [this](const QString& up, const QString& down, int steps, QChar target = {}) {
        m_hotKeyDispatcher->turn(up, down, steps, kAndromedaSource, target);
    };
    const auto mox = [this, press] {
        if (m_hotKeyDispatcher->holdsTransmit(kAndromedaSource)) {
            m_hotKeyDispatcher->release(QStringLiteral("tx.hold"), kAndromedaSource);
        } else if (m_hotKeyDispatcher->endCalibration()) {
            // The press is used up, whenever it was made.
        } else if (m_hotKeyDispatcher->pressMayBeOld()) {
            // A toggle, and no release follows: an old press never keys.
            qCInfo(lcHotKeys) << "Front panel MOX not run: the window was held up when it was pressed";
        } else {
            press(QStringLiteral("tx.hold"));
        }
    };
    const auto tune = [this, state, press, releaseHostedTune] {
        // Before the TUNE of the calibration is taken for somebody else's.
        if (m_hotKeyDispatcher->endCalibration()) { return; }
        const bool wasOn = m_radioModel->transmitModel().isTune();
        if (desktopHosting()) {
            if (m_desktopStationController->panelTunePending()) {
                releaseHostedTune();
                return;
            }
            if (wasOn && !desktopOwnsTransmit()) { return; }
            const QPointer<MainWindow> self(this);
            m_dispatchingPanelTune = true;
            press(QStringLiteral("tx.tune"));
            if (self) { m_dispatchingPanelTune = false; }
            return;
        }
        if (wasOn && !state->tuneOwned) { return; }
        press(QStringLiteral("tx.tune"));
        state->tuneOwned = !wasOn && m_radioModel->transmitModel().isTune();
    };
    const auto notice = [this](const QString& text) { showToast(text, ToastSeverity::Info, 4000); };
    const auto copy = [this](bool toA, bool toB) {
        auto* a = m_radioModel->sliceById(0);
        auto* b = m_radioModel->sliceById(1);
        if (!a || !b || !m_hotKeyTargets->sliceRefusal(a).isEmpty()
            || !m_hotKeyTargets->sliceRefusal(b).isEmpty()) { return; }
        const double first = a->frequency();
        if (toA && !m_hotKeyTargets->tuneTo(a, b->frequency())) { return; }
        if (toB) { m_hotKeyTargets->tuneTo(b, first); }
    };
    connect(panel, &AndromedaPanel::control, this,
        [this, panel, state, press, turn, mox, tune, notice, copy](int kind, int number, int value) {
        if (kind == 2 && value == 0) { state->down.remove(number); return; }
        if (kind != 2 && value == 0) { return; }
        if (m_shuttingDown || !m_hotKeyDispatcher->enabled()) { return; }
        const QString assigned = panel->binding(kind, number, kind == 2 ? value : (value > 0 ? 1 : -1));
        if (!m_radioModel->isConnected()) {
            if (assigned.isEmpty() && kind == 2 && value == 1 && !panel->isSaturnPanel() && number == 46
                && m_actConnect && m_actConnect->isEnabled()) {
                m_actConnect->trigger();
            }
            return;
        }
        if (kind == 2 && value == 1) {
            if (state->down.contains(number)) { return; }
            state->down.insert(number);
        }
        if (!assigned.isEmpty()) {
            if (const auto* action = HotKeyActionList::find(assigned);
                action && action->gesture != HotKeyGesture::Hold
                && (kind == 2 || action->gesture == HotKeyGesture::Turn)) {
                if (kind == 2) {
                    if (assigned == QLatin1String("tx.mox")) { mox(); }
                    else if (assigned == QLatin1String("tx.tune")) { tune(); }
                    else { press(assigned); }
                } else {
                    turn(assigned, assigned, std::abs(value));
                }
            }
            return;
        }
        auto* slice = m_hotKeyTargets->windowSlice();
        auto* pan = activeSpectrumWidget();
        const bool mayChangeSlice = slice && m_hotKeyTargets->sliceRefusal(slice).isEmpty();
        // From Thetis Andromeda.cs:2619-2645 [v2.10.3.15] (zero-based grid).
        // Explicit NereusSDR bindings take precedence over the shifted default.
        // A shifted keypad press is an explicit band selection, not VFO tuning.
        if (!panel->isSaturnPanel() && kind == 2 && value == 1
            && state->shift && number >= 30 && number <= 41) {
            if (mayChangeSlice && !slice->locked()) {
                pressBand(slice, bandFromUiIndex(number - 30), Qt::NoModifier);
            }
            return;
        }
        if (panel->isSaturnPanel()) {
            if (kind == 2 && number >= 27 && number <= 38) {
                // PB 38 is labelled LF/MF. It has no single ham-band target.
                if (number < 38 && value == 1 && mayChangeSlice && !slice->locked()) {
                    pressBand(slice, AndromedaPanel::saturnBand(number), Qt::NoModifier);
                }
                return;
            }
            number = AndromedaPanel::standardControlNumber(true, kind, number);
            if (kind != 0 && number == 0) { return; }
        }
        if (kind == 0) {
            turn(QStringLiteral("tune.up"), QStringLiteral("tune.down"), value);
            return;
        }
        if (kind == 1) {
            if (number == 1 || number == 3) {
                turn(QStringLiteral("volume.up"), QStringLiteral("volume.down"), value,
                     number == 1 ? QLatin1Char('A') : QLatin1Char('B'));
            } else if (number == 2 || number == 4) {
                auto* target = m_radioModel->sliceById(number == 2 ? 0 : 1);
                if (target && m_hotKeyTargets->sliceRefusal(target).isEmpty()) {
                    const qint64 deltaDb = qint64(value) * ControlRanges::kAgcThresholdStepDb;
                    target->setAgcThreshold(static_cast<int>(std::clamp<qint64>(
                        target->agcThreshold() + deltaDb, ControlRanges::kAgcThresholdMinDb,
                        ControlRanges::kAgcThresholdMaxDb)));
                }
            } else if (mayChangeSlice && number == 5) {
                slice->setFilter(slice->filterLow(), slice->filterHigh() + value * 50);
            } else if (mayChangeSlice && number == 6) {
                slice->setFilter(slice->filterLow() + value * 50, slice->filterHigh());
            } else if (number == 7 || number == 8) {
                // From Thetis Andromeda.cs:1704-1705 [v2.10.3.15]
                // 7A: diversity gain
                // 7B: diversity phase
                // Use the slice's dB and degree controls, independent of the tuner.
                if (auto* target = m_radioModel->diversityTargetSlice();
                    target && m_hotKeyTargets->sliceRefusal(target).isEmpty()) {
                    if (number == 7) { target->setDiversityGainDb(target->diversityGainDb() + value * 0.1); }
                    else { target->setDiversityPhaseDeg(target->diversityPhaseDeg() + value); }
                }
            } else if (mayChangeSlice && number == 9) {
                slice->setRitHz(adjustedRitXitHz(slice->ritHz(), value));
            } else if (mayChangeSlice && number == 10) {
                slice->setXitHz(adjustedRitXitHz(slice->xitHz(), value));
            } else if (number == 11) {
                if (state->selectingMultifunction) {
                    state->multifunction = std::clamp(state->multifunction + value, 0, 2);
                    notice(tr("Andromeda encoder · %1").arg(QStringList{tr("Volume"), tr("VFO"), tr("Zoom")}.at(state->multifunction)));
                } else if (state->multifunction == 0) {
                    turn(QStringLiteral("volume.up"), QStringLiteral("volume.down"), value);
                } else if (state->multifunction == 1) {
                    turn(QStringLiteral("tune.up"), QStringLiteral("tune.down"), value);
                } else if (pan) {
                    pan->zoomBy(value > 0 ? 0.8 : 1.25);
                }
            } else if (number == 12 && windowHoldsTransmit()
                       && transmitControlsPermitted() && transmitSettingsPermitted()) {
                auto& tx = m_radioModel->transmitModel();
                tx.setPower(std::clamp(tx.power() + value, 0,
                    rfPowerSliderMaxFor(m_radioModel->hardwareProfile().model)));
            }
            return;
        }
        const auto toggleCtun = [pan, mayChangeSlice] {
            if (pan && mayChangeSlice) { pan->setCtunEnabled(!pan->ctunEnabled()); }
        };
        const bool softKey = number >= 21 && number <= 28 && value == 1;
        const QString softAction = softKey ? kSoftKeys.at(state->menu).at(number - 21) : QString();
        // From Thetis Andromeda.cs:4114-4136 [v2.10.3.15] — use the current slice's menus.
        if (value == 2 || softAction == QLatin1String("Mode form") || softAction == QLatin1String("Filter form")) {
            if (number == 31 || number == 34 || softAction == QLatin1String("Mode form")) {
                if (mayChangeSlice && m_modeActionGroup) {
                    auto* menu = new QMenu(this);
                    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
                    menu->setToolTipsVisible(true);
                    menu->addActions(m_modeActionGroup->actions());
                    menu->popup(QCursor::pos());
                }
            } else if (number == 32 || number == 35 || softAction == QLatin1String("Filter form")) {
                if (mayChangeSlice && m_radioModel->filterPresetStore()) {
                    auto* menu = new QMenu(this);
                    connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
                    const QPointer<SliceModel> target(slice);
                    for (const auto& preset : m_radioModel->filterPresetStore()->presetsForMode(slice->dspMode())) {
                        menu->addAction(preset.name, this, [this, target, preset] {
                            if (target && m_hotKeyTargets->sliceRefusal(target).isEmpty()) {
                                target->setFilter(preset.low, preset.high);
                            }
                        });
                    }
                    menu->popup(QCursor::pos());
                }
            }
            return;
        }
        if (number >= 21 && number <= 28) {
            const QString action = kSoftKeys.at(state->menu).at(number - 21);
            static const QHash<QString, QString> keys{
                {"Noise reduction", "nr.toggle"}, {"Noise blanker", "nb.toggle"}, {"Auto notch", "anf.toggle"},
                {"Mute", "mute"}, {"Band stack", "bandstack.next"}, {"Lock", "slice.lock"},
                {"Filter previous", "filter.previous"}, {"Filter next", "filter.next"},
                {"Mode previous", "mode.previous"}, {"Mode next", "mode.next"},
                {"Receiver", "slice.next"}, {"Band previous", "band.previous"}, {"Band next", "band.next"},
                {"Step smaller", "step.smaller"}, {"Step larger", "step.larger"},
                {"Zoom in", "zoom.in"}, {"Zoom out", "zoom.out"}, {"Volume down", "volume.down"}, {"Volume up", "volume.up"}
            };
            if (number == 21) {
                state->menu = state->menu >= 6 ? 0 : state->menu + 1;
                notice(tr("Andromeda softkeys · %1").arg(menuLegend(state->menu)));
            } else if (action == QLatin1String("Extended Menu")) {
                state->menu = 7;
                notice(tr("Andromeda softkeys · %1").arg(menuLegend(state->menu)));
            } else if (keys.contains(action)) {
                press(keys.value(action));
            } else if (action == QLatin1String("Diversity form")) {
                openDiversityDialog();
            } else if (action == QLatin1String("Diversity")) {
                if (auto* target = m_radioModel->diversityTargetSlice();
                    target && m_hotKeyTargets->sliceRefusal(target).isEmpty()) {
                    target->setDiversityEnabled(!target->diversityEnabled());
                }
            } else if (action == QLatin1String("Spectral noise blanker") && mayChangeSlice) {
                slice->setSnbEnabled(!slice->snbEnabled());
            } else if (action == QLatin1String("AGC step") && mayChangeSlice) {
                // From Thetis Andromeda.cs:3757-3772 [v2.10.3.15]
                // step the AGC setting
                const auto next = slice->agcMode() == AGCMode::Custom ? AGCMode::Off
                    : static_cast<AGCMode>(static_cast<int>(slice->agcMode()) + 1);
                slice->setAgcMode(next);
            } else if (action == QLatin1String("Atten step") && mayChangeSlice) {
                if (auto* att = m_radioModel->stepAttFacade()) {
                    const int current = att->attenuationDbForSlice(slice->sliceIndex());
                    // From Thetis Andromeda.cs:3710-3729 [v2.10.3.15]
                    // step the attenuation value in 6dB steps
                    constexpr int kStepDb = 6;
                    constexpr int kLastDb = 30;
                    const int nextDb = current >= kLastDb ? 0 : (std::max(0, current) / kStepDb + 1) * kStepDb;
                    att->setAttenuationDbForSlice(slice->sliceIndex(), nextDb);
                }
            } else if (action == QLatin1String("Band form") && mayChangeSlice && !slice->locked()) {
                auto* menu = new QMenu(this);
                connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
                const QPointer<SliceModel> target(slice);
                for (int i = 0; i < 12; ++i) {
                    const Band band = bandFromUiIndex(i);
                    menu->addAction(bandLabel(band), this, [this, target, band] {
                        if (target && !target->locked() && m_hotKeyTargets->sliceRefusal(target).isEmpty()) {
                            pressBand(target, band, Qt::NoModifier);
                        }
                    });
                }
                menu->popup(QCursor::pos());
            } else if (action == QLatin1String("Tune step form") && mayChangeSlice) {
                auto* menu = new QMenu(this);
                connect(menu, &QMenu::aboutToHide, menu, &QObject::deleteLater);
                const QPointer<SliceModel> target(slice);
                for (const auto& step : kTuneStepList) {
                    menu->addAction(QString::fromLatin1(step.name), this, [this, target, step] {
                        if (target && m_hotKeyTargets->sliceRefusal(target).isEmpty()) { target->setStepHz(step.stepHz); }
                    });
                }
                menu->popup(QCursor::pos());
            } else if (action == QLatin1String("Zoom") && pan) {
                pan->zoomBy(0.8);
            } else if (action == QLatin1String("Bandstack form")) {
                press(QStringLiteral("bandstack.panel"));
            } else if (action == QLatin1String("PureSignal form")) {
                openPureSignalDialog();
            } else if (action == QLatin1String("PS two tone")) {
                press(QStringLiteral("tx.twotone"));
            } else if (action == QLatin1String("PureSignal") || action == QLatin1String("Duplex")
                       || action == QLatin1String("TX monitor") || action == QLatin1String("VAC1")
                       || action == QLatin1String("VAC2")) {
                using Id = OtherButtonItem::ButtonId;
                const QHash<QString, Id> buttons{{"PureSignal", Id::PsA}, {"Duplex", Id::Dup},
                    {"TX monitor", Id::Mon}, {"VAC1", Id::Vac1}, {"VAC2", Id::Vac2}};
                if (m_containerButtons) {
                    const auto reason = m_containerButtons->click(buttons.value(action), ContainerWidget::kFirstRxSource);
                    if (!reason.isEmpty()) { notice(reason); }
                }
            } else if (action == QLatin1String("CTUN")) {
                toggleCtun();
            } else if (action == QLatin1String("Swap VFO")) {
                copy(true, true);
            } else if (action == QLatin1String("Center") && pan) {
                pan->recenterOnVfo();
            } else if (action == QLatin1String("MOX")) {
                mox();
            } else if (action == QLatin1String("TUNE")) {
                tune();
            } else if (action == QLatin1String("Setup")) {
                openSetupAtPage(QStringLiteral("Keyboard"));
            } else if (action == QLatin1String("Audio setup")) {
                openSetupAtPage(QStringLiteral("Audio Devices"));
            } else if (action == QLatin1String("Display setup")) {
                openSetupAtPage(QStringLiteral("Colors & Theme"));
            } else if (action == QLatin1String("TX setup")) {
                openSetupAtPage(QStringLiteral("TX Profile"));
            } else if (action.isEmpty()) {
                notice(tr("Andromeda · F%1 is unavailable in this menu").arg(number - 20));
            } else {
                notice(tr("Andromeda · %1 is unavailable").arg(action));
            }
            return;
        }
        // From Thetis Andromeda.cs:1641-1690 [v2.10.3.15] — physical button numbers.
        switch (number) {
        case 1: press(QStringLiteral("mute"), QLatin1Char('A')); break;
        case 3: press(QStringLiteral("mute"), QLatin1Char('B')); break;
        case 5:
            if (mayChangeSlice) {
                const auto preset = FilterPresetStore::defaultPreset(slice->dspMode(), 0);
                slice->setFilter(preset.low, preset.high);
            }
            break;
        case 7:
            if (auto* target = m_radioModel->diversityTargetSlice();
                target && m_hotKeyTargets->sliceRefusal(target).isEmpty()) {
                target->setDiversityEnabled(!target->diversityEnabled());
            }
            break;
        case 9:
            if (mayChangeSlice) { slice->setRitHz(0); slice->setXitHz(0); }
            break;
        case 11:
            state->selectingMultifunction = !state->selectingMultifunction;
            notice(tr("Andromeda encoder · %1").arg(QStringList{tr("Volume"), tr("VFO"), tr("Zoom")}.at(state->multifunction)));
            break;
        case 29: state->shift = !state->shift; break;
        case 30: press(QStringLiteral("band.next")); break;
        case 31: press(QStringLiteral("mode.next")); break;
        case 32: press(QStringLiteral("filter.next")); break;
        case 33: press(QStringLiteral("band.previous")); break;
        case 34: press(QStringLiteral("mode.previous")); break;
        case 35: press(QStringLiteral("filter.previous")); break;
        case 36: copy(false, true); break;
        case 37: copy(true, false); break;
        case 38:
            // Split in a slice-based radio selects the other receiver for TX.
            if (slice && transmitControlsPermitted()) {
                auto* other = m_hotKeyTargets->sliceByLetter(slice->sliceLetter() == QLatin1Char('A')
                    ? QLatin1Char('B') : QLatin1Char('A'));
                if (other) { requestTransmitSlice(slice->isTxSlice() ? other->sliceIndex() : slice->sliceIndex()); }
            }
            break;
        case 42:
            // From Thetis Andromeda.cs:3606-3623 [v2.10.3.15]
            // step off-RIT-XIT
            if (mayChangeSlice) {
                const bool rit = slice->ritEnabled();
                const bool xit = slice->xitEnabled();
                slice->setRitEnabled(!rit && !xit);
                slice->setXitEnabled(rit);
            }
            break;
        case 43:
            if (slice) {
                if (auto* target = m_hotKeyTargets->sliceByLetter(slice->sliceLetter() == QLatin1Char('A')
                        ? QLatin1Char('B') : QLatin1Char('A'))) {
                    selectSliceForWindow(target->sliceIndex());
                }
            }
            break;
        case 44: press(QStringLiteral("slice.lock")); break;
        case 45: toggleCtun(); break;
        case 46:
            if (m_actDisconnect && m_actDisconnect->isEnabled()) { m_actDisconnect->trigger(); }
            break;
        case 47: mox(); break;
        case 48: tune(); break;
        case 49:
            if (m_containerButtons) {
                const auto reason = m_containerButtons->click(OtherButtonItem::ButtonId::PsA, ContainerWidget::kFirstRxSource);
                if (!reason.isEmpty()) { notice(reason); }
            }
            break;
        case 50: press(QStringLiteral("tx.twotone")); break;
        default: break;
        }
    });
}
} // namespace NereusSDR
