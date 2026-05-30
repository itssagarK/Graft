#include "webview/webview_win.h"
#include "webview/window_manager.h"
#include "core/helpers.h"
#include "core/logger.h"
#include "core/resources.h"
#include <string>
#include <unordered_map>
#include <wrl.h>
#include <webview2.h>
#include <WebView2EnvironmentOptions.h>
#include <ShlObj.h>
#include <shlwapi.h>
#include <nlohmann/json.hpp>

#pragma comment(lib, "shlwapi.lib")

using namespace Microsoft::WRL;

namespace graft {

static std::unordered_map<HWND, WebViewWin*> g_window_map;

LRESULT CALLBACK WebViewWin::wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    auto it = g_window_map.find(hwnd);
    if (it != g_window_map.end()) {
        WebViewWin* webview = it->second;
        bool handled = false;
        LRESULT res = WindowManager::instance().handleMessage(hwnd, msg, wparam, lparam, handled);
        if (handled) return res;
        if (msg == WM_SIZE) webview->resize_webview();
        else if (msg == WM_DESTROY) {
            g_window_map.erase(hwnd);
            if (g_window_map.empty()) PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

WebViewWin::WebViewWin(const std::string& window_id, const std::string& title, int width, int height)
    : window_id_(window_id), title_(title), width_(width), height_(height),
      window_(nullptr), webview_(nullptr), controller_(nullptr), env_(nullptr) {}

WebViewWin::~WebViewWin() {
    if (window_) { g_window_map.erase(window_); WindowManager::instance().unregisterWindow(window_id_); }
    if (webview_) { webview_->Release(); webview_ = nullptr; }
    if (controller_) { controller_->Release(); controller_ = nullptr; }
    if (env_) { env_->Release(); env_ = nullptr; }
    if (window_) { DestroyWindow(window_); window_ = nullptr; }
}

#define WM_WEBVIEW_INIT_COMPLETE (WM_APP + 1)

bool WebViewWin::initialize() {
    static bool class_registered = false;
    if (!class_registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = wnd_proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"GraftWindow";
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        RegisterClassExW(&wc);
        class_registered = true;
    }

    // Create Window
    window_ = CreateWindowExW(0, L"GraftWindow", helpers::utf8_to_wide(title_).c_str(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, width_, height_, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window_) return false;
    g_window_map[window_] = this;
    WindowManager::instance().registerWindow(window_id_, window_);

    // UDF Setup
    std::wstring udf_path = L"C:\\GraftCache";
    CreateDirectoryW(L"C:\\GraftCache", NULL);

    // Options
    auto options = Make<CoreWebView2EnvironmentOptions>();
    options->put_AdditionalBrowserArguments(L"--no-sandbox --disable-gpu");

    GLOG_INFO("Attempting WebView2 Environment creation...");

    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, udf_path.c_str(), options.Get(),
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
            
            if (FAILED(result)) {
                GLOG_ERROR("Environment Callback Failed!");
                PostMessageW(window_, WM_WEBVIEW_INIT_COMPLETE, 0, 0); // Signal failure
                return result;
            }
            
            env_ = env; env_->AddRef();
            GLOG_INFO("Environment created, attempting Controller creation...");

            env->CreateCoreWebView2Controller(window_, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([this](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                
                if (FAILED(result)) {
                    GLOG_ERROR("Controller Callback Failed!");
                    PostMessageW(window_, WM_WEBVIEW_INIT_COMPLETE, 0, 0); // Signal failure
                    return result;
                }

                controller_ = controller;
                controller->get_CoreWebView2(&webview_);
                
                // Force Visible Size
                RECT bounds = { 0, 0, width_, height_ };
                controller_->put_Bounds(bounds);
                controller_->put_IsVisible(TRUE);

                // Render Handshake
                const wchar_t* html = L"<html><body style='background:#1e1e2e; color:#00ff88; font-family:sans-serif; display:flex; flex-direction:column; align-items:center; justify-content:center; height:100vh; margin:0; border:5px solid #00ff88; box-sizing:border-box;'><h1>🌿 GRAFT BOOTSTRAP SUCCESS</h1><p>The native engine has successfully handed off to the renderer.</p></body></html>";
                webview_->NavigateToString(html);

                ShowWindow(window_, SW_SHOWNORMAL);
                UpdateWindow(window_);
                
                GLOG_INFO("WebView2 initialization complete.");
                
                // SIGNAL SUCCESS TO THE MAIN THREAD
                PostMessageW(window_, WM_WEBVIEW_INIT_COMPLETE, 1, 0);

                return S_OK;
            }).Get());
            return S_OK;
        }).Get());

    if (FAILED(hr)) {
        GLOG_ERROR("Synchronous Create Failed!");
        return false;
    }

    // THE ROOT CAUSE FIX: The Localized Message Pump
    // We must wait here until the asynchronous callbacks above actually finish.
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_WEBVIEW_INIT_COMPLETE) {
            // Initialization is done (either success or failure)
            if (msg.wParam == 0) {
                 MessageBoxW(NULL, L"FATAL: WebView2 Asynchronous Initialization Failed.", L"Graft Error", MB_OK | MB_ICONERROR);
                 return false; 
            }
            break; // Exit the loop on success
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }

    return true; // We successfully waited for the browser to start
}

void WebViewWin::navigate(const std::string& url) {}
void WebViewWin::inject_script(const std::string& script) {}
void WebViewWin::emit_event(const std::string& name, const std::string& json) {}
void WebViewWin::execute_script(const std::string& js) {}
void WebViewWin::set_webview_created_callback(std::function<void(ICoreWebView2*)> callback) {}
void WebViewWin::set_message_handler(MessageHandler handler) {}
void WebViewWin::send_response(const ipc::Response& resp) {}
void WebViewWin::suspend() {}
void WebViewWin::resume() {}
void WebViewWin::setup_message_handler() {}

void WebViewWin::resize_webview() {
    if (controller_ && window_) { RECT bounds; GetClientRect(window_, &bounds); controller_->put_Bounds(bounds); }
}

int WebViewWin::run() {
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) { TranslateMessage(&msg); DispatchMessage(&msg); }
    return (int)msg.wParam;
}

std::unique_ptr<WebView> WebView::create(const std::string& window_id, const std::string& title, int width, int height) {
    return std::make_unique<WebViewWin>(window_id, title, width, height);
}

} // namespace graft
