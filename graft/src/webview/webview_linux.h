#ifndef GRAFT_WEBVIEW_LINUX_H
#define GRAFT_WEBVIEW_LINUX_H

#include "webview.h"
#include <string>
#include <vector>

#ifdef __linux__
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>
#else
typedef void* GtkWidget;
typedef void* WebKitWebView;
#endif

namespace graft {

/**
 * @brief WebKitGTK-backed native window for the Graft framework on Linux.
 */
class WebViewLinux : public WebView {
public:
    WebViewLinux(const std::string& window_id, const std::string& title, int width, int height);
    ~WebViewLinux() override;

    bool initialize() override;
    void navigate(const std::string& url) override;
    void inject_script(const std::string& script) override;
    void emit_event(const std::string& name, const std::string& json) override;
    void execute_script(const std::string& js) override;
    void set_message_handler(MessageHandler handler) override;
    std::string get_window_id() const override { return window_id_; }
    int run() override;

private:
    static void on_window_destroy(GtkWidget* widget, gpointer data);
    static void on_script_message_received(WebKitUserContentManager* manager, WebKitJavascriptResult* result, gpointer data);

    std::string window_id_;
    std::string title_;
    int width_;
    int height_;
    
    GtkWidget* window_;
    GtkWidget* webview_;
    MessageHandler message_handler_;

    std::string pending_url_;
    std::vector<std::string> pending_scripts_;
};

} // namespace graft

#endif // GRAFT_WEBVIEW_LINUX_H
