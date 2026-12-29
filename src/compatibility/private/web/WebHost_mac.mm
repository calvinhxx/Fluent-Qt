#include "WebHost_p.h"
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include <QGuiApplication>
#include <QWidget>
#include <QPointer>

@interface FluentWebNavigation : NSObject <WKNavigationDelegate, WKUIDelegate>
{
@public
    std::shared_ptr<compatibility::detail::InlineNavigation> requests;
}
@end
@implementation FluentWebNavigation
- (void)webView:(WKWebView*)view
    decidePolicyForNavigationAction:(WKNavigationAction*)action
    decisionHandler:(void (^)(WKNavigationActionPolicy))decide
{
    // loadHTMLString uses Other. A reload or history traversal would lose the active document.
    // zh_CN: 加载内联文档的类型是 Other。拒绝刷新和历史跳转，避免丢失当前文档。
    const BOOL local = action.navigationType == WKNavigationTypeOther && action.targetFrame.mainFrame
        && [action.request.URL.absoluteString isEqualToString:@"about:blank"] && requests && requests->accept();
    decide(local ? WKNavigationActionPolicyAllow : WKNavigationActionPolicyCancel);
}
- (void)webView:(WKWebView*)view runOpenPanelWithParameters:(WKOpenPanelParameters*)parameters
    initiatedByFrame:(WKFrameInfo*)frame completionHandler:(void (^)(NSArray<NSURL*>*))completion
{
    completion(nil);
}
@end

namespace compatibility::detail {
namespace {
class CocoaWebHost final : public WebHost {
public:
    bool initialize(QWidget* surface)
    {
        m_surface = surface;
        NSView* parent = (__bridge NSView*)reinterpret_cast<void*>(surface->winId());
        if (!parent || !m_surface)
            return false;
        // webview installs its own NSWindow.contentView. Never give it Qt's top-level window.
        m_window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 1, 1)
                                               styleMask:NSWindowStyleMaskBorderless
                                                 backing:NSBackingStoreBuffered
                                                   defer:YES];
        if (!m_window)
            return false;
        m_window.releasedWhenClosed = NO;
        m_handle = webview_create(0, (__bridge void*)m_window);
        if (!m_handle)
            return false;
        m_view = (__bridge WKWebView*)webview_get_native_handle(m_handle, WEBVIEW_NATIVE_HANDLE_KIND_UI_WIDGET);
        if (!m_view)
            return false;
        m_window.contentView = nil;
        m_navigation = [FluentWebNavigation new];
        m_navigation->requests = m_inlineNavigation;
        m_upstreamDelegate = m_view.UIDelegate;
        m_view.UIDelegate = m_navigation;
        m_view.navigationDelegate = m_navigation;
        m_view.allowsBackForwardNavigationGestures = NO;
        m_view.autoresizingMask = NSViewWidthSizable | NSViewHeightSizable;
        sync();
        return true;
    }

    ~CocoaWebHost() override
    {
        [m_view stopLoading];
        [m_view.configuration.userContentController removeScriptMessageHandlerForName:@"__webview__"];
        m_view.navigationDelegate = nil;
        // webview_destroy releases the delegate that it originally created.
        m_view.UIDelegate = m_upstreamDelegate;
        [m_view removeFromSuperview];
        if (m_handle)
            webview_destroy(m_handle);
    }

    void* handle() const override { return m_handle; }
    QString cssColor(const QColor& color) const override
    {
        // Qt raster widgets use display RGB. WebKit interprets plain rgba() as sRGB.
        NSColorSpace* display = m_view.window.screen.colorSpace;
        if (!display || display.colorSpaceModel != NSColorSpaceModelRGB)
            return WebHost::cssColor(color);
        const CGFloat values[] = {color.redF(), color.greenF(), color.blueF(), color.alphaF()};
        NSColor* source = [NSColor colorWithColorSpace:display components:values count:4];
        NSColor* converted = [source colorUsingColorSpace:NSColorSpace.displayP3ColorSpace];
        if (!converted)
            return WebHost::cssColor(color);
        return QStringLiteral("color(display-p3 %1 %2 %3 / %4)")
            .arg(converted.redComponent, 0, 'f', 6)
            .arg(converted.greenComponent, 0, 'f', 6)
            .arg(converted.blueComponent, 0, 'f', 6)
            .arg(converted.alphaComponent, 0, 'f', 4);
    }
    void sync() override
    {
        // Reparenting can replace Qt's NSView. Never create a surface while Qt is tearing it down.
        // zh_CN: 更换父控件后 Qt 可能替换 NSView，同步时只使用现有句柄。
        if (!m_surface)
            return;
        NSView* parent = (__bridge NSView*)reinterpret_cast<void*>(m_surface->internalWinId());
        if (!parent)
            return;
        if (m_view.superview != parent)
            [parent addSubview:m_view];
        m_view.frame = parent.bounds;
        // WebKit already maps points to backing pixels. Apply only Qt's additional UI scale.
        if (@available(macOS 11.0, *)) {
            const CGFloat backing = m_view.window.backingScaleFactor;
            if (m_surface && backing > 0) {
                const CGFloat scale = m_surface->devicePixelRatioF() / backing;
                if (!qFuzzyCompare(m_view.pageZoom, scale))
                    m_view.pageZoom = scale;
            }
        }
    }
    void focus() override { [m_view.window makeFirstResponder:m_view]; }

private:
    QPointer<QWidget> m_surface;
    NSWindow* m_window = nil;
    WKWebView* m_view = nil;
    id<WKUIDelegate> m_upstreamDelegate = nil;
    FluentWebNavigation* m_navigation = nil;
    webview_t m_handle = nullptr;
};
} // namespace

std::unique_ptr<WebHost> createWebHost(QWidget* surface, QString* error)
{
    if (QGuiApplication::platformName() == QStringLiteral("cocoa")) {
        auto host = std::make_unique<CocoaWebHost>();
        if (host->initialize(surface))
            return host;
    }
    if (error)
        *error = QStringLiteral("WebBridge needs a native Cocoa window and WKWebView.");
    return {};
}

QString webHostBackend()
{
    return QStringLiteral("WKWebView");
}
} // namespace compatibility::detail
