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
//               window owns, not a global. It is repainted directly and
//               never runs the event loop, so no queued startup work runs
//               inside the window's constructor. It is a frameless tool
//               window, because Qt runs the event loop when a
//               Qt::SplashScreen is shown before the loop starts; on Windows
//               its first paint is asked for directly. It hides itself when a
//               dialog opens, so no dialog sits under it. It loads a
//               splash-sized copy of the picture. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code / Opus 5.5.
//   2026-11-30: JJ's decisions on PR 822: shown at launch only, never on a
//               Core switch; sized to the screen it is on (at most 60% of
//               its width and height, so it fits an 800x480 Pi screen);
//               names the startup step in progress; a progress bar replaces
//               the Loading dots. J.J. Boyd (KG4VCF), AI-assisted via Claude
//               Code / Opus 5.5.
//   2026-12-01: On macOS the splash is ordered on screen as it paints, so
//               it is visible while the main window is built. Brian Sutton
//               (W4KZO), AI-assisted via xAI Grok.
//   2026-12-06: A round splash with a progress ring that fills one step at a
//               time as startup goes on. DH1KLM, AI-assisted via OpenAI
//               Codex.
//   2026-12-14: The corners outside the ring stay transparent. A 32-bit
//               window keeps the alpha channel; a shallower one is clipped
//               to the ring.
// =================================================================

#include "NereusGuiExport.h"

#include <QImage>
#include <QRect>
#include <QPixmap>
#include <QWidget>


namespace NereusSDR {

// The main window's startup steps, in the order they run.
enum class StartupStep {
    StartingUp,       // the window's models, servers and wiring
    BuildingPanels,   // pans, waterfalls and the band stack
    AddingControls,   // overlays, spots, containers and the meter poller
    RestoringLayout,  // the saved containers
    SettingUpApplets, // applets and container content
    FinishingWorkspace,
    BuildingMenus,    // menus, title strip and status bar
    RestoringWindow,  // saved panels and window position
    Connecting,       // the first connection, when one starts at launch
};

// Shown while the main window is built at launch. MainWindow owns it and
// deletes it on the first turn of the event loop, after the window is
// shown. A test run and a Core switch never make one.
class NEREUS_GUI_EXPORT StartupSplash : public QWidget {
public:
    // True the first time it is asked in this process, false after: the
    // splash belongs to launch, not to a later window (a Core switch).
    static bool claimLaunch();
    // The splash's size for a screen's available area: at most 60% of its
    // width and height.
    static QSize sizeFor(const QRect& available);
    // Pixels copied into the native splash window. A 32-bit window keeps
    // the alpha channel, so corners the paint left clear stay transparent.
    // Any other depth has no alpha channel and is clipped to the ring.
    static QImage pixelsForWindowDepth(const QImage& rendered, int depth);

    // available: the screen area to fit and center on; empty means the
    // primary screen's. dpr: that screen's pixel ratio; 0 means its own.
    explicit StartupSplash(QRect available = {}, qreal dpr = 0.0);
    ~StartupSplash() override;

    // Shows the splash and paints it.
    void start();
    // Names this step and fills the ring with the steps before it. A step
    // earlier than the current one changes nothing: the ring never goes
    // back. Paints at once; never runs the event loop.
    void setStep(StartupStep step);
    // Fills the ring, just before the splash goes.
    void finish();

    QString stepText() const;
    int progress() const;  // 0 to kProgressMax
    static constexpr int kProgressMax = 1000;

protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void showProgress(const QString& text, int value);
    // Square corners outside the ring are not part of the window. Used
    // where there is no alpha channel, so those corners are not a filled
    // rectangle.
    void clipToRing();
    friend void flushSplashWindowX11(QWidget* splash, bool waitForMap);

    QPixmap m_photo;
    QString m_status;
    int m_progress = 0;
    int m_step = -1;
};

} // namespace NereusSDR
