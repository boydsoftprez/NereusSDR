#pragma once
// =================================================================
// src/gui/StartupSplash.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. The launch splash shown while the
// main window is built.
//
// Modification history (NereusSDR):
//   2026-11-30: Created. A splash (the NereusSDR picture, a border, and a
//               cycling Loading line) stays up until the main window is
//               built. Brian Sutton (W4KZO), AI-assisted via xAI Grok.
//   2026-11-30: Review fix round (PR 822). The splash is an object the
//               window owns, not a global. pulse() repaints it directly and
//               never runs the event loop, so no queued startup work runs
//               inside the window's constructor. It is a frameless tool
//               window, because Qt runs the event loop when a
//               Qt::SplashScreen is shown before the loop starts; on Windows
//               its first paint is asked for directly. It hides itself when a
//               dialog opens, so no dialog sits under it. It loads a
//               splash-sized copy of the picture. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code / Opus 5.5.
// =================================================================

#include "NereusGuiExport.h"

#include <QElapsedTimer>
#include <QWidget>

class QLabel;

namespace NereusSDR {

// Shown while the main window is built. MainWindow owns it and deletes it
// on the first turn of the event loop, after the window is shown. A test
// run never makes one.
class NEREUS_GUI_EXPORT StartupSplash : public QWidget {
public:
    StartupSplash();
    ~StartupSplash() override;

    // Shows the splash and paints it.
    void start();
    // Paints the next Loading frame if it is due. Never runs the event loop:
    // posted events, timers and queued signals all wait for it.
    void pulse();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    QLabel* m_status = nullptr;
    QElapsedTimer m_clock;
    int m_phase = 0;
};

} // namespace NereusSDR
