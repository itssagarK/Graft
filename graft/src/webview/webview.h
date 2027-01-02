#ifndef GRAFT_WEBVIEW_H
#define GRAFT_WEBVIEW_H

#include <string>
#include <memory>
#include <functional>
#include "ipc/message.h"

namespace graft {

/**
 * @brief Cross-platform WebView interface.
 *
 * Provides a unified API for interacting with the native OS webview
 * (WebView2 on Windows, WKWebView on macOS, WebKitGTK on Linux).
 */
class WebView {
public:
    using EventCallback = std::function<void(const std::string&, const std::string&)>;
    using MessageHandler = std::function<std::string(const std::string&, const std::string&)>;

    virtual ~WebView() = default;

    /// Initialize the native window and webview. Returns false on failure.
    virtual bool initialize() = 0;

    /// Navigate the webview to a URL
    virtual void navigate(const std::string& url) = 0;

    /// Inject JavaScript to execute on every page load
    virtual void inject_script(const std::string& script) = 0;

    /// Dispatch a custom event to the frontend
    virtual void emit_event(const std::string& name, const std::string& json) = 0;

    /// Execute arbitrary JavaScript in the webview
    virtual void execute_script(const std::string& js) = 0;

    /// Send a response back to the frontend (handles shared memory)
    virtual void send_response(const ipc::Response& resp) = 0;

    /// Post a read-only zero-copy shared memory buffer to the frontend (WebView2 SharedBuffer when supported)
    virtual bool post_shared_buffer(const std::string& /*shm_name*/,
                                    const void* /*data*/,
                                    size_t /*size*/,
                                    const std::string& /*metadata_json*/) {
        return false;
    }

    /// Suspend the webview to save resources
    virtual void suspend() = 0;

    /// Resume the webview from suspension
    virtual void resume() = 0;

    /// Set handler for messages received from the frontend
    virtual void set_message_handler(MessageHandler handler) = 0;

    /// Get the window ID
    virtual std::string get_window_id() const = 0;

    /// Run the native event loop (blocks until the application exits)
    virtual int run() = 0;

    /// Factory method to create an OS-specific WebView instance
    static std::unique_ptr<WebView> create(const std::string& window_id, const std::string& title, int width, int height);
};

} // namespace graft

#endif // GRAFT_WEBVIEW_H
