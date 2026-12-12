// =================================================================
// src/gui/containers/PureSignalBenchContent.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See PureSignalBenchContent.h.
// =================================================================
// Modification history (NereusSDR):
//   2026-12-07 - Written for NereusSDR by Brian Sutton (W4KZO), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include "gui/containers/PureSignalBenchContent.h"

#include "gui/StyleConstants.h"
#include "gui/containers/ContainerContentRegistry.h"

#include <QLabel>

namespace NereusSDR {

namespace PureSignalBenchContent {

namespace {

QWidget* placeholder(QWidget* parent)
{
    auto* label = new QLabel(QObject::tr("PureSignal Bench"), parent);
    label->setObjectName(QStringLiteral("PureSignalBenchPlaceholder"));
    label->setAlignment(Qt::AlignCenter);
    label->setMinimumSize(160, 90);
    label->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    label->setProperty("containerStackFill", true);
    label->setStyleSheet(QStringLiteral("QLabel { color: %1; background: %2; }")
                             .arg(QLatin1String(Style::kTextSecondary), QLatin1String(Style::kAppBg)));
    return label;
}

} // namespace

void registerContent(ContainerContentRegistry& registry, LiveFactory live)
{
    const bool available = static_cast<bool>(live);
    registry.registerWidgetFactory(
        QLatin1String(kTypeId),
        {QLatin1String(kTypeId), QObject::tr("PureSignal Bench"), false, available,
         available ? QString() : QObject::tr("There is no radio in this session"),
         ContentGroup::Panels},
        [live = std::move(live)](const ContentEntry&, QWidget* parent,
                                 ContentRenderMode mode) -> QWidget* {
            // A preview tile or a validation pass must not build a live bench:
            // it would wire to the coordinator and run its polling.
            if (mode != ContentRenderMode::Live || !live) { return placeholder(parent); }
            return live(parent);
        });
    registry.setNewEntryCanvasSize(QLatin1String(kTypeId),
                                   [](const ContentEntry&) { return QSize(920, 830); });
}

} // namespace PureSignalBenchContent

} // namespace NereusSDR
