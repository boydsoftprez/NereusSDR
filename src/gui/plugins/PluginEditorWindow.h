// =================================================================
// src/gui/plugins/PluginEditorWindow.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. A separate native top-level window
// that holds a receive plugin's own view, never a Qt child widget (design
// V11): an NSWindow on macOS, a Win32 window on Windows, an X11 window
// (through QWindow) on Linux. The plugin attaches its view to
// nativeParent() (AudioPlugin::attachEditor).
//
// Plan Tasks 10 and 11. Main thread only.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Tasks 10, 11).
//                 Brian Sutton (W4KZO), AI-assisted via Anthropic Claude
//                 Code.
// =================================================================

#pragma once

#include <QSize>
#include <QString>

#include <functional>
#include <memory>

namespace NereusSDR {

class PluginEditorWindow {
public:
    // Why no window can open on this platform here, or empty (Wayland
    // without XWayland, for one).
    static QString unavailableReason();

    // A hidden window with a content area of contentSize. onClosed runs
    // when the operator closes it (not when it is destroyed).
    static std::unique_ptr<PluginEditorWindow> create(const QString& title, QSize contentSize,
                                                      std::function<void()> onClosed);

    virtual ~PluginEditorWindow() = default;

    // NSView*, HWND or an X11 window id, as the plugin's view expects.
    virtual void* nativeParent() const = 0;
    virtual void resizeContent(QSize contentSize) = 0;
    virtual void show() = 0;
    virtual void raise() = 0;
};

} // namespace NereusSDR
