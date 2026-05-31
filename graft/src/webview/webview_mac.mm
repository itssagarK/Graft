#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include "webview_mac.h"
#include "webview/window_manager.h"
#include "core/logger.h"
#include "core/helpers.h"

#ifdef __APPLE__

@interface GraftMessageHandler : NSObject <WKScriptMessageHandler>
@property (nonatomic, assign) graft::WebViewMac* webview;
@end

@implementation GraftMessageHandler
- (void)userContentController:(WKUserContentManager *)userContentController didReceiveScriptMessage:(WKScriptMessage *)message {
    if ([message.name isEqualToString:@"graft"]) {
        std::string jsonMsg = [message.body UTF8String];
        if (self.webview->handler_) {
            std::string response = self.webview->handler_(self.webview->window_id_, jsonMsg);
            self.webview->execute_script("__GRAFT_IPC_RESPONSE__(" + response + ")");
        }
    }
}
@end

namespace graft {

class WebViewMac::Impl {
public:
    NSWindow* window;
    WKWebView* webview;
    GraftMessageHandler* handler;
};

WebViewMac::WebViewMac(const std::string& window_id, const std::string& title, int width, int height)
    : WebView(window_id, title, width, height), impl_(std::make_unique<Impl>()) {
}

WebViewMac::~WebViewMac() {
    [impl_->window close];
}

bool WebViewMac::initialize() {
    NSRect frame = NSMakeRect(0, 0, width_, height_);
    NSUInteger style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable;
    
    impl_->window = [[NSWindow alloc] initWithContentRect:frame styleMask:style backing:NSBackingStoreBuffered defer:NO];
    [impl_->window setTitle:[NSString stringWithUTF8String:title_.c_str()]];
    [impl_->window center];

    // Register with WindowManager
    WindowManager::instance().registerWindow(window_id_, (NativeHandle)impl_->window);

    // Setup WebKit
    WKWebViewConfiguration* config = [[WKWebViewConfiguration alloc] init];
    impl_->handler = [[GraftMessageHandler alloc] init];
    impl_->handler.webview = this;
    [config.userContentController addScriptMessageHandler:impl_->handler name:@"graft"];

    impl_->webview = [[WKWebView alloc] initWithFrame:frame configuration:config];
    [impl_->window setContentView:impl_->webview];

    [impl_->window makeKeyAndOrderFront:nil];

    if (!pending_url_.empty()) {
        NSString* nsUrl = [NSString stringWithUTF8String:pending_url_.c_str()];
        NSURLRequest* request = [NSURLRequest requestWithURL:[NSURL URLWithString:nsUrl]];
        [impl_->webview loadRequest:request];
        pending_url_.clear();
    }

    return true;
}

void WebViewMac::navigate(const std::string& url) {
    if (impl_->webview) {
        NSString* nsUrl = [NSString stringWithUTF8String:url.c_str()];
        NSURLRequest* request = [NSURLRequest requestWithURL:[NSURL URLWithString:nsUrl]];
        [impl_->webview loadRequest:request];
    } else {
        pending_url_ = url;
    }
}

void WebViewMac::execute_script(const std::string& script) {
    NSString* nsScript = [NSString stringWithUTF8String:script.c_str()];
    [impl_->webview evaluateJavaScript:nsScript completionHandler:nil];
}

void WebViewMac::inject_script(const std::string& script) {
    NSString* nsScript = [NSString stringWithUTF8String:script.c_str()];
    WKUserScript* userScript = [[WKUserScript alloc] initWithSource:nsScript injectionTime:WKUserScriptInjectionTimeAtDocumentStart forMainFrameOnly:YES];
    [impl_->webview.configuration.userContentController addUserScript:userScript];
}

std::unique_ptr<WebView> WebView::create(const std::string& window_id, const std::string& title, int width, int height) {
    return std::make_unique<WebViewMac>(window_id, title, width, height);
}

} // namespace graft
#endif
