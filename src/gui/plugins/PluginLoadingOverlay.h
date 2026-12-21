// =================================================================
// src/gui/plugins/PluginLoadingOverlay.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. A translucent cover over the main
// window, saying "Loading FX plugin…", while a receive plugin loads. The
// load runs on the GUI thread (VST 3 wants a plugin's initialize and
// setActive there) and a slow plugin holds it for seconds (Clear: 10-25 s
// on Windows), so the window cannot answer; this says why. It is drawn
// before the load starts and stays on screen until the load finishes.
//
// Modification history (NereusSDR):
//   2026-12-21 - Created. Brian Sutton (W4KZO), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================

#pragma once

#include <QWidget>

namespace NereusSDR {

class PluginLoadingOverlay : public QWidget {
    Q_OBJECT

public:
    // Covers parent, which it follows as it resizes; hidden until a load.
    explicit PluginLoadingOverlay(QWidget* parent);

    // Covers the window and draws now, before the caller's load holds the
    // thread.
    void showLoading();
    void hideLoading();

    // What the cover says, for tests.
    QString message() const;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
};

} // namespace NereusSDR
