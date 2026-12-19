// =================================================================
// src/gui/plugins/PluginEditorWindowMac.mm  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. macOS: an NSWindow whose content
// view takes the plugin's NSView (kPlatformTypeNSView). Compiled with ARC.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 10). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "gui/plugins/PluginEditorWindow.h"

#import <Cocoa/Cocoa.h>

#include <algorithm>

@interface NereusPluginWindowDelegate : NSObject <NSWindowDelegate>
@property (nonatomic, assign) std::function<void()>* onClosed;
@end

@implementation NereusPluginWindowDelegate
- (BOOL)windowShouldClose:(NSWindow*)sender
{
    (void)sender;
    if (self.onClosed != nullptr && *self.onClosed) {
        (*self.onClosed)();   // the owner detaches the view and destroys us
    }
    return NO;
}
@end

namespace NereusSDR {

namespace {

class MacPluginWindow final : public PluginEditorWindow {
public:
    MacPluginWindow(const QString& title, QSize size, std::function<void()> onClosed)
        : m_onClosed(std::move(onClosed))
    {
        const NSRect frame = NSMakeRect(0, 0, std::max(size.width(), 200), std::max(size.height(), 100));
        m_window = [[NSWindow alloc] initWithContentRect:frame
                                               styleMask:(NSWindowStyleMaskTitled
                                                          | NSWindowStyleMaskClosable
                                                          | NSWindowStyleMaskMiniaturizable)
                                                 backing:NSBackingStoreBuffered
                                                   defer:NO];
        m_window.releasedWhenClosed = NO;
        m_window.title = title.toNSString();
        m_delegate = [[NereusPluginWindowDelegate alloc] init];
        m_delegate.onClosed = &m_onClosed;
        m_window.delegate = m_delegate;
        [m_window center];
    }

    ~MacPluginWindow() override
    {
        m_window.delegate = nil;
        m_delegate.onClosed = nullptr;
        [m_window orderOut:nil];
        [m_window close];
        m_window = nil;
        m_delegate = nil;
    }

    void* nativeParent() const override
    {
        return (__bridge void*)m_window.contentView;
    }

    void resizeContent(QSize size) override
    {
        [m_window setContentSize:NSMakeSize(size.width(), size.height())];
    }

    void show() override
    {
        [m_window makeKeyAndOrderFront:nil];
    }

    void raise() override
    {
        [m_window makeKeyAndOrderFront:nil];
    }

private:
    std::function<void()> m_onClosed;
    NSWindow* m_window{nil};
    NereusPluginWindowDelegate* m_delegate{nil};
};

} // namespace

QString PluginEditorWindow::unavailableReason()
{
    return {};
}

std::unique_ptr<PluginEditorWindow> PluginEditorWindow::create(const QString& title, QSize size,
                                                               std::function<void()> onClosed)
{
    return std::make_unique<MacPluginWindow>(title, size, std::move(onClosed));
}

} // namespace NereusSDR
