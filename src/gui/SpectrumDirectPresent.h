#pragma once
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2027-01-01 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 on Windows the spectrum is shown without refreshing the
//                 rest of its window, and the rest of the window leaves it
//                 time between refreshes.

#include "gui/NereusGuiExport.h"

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>

#include <algorithm>

class QRhiWidget;
class QWidget;

namespace NereusSDR {

// Draws the spectrum and puts it on screen by itself. Returns false when it
// could not (not Windows, no Direct3D yet, hidden, a device just lost); the
// caller then asks for an ordinary update().
//
// Why: QRhiWidget::update() refreshes the whole window. That paints every
// other waiting widget first, and Qt 6.11.0 then copies the whole window
// picture for each native window whose widgets changed
// (QBackingStoreDefaultCompositor::toTexture() detaches the store's image).
// On JJ's G2 window, 2027-01-01, one refresh took 33 ms at the median and the
// waterfall got about 26 pictures a second. On macOS the store hands the
// compositor its buffer, with no copy.
//
// The spectrum has a native window of its own on Windows, with its own swap
// chain. This renders its texture and flushes that one window with an empty
// region, which takes the copy-free path; the flag and the buttons over the
// spectrum come from the window picture uploaded at the last refresh.
//
// When something has asked the window to redraw the spectrum (a control over
// it moved, or its size changed), the two belong in one picture: the window's
// refresh is let through at once and draws the spectrum, and this does not.
//
// NEREUS_TRACE_PAINT_RATES logs how many pictures went each way.
// NEREUS_SPECTRUM_WINDOW_REFRESH=1 turns this off, for comparison.
NEREUS_GUI_EXPORT bool presentSpectrumDirectly(QRhiWidget* spectrum);

// Spaces out the refreshes of a window whose spectrum is shown by itself. A
// refresh that took n ms is followed by n ms (kMaxGapMs at most) in which the
// spectrum has the thread, so quick refreshes are not slowed and slow ones
// cannot take the whole thread. Nothing is dropped: Qt keeps the widgets
// marked, and they are painted at the next refresh. It stands aside while a
// mouse button is down, so drags and resizes follow the hand, and when the
// spectrum has not been shown by itself for kIdleMs.
class NEREUS_GUI_EXPORT WindowRefreshGovernor final : public QObject {
public:
    static constexpr qint64 kMaxGapMs = 50;
    static constexpr qint64 kIdleMs = 500;

    static constexpr qint64 gapAfterMs(qint64 refreshMs)
    {
        return std::clamp<qint64>(refreshMs, 0, kMaxGapMs);
    }

    // The governor of `top`, made on the first call. Owned by `top`.
    static WindowRefreshGovernor* forWindow(QWidget* top);

    // For a repaint() that must be on screen before this returns, because the
    // thread is about to be held: shows what `widget`'s window holds back.
    static void refreshNow(const QWidget* widget);
    // The next refresh does not wait; one being held goes now.
    void letRefreshThrough();

    // The spectrum was just shown by itself.
    void noteSpectrumPresented() { m_sincePresent.start(); }
    // A test sets the gap the next refresh must wait out.
    void startGapForTest(qint64 gapMs);

protected:
    bool eventFilter(QObject* receiver, QEvent* event) override;

private:
    explicit WindowRefreshGovernor(QWidget* top);
    static WindowRefreshGovernor* find(const QWidget* top);
    void refresh();

    QWidget* const m_top;
    QTimer m_held;
    QElapsedTimer m_sincePresent;
    QElapsedTimer m_sinceRefresh;
    qint64 m_gapMs{0};
    bool m_refreshing{false};
};

} // namespace NereusSDR
