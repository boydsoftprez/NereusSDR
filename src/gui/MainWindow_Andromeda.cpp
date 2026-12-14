// SPDX-License-Identifier: GPL-3.0-or-later
#include "MainWindow.h"
#include "SpectrumWidget.h"
#include "gui/hotkeys/HotKeyDispatcher.h"
#include "gui/hotkeys/MainWindowHotKeyTargets.h"
#include "gui/hotkeys/devices/AndromedaPanel.h"
#include "core/ControlRanges.h"
#include "core/hotkeys/HotKeyActionList.h"
#include "core/P2RadioConnection.h"
#include "gui/widgets/StatusToast.h"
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
    QSet<int> down;
};

const std::array<QStringList, 7> kSoftKeys{{
    {"Next", "Noise reduction", "Noise blanker", "Auto notch", "Mute", "Band stack", "Lock", "CTUN"},
    {"Next", "Filter previous", "Filter next", "Mode previous", "Mode next", "Mute", "Receiver", "CTUN"},
    {"Next", "Band previous", "Band next", "Band stack", "Swap VFO", "Step smaller", "Step larger", "Center"},
    {"Next", "TX setup", "", "", "MOX", "TUNE", "", ""},
    {"Next", "Center", "Zoom in", "Zoom out", "Display setup", "CTUN", "", ""},
    {"Next", "Audio setup", "Mute", "Volume down", "Volume up", "", "", ""},
    {"Next", "Setup", "Receiver", "Filter next", "Audio setup", "Display setup", "", ""}
}};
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
        } else {
            press(QStringLiteral("tx.hold"));
        }
    };
    const auto tune = [this, state, press, releaseHostedTune] {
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
        if (m_shuttingDown || !m_radioModel->isConnected() || !m_hotKeyDispatcher->enabled()) { return; }
        if (kind == 2 && value == 1) {
            if (state->down.contains(number)) { return; }
            state->down.insert(number);
        }
        const QString assigned = panel->binding(kind, number, kind == 2 ? value : (value > 0 ? 1 : -1));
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
        if (panel->isSaturnPanel()) {
            if (kind == 2 && number >= 27 && number <= 38) {
                // PB 38 is labelled LF/MF. It has no single ham-band target.
                if (number < 38 && value == 1 && mayChangeSlice && !slice->locked()) {
                    if (const auto limits = hamBandRangeHz(AndromedaPanel::saturnBand(number))) {
                        m_hotKeyTargets->tuneTo(slice, (limits->first + limits->second) / 2.0);
                    }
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
            } else if (mayChangeSlice && number == 9) {
                slice->setRitHz(adjustedRitXitHz(slice->ritHz(), value));
            } else if (mayChangeSlice && number == 10) {
                slice->setXitHz(adjustedRitXitHz(slice->xitHz(), value));
            } else if (number == 11) {
                if (state->multifunction == 0) {
                    turn(QStringLiteral("volume.up"), QStringLiteral("volume.down"), value);
                } else if (state->multifunction == 1) {
                    turn(QStringLiteral("tune.up"), QStringLiteral("tune.down"), value);
                } else if (pan) {
                    pan->zoomBy(value > 0 ? 0.8 : 1.25);
                }
            } else if (number == 12 && transmitControlsPermitted()) {
                auto& tx = m_radioModel->transmitModel();
                tx.setPower(std::clamp(tx.power() + value, 0,
                    rfPowerSliderMaxFor(m_radioModel->hardwareProfile().model)));
            }
            return;
        }
        const auto toggleCtun = [pan, mayChangeSlice] {
            if (pan && mayChangeSlice) { pan->setCtunEnabled(!pan->ctunEnabled()); }
        };
        if (value == 2) {
            if (number == 31 || number == 34) {
                notice(tr("Andromeda · Mode: 31 next, 34 previous"));
            } else if (number == 32 || number == 35) {
                notice(tr("Andromeda · Filter: 32 next, 35 previous"));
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
                state->menu = (state->menu + 1) % kSoftKeys.size();
                notice(tr("Andromeda softkeys · %1").arg(kSoftKeys.at(state->menu).join(QStringLiteral(" | "))));
            } else if (keys.contains(action)) {
                press(keys.value(action));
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
            }
            return;
        }
        if (state->shift && number >= 30 && number <= 41 && mayChangeSlice && !slice->locked()) {
            // Frequencies come from NereusSDR's band definitions rather than
            // the source application's MHz-valued VFO model.
            const Band band = bandFromUiIndex(number - 30);
            if (const auto limits = hamBandRangeHz(band)) {
                m_hotKeyTargets->tuneTo(slice, (limits->first + limits->second) / 2.0);
                return;
            }
        }
        switch (number) {
        case 1: press(QStringLiteral("mute"), QLatin1Char('A')); break;
        case 3: press(QStringLiteral("mute"), QLatin1Char('B')); break;
        case 5:
            if (mayChangeSlice) {
                const auto preset = FilterPresetStore::defaultPreset(slice->dspMode(), 0);
                slice->setFilter(preset.low, preset.high);
            }
            break;
        case 9:
            if (mayChangeSlice) { slice->setRitHz(0); slice->setXitHz(0); }
            break;
        case 11:
            state->multifunction = (state->multifunction + 1) % 3;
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
        case 43: press(QStringLiteral("slice.next")); break;
        case 44: press(QStringLiteral("slice.lock")); break;
        case 45: toggleCtun(); break;
        case 47: mox(); break;
        case 48: tune(); break;
        default: break;
        }
    });
}
} // namespace NereusSDR
