// =================================================================
// src/gui/StartupSplashMac.mm  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. macOS half of StartupSplash::start.
//
// Modification history (NereusSDR):
//   2026-12-01: The launch splash is ordered on screen and its layer paint
//               is committed here, without running the Qt event loop.
//               Brian Sutton (W4KZO), AI-assisted via xAI Grok.
// =================================================================

#ifdef slots
#undef slots
#endif
#ifdef signals
#undef signals
#endif
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include <QtGui/QGuiApplication>
#include <QtGui/qwindowdefs.h>

namespace NereusSDR {

void flushSplashWindow(WId wid, bool orderFront)
{
    // Only the Cocoa plugin supplies an NSView. Offscreen window IDs
    // are integers and cannot receive Objective-C messages.
    if (wid == 0 || QGuiApplication::platformName() != QStringLiteral("cocoa")) {
        return;
    }
    NSView* view = reinterpret_cast<NSView*>(wid);
    NSWindow* window = view.window;
    if (window == nil) {
        return;
    }
    // A tool window stays off screen until the application is active, and
    // that notification waits for the run loop. The splash is deleted on
    // the first turn of that loop. Order it front now, with no animation,
    // and commit the layer Qt just painted. Neither call runs Qt events.
    if (orderFront) {
        if (window.animationBehavior != NSWindowAnimationBehaviorNone) {
            window.animationBehavior = NSWindowAnimationBehaviorNone;
        }
        [window orderFrontRegardless];
    }
    [CATransaction flush];
}

} // namespace NereusSDR
