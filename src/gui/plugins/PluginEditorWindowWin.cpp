// =================================================================
// src/gui/plugins/PluginEditorWindowWin.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. Windows: a Win32 top-level window
// whose client area takes the plugin's view (kPlatformTypeHWND). Not
// compiled on macOS; CI builds it.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 10). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "gui/plugins/PluginEditorWindow.h"

#include <QtGlobal>

#ifdef Q_OS_WIN

#include <windows.h>

#include <algorithm>

namespace NereusSDR {

namespace {

constexpr wchar_t kClassName[] = L"NereusSDRPluginWindow";
constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;

class WinPluginWindow;

LRESULT CALLBACK pluginWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

bool registerClassOnce()
{
    static bool registered = false;
    if (registered) {
        return true;
    }
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = pluginWindowProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = kClassName;
    registered = RegisterClassExW(&wc) != 0;
    return registered;
}

class WinPluginWindow final : public PluginEditorWindow {
public:
    WinPluginWindow(const QString& title, QSize size, std::function<void()> onClosed)
        : m_onClosed(std::move(onClosed))
    {
        registerClassOnce();
        RECT r{0, 0, std::max(size.width(), 200), std::max(size.height(), 100)};
        AdjustWindowRect(&r, kStyle, FALSE);
        m_hwnd = CreateWindowExW(0, kClassName, reinterpret_cast<LPCWSTR>(title.utf16()), kStyle,
                                 CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                                 nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
        if (m_hwnd != nullptr) {
            SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        }
    }

    ~WinPluginWindow() override
    {
        if (m_hwnd != nullptr) {
            SetWindowLongPtrW(m_hwnd, GWLP_USERDATA, 0);
            DestroyWindow(m_hwnd);
        }
    }

    void* nativeParent() const override { return m_hwnd; }

    void resizeContent(QSize size) override
    {
        RECT r{0, 0, size.width(), size.height()};
        AdjustWindowRect(&r, kStyle, FALSE);
        SetWindowPos(m_hwnd, nullptr, 0, 0, r.right - r.left, r.bottom - r.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }

    void show() override { ShowWindow(m_hwnd, SW_SHOW); }

    void raise() override
    {
        ShowWindow(m_hwnd, SW_RESTORE);
        SetForegroundWindow(m_hwnd);
    }

    void closeRequested()
    {
        if (m_onClosed) {
            m_onClosed();   // the owner detaches the view and destroys us
        }
    }

private:
    std::function<void()> m_onClosed;
    HWND m_hwnd{nullptr};
};

LRESULT CALLBACK pluginWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (msg == WM_CLOSE) {
        auto* window = reinterpret_cast<WinPluginWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
        if (window != nullptr) {
            window->closeRequested();
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

QString PluginEditorWindow::unavailableReason()
{
    return {};
}

std::unique_ptr<PluginEditorWindow> PluginEditorWindow::create(const QString& title, QSize size,
                                                               std::function<void()> onClosed)
{
    return std::make_unique<WinPluginWindow>(title, size, std::move(onClosed));
}

} // namespace NereusSDR

#endif // Q_OS_WIN
