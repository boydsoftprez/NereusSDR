#pragma once
// =================================================================
// src/gui/containers/WidgetZoom.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. Zooms a widget tree in place: the
// pixel sizes applets are built from (style-sheet px values, explicit
// fonts, fixed and minimum sizes, layout margins and spacing) are
// multiplied by a factor, so a free container's applets grow and shrink
// with the container and stay crisp. Design: docs/architecture/
// 2026-12-04-pan-container-workspace-plan.md, "Container zoom".
// =================================================================
// Modification history (NereusSDR):
//   2026-12-05 - Written for NereusSDR by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include "gui/NereusGuiExport.h"

#include <QString>

class QWidget;

namespace NereusSDR::WidgetZoom {

inline constexpr double kMinimum = 0.5;
inline constexpr double kMaximum = 3.0;

/// Zoom `root` and everything under it to `zoom` (clamped to kMinimum ..
/// kMaximum), relative to how it was built. 1.0 puts every value back
/// exactly. Each widget's unzoomed values are remembered the first time it
/// is zoomed; a style sheet, font or size the widget's own code sets later
/// becomes its new unzoomed value and is zoomed too, and widgets added
/// later are zoomed as they arrive.
///
/// Not touched: a widget with the property "zoomExempt" set, and
/// everything under it (meter runs, whose heights the content host sets
/// itself). `root`'s own sizes are left alone -- its owner sets them --
/// but its style sheet, font and layout are zoomed. What a widget paints
/// itself with hard-coded sizes (QPainter text) does not change.
NEREUS_GUI_EXPORT void apply(QWidget* root, double zoom);

/// The zoom `widget` was last given by apply, 1.0 if never.
NEREUS_GUI_EXPORT double zoomOf(const QWidget* widget);

/// Every "<number>px" in a style sheet multiplied by `zoom` and rounded
/// (0px stays 0px; a non-zero value never rounds below 1px). Public for
/// tests.
NEREUS_GUI_EXPORT QString scaledStyleSheet(const QString& sheet, double zoom);

} // namespace NereusSDR::WidgetZoom
