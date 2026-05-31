#include "webview_linux.h"
#include "webview/window_manager.h"
#include "core/logger.h"
#include "core/helpers.h"
#include "core/resources.h"

#ifdef __linux__
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>

namespace graft {

class WebViewLinux::Impl {
public:
    GtkWidget* window = nullptr;
    GtkWidget* webview = nullptr;
};

WebViewLinux::WebViewLinux(const std::string& window_id, const std::string& title, int width, int height)
    : WebView(window_id, title, width, height), impl_(std::make_unique<Impl>()) {
}

WebViewLinux::~WebViewLinux() {
    if (impl_->window) {
        gtk_widget_destroy(impl_->window);
    }
}

bool WebViewLinux::initialize() {
    if (!gtk_init_check(nullptr, nullptr)) {
        GLOG_ERROR("Failed to initialize GTK");
        return false;
    }

    impl_->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(impl_->window), title_.c_str());
    gtk_window_set_default_size(GTK_WINDOW(impl_->window), width_, height_);

    // Register with WindowManager
    WindowManager::instance().registerWindow(window_id_, (NativeHandle)impl_->window);

    // Setup WebKit
    impl_->webview = webkit_web_view_new();
    gtk_container_add(GTK_CONTAINER(impl_->window), impl_->webview);

    // Handle messages from JS
    WebKitUserContentManager* content_manager = webkit_web_view_get_user_content_manager(WEBKIT_WEB_VIEW(impl_->webview));
    webkit_user_content_manager_register_script_message_handler(content_manager, "graft");

    g_signal_connect(content_manager, "script-message-received::graft", G_CALLBACK(+[](WebKitUserContentManager* manager, WebKitJavascriptResult* result, gpointer user_data) {
        WebViewLinux* self = static_cast<WebViewLinux*>(user_data);
        JSCValue* value = webkit_javascript_result_get_js_value(result);
        char* message = jsc_value_to_string(value);
        
        if (self->handler_) {
            std::string response = self->handler_(self->window_id_, message);
            self->execute_script("__GRAFT_IPC_RESPONSE__(" + response + ")");
        }
        
        g_free(message);
    }), this);

    // Window close signal
    g_signal_connect(impl_->window, "destroy", G_CALLBACK(+[](GtkWidget* widget, gpointer user_data) {
        WebViewLinux* self = static_cast<WebViewLinux*>(user_data);
        WindowManager::instance().unregisterWindow(self->window_id_);
    }), this);

    gtk_widget_show_all(impl_->window);

    if (!pending_url_.empty()) {
        webkit_web_view_load_uri(WEBKIT_WEB_VIEW(impl_->webview), pending_url_.c_str());
        pending_url_.clear();
    }

    return true;
}

void WebViewLinux::navigate(const std::string& url) {
    if (impl_->webview) {
        webkit_web_view_load_uri(WEBKIT_WEB_VIEW(impl_->webview), url.c_str());
    } else {
        pending_url_ = url;
    }
}

void WebViewLinux::execute_script(const std::string& script) {
    if (impl_->webview) {
        webkit_web_view_run_javascript(WEBKIT_WEB_VIEW(impl_->webview), script.c_str(), nullptr, nullptr, nullptr);
    }
}

void WebViewLinux::inject_script(const std::string& script) {
    if (impl_->webview) {
        WebKitUserContentManager* cm = webkit_web_view_get_user_content_manager(WEBKIT_WEB_VIEW(impl_->webview));
        WebKitUserScript* s = webkit_user_script_new(script.c_str(), WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES, WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START, nullptr, nullptr);
        webkit_user_content_manager_add_script(cm, s);
        webkit_user_script_unref(s);
    }
}

std::unique_ptr<WebView> WebView::create(const std::string& window_id, const std::string& title, int width, int height) {
    return std::make_unique<WebViewLinux>(window_id, title, width, height);
}

} // namespace graft
#endif
