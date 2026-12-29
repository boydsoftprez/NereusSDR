#pragma once
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-12-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 a window's native children keep their size when it moves to
//                 a monitor with another scale.

#include <QtGlobal>

#ifdef Q_OS_WIN

#include <QAbstractNativeEventFilter>

namespace NereusSDR {

// Windows only: answers WM_DPICHANGED_AFTERPARENT for the native windows
// inside a top-level window, in place of Qt.
//
// When a window moves to a monitor with another scale, Windows sends that
// message to each native window inside it, from the outside in. Qt then
// multiplies the child's size by the change of scale
// (QWindowsWindow::handleDpiChangedAfterParent, Qt 6.11.0
// qwindowswindow.cpp). By then the widgets have already been laid out for the
// new scale, so the child was the right size and becomes 1.5 times too large
// on the way from 100 % to 150 %. Its layout enlarges the windows inside it,
// each of which is then multiplied again. The spectrum lies about nine
// native windows deep, so it was asked to be 15516 x 8526 pixels and more,
// Direct3D gave up its device, and the next drawing crashed.
//
// The widget's own geometry is right at that moment, so the child gets that.
class ChildWindowDpiFilter : public QAbstractNativeEventFilter
{
public:
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;
};

} // namespace NereusSDR

#endif // Q_OS_WIN
