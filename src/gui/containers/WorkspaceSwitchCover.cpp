// =================================================================
// src/gui/containers/WorkspaceSwitchCover.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See WorkspaceSwitchCover.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-10 - New: snapshot cover and cross-fade for workspace profile
//                 switches. On Windows the cover is a Win32 layered window
//                 filled with UpdateLayeredWindow, so it is on screen before
//                 the rebuild starts; a Qt window is not exposed until the
//                 event loop runs, which is after the switch. Brian Sutton
//                 (W4KZO), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-10 - macOS: the cover is an AppKit child window committed with
//                 [CATransaction flush] (WorkspaceSwitchCoverMac.mm), so it is
//                 on screen before the rebuild, as on Windows. Main windows
//                 are covered before tool windows, so a tool window's cover
//                 stays above the main window's. Brian Sutton (W4KZO),
//                 AI-assisted via Claude Code / Opus 5.5.
// =================================================================

#include "WorkspaceSwitchCover.h"

#include "core/LogCategories.h"
#include "gui/SpectrumDirectPresent.h"

#include <QApplication>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>

#include <algorithm>
#include <memory>
#include <vector>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace NereusSDR::WorkspaceSwitchCover {

namespace {

// Shortest time the cover stays up after the switch returns.
constexpr int kMinHoldMs = 60;
// The GUI must be quiet this long before the reveal starts.
constexpr int kQuietMs = 120;
// Longest the cover stays up after the switch returns, whatever happens.
constexpr int kMaxHoldMs = 1500;
// The watcher's tick; a tick this much later than due means the GUI
// thread was busy (layout, painting, GPU set-up).
constexpr int kTickMs = 16;
constexpr int kLateTickMs = 40;
// Cross-fade from the snapshot to the live layout.
constexpr int kFadeMs = 160;

constexpr auto kCoverObjectName = "NereusWorkspaceSwitchCover";

// One covered window. opacity runs 1 (snapshot only) to 0 (live only).
class Cover {
public:
    virtual ~Cover() = default;
    virtual bool alive() const = 0;
    virtual void setOpacity(qreal opacity) = 0;
};

#ifdef Q_OS_WIN

// A layered popup owned by the covered window: above it (and dropped with
// it), click-through, never activated. UpdateLayeredWindow hands DWM the
// pixels at once, with no WM_PAINT, so it shows while the GUI thread is
// still busy with the switch.
class NativeCover final : public Cover {
public:
    static std::unique_ptr<NativeCover> create(QWidget* covered)
    {
        const auto owner = reinterpret_cast<HWND>(covered->winId());
        RECT rc{};
        if (!GetClientRect(owner, &rc) || rc.right <= 0 || rc.bottom <= 0) {
            return {};
        }
        POINT origin{0, 0};
        ClientToScreen(owner, &origin);
        const SIZE size{rc.right, rc.bottom};

        HDC screenDc = GetDC(nullptr);
        HDC memDc = CreateCompatibleDC(screenDc);
        HBITMAP bitmap = CreateCompatibleBitmap(screenDc, size.cx, size.cy);
        HGDIOBJ old = SelectObject(memDc, bitmap);
        // PW_CLIENTONLY | PW_RENDERFULLCONTENT: the client area as DWM
        // composes it, D3D child content included, whatever overlaps it.
        constexpr UINT kPwClientOnly = 0x1;
        constexpr UINT kPwRenderFullContent = 0x2;
        const bool grabbed = PrintWindow(owner, memDc, kPwClientOnly | kPwRenderFullContent) != FALSE;

        std::unique_ptr<NativeCover> cover;
        if (grabbed) {
            HWND hwnd = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                                        windowClass(), L"", WS_POPUP, origin.x, origin.y, size.cx, size.cy,
                                        owner, nullptr, GetModuleHandleW(nullptr), nullptr);
            if (hwnd != nullptr) {
                POINT src{0, 0};
                // No AC_SRC_ALPHA: GDI leaves the bitmap's alpha unset, so the
                // pixels are drawn opaque and only the constant alpha applies.
                BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, 0};
                if (UpdateLayeredWindow(hwnd, screenDc, &origin, const_cast<SIZE*>(&size), memDc, &src, 0,
                                        &blend, ULW_ALPHA)) {
                    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
                    SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                    cover = std::make_unique<NativeCover>(hwnd);
                } else {
                    DestroyWindow(hwnd);
                }
            }
        }
        SelectObject(memDc, old);
        DeleteObject(bitmap);
        DeleteDC(memDc);
        ReleaseDC(nullptr, screenDc);
        return cover;
    }

    explicit NativeCover(HWND hwnd) : m_hwnd(hwnd) {}

    ~NativeCover() override
    {
        // Windows destroys an owned window with its owner; only a window
        // that still exists is destroyed here.
        if (IsWindow(m_hwnd)) {
            DestroyWindow(m_hwnd);
        }
    }

    bool alive() const override { return IsWindow(m_hwnd) != FALSE; }

    void setOpacity(qreal opacity) override
    {
        if (!alive()) {
            return;
        }
        const auto alpha = static_cast<BYTE>(std::clamp(opacity, 0.0, 1.0) * 255.0 + 0.5);
        BLENDFUNCTION blend{AC_SRC_OVER, 0, alpha, 0};
        UpdateLayeredWindow(m_hwnd, nullptr, nullptr, nullptr, nullptr, nullptr, 0, &blend, ULW_ALPHA);
    }

private:
    static const wchar_t* windowClass()
    {
        static const wchar_t* const name = [] {
            static constexpr wchar_t kClassName[] = L"NereusWorkspaceSwitchCover";
            WNDCLASSEXW wc{};
            wc.cbSize = sizeof(wc);
            wc.lpfnWndProc = DefWindowProcW;
            wc.hInstance = GetModuleHandleW(nullptr);
            wc.lpszClassName = kClassName;
            RegisterClassExW(&wc);
            return kClassName;
        }();
        return name;
    }

    HWND m_hwnd = nullptr;
};

#endif // Q_OS_WIN

#ifdef Q_OS_MACOS

} // namespace
namespace mac {
// WorkspaceSwitchCoverMac.mm. Shows the snapshot in an AppKit child window
// of the covered one and commits it without the Qt event loop.
void* create(WId coveredView, const QImage& snapshot, qreal devicePixelRatio);
void setOpacity(void* handle, qreal opacity);
void destroy(void* handle);
} // namespace mac
namespace {

// The snapshot is the widget tree's grab(), shown in an AppKit window that
// is ordered on screen and committed at once, so it shows while the GUI
// thread is still busy with the switch.
class MacCover final : public Cover {
public:
    static std::unique_ptr<MacCover> create(QWidget* covered)
    {
        const QPixmap snapshot = covered->grab();
        if (snapshot.isNull()) {
            return {};
        }
        void* handle = mac::create(covered->winId(), snapshot.toImage(), snapshot.devicePixelRatio());
        if (handle == nullptr) {
            return {};
        }
        return std::make_unique<MacCover>(covered, handle);
    }

    MacCover(QWidget* covered, void* handle) : m_covered(covered), m_handle(handle) {}

    ~MacCover() override { mac::destroy(m_handle); }

    bool alive() const override { return !m_covered.isNull(); }

    void setOpacity(qreal opacity) override { mac::setOpacity(m_handle, opacity); }

private:
    QPointer<QWidget> m_covered;
    void* m_handle = nullptr;
};

#endif // Q_OS_MACOS

// Linux, or if the native cover fails: a frameless Qt tool window showing the widget tree's grab().
// It is only exposed once the event loop runs.
class QtCoverWindow : public QWidget {
public:
    QtCoverWindow(QWidget* covered, QPixmap snapshot)
        : QWidget(covered, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowDoesNotAcceptFocus
                               | Qt::WindowTransparentForInput | Qt::NoDropShadowWindowHint)
        , m_snapshot(std::move(snapshot))
    {
        setObjectName(QLatin1String(kCoverObjectName));
        setAttribute(Qt::WA_ShowWithoutActivating);
        setAttribute(Qt::WA_OpaquePaintEvent);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        setGeometry(covered->geometry());
    }

protected:
    void paintEvent(QPaintEvent* /*event*/) override
    {
        QPainter p(this);
        p.drawPixmap(rect(), m_snapshot);
    }

private:
    QPixmap m_snapshot;
};

class QtCover final : public Cover {
public:
    static std::unique_ptr<QtCover> create(QWidget* covered)
    {
        QPixmap snapshot = covered->grab();
        if (snapshot.isNull()) {
            return {};
        }
        auto* window = new QtCoverWindow(covered, std::move(snapshot)); // parent: the covered window
        window->show();
        window->repaint();
        WindowRefreshGovernor::refreshNow(window);
        return std::make_unique<QtCover>(window);
    }

    explicit QtCover(QtCoverWindow* window) : m_window(window) {}

    ~QtCover() override
    {
        if (m_window) {
            m_window->hide();
            m_window->deleteLater();
        }
    }

    bool alive() const override { return !m_window.isNull(); }

    void setOpacity(qreal opacity) override
    {
        if (m_window) {
            m_window->setWindowOpacity(opacity);
        }
    }

private:
    QPointer<QtCoverWindow> m_window;
};

std::unique_ptr<Cover> coverFor(QWidget* covered)
{
#ifdef Q_OS_WIN
    if (auto cover = NativeCover::create(covered)) {
        return cover;
    }
#endif
#ifdef Q_OS_MACOS
    if (auto cover = MacCover::create(covered)) {
        return cover;
    }
#endif
    return QtCover::create(covered);
}

struct State {
    std::vector<std::unique_ptr<Cover>> covers;
    QPointer<QTimer> watcher;
    std::unique_ptr<QVariantAnimation> fade;
    QElapsedTimer sinceBegin;
    QElapsedTimer sinceReturned;
    QElapsedTimer sinceActivity;
    QElapsedTimer sinceTick;
    bool holding = false;   // covers up, waiting to reveal
    bool returned = false;  // switchFinished() seen for this hold
};

State& state()
{
    static State s;
    return s;
}

bool disabled()
{
    static const bool off = qEnvironmentVariableIntValue("NEREUS_NO_SWITCH_COVER") != 0;
    if (off) {
        return true;
    }
    const QString platform = QGuiApplication::platformName();
    return platform == QLatin1String("offscreen") || platform == QLatin1String("minimal");
}

bool coverable(const QWidget* w)
{
    if (!w->isVisible() || w->isMinimized() || w->objectName() == QLatin1String(kCoverObjectName)) {
        return false;
    }
    const Qt::WindowType type = w->windowType();
    return type == Qt::Window || type == Qt::Tool;
}

void dropCovers()
{
    state().covers.clear();
}

void setCoverOpacity(qreal opacity)
{
    for (const auto& c : state().covers) {
        c->setOpacity(opacity);
    }
}

void stopFade()
{
    State& s = state();
    if (s.fade) {
        s.fade->stop();
        s.fade.reset();
    }
}

void startReveal(const char* reason)
{
    State& s = state();
    s.holding = false;
    if (s.watcher) {
        s.watcher->stop();
    }
    qCDebug(lcContainerTiming).noquote()
        << QStringLiteral("switch cover: reveal (%1) at %2 ms after begin, %3 ms after the switch returned")
               .arg(QLatin1String(reason))
               .arg(s.sinceBegin.elapsed())
               .arg(s.returned ? s.sinceReturned.elapsed() : -1);
    stopFade();
    auto fade = std::make_unique<QVariantAnimation>();
    fade->setStartValue(1.0);
    fade->setEndValue(0.0);
    fade->setDuration(kFadeMs);
    fade->setEasingCurve(QEasingCurve::OutCubic);
    QObject::connect(fade.get(), &QVariantAnimation::valueChanged,
                     [](const QVariant& v) { setCoverOpacity(v.toReal()); });
    // The finished animation is kept until the next reveal replaces it,
    // so it is never destroyed inside its own signal.
    QObject::connect(fade.get(), &QVariantAnimation::finished, qApp, &dropCovers);
    s.fade = std::move(fade);
    s.fade->start();
}

void tick()
{
    State& s = state();
    if (!s.holding) {
        return;
    }
    if (s.sinceTick.elapsed() > kLateTickMs) {
        s.sinceActivity.restart();
    }
    s.sinceTick.restart();
    if (s.sinceReturned.elapsed() >= kMaxHoldMs) {
        startReveal("cap");
        return;
    }
    if (s.sinceReturned.elapsed() >= kMinHoldMs && s.sinceActivity.elapsed() >= kQuietMs) {
        startReveal("settled");
    }
}

} // namespace

void begin()
{
    if (disabled() || qApp == nullptr) {
        return;
    }
    State& s = state();
    s.sinceBegin.restart();
    s.sinceActivity.restart();
    s.returned = false;

    // Drop covers whose window went away.
    s.covers.erase(std::remove_if(s.covers.begin(), s.covers.end(),
                                  [](const std::unique_ptr<Cover>& c) { return !c->alive(); }),
                   s.covers.end());

    if (!s.covers.empty()) {
        // A switch while the last one is still covered or fading: keep the
        // snapshots of the settled layout, not the half-built one under them.
        stopFade();
        setCoverOpacity(1.0);
        s.holding = true;
        qCDebug(lcContainerTiming) << "switch cover: kept the existing cover for a new switch";
    } else {
        QElapsedTimer grabTimer;
        grabTimer.start();
        QList<QWidget*> tops = QApplication::topLevelWidgets();
        // Main windows first: a later cover is ordered above an earlier
        // one, so a floating window's cover stays above the main window's.
        std::stable_partition(tops.begin(), tops.end(),
                              [](const QWidget* w) { return w->windowType() == Qt::Window; });
        for (QWidget* w : tops) {
            if (!coverable(w)) {
                continue;
            }
            if (auto cover = coverFor(w)) {
                s.covers.push_back(std::move(cover));
            }
        }
        if (s.covers.empty()) {
            return;
        }
        // Dialogs (the profiles dialog, say) stay above the covers.
        for (QWidget* w : tops) {
            if (w->isVisible() && w->windowType() == Qt::Dialog) {
                w->raise();
            }
        }
        s.holding = true;
        qCDebug(lcContainerTiming).noquote()
            << QStringLiteral("switch cover: %1 window(s) covered in %2 ms")
                   .arg(s.covers.size())
                   .arg(grabTimer.elapsed());
    }

    if (!s.watcher) {
        auto* watcher = new QTimer(qApp);
        watcher->setTimerType(Qt::PreciseTimer);
        watcher->setInterval(kTickMs);
        QObject::connect(watcher, &QTimer::timeout, qApp, &tick);
        s.watcher = watcher;
    }
}

void switchFinished()
{
    State& s = state();
    if (!s.holding) {
        return;
    }
    s.returned = true;
    s.sinceReturned.restart();
    s.sinceActivity.restart();
    s.sinceTick.restart();
    if (s.watcher) {
        s.watcher->start();
    }
}

void noteGpuActivity()
{
    State& s = state();
    if (s.holding) {
        s.sinceActivity.restart();
    }
}

bool active()
{
    return !state().covers.empty();
}

} // namespace NereusSDR::WorkspaceSwitchCover
