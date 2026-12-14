// src/gui/containers/DockAppletFit.h (NereusSDR)
// no-port-check: Original Qt layout policy for borrowed dock panels.
// Modification history (NereusSDR):
//   2026-12-13 - Show the room status beside the pinned Live desk controls.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Fit the Roundtable history to a dedicated dock.
//                 J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
//   2026-12-13 - Automatic dock fitting by J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
#pragma once

#include "gui/applets/PhoneCwApplet.h"
#include "gui/applets/PureSignalApplet.h"
#include "gui/applets/Rf2ksApplet.h"
#include "gui/applets/RoundtableApplet.h"
#include "gui/applets/RoundtableControlsApplet.h"
#include "gui/applets/RxApplet.h"
#include "gui/applets/TxApplet.h"

#include <QVariant>

namespace NereusSDR {

// Only singleton panels opt in. Store the natural height across a compact
// interval so the smaller hint can't cause a resize/restore loop. The host
// restores before releasing the view or applying an explicit canvas zoom.
inline void setDockAppletFit(QWidget* applet, const QString& typeId, bool compact)
{
    const auto fit = [compact](auto* panel) {
        if (!panel) {
            return;
        }
        constexpr auto kNativeHeight = "_nereusDockNaturalHeight";
        const QVariant saved = panel->property(kNativeHeight);
        if (compact == saved.isValid()) {
            return;
        }
        panel->setProperty(kNativeHeight, compact ? QVariant(panel->sizeHint().height()) : QVariant());
        panel->setCompactDock(compact);
        panel->updateGeometry();
    };
    if (typeId == QLatin1String("applet:rx")) {
        fit(qobject_cast<RxApplet*>(applet));
    } else if (typeId == QLatin1String("applet:PHCW")) {
        fit(qobject_cast<PhoneCwApplet*>(applet));
    } else if (typeId == QLatin1String("applet:RfKit")) {
        fit(qobject_cast<Rf2ksApplet*>(applet));
    } else if (typeId == QLatin1String("applet:pure_signal")) {
        fit(qobject_cast<PureSignalApplet*>(applet));
    } else if (typeId == QLatin1String("applet:roundtable")) {
        fit(qobject_cast<RoundtableApplet*>(applet));
    } else if (typeId == QLatin1String("applet:roundtable_controls")) {
        fit(qobject_cast<RoundtableControlsApplet*>(applet));
    } else if (typeId == QLatin1String("applet:TX")) {
        fit(qobject_cast<TxApplet*>(applet));
    }
}

} // namespace NereusSDR
