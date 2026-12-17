// =================================================================
// src/gui/StartupSplashX11.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. See StartupSplash.h.
//
// Modification history (NereusSDR):
//   2026-12-11: Created. On X11 the launch splash never reached the
//               screen: Qt pushes a window's pixels only after the X
//               server's Expose event, which only the event loop reads,
//               and the splash is deleted on the loop's first turn. This
//               waits briefly for the window to be mapped and puts the
//               painted splash into it with xcb, as StartupSplashMac.mm
//               does on macOS. The Qt event loop does not run. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code / Opus 5.5.
//   2026-12-14: The copy keeps the splash's alpha on a 32-bit window.
//               grab() on a 24-bit screen is opaque, and Format_RGB32
//               forces the high byte opaque, so clear corners were black.
// =================================================================

#include "gui/StartupSplashX11.h"

#include "gui/StartupSplash.h"

#include <QGuiApplication>
#include <QImage>
#include <QWidget>

#if QT_CONFIG(xcb)
#include <QtGui/qguiapplication_platform.h>
#include <xcb/xcb.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <thread>
#endif

namespace NereusSDR {

#if QT_CONFIG(xcb)
namespace {

// How long start() waits for the window manager to map the splash, and how
// often it asks. A window manager maps a new window in a few milliseconds;
// past the limit the splash is simply not drawn, as before.
constexpr auto kMapWaitLimit = std::chrono::milliseconds(500);
constexpr auto kMapPollInterval = std::chrono::milliseconds(5);
// Room left in each PutImage request for its own header.
constexpr uint32_t kPutImageHeaderBytes = 64;

xcb_connection_t* x11Connection()
{
    auto* x11 = qGuiApp != nullptr
        ? qGuiApp->nativeInterface<QNativeInterface::QX11Application>()
        : nullptr;
    return x11 != nullptr ? x11->connection() : nullptr;
}

bool isViewable(xcb_connection_t* conn, xcb_window_t window)
{
    xcb_get_window_attributes_reply_t* reply = xcb_get_window_attributes_reply(
        conn, xcb_get_window_attributes(conn, window), nullptr);
    if (reply == nullptr) {
        return false;
    }
    const bool viewable = reply->map_state == XCB_MAP_STATE_VIEWABLE;
    std::free(reply);
    return viewable;
}

// The window's depth, when its pixels are 32-bit little-endian words with
// red, green and blue in the usual places. Depth 32 keeps an alpha byte
// in the high byte (Format_ARGB32_Premultiplied). Depth 24 ignores it.
// 0 for anything else, which is left to Qt.
uint8_t rgb32Depth(xcb_connection_t* conn, xcb_window_t window)
{
    xcb_get_geometry_reply_t* geometry =
        xcb_get_geometry_reply(conn, xcb_get_geometry(conn, window), nullptr);
    if (geometry == nullptr) {
        return 0;
    }
    const uint8_t depth = geometry->depth;
    std::free(geometry);
    if (depth != 24 && depth != 32) {
        return 0;
    }

    const xcb_setup_t* setup = xcb_get_setup(conn);
    if (setup->image_byte_order != XCB_IMAGE_ORDER_LSB_FIRST) {
        return 0;
    }
    bool thirtyTwoBits = false;
    for (auto it = xcb_setup_pixmap_formats_iterator(setup); it.rem > 0;
         xcb_format_next(&it)) {
        if (it.data->depth == depth) {
            thirtyTwoBits = it.data->bits_per_pixel == 32;
        }
    }
    if (!thirtyTwoBits) {
        return 0;
    }

    xcb_get_window_attributes_reply_t* attributes = xcb_get_window_attributes_reply(
        conn, xcb_get_window_attributes(conn, window), nullptr);
    if (attributes == nullptr) {
        return 0;
    }
    const xcb_visualid_t visualId = attributes->visual;
    std::free(attributes);
    for (auto screens = xcb_setup_roots_iterator(setup); screens.rem > 0;
         xcb_screen_next(&screens)) {
        for (auto depths = xcb_screen_allowed_depths_iterator(screens.data);
             depths.rem > 0; xcb_depth_next(&depths)) {
            for (auto visuals = xcb_depth_visuals_iterator(depths.data);
                 visuals.rem > 0; xcb_visualtype_next(&visuals)) {
                if (visuals.data->visual_id == visualId) {
                    const bool standard = visuals.data->red_mask == 0xff0000u
                        && visuals.data->green_mask == 0x00ff00u
                        && visuals.data->blue_mask == 0x0000ffu;
                    return standard ? depth : 0;
                }
            }
        }
    }
    return 0;
}

QImage renderSplash(QWidget* splash)
{
    const qreal dpr = splash->devicePixelRatio();
    QImage image((QSizeF(splash->size()) * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
        return {};
    }
    image.setDevicePixelRatio(dpr);
    image.fill(Qt::transparent);
    // grab() targets a screen pixmap. On a 24-bit screen that pixmap has
    // no alpha, so a clear corner is already black before it is copied.
    splash->render(&image);
    return image;
}

} // namespace
#endif

void flushSplashWindowX11(QWidget* splash, bool waitForMap)
{
#if QT_CONFIG(xcb)
    if (splash == nullptr || !splash->isVisible()) {
        return;
    }
    xcb_connection_t* conn = x11Connection();
    if (conn == nullptr) {
        // Not X11 (Wayland, offscreen): Qt shows the window in its own time.
        return;
    }
    const auto window = static_cast<xcb_window_t>(splash->winId());
    // Qt sent the map request when the splash was shown; send it now.
    xcb_flush(conn);

    // Each check is one round trip to the X server; no Qt event runs.
    bool viewable = isViewable(conn, window);
    if (waitForMap) {
        const auto deadline = std::chrono::steady_clock::now() + kMapWaitLimit;
        while (!viewable && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(kMapPollInterval);
            viewable = isViewable(conn, window);
        }
    }
    if (!viewable) {
        return;
    }

    const uint8_t depth = rgb32Depth(conn, window);
    if (depth == 0) {
        return;
    }
    if (depth != 32) {
        // No alpha channel: clip the square off so its corners are not black.
        static_cast<StartupSplash*>(splash)->clipToRing();
    }

    // Paint into an image that has an alpha channel, then keep that channel
    // on a 32-bit window. Format_RGB32 would store a clear corner as opaque
    // black.
    const QImage image = StartupSplash::pixelsForWindowDepth(renderSplash(splash), depth);
    if (image.isNull()) {
        return;
    }

    const xcb_gcontext_t gc = xcb_generate_id(conn);
    xcb_create_gc(conn, gc, window, 0, nullptr);

    // A large splash is bigger than one request may be: send it in bands.
    const auto stride = uint32_t(image.bytesPerLine());
    const uint32_t maxBytes = xcb_get_maximum_request_length(conn) * 4u;
    const int rowsPerBand = std::max(
        1, int((maxBytes > kPutImageHeaderBytes ? maxBytes - kPutImageHeaderBytes : 0)
               / stride));
    for (int top = 0; top < image.height(); top += rowsPerBand) {
        const int rows = std::min(rowsPerBand, image.height() - top);
        xcb_put_image(conn, XCB_IMAGE_FORMAT_Z_PIXMAP, window, gc,
                      uint16_t(image.width()), uint16_t(rows), 0, int16_t(top), 0, depth,
                      stride * uint32_t(rows), image.constScanLine(top));
    }
    xcb_free_gc(conn, gc);
    xcb_flush(conn);
#else
    Q_UNUSED(splash);
    Q_UNUSED(waitForMap);
#endif
}

} // namespace NereusSDR
