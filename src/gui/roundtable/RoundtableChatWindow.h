#pragma once
// no-port-check: NereusSDR-original.
// =================================================================
// src/gui/roundtable/RoundtableChatWindow.h  (NereusSDR)
// =================================================================
//
// The Roundtable chat in its own window: the messages and the box, and
// nothing of the room around them. The inspector's Messages button shows
// it and hides it. It is an ordinary window, so it minimizes and maximizes.
// Closing it with the close box puts the panel back (dockRequested). A
// close that is not the operator's only hides it, as RoundtableWindow does.
//
// Coming to the front emits activated(): the inspector's Messages, lit up
// for a new message, goes out.
//
// It remembers its size and screen under Roundtable/ChatWindowGeometry
// (this computer's own).
//
// =================================================================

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

    /// A top-level window over `parent`.
    explicit RoundtableChatWindow(QWidget* parent = nullptr);
    ~RoundtableChatWindow() override;

    /// Takes the panel and shows only its chat.
    void takePanel(RoundtablePanel* panel);
    RoundtablePanel* releasePanel();
    RoundtablePanel* panel() const { return m_panel; }

    /// Shows it at its saved size and screen, or at the default the first time.
    void showAtSavedGeometry();

signals:
    /// The operator closed the window: put the panel back.
    void dockRequested();
    /// It became the active window: the operator is looking at the chat.
    void activated();

protected:
    void resizeEvent(QResizeEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;

private:
    void retitle();
    void saveGeometryNow();

    QPointer<RoundtablePanel> m_panel;
    bool m_restoring = false;
};

} // namespace NereusSDR
