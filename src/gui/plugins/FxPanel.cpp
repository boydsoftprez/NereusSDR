// =================================================================
// src/gui/plugins/FxPanel.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See FxPanel.h.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 8). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "gui/plugins/FxPanel.h"

#include "core/plugins/AudioPlugin.h"
#include "gui/plugins/PluginWindows.h"
#include "gui/widgets/DspParamPopup.h"
#include "models/RadioModel.h"
#include "models/RxPluginController.h"
#include "models/SliceModel.h"

#include <QCoreApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>

#include <cmath>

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

    if (plugin != nullptr) {
        const QVector<PluginParameter> params = plugin->parameters();
        int shown = 0;
        for (const PluginParameter& p : params) {
            if (shown >= kMaxControls) {
                break;
            }
            ++shown;
            const quint32 id = p.id;
            const QString label = p.unit.isEmpty() ? p.name : QStringLiteral("%1 (%2)").arg(p.name, p.unit);
            if (p.isSwitch) {
                popup->addCheckbox(label, plugin->parameterValue(id) >= 0.5f,
                                   [plugins, guard, id](bool on) {
                    if (guard) { plugins->setParameter(guard.data(), id, on ? 1.0f : 0.0f); }
                });
                continue;
            }
            const int steps = p.stepCount > 1 ? p.stepCount : kSliderSteps;
            const int value = static_cast<int>(std::lround(plugin->parameterValue(id) * steps));
            const int factory = static_cast<int>(std::lround(p.defaultValue * steps));
            popup->addSlider(label, 0, steps, value,
                             [plugins, guard, id, steps](int v) -> QString {
                                 AudioPlugin* live = guard ? plugins->plugin(guard.data()) : nullptr;
                                 const float x = static_cast<float>(v) / static_cast<float>(steps);
                                 return live != nullptr ? live->parameterText(id, x)
                                                        : QString::number(static_cast<double>(x), 'f', 2);
                             },
                             [plugins, guard, id, steps](int v) {
                                 if (guard) {
                                     plugins->setParameter(guard.data(), id,
                                                           static_cast<float>(v) / static_cast<float>(steps));
                                 }
                             },
                             QString(), factory);
        }
        if (params.size() > kMaxControls) {
            auto* more = new QLabel(tr("%1 more controls are in the plugin's own window.")
                                        .arg(params.size() - kMaxControls),
                                    popup);
            more->setWordWrap(true);
            popup->addWidget(more);
        }
        auto* delay = new QLabel(tr("Delay: %1 ms").arg(plugins->latencyMs(slice), 0, 'f', 1), popup);
        delay->setObjectName(QStringLiteral("fxDelay"));
        popup->addWidget(delay);
    }

    popup->finalize(std::move(openSetup), nullptr);
}

} // namespace NereusSDR::FxPanel
