// =================================================================
// src/gui/plugins/PluginEditorWindowLinux.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. Linux: an X11 top-level window, made
// through QWindow (no Qt widget around it), whose id the plugin's view
// takes (kPlatformTypeX11EmbedWindowID). The plugin's own run loop is
// Vst3Plugin's (IRunLoop on its frame). On Wayland without XWayland there
// is no X11 window to give, so the window is not offered (plan Task 11).
// Not compiled on macOS; CI builds it.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 11). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "gui/plugins/PluginEditorWindow.h"

#include <QtGlobal>

#if defined(Q_OS_LINUX)

#include <QCoreApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QWindow>

#include <algorithm>

namespace NereusSDR {

namespace {

class ClosingWindow final : public QWindow {
public:
    std::function<void()> onClosed;

protected:
    bool event(QEvent* e) override
    {
        if (e->type() == QEvent::Close) {
            e->ignore();
            if (onClosed) {
                onClosed();   // the owner detaches the view and destroys us
            }
            return true;
        }
        return QWindow::event(e);
    }
};

class LinuxPluginWindow final : public PluginEditorWindow {
public:
    LinuxPluginWindow(const QString& title, QSize size, std::function<void()> onClosed)
    {
        m_window = std::make_unique<ClosingWindow>();
        m_window->onClosed = std::move(onClosed);
        m_window->setTitle(title);
        m_window->resize(std::max(size.width(), 200), std::max(size.height(), 100));
        m_window->create();
    }

    void* nativeParent() const override
    {
        return reinterpret_cast<void*>(static_cast<quintptr>(m_window->winId()));
    }

    void resizeContent(QSize size) override { m_window->resize(size); }
    void show() override { m_window->show(); }
    void raise() override
    {
        m_window->show();
        m_window->raise();
        m_window->requestActivate();
    }

private:
    std::unique_ptr<ClosingWindow> m_window;
};

} // namespace

QString PluginEditorWindow::unavailableReason()
{
    if (QGuiApplication::platformName() != QStringLiteral("xcb")) {
        return QCoreApplication::translate(
            "PluginEditorWindow",
            "The plugin's own window needs X11; this desktop is running without it.");
    }
    return {};
}

std::unique_ptr<PluginEditorWindow> PluginEditorWindow::create(const QString& title, QSize size,
                                                               std::function<void()> onClosed)
{
    if (!unavailableReason().isEmpty()) {
        return nullptr;
    }
    return std::make_unique<LinuxPluginWindow>(title, size, std::move(onClosed));
}

} // namespace NereusSDR

#endif // Q_OS_LINUX
