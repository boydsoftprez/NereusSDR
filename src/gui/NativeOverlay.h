// no-port-check: NereusSDR-original helper for widgets drawn over a native view.
// =================================================================
// src/gui/NativeOverlay.h  (NereusSDR)
// =================================================================
// Modification history (NereusSDR):
//   2026-12-07 - New. With Qt::AA_DontCreateNativeWidgetSiblings on macOS
//                 (main.cpp, PR 844), a widget drawn over a native spectrum
//                 or meter view is no longer made native by Qt, so it would
//                 be drawn under that view. stackAboveNativeViews() makes
//                 just those widgets native. J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
// =================================================================
#pragma once

#include <QCoreApplication>
#include <QWidget>

namespace NereusSDR {

// A widget that sits over a native view (SpectrumWidget, MeterWidget: both
// WA_NativeWindow) as that view's sibling: the pan's status strip, its "no
// slice" hint and Take a receiver button, an entry header, grip or drop line
// over a meter, a Place Free object's header and resize corner.
//
// Qt's default makes every sibling of a native widget native, which is what
// let these stack above the view. On macOS main.cpp turns that off (only
// widgets that ask get a native window), so each of these asks here. Like
// the views it covers, it does not make its ancestors native. Nothing
// changes elsewhere, nor on macOS with NEREUS_NATIVE_SIBLINGS=1 (Qt's
// default back).
inline void stackAboveNativeViews(QWidget* widget)
{
#if defined(Q_OS_MAC)
    if (widget != nullptr && QCoreApplication::testAttribute(Qt::AA_DontCreateNativeWidgetSiblings)) {
        widget->setAttribute(Qt::WA_DontCreateNativeAncestors);
        widget->setAttribute(Qt::WA_NativeWindow);
    }
#else
    Q_UNUSED(widget);
#endif
}

} // namespace NereusSDR
