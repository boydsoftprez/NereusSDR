#pragma once
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
//   2026-12-26 - J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//                 a window whose graphics device is lost makes a new one.

class QEvent;
class QObject;
class QRhiWidget;

namespace NereusSDR {

// A window's graphics device can be lost while it runs (Windows: a driver
// update or reset, a graphics card taken away). These two give the window a
// new one: every GPU widget in it builds its resources again, and it repaints.
//
// Qt 6.11.0 does not do this for Direct3D 11. The repaint manager waits for
// FlushFailedDueToLostDevice, which needs beginFrame() to report the loss;
// QRhiD3D11 reports it only from Present() and ResizeBuffers(), and the
// backing store ignores both. Drawing went on with textures that could not
// be made, and crashed inside d3d11.dll.
//
// Neither does anything where the window does not draw with Direct3D.

// GuiApplication::notify calls this before each delivery. An event that makes
// a window paint gets the new device first, because Qt's own compositing
// crashes on a lost one too, and a move between monitors paints many times
// without a turn of the event loop.
void renewLostGraphicsDevice(QObject* receiver, const QEvent* event);

// Call first in a QRhiWidget's paintEvent, and do not paint when it returns
// true: the device was lost during this very paint. The new one follows from
// the event loop.
bool skipPaintOnLostGraphicsDevice(QRhiWidget* widget);

} // namespace NereusSDR
