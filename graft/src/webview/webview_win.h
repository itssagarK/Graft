#ifndef GRAFT_WEBVIEW_WIN_H
#define GRAFT_WEBVIEW_WIN_H

#include "webview.h"
#include <string>
#include <memory>
#include <functional>
#include <vector>
#include <windows.h>

struct ICoreWebView2;
struct ICoreWebView2Controller;
struct ICoreWebView2Environment;

namespace graft {

/**
 * @brief WebView2-backed native window for the Graft framework.
 *
 * Creates a Win32 window, initializes WebView2 COM objects,
 * sets up the IPC bridge, and integrates with WindowManager
 * for comprehensive window state management.
 */
class WebViewWin : public WebView {
public:
    WebViewWin(const std::string& window_id, const std::string& title, int width, int height);
    ~WebViewWin() override;

    /// Initialize the Win32 window + WebView2. Returns false on failure.
    bool initialize() override;

    /// Navigate the webview to a URL
    void navigate(const std::string& url) override;

    /// Inject JavaScript to execute on every page load
    void inject_script(const std::string& script) override;

    /// Dispatch a custom event to the frontend
    void emit_event(const std::string& name, const std::string& json) override;

    /// Execute arbitrary JavaScript in the webview
    void execute_script(const std::string& js) override;

    /// Send a response back to the frontend (handles shared memory)
    void send_response(const ipc::Response& resp) override;

    /// Post a read-only zero-copy shared memory buffer via WebView2 SharedBuffer API
    bool post_shared_buffer(const std::string& shm_name,
                            const void* data,
                            size_t size,
                            const std::string& metadata_json) override;

    /// Suspend the webview to save resources
    void suspend() override;

    /// Resume the webview from suspension
    void resume() override;

    /// Set callback for when WebView2 is ready
    void set_webview_created_callback(std::function<void(ICoreWebView2*)> callback);

    /// Set handler for messages received from the frontend
    void set_message_handler(MessageHandler handler) override;

    /// Get the native window handle
    HWND get_hwnd() const { return window_; }

    /// Get the window ID
    std::string get_window_id() const override { return window_id_; }

    /// Get the WebView2 interface
    ICoreWebView2* get_webview() const { return webview_; }

    /// Get the WebView2 controller
    ICoreWebView2Controller* get_controller() const { return controller_; }

    /// Run the Win32 message loop (blocks until WM_QUIT)
    int run() override;

    /// Process a single window message
    static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

private:
    void setup_message_handler();
    void resize_webview();

    std::string window_id_;
    std::string title_;
    int width_;
    int height_;
    HWND window_;
    ICoreWebView2* webview_;
    ICoreWebView2Controller* controller_;
    ICoreWebView2Environment* env_;
    EventCallback event_callback_;
    MessageHandler message_handler_;
    std::function<void(ICoreWebView2*)> webview_created_callback_;

    // Queued actions before WebView is ready
    std::string pending_url_;
    std::vector<std::string> pending_scripts_;
};

} // namespace graft

#endif // GRAFT_WEBVIEW_WIN_H
