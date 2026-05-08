#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include "webview_mac.h"
#include "core/logger.h"
#include "core/helpers.h"

@interface GraftMessageHandler : NSObject <WKScriptMessageHandler>
@property (nonatomic, assign) graft::WebViewMac* webview;
@end

@implementation GraftMessageHandler
- (void)userContentController:(WKUserContentController *)userContentController
      didReceiveScriptMessage:(WKScriptMessage *)message {
    if ([message.name isEqualToString:@"graft"]) {
        std::string msg = [message.body UTF8String];
        self.webview->handle_script_message(msg);
    }
}
@end

namespace graft {

WebViewMac::WebViewMac(const std::string& window_id, const std::string& title, int width, int height)
    : window_id_(window_id), title_(title), width_(width), height_(height),
      window_(nullptr), webview_(nullptr) {
}

WebViewMac::~WebViewMac() {
    if (window_) {
        [window_ close];
        window_ = nullptr;
    }
}

bool WebViewMac::initialize() {
    [NSApplication sharedApplication];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];

    NSRect frame = NSMakeRect(0, 0, width_, height_);
    NSUint styleMask = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable |
                       NSWindowStyleMaskResizable | NSWindowStyleMaskMiniaturizable;
    
    window_ = [[NSWindow alloc] initWithContentRect:frame
                                          styleMask:styleMask
                                            backing:NSBackingStoreBuffered
                                              defer:NO];
    
    [window_ setTitle:[NSString stringWithUTF8String:title_.c_str()]];
    [window_ center];
    [window_ makeKeyAndOrderFront:nil];

    WKWebViewConfiguration *config = [[WKWebViewConfiguration alloc] init];
    GraftMessageHandler *handler = [[GraftMessageHandler alloc] init];
    handler.webview = this;
    
    [config.userContentController addScriptMessageHandler:handler name:@"graft"];

    // Set up internal message handler bridge
    NSString *bridge = @"window.chrome = { webview: { postMessage: function(msg) { window.webkit.messageHandlers.graft.postMessage(msg); } } };";
    WKUserScript *script = [[WKUserScript alloc] initWithSource:bridge
                                                 injectionTime:WKUserScriptInjectionTimeAtDocumentStart
                                              forMainFrameOnly:YES];
    [config.userContentController addUserScript:script];

    webview_ = [[WKWebView alloc] initWithFrame:frame configuration:config];
    [window_ setContentView:webview_];

    if (!pending_url_.empty()) {
        navigate(pending_url_);
    }

    for (const auto& s : pending_scripts_) {
        inject_script(s);
    }
    pending_scripts_.clear();

    return true;
}

void WebViewMac::navigate(const std::string& url) {
    if (webview_) {
        NSString *nsurl = [NSString stringWithUTF8String:url.c_str()];
        NSURLRequest *request = [NSURLRequest requestWithURL:[NSURL URLWithString:nsurl]];
        [webview_ loadRequest:request];
    } else {
        pending_url_ = url;
    }
}

void WebViewMac::inject_script(const std::string& script) {
    if (webview_) {
        NSString *source = [NSString stringWithUTF8String:script.c_str()];
        WKUserScript *us = [[WKUserScript alloc] initWithSource:source
                                                  injectionTime:WKUserScriptInjectionTimeAtDocumentStart
                                               forMainFrameOnly:YES];
        [webview_.configuration.userContentController addUserScript:us];
    } else {
        pending_scripts_.push_back(script);
    }
}

void WebViewMac::emit_event(const std::string& name, const std::string& json) {
    std::string js = "window.dispatchEvent(new CustomEvent('graft-event', { detail: { name: '" + name + "', data: " + json + " } }));";
    execute_script(js);
}

void WebViewMac::execute_script(const std::string& js) {
    if (webview_) {
        NSString *nsjs = [NSString stringWithUTF8String:js.c_str()];
        [webview_ evaluateJavaScript:nsjs completionHandler:nil];
    }
}

void WebViewMac::set_message_handler(MessageHandler handler) {
    message_handler_ = handler;
}

void WebViewMac::handle_script_message(const std::string& msg) {
    if (message_handler_) {
        std::string response = message_handler_(window_id_, msg);
        if (!response.empty()) {
            std::string js = "if (window.__GRAFT_IPC_RESPONSE__) window.__GRAFT_IPC_RESPONSE__(" + response + ");";
            execute_script(js);
        }
    }
}

int WebViewMac::run() {
    [NSApp run];
    return 0;
}

#ifdef __APPLE__
std::unique_ptr<WebView> WebView::create(const std::string& window_id, const std::string& title, int width, int height) {
    return std::make_unique<WebViewMac>(window_id, title, width, height);
}
#endif

} // namespace graft
