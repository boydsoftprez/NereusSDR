// =================================================================
// src/gui/containers/WorkspaceSwitchCoverMac.mm  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. macOS half of WorkspaceSwitchCover.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-10 - New: the switch cover on macOS is a borderless AppKit child
//                 window whose layer holds the snapshot. It is ordered on
//                 screen and its layer committed with [CATransaction flush],
//                 so it shows before the rebuild starts; a Qt window is not
//                 exposed until the event loop runs. Brian Sutton (W4KZO),
//                 AI-assisted via Claude Code / Opus 5.5.
// =================================================================

#ifdef slots
#undef slots
#endif
#ifdef signals
#undef signals
#endif
#import <AppKit/AppKit.h>
#import <QuartzCore/QuartzCore.h>

#include <QtGui/QImage>
#include <QtGui/qwindowdefs.h>

#include <algorithm>

namespace NereusSDR::WorkspaceSwitchCover::mac {

namespace {

// Qt's ARGB32_Premultiplied is 0xAARRGGBB in host order. The pixels are
// copied, so the CGImage does not depend on the QImage. QImage::toCGImage()
// is not used: Qt 6.11.0 frees its colour space too early (see
// FilterPassbandWidget.cpp).
CGImageRef makeImage(const QImage& source, CGColorSpaceRef colorSpace)
{
    const QImage image = source.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
        return nullptr;
    }
    CFDataRef data = CFDataCreate(nullptr, image.constBits(), static_cast<CFIndex>(image.sizeInBytes()));
    if (data == nullptr) {
        return nullptr;
    }
    CGDataProviderRef provider = CGDataProviderCreateWithCFData(data);
    CFRelease(data);
    if (provider == nullptr) {
        return nullptr;
    }
    CGImageRef cgImage = CGImageCreate(static_cast<size_t>(image.width()), static_cast<size_t>(image.height()), 8,
                                       32, static_cast<size_t>(image.bytesPerLine()), colorSpace,
                                       kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Host, provider,
                                       nullptr, false, kCGRenderingIntentDefault);
    CGDataProviderRelease(provider);
    return cgImage;
}

} // namespace

// A borderless child window over the covered window's content view: it
// moves with its parent, takes no mouse events, is never key or main and
// has no shadow. Returns the window, retained, or null.
void* create(WId coveredView, const QImage& snapshot, qreal devicePixelRatio)
{
    if (coveredView == 0 || snapshot.isNull()) {
        return nullptr;
    }
    NSView* view = reinterpret_cast<NSView*>(coveredView);
    NSWindow* parent = view.window;
    if (parent == nil || !parent.visible) {
        return nullptr;
    }
    const NSRect frame = [parent convertRectToScreen:[view convertRect:view.bounds toView:nil]];
    if (NSIsEmptyRect(frame)) {
        return nullptr;
    }

    // Tag the pixels with the colour space the window is shown in, so the
    // snapshot matches the live window it fades into.
    CGColorSpaceRef colorSpace = parent.colorSpace.CGColorSpace;
    CGColorSpaceRef srgb = nullptr;
    if (colorSpace == nullptr) {
        srgb = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
        colorSpace = srgb;
    }
    CGImageRef image = makeImage(snapshot, colorSpace);
    if (srgb != nullptr) {
        CGColorSpaceRelease(srgb);
    }
    if (image == nullptr) {
        return nullptr;
    }

    NSWindow* cover = [[NSWindow alloc] initWithContentRect:frame
                                                  styleMask:NSWindowStyleMaskBorderless
                                                    backing:NSBackingStoreBuffered
                                                      defer:NO];
    cover.releasedWhenClosed = NO;
    cover.animationBehavior = NSWindowAnimationBehaviorNone;
    cover.ignoresMouseEvents = YES;
    cover.hasShadow = NO;
    cover.opaque = NO;
    cover.backgroundColor = NSColor.clearColor;
    cover.collectionBehavior = NSWindowCollectionBehaviorTransient | NSWindowCollectionBehaviorIgnoresCycle
                               | NSWindowCollectionBehaviorFullScreenAuxiliary;

    NSView* content = cover.contentView;
    content.wantsLayer = YES;
    CALayer* layer = content.layer;
    layer.contents = (__bridge id)image;
    layer.contentsGravity = kCAGravityResize;
    layer.contentsScale = std::max<qreal>(devicePixelRatio, 1.0);
    layer.opaque = YES;
    CGImageRelease(image);

    // A child window moves with its parent and stays above it.
    [parent addChildWindow:cover ordered:NSWindowAbove];
    [cover orderFrontRegardless];
    // Order it on screen and commit its layer now, without the Qt event
    // loop: the switch runs on this turn of the loop.
    [content displayIfNeeded];
    [CATransaction flush];
    return reinterpret_cast<void*>(cover);
}

void setOpacity(void* handle, qreal opacity)
{
    if (handle == nullptr) {
        return;
    }
    NSWindow* cover = reinterpret_cast<NSWindow*>(handle);
    cover.alphaValue = std::clamp<CGFloat>(static_cast<CGFloat>(opacity), 0.0, 1.0);
}

void destroy(void* handle)
{
    if (handle == nullptr) {
        return;
    }
    NSWindow* cover = reinterpret_cast<NSWindow*>(handle);
    // parentWindow is weak: nil once Qt has destroyed the covered window.
    if (NSWindow* parent = cover.parentWindow) {
        [parent removeChildWindow:cover];
    }
    [cover orderOut:nil];
    [cover close];
#if !__has_feature(objc_arc)
    [cover release];
#endif
}

} // namespace NereusSDR::WorkspaceSwitchCover::mac
