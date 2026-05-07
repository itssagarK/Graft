#include "webview_mac.h"
#include "core/logger.h"

// Note: This is a stub implementation.
// Full Objective-C++ Cocoa/WKWebView implementation will be added here.

namespace graft {

WebViewMac::WebViewMac(const std::string& window_id, const std::string& title, int width, int height)
    : window_id_(window_id), title_(title), width_(width), height_(height),
      window_(nullptr), webview_(nullptr) {
}

WebViewMac::~WebViewMac() {
    // Cleanup Cocoa objects
}

bool WebViewMac::initialize() {
    GLOG_INFO("macOS WebView initialization stub called for window: " + window_id_);
    // TODO: Create NSWindow and WKWebView
    return true;
}

void WebViewMac::navigate(const std::string& url) {
    pending_url_ = url;
    // TODO: Load NSURLRequest in WKWebView
}

void WebViewMac::inject_script(const std::string& script) {
    pending_scripts_.push_back(script);
    // TODO: Add WKUserScript to WKUserContentController
}

void WebViewMac::emit_event(const std::string& name, const std::string& json) {
    std::string js = "window.dispatchEvent(new CustomEvent('graft-event', { detail: { name: '" + name + "', data: " + json + " } }));";
    execute_script(js);
}

void WebViewMac::execute_script(const std::string& js) {
    // TODO: Call evaluateJavaScript on WKWebView
}

void WebViewMac::set_message_handler(MessageHandler handler) {
    message_handler_ = handler;
    // TODO: Add WKScriptMessageHandler
}

int WebViewMac::run() {
    // TODO: Run NSApplication sharedApplication run
    return 0;
}

#ifdef __APPLE__
std::unique_ptr<WebView> WebView::create(const std::string& window_id, const std::string& title, int width, int height) {
    return std::make_unique<WebViewMac>(window_id, title, width, height);
}
#endif

} // namespace graft