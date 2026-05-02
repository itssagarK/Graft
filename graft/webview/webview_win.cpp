#include "webview_win.h"
#include "core/logger.h"
#include <string>
#include <wrl.h>
#include <webview2.h>
#include <ShlObj.h>
#include <iostream>
#include <map>

#pragma comment(lib, "WebView2Loader.lib")

using namespace Microsoft::WRL;

static std::wstring s_token;
static std::wstring s_pipe_name;
static int s_port = 9876;
static std::function<void(const std::string&, const std::string&)> s_event_cb;
static ICoreWebView2* s_webview = nullptr;

namespace graft {

void PostQuitMessage(int code) {
    PostThreadMessage(GetCurrentThreadId(), WM_QUIT, code, 0);
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

WebView::WebView(const std::string& title, int width, int height)
    : title_(title), width_(width), height_(height),
      window_(nullptr), webview_(nullptr), controller_(nullptr) {}

WebView::~WebView() {
    if (webview_) {
        webview_->Release();
        webview_ = nullptr;
    }
    if (controller_) {
        controller_->Release();
        controller_ = nullptr;
    }
    if (window_) {
        DestroyWindow(window_);
        window_ = nullptr;
    }
}

bool WebView::initialize() {
    // Register window class
    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"GraftWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    RegisterClassExW(&wc);

    // Create window
    window_ = CreateWindowExW(
        0, L"GraftWindow", std::wstring(title_.begin(), title_.end()).c_str(),
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
        width_, height_, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr
    );

    if (!window_) {
        GRAFT_LOG_ERROR("Failed to create window");
        return false;
    }

    GRAFT_LOG_INFO("Window created, initializing WebView2...");

    // Create WebView2 environment
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, nullptr, nullptr,
        Callback<ICoreWebView2EnvironmentCompletedHandler>([this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(result)) {
                GRAFT_LOG_ERROR("Failed to create WebView2 environment: " + std::to_string(result));
                return result;
            }

            GRAFT_LOG_INFO("WebView2 environment created");

            // Create controller
            env->CreateCoreWebView2Controller(window_, Callback<ICoreWebView2ControllerCompletedHandler>([this](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                if (FAILED(result)) {
                    GRAFT_LOG_ERROR("Failed to create WebView2 controller: " + std::to_string(result));
                    return result;
                }

                controller_ = controller;
                controller->get_WebView(&webview_);

                if (!webview_) {
                    GRAFT_LOG_ERROR("Failed to get WebView");
                    return E_FAIL;
                }

                GRAFT_LOG_INFO("WebView2 controller created");

                // Set up webview created callback
                if (webview_created_callback_) {
                    webview_created_callback_(webview_);
                }

                // Set up message handler
                setup_message_handler();

                // Inject initialization script
                std::wstring init_script = L"window.__GRAFT_TOKEN__='" + s_token + L"'; window.__GRAFT_PIPE__='" + s_pipe_name + L"'; window.__GRAFT_PORT__=" + std::to_wstring(s_port) + L";";
                webview_->AddScriptToExecuteOnDocumentCreated(init_script.c_str(), nullptr);

                // Make window visible
                controller->put_IsVisible(true);

                // Set window title
                controller->put_Title(std::wstring(title_.begin(), title_.end()).c_str());

                GRAFT_LOG_INFO("WebView2 initialized successfully");

                return S_OK;
            }).Get());

            return S_OK;
        }).Get()
    );

    if (FAILED(hr)) {
        GRAFT_LOG_ERROR("Failed to create WebView2 environment (hr): " + std::to_string(hr));
        return false;
    }

    ShowWindow(window_, SW_SHOW);
    UpdateWindow(window_);

    return true;
}

void WebView::navigate(const std::string& url) {
    if (webview_) {
        GRAFT_LOG_INFO("Navigating to: " + url);
        webview_->Navigate(std::wstring(url.begin(), url.end()).c_str());
    }
}

void WebView::inject_script(const std::string& script) {
    if (webview_) {
        webview_->AddScriptToExecuteOnDocumentCreated(
            std::wstring(script.begin(), script.end()).c_str(), nullptr);
    }
}

void WebView::emit_event(const std::string& name, const std::string& json) {
    if (webview_) {
        std::string js = "window.dispatchEvent(new CustomEvent('" + name + "', { detail: " + json + " }));";
        webview_->ExecuteScript(std::wstring(js.begin(), js.end()).c_str(), nullptr);
    }
}

void WebView::set_webview_created_callback(std::function<void(ICoreWebView2*)> callback) {
    webview_created_callback_ = callback;
}

void WebView::set_message_handler(MessageHandler handler) {
    message_handler_ = handler;
}

void WebView::setup_message_handler() {
    if (!webview_) return;

    webview_->add_WebMessageReceived(
        Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [this](ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                LPWSTR message;
                args->TryGetWebMessageAsString(&message);
                if (message) {
                    std::wstring wmsg(message);
                    std::string msg(wmsg.begin(), wmsg.end());
                    CoTaskMemFree(message);

                    if (message_handler_) {
                        std::string response = message_handler_(msg);
                        // Send response back via ExecuteScript
                        // Wrap in a function call that the client library will listen for
                        std::string js = "window.__GRAFT_IPC_RESPONSE__(" + response + ")";
                        std::wstring wjs(js.begin(), js.end());
                        webview_->ExecuteScript(wjs.c_str(), nullptr);
                    }
                }
                return S_OK;
            }).Get(), nullptr);
}

int WebView::run() {
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

} // namespace graft

extern "C" {

__declspec(dllexport) void graft_set_token(const wchar_t* token) {
    s_token = token;
}

__declspec(dllexport) void graft_set_pipe_name(const wchar_t* pipe_name) {
    s_pipe_name = pipe_name;
}

__declspec(dllexport) void graft_set_port(int port) {
    s_port = port;
}

__declspec(dllexport) void graft_set_event_callback(void (*cb)(const char*, const char*)) {
    // Stored callback would go here
}

} // extern "C"
