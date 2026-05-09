#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>
#include "webview_mac.h"
#include "core/logger.h"
#include "core/helpers.h"
#include "core/resources.h"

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

@interface GraftSchemeHandler : NSObject <WKURLSchemeHandler>
@end

@implementation GraftSchemeHandler
- (void)webView:(WKWebView *)webView startURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
    NSURL *url = urlSchemeTask.request.URL;
    if ([url.scheme isEqualToString:@"graft"]) {
        std::string path = [[url path] UTF8String] ? [[url path] UTF8String] : "";
        std::string host = [[url host] UTF8String] ? [[url host] UTF8String] : "";
        
        std::string full_path;
        if (host == "app" || host.empty()) {
            full_path = path.empty() || path == "/" ? "app/index.html" : "app" + path;
        } else {
            full_path = host + path;
        }
        
        // Remove leading slash if present
        if (!full_path.empty() && full_path[0] == '/') {
            full_path = full_path.substr(1);
        }
        
        if (!graft::helpers::starts_with(full_path, "app/") && !graft::helpers::starts_with(full_path, "client/")) {
            full_path = "app/" + full_path;
        }

        std::string content = graft::Resources::instance().read(full_path);
        if (!content.empty()) {
            std::string ext = graft::helpers::get_extension(full_path);
            std::string mime = graft::helpers::get_content_type(ext);

            NSData *data = [NSData dataWithBytes:content.data() length:content.size()];
            NSURLResponse *response = [[NSURLResponse alloc] initWithURL:url
                                                                MIMEType:[NSString stringWithUTF8String:mime.c_str()]
                                                   expectedContentLength:content.size()
                                                        textEncodingName:nil];
            
            [urlSchemeTask didReceiveResponse:response];
            [urlSchemeTask didReceiveData:data];
            [urlSchemeTask didFinish];
        } else {
            NSError *error = [NSError errorWithDomain:NSURLErrorDomain code:NSURLErrorFileDoesNotExist userInfo:nil];
            [urlSchemeTask didFailWithError:error];
        }
    }
}

- (void)webView:(WKWebView *)webView stopURLSchemeTask:(id<WKURLSchemeTask>)urlSchemeTask {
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
    
    GraftSchemeHandler *schemeHandler = [[GraftSchemeHandler alloc] init];
    [config setURLSchemeHandler:schemeHandler forURLScheme:@"graft"];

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
