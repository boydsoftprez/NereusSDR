#pragma once
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-12-13 - Share the live stack's native clip with Container Settings.
//                 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

#include "gui/meters/MeterWidget.h"
#include <QCoreApplication>
#include <QScrollArea>

namespace NereusSDR {

// With native siblings isolated a Metal meter otherwise belongs to the
// top-level window. Give it a native clip at the fixed viewport before
// its first frame, without promoting the whole workspace or ordinary applets.
// Assemble the rows before making the body native. A TX applet's texture
// bars otherwise force a raster body to be recreated for Metal, stranding
// the mic meter on the old surface. A hidden stack can change more than
// once before first show, so prepare that stack in its Show event.
inline void prepareMeterViewport(QScrollArea* scroll)
{
#if defined(Q_OS_MAC) && defined(NEREUS_METER_GPU)
    if (QCoreApplication::testAttribute(Qt::AA_DontCreateNativeWidgetSiblings)) {
        // The viewport clips. The body moves. With only a native viewport
        // Qt scrolls the raster rows but leaves the meter at its old offset.
        for (QWidget* widget : {scroll->viewport(), scroll->widget()}) {
            widget->setAttribute(Qt::WA_DontCreateNativeAncestors);
            widget->setAttribute(Qt::WA_NativeWindow);
        }
    }
#else
    Q_UNUSED(scroll);
#endif
}

} // namespace NereusSDR
