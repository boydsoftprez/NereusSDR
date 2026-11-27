#pragma once
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-11-26 - One window flush per spectrum frame: holds a paced
//                window's raster UpdateRequest until the spectrum's next
//                frame, at most 25 ms. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.

#include <QHash>
#include <QtGlobal>

#include <functional>

namespace NereusSDR {

// Decides when a top-level window's QEvent::UpdateRequest (one flush of its
// backing store) is delivered. Each flush on Qt 6.11 and 6.8 copies the whole
// backing store (QBackingStoreDefaultCompositor::toTexture), so raster
// widgets ticking on their own clocks cost a full copy each. A window that
// holds a GPU spectrum is paced: its raster requests wait for the
// spectrum's next frame and go out with it, so the window flushes about
// once a frame.
//
// A pure decision core: the window is an opaque key (a QWidget* converts to
// it and is never dereferenced here), and the clock, the redelivery and the
// hold timer are injected, so it is tested without a window.
class FlushPacer
{
public:
    using WindowKey = const void*;

    // A window is paced while a spectrum in it asked for a frame this
    // recently.
    static constexpr qint64 kPacedFrameWindowMs = 250;
    // Input reached the window this recently: its requests go out at once.
    static constexpr qint64 kInputImmediateMs = 100;
    // The longest a request is held when no frame comes.
    static constexpr int kMaxHoldMs = 25;

    struct Hooks {
        // A monotonic clock in milliseconds.
        std::function<qint64()> nowMs;
        // Deliver one fresh UpdateRequest to the window (posted, so it goes
        // out after the frame's own update() has marked its region). It
        // reaches admit(), which lets it through.
        std::function<void(WindowKey)> redeliver;
        // (Re)start the window's single single-shot timer; when it fires,
        // call onHoldTimeout(window).
        std::function<void(WindowKey, int)> armHoldTimer;
    };

    struct WindowCounts {
        qint64 flushes = 0;
        qint64 held = 0;
    };

    explicit FlushPacer(Hooks hooks);

    // Off: every request is delivered at once (NEREUS_FLUSH_PACING=0).
    // Flushes are still counted.
    void setEnabled(bool enabled);
    bool isEnabled() const { return m_enabled; }

    // A spectrum in this top-level asked for a frame. Releases a held
    // request with that frame.
    void notePacerFrame(WindowKey window);
    // A mouse, key, wheel or touch event reached this top-level.
    void noteInput(WindowKey window);
    // An UpdateRequest reached this top-level: true to deliver it now,
    // false to hold it (a redelivery is then arranged).
    bool admit(WindowKey window);
    // The hold timer fired: deliver what is held.
    void onHoldTimeout(WindowKey window);
    // The window is hidden or gone: release what is held and drop its
    // state.
    void forgetWindow(WindowKey window);

    bool knowsWindow(WindowKey window) const { return m_windows.contains(window); }
    bool isPaced(WindowKey window) const;
    bool isHolding(WindowKey window) const;

    // The counts since the last call, per known window; resets them.
    QHash<WindowKey, WindowCounts> takeCounts();

private:
    struct WindowState {
        qint64 lastFrameMs = 0;
        qint64 lastInputMs = 0;
        qint64 holdSinceMs = 0;
        bool hasFrame = false;
        bool hasInput = false;
        // The frame's own request has not come yet.
        bool framePending = false;
        bool holding = false;
        // Redelivered requests not yet admitted.
        int releaseTokens = 0;
        WindowCounts counts;
    };

    bool paced(const WindowState& state, qint64 now) const;
    void release(WindowKey window, WindowState& state);

    Hooks m_hooks;
    bool m_enabled = true;
    QHash<WindowKey, WindowState> m_windows;
};

} // namespace NereusSDR
