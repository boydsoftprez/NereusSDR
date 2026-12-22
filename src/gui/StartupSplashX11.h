#pragma once
// =================================================================
// src/gui/StartupSplashX11.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See StartupSplash.h.
//
// Modification history (NereusSDR):
//   2026-12-11: Created. The X11 counterpart of StartupSplashMac.mm.
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-14: A 32-bit window is copied with its alpha channel, so the
//               corners outside the ring stay transparent.
// =================================================================

class QWidget;

namespace NereusSDR {

// On X11, puts the painted splash on screen without the Qt event loop.
// waitForMap: wait briefly for the window manager to map the window first
// (the first paint); otherwise draw only if it is already mapped. Does
// nothing on other platforms, including Wayland.
void flushSplashWindowX11(QWidget* splash, bool waitForMap);

} // namespace NereusSDR
