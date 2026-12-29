// =================================================================
// src/gui/plugins/FxPanel.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See FxPanel.h.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 8). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-21 - Receive plugins phase 2: the controls work in a remote window, and
//                 follow the Core's values.
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
//   2026-12-27 - A remote window does not point at a window it cannot open;
//                 Reset goes to the plugin's defaults, and is off without one.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "gui/plugins/FxPanel.h"

#include "core/plugins/AudioPlugin.h"
#include "gui/plugins/PluginWindows.h"
#include "gui/widgets/DspParamPopup.h"
#include "models/RadioModel.h"
#include "models/RxPluginController.h"
#include "models/SliceModel.h"

#include <QCheckBox>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSlider>
#include <QVBoxLayout>

#include <cmath>
#include <memory>
#include <optional>

namespace NereusSDR::FxPanel {

namespace {

QString tr(const char* text)
{
    return QCoreApplication::translate("FxPanel", text);
}

} // namespace

void populate(DspParamPopup* popup, RadioModel* model, SliceModel* slice,
              std::function<void()> openChooser, std::function<void()> openSetup)
{
    RxPluginController* plugins = model != nullptr ? model->rxPlugins() : nullptr;
    QPointer<SliceModel> guard(slice);

    // Header: what is chosen, and why it is not running when it is not.
    auto* header = new QWidget(popup);
    auto* hl = new QVBoxLayout(header);
    hl->setContentsMargins(0, 0, 0, 0);
    hl->setSpacing(4);
    const QString name = slice->rxPluginName();
    auto* title = new QLabel(header);
    title->setWordWrap(true);
    if (slice->rxPluginId().isEmpty()) {
        title->setText(tr("No plugin chosen."));
    } else if (slice->rxPluginVendor().isEmpty()) {
        title->setText(name.isEmpty() ? tr("A plugin") : name);
    } else {
        title->setText(QStringLiteral("%1 (%2)").arg(name, slice->rxPluginVendor()));
    }
    hl->addWidget(title);
    if (!slice->rxPluginStatusText().isEmpty()) {
        auto* why = new QLabel(slice->rxPluginStatusText(), header);
        why->setWordWrap(true);
        hl->addWidget(why);
    }

    auto* row = new QHBoxLayout;
    auto* change = new QPushButton(slice->rxPluginId().isEmpty() ? tr("Choose...") : tr("Change..."),
                                   header);
    change->setObjectName(QStringLiteral("fxChange"));
    QObject::connect(change, &QPushButton::clicked, popup, [popup, openChooser]() {
        popup->close();
        if (openChooser) { openChooser(); }
    });
    row->addWidget(change);
    if (!slice->rxPluginId().isEmpty()) {
        auto* remove = new QPushButton(tr("Remove"), header);
        remove->setObjectName(QStringLiteral("fxRemove"));
        QObject::connect(remove, &QPushButton::clicked, popup, [popup, plugins, guard]() {
            popup->close();
            if (plugins != nullptr && guard) { plugins->clear(guard.data()); }
        });
        row->addWidget(remove);
    }
    hl->addLayout(row);

    AudioPlugin* plugin = plugins != nullptr ? plugins->plugin(slice) : nullptr;
    PluginWindows* windows = PluginWindows::forModel(model);
    if (plugin != nullptr && windows != nullptr) {
        const QString reason = windows->cannotOpenReason(slice);
        auto* open = new QPushButton(tr("Open window"), header);
        open->setObjectName(QStringLiteral("fxOpenWindow"));
        open->setEnabled(reason.isEmpty());
        open->setToolTip(reason);
        QObject::connect(open, &QPushButton::clicked, popup, [popup, windows, guard]() {
            popup->close();
            if (guard) { windows->open(guard.data()); }
        });
        hl->addWidget(open);
    }
    popup->addWidget(header);

    const QVector<PluginControl> controls = plugins != nullptr ? plugins->controls(slice)
                                                               : QVector<PluginControl>();
    const bool running = plugin != nullptr || !controls.isEmpty();
    for (const PluginControl& control : controls) {
        const PluginParameter& p = control.parameter;
        const quint32 id = p.id;
        const QString label = p.unit.isEmpty() ? p.name : QStringLiteral("%1 (%2)").arg(p.name, p.unit);
        // When the operator last moved it here (see kEchoHoldMs).
        auto moved = std::make_shared<QElapsedTimer>();
        const auto held = [moved]() { return moved->isValid() && moved->elapsed() < kEchoHoldMs; };
        const auto now = [plugins, guard, id]() -> std::optional<PluginControl> {
            if (guard) {
                for (const PluginControl& c : plugins->controls(guard.data())) {
                    if (c.parameter.id == id) {
                        return c;
                    }
                }
            }
            return std::nullopt;
        };
        if (p.isSwitch) {
            QCheckBox* box = popup->addCheckbox(label, control.value >= 0.5f,
                                                [plugins, guard, id, moved](bool on) {
                moved->start();
                if (guard) { plugins->setParameter(guard.data(), id, on ? 1.0f : 0.0f); }
            }, p.defaultValue >= 0.5f);
            box->setObjectName(QStringLiteral("fxControl%1").arg(id));
            QObject::connect(plugins, &RxPluginController::controlsChanged, box, [box, held, now]() {
                const auto c = now();
                if (c && !held()) {
                    const QSignalBlocker block(box);
                    box->setChecked(c->value >= 0.5f);
                }
            });
            continue;
        }
        const int steps = p.stepCount > 1 ? p.stepCount : kSliderSteps;
        const auto place = [steps](float x) {
            return static_cast<int>(std::lround(x * static_cast<float>(steps)));
        };
        const auto words = [plugins, guard, id, steps](int v) -> QString {
            const float x = static_cast<float>(v) / static_cast<float>(steps);
            return guard ? plugins->controlText(guard.data(), id, x) : QString();
        };
        const DspParamPopup::SliderRow row2 = popup->addSlider(
            label, 0, steps, place(control.value), words,
            [plugins, guard, id, steps, moved](int v) {
                moved->start();
                if (guard) {
                    plugins->setParameter(guard.data(), id,
                                          static_cast<float>(v) / static_cast<float>(steps));
                }
            },
            QString(), place(p.defaultValue));
        QSlider* slider = row2.slider;
        QLabel* value = row2.value;
        slider->setObjectName(QStringLiteral("fxControl%1").arg(id));
        value->setObjectName(QStringLiteral("fxControlText%1").arg(id));
        QObject::connect(plugins, &RxPluginController::controlsChanged, slider,
                         [slider, value, held, now, place, words]() {
            const auto c = now();
            if (!c) {
                return;
            }
            if (!held() && !slider->isSliderDown()) {
                const QSignalBlocker block(slider);
                slider->setValue(place(c->value));
            }
            value->setText(words(slider->value()));
        });
    }
    if (running) {
        const int more = plugins->controlCount(slice) - static_cast<int>(controls.size());
        if (more > 0) {
            // A remote window cannot open the plugin's own window.
            auto* rest = new QLabel((plugin != nullptr ? tr("%1 more controls are in the plugin's own window.")
                                                       : tr("%1 more controls are not shown here.")).arg(more),
                                    popup);
            rest->setWordWrap(true);
            popup->addWidget(rest);
        }
        auto* delay = new QLabel(tr("Delay: %1 ms").arg(plugins->latencyMs(slice), 0, 'f', 1), popup);
        delay->setObjectName(QStringLiteral("fxDelay"));
        popup->addWidget(delay);
    }

    const QString resetBlocked = slice->rxPluginId().isEmpty() ? tr("No plugin is chosen.")
                               : !running                      ? tr("The plugin is not loaded.")
                                                               : QString();
    popup->finalize(std::move(openSetup), [plugins, guard]() {
        // Also those beyond the ones shown, which only this computer's plugin
        // tells of.
        const AudioPlugin* const own = plugins != nullptr && guard ? plugins->plugin(guard.data()) : nullptr;
        if (own == nullptr) {
            return;
        }
        for (const PluginParameter& p : own->parameters()) {
            plugins->setParameter(guard.data(), p.id, p.defaultValue);
        }
    }, resetBlocked);
}

} // namespace NereusSDR::FxPanel
