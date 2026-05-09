#include "webview_linux.h"
#include "core/logger.h"
#include "core/helpers.h"
#include "core/resources.h"
#include <gio/gio.h>

#ifdef __linux__
#include <gtk/gtk.h>
#include <webkit2/webkit2.h>
#endif

namespace graft {

#ifdef __linux__
static void graft_scheme_request_cb(WebKitURISchemeRequest* request, gpointer user_data) {
    const gchar* uri = webkit_uri_scheme_request_get_uri(request);
    std::string s_uri(uri);

    if (helpers::starts_with(s_uri, "graft://")) {
        std::string path = s_uri.substr(8);
        if (path.empty() || path == "app" || path == "app/") path = "app/index.html";
        if (!helpers::starts_with(path, "app/") && !helpers::starts_with(path, "client/")) {
            path = "app/" + path;
        }

        std::string content = Resources::instance().read(path);
        if (!content.empty()) {
            std::string ext = helpers::get_extension(path);
            std::string mime = helpers::get_content_type(ext);

            gpointer data = g_malloc(content.size());
            memcpy(data, content.data(), content.size());

            GInputStream* stream = g_memory_input_stream_new_from_data(data, content.size(), g_free);
            webkit_uri_scheme_request_finish(request, stream, content.size(), mime.c_str());
            g_object_unref(stream);
            return;
        }
    }

    GError* error = g_error_new(G_FILE_ERROR, G_FILE_ERROR_NOENT, "Resource not found");
    webkit_uri_scheme_request_finish_error(request, error);
    g_error_free(error);
}
#endif

WebViewLinux::WebViewLinux(const std::string& window_id, const std::string& title, int width, int height)
    : window_id_(window_id), title_(title), width_(width), height_(height),
      window_(nullptr), webview_(nullptr) {
}

WebViewLinux::~WebViewLinux() {
}

bool WebViewLinux::initialize() {
#ifdef __linux__
    if (!gtk_init_check(nullptr, nullptr)) {
        GLOG_ERROR("Failed to initialize GTK");
        return false;
    }

    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window_), title_.c_str());
    gtk_window_set_default_size(GTK_WINDOW(window_), width_, height_);
    g_signal_connect(window_, "destroy", G_CALLBACK(on_window_destroy), this);

    webview_ = webkit_web_view_new();
    gtk_container_add(GTK_CONTAINER(window_), webview_);

    // Register graft:// custom scheme
    WebKitWebContext* context = webkit_web_view_get_context(WEBKIT_WEB_VIEW(webview_));
    webkit_web_context_register_uri_scheme(context, "graft", graft_scheme_request_cb, nullptr, nullptr);

    // Setup IPC
    WebKitUserContentManager* manager = webkit_web_view_get_user_content_manager(WEBKIT_WEB_VIEW(webview_));
    webkit_user_content_manager_register_script_message_handler(manager, "graft");
    g_signal_connect(manager, "script-message-received::graft", G_CALLBACK(on_script_message_received), this);

    // Set up internal message handler bridge
    inject_script(R"(
        window.chrome = {
            webview: {
                postMessage: function(msg) {
                    window.webkit.messageHandlers.graft.postMessage(msg);
                }
            }
        };
    )");

    gtk_widget_show_all(window_);

    if (!pending_url_.empty()) {
        navigate(pending_url_);
    }

    for (const auto& script : pending_scripts_) {
        inject_script(script);
    }
    pending_scripts_.clear();

    return true;
#else
    GLOG_ERROR("Linux WebView initialization called on non-Linux platform");
    return false;
#endif
}

void WebViewLinux::navigate(const std::string& url) {
#ifdef __linux__
    if (webview_) {
        webkit_web_view_load_uri(WEBKIT_WEB_VIEW(webview_), url.c_str());
    } else {
        pending_url_ = url;
    }
#endif
}

void WebViewLinux::inject_script(const std::string& script) {
#ifdef __linux__
    if (webview_) {
        WebKitUserContentManager* manager = webkit_web_view_get_user_content_manager(WEBKIT_WEB_VIEW(webview_));
        webkit_user_content_manager_add_script(manager, webkit_user_script_new(
            script.c_str(), WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES, WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START, nullptr, nullptr));
    } else {
        pending_scripts_.push_back(script);
    }
#endif
}

void WebViewLinux::emit_event(const std::string& name, const std::string& json) {
    std::string js = "window.dispatchEvent(new CustomEvent('graft-event', { detail: { name: '" + name + "', data: " + json + " } }));";
    execute_script(js);
}

void WebViewLinux::execute_script(const std::string& js) {
#ifdef __linux__
    if (webview_) {
        webkit_web_view_run_javascript(WEBKIT_WEB_VIEW(webview_), js.c_str(), nullptr, nullptr, nullptr);
    }
#endif
}

void WebViewLinux::set_message_handler(MessageHandler handler) {
    message_handler_ = handler;
}

int WebViewLinux::run() {
#ifdef __linux__
    gtk_main();
#endif
    return 0;
}

#ifdef __linux__
void WebViewLinux::on_window_destroy(GtkWidget* widget, gpointer data) {
    gtk_main_quit();
}

void WebViewLinux::on_script_message_received(WebKitUserContentManager* manager, WebKitJavascriptResult* result, gpointer data) {
    WebViewLinux* self = static_cast<WebViewLinux*>(data);
    if (!self->message_handler_) return;

    JSCValue* value = webkit_javascript_result_get_js_value(result);
    if (jsc_value_is_string(value)) {
        char* str = jsc_value_to_string(value);
        std::string msg(str);
        g_free(str);
        
        std::string response = self->message_handler_(self->window_id_, msg);
        if (!response.empty()) {
            // We need a way to send the response back. 
            // In Windows we used a global JS function.
            std::string js = "if (window.__GRAFT_IPC_RESPONSE__) window.__GRAFT_IPC_RESPONSE__(" + response + ");";
            self->execute_script(js);
        }
    }
}

std::unique_ptr<WebView> WebView::create(const std::string& window_id, const std::string& title, int width, int height) {
    return std::make_unique<WebViewLinux>(window_id, title, width, height);
}
#endif

} // namespace graft
