#ifndef GRAFT_WEBVIEW_MAC_H
#define GRAFT_WEBVIEW_MAC_H

#include "webview.h"
#include <string>
#include <vector>

#ifdef __OBJC__
@class NSWindow;
@class WKWebView;
#else
struct NSWindow;
struct WKWebView;
#endif

namespace graft {

/**
 * @brief WKWebView-backed native window for the Graft framework on macOS.
 */
class WebViewMac : public WebView {
public:
    WebViewMac(const std::string& window_id, const std::string& title, int width, int height);
    ~WebViewMac() override;

    bool initialize() override;
    void navigate(const std::string& url) override;
    void inject_script(const std::string& script) override;
    void emit_event(const std::string& name, const std::string& json) override;
    void execute_script(const std::string& js) override;
    void set_message_handler(MessageHandler handler) override;
    std::string get_window_id() const override { return window_id_; }
    int run() override;

    // Helper for Objective-C bridge
    void handle_script_message(const std::string& msg);

private:
    std::string window_id_;
    std::string title_;
    int width_;
    int height_;
    
    NSWindow* window_;
    WKWebView* webview_;
    MessageHandler message_handler_;

    std::string pending_url_;
    std::vector<std::string> pending_scripts_;
};

} // namespace graft

#endif // GRAFT_WEBVIEW_MAC_H