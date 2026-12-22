// =================================================================
// src/gui/styles/RequestedStyleSheet.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original.
//
// setStyleSheetIfChanged(): sets a widget's style sheet only when the
// sheet asked for differs from the one asked for last time.
//
// Setting a style sheet, even the same one, re-polishes the widget and
// redraws it. Code that restyles a widget on a timer or per reading
// therefore redraws it on every call. The widget's own styleSheet()
// cannot be compared with the request: with the workspace look on, the
// live theming pass (WorkspacePreview) replaces the sheet with its
// translated form right after it is set. So the request is kept in a
// dynamic property and compared with that.
//
// A widget whose sheet is set through this helper must have it set only
// through this helper, or the stored request goes stale.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-26 - Written by J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================
#pragma once

#include <QString>
#include <QVariant>
#include <QWidget>

namespace NereusSDR {

inline constexpr char kRequestedStyleSheetProperty[] = "_nereusRequestedStyleSheet";

// Returns true when the sheet was set, false when it was already the one
// asked for.
inline bool setStyleSheetIfChanged(QWidget* widget, const QString& sheet)
{
    if (widget == nullptr) {
        return false;
    }
    const QVariant requested = widget->property(kRequestedStyleSheetProperty);
    if (requested.isValid() && requested.toString() == sheet) {
        return false;
    }
    widget->setProperty(kRequestedStyleSheetProperty, sheet);
    widget->setStyleSheet(sheet);
    return true;
}

} // namespace NereusSDR
