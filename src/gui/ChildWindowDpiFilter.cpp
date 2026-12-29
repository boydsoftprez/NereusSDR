// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-12-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 a window's native children keep their size when it moves to
//                 a monitor with another scale.

#include "ChildWindowDpiFilter.h"

#ifdef Q_OS_WIN

#include <QWidget>
#include <QWindow>

#include <qt_windows.h>

namespace NereusSDR {

namespace {
// WM_DPICHANGED_AFTERPARENT; MinGW's winuser.h has it only for
// WINVER >= 0x0605.
constexpr UINT kDpiChangedAfterParent = 0x02E3;
} // namespace

bool ChildWindowDpiFilter::nativeEventFilter(const QByteArray& eventType, void* message,
                                             qintptr* result)
{
    if (eventType != "windows_generic_MSG") {
        return false;
    }
    const auto* msg = static_cast<const MSG*>(message);
    if (msg->message != kDpiChangedAfterParent) {
        return false;
    }
    const QWidget* widget = QWidget::find(reinterpret_cast<WId>(msg->hwnd));
    if (widget == nullptr || widget->isWindow() || widget->windowHandle() == nullptr) {
        return false;
    }
    const QWidget* nativeParent = widget->nativeParentWidget();
    if (nativeParent == nullptr) {
        return false;
    }
    // Does nothing when the layout has already placed it, which is the usual
    // case; a hidden child may still have its old size.
    widget->windowHandle()->setGeometry(
        QRect(widget->mapTo(nativeParent, QPoint(0, 0)), widget->size()));
    if (result != nullptr) {
        *result = 0;
    }
    return true;
}

} // namespace NereusSDR

#endif // Q_OS_WIN
