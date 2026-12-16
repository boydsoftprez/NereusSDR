#pragma once
// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/roundtable/RoundtableChatWindow.h  (NereusSDR)
// =================================================================
//
// The Roundtable chat in its own window: the messages and the box, and
// nothing of the room around them. The inspector's Messages button shows
// it and hides it. It is an ordinary window, so it minimizes and maximizes.
// Closing it with the close box returns the messages (dockRequested). A
// close that is not the operator's only hides it, as RoundtableWindow does.
//
// The operator using it emits seen(): it came to the front, or was clicked,
// scrolled or typed in. The inspector's Messages, lit up for a new message,
// goes out.
// Like a browser's zoom, Ctrl/Cmd and + or = draws the messages and the box
// bigger, Ctrl/Cmd and - smaller, and Ctrl/Cmd+0 back to their usual size;
// so does Ctrl/Cmd with the mouse wheel. Only while this window is in front:
// the main window's shortcuts are untouched. The zoom is kept under
// Roundtable/ChatWindowTextScale (this computer's own).
//
// It remembers its size and screen under Roundtable/ChatWindowGeometry
// (this computer's own).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-16 - Integrate Roundtable chat, zoom and unread alerts with Live Desk.
//                J.J. Boyd (KG4VCF), assisted by OpenAI Codex.

#include "gui/NereusGuiExport.h"

#include <QPointer>
#include <QWidget>

namespace NereusSDR {

class RoundtablePanel;

class NEREUS_GUI_EXPORT RoundtableChatWindow : public QWidget {
    Q_OBJECT

public:
    /// This computer's own (SettingsScope OperatorLocal).
    static constexpr const char* kGeometryKey = "Roundtable/ChatWindowGeometry";
    static constexpr int kDefaultWidth = 440;
    static constexpr int kDefaultHeight = 640;
    /// This computer's own (SettingsScope OperatorLocal): "1.2".
    static constexpr const char* kTextScaleKey = "Roundtable/ChatWindowTextScale";
    /// The zoom's range and step, as a browser's: 70% to 200%, 10% a step.
    static constexpr double kMinTextScale = 0.7;
    static constexpr double kMaxTextScale = 2.0;
    static constexpr double kTextScaleStep = 0.1;

    /// A top-level window over `parent`.
    explicit RoundtableChatWindow(QWidget* parent = nullptr);
    ~RoundtableChatWindow() override;

    /// Borrows the panel's messages and composer. The desk stays in place.
    void takePanel(RoundtablePanel* panel);
    RoundtablePanel* releasePanel();
    RoundtablePanel* panel() const { return m_panel; }

    /// Shows it at its saved size and screen, or at the default the first time.
    void showAtSavedGeometry();

    /// The messages' zoom: clamped and rounded to a step, saved, and given to
    /// the panel.
    void setTextScale(double scale);
    double textScale() const { return m_textScale; }
    void zoomIn() { setTextScale(m_textScale + kTextScaleStep); }
    void zoomOut() { setTextScale(m_textScale - kTextScaleStep); }
    void resetZoom() { setTextScale(1.0); }

signals:
    /// The operator closed the window: return the messages.
    void dockRequested();
    /// The operator is reading the chat: the window came to the front, or
    /// was clicked, scrolled or typed in.
    void seen();

protected:
    void resizeEvent(QResizeEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;
    // A click, wheel or key anywhere in this window (the application's filter).
    // Ctrl/Cmd with the wheel anywhere in this window zooms (the application's filter).
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void retitle();
    void saveGeometryNow();

    QPointer<RoundtablePanel> m_panel;
    bool m_restoring = false;
    double m_textScale = 1.0;
    // Ctrl with the wheel: the delta not yet a whole notch.
    int m_wheelZoom = 0;
};

} // namespace NereusSDR
