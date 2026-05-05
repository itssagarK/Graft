#include "webview/webview_win.h"
#include "webview/window_manager.h"
#include "core/helpers.h"
#include "core/logger.h"
#include <string>
#include <wrl.h>
#include <webview2.h>
#include <ShlObj.h>

using namespace Microsoft::WRL;

namespace graft {

static WebView* g_active_webview = nullptr;

LRESULT CALLBACK WebView::wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (g_active_webview && g_active_webview->get_hwnd() == hwnd) {
        bool handled = false;
        LRESULT res = WindowManager::instance().handleMessage(hwnd, msg, wparam, lparam, handled);
        if (handled) return res;

        if (msg == WM_SIZE) {
            g_active_webview->resize_webview();
        } else if (msg == WM_DESTROY) {
            PostQuitMessage(0);
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

WebView::WebView(const std::string& title, int width, int height)
    : title_(title), width_(width), height_(height),
      window_(nullptr), webview_(nullptr), controller_(nullptr) {
    g_active_webview = this;
}

WebView::~WebView() {
    if (g_active_webview == this) {
        g_active_webview = nullptr;
    }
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
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.hIcon = LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION);
    RegisterClassExW(&wc);

    // Create window
    std::wstring wtitle = helpers::utf8_to_wide(title_);
    window_ = CreateWindowExW(
        0, L"GraftWindow", wtitle.c_str(),
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
        width_, height_, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr
    );

    if (!window_) {
        GLOG_ERROR("Failed to create window");
        return false;
    }

    // Initialize WindowManager
    WindowManager::instance().init(window_);
    
    // Set up window event dispatching to JavaScript
    WindowManager::instance().setEventHandler([this](WindowEvent event, const std::string& jsonData) {
        std::string eventName;
        switch (event) {
            case WindowEvent::Close:            eventName = "windowClose"; break;
            case WindowEvent::Focus:            eventName = "windowFocus"; break;
            case WindowEvent::Blur:             eventName = "windowBlur"; break;
            case WindowEvent::FullscreenEnter:  eventName = "windowFullscreenEnter"; break;
            case WindowEvent::FullscreenExit:   eventName = "windowFullscreenExit"; break;
            case WindowEvent::Minimize:         eventName = "windowMinimize"; break;
            case WindowEvent::Restore:          eventName = "windowRestore"; break;
            case WindowEvent::Show:             eventName = "windowShow"; break;
            case WindowEvent::Hide:             eventName = "windowHide"; break;
            case WindowEvent::Maximize:         eventName = "windowMaximize"; break;
            case WindowEvent::Resize:           eventName = "windowResize"; break;
            case WindowEvent::Move:             eventName = "windowMove"; break;
            default:                            eventName = "unknown"; break;
        }
        emit_event(eventName, jsonData);
    });

    GLOG_INFO("Window created, initializing WebView2...");

    // Create WebView2 environment
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, nullptr, nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(result)) {
                GLOG_ERROR("Failed to create WebView2 environment: " + std::to_string(result));
                return result;
            }

            GLOG_INFO("WebView2 environment created");

            env->CreateCoreWebView2Controller(window_, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([this](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                if (FAILED(result)) {
                    GLOG_ERROR("Failed to create WebView2 controller: " + std::to_string(result));
                    return result;
                }

                controller_ = controller;
                controller->get_CoreWebView2(&webview_);

                if (!webview_) {
                    GLOG_ERROR("Failed to get WebView");
                    return E_FAIL;
                }

                GLOG_INFO("WebView2 controller created");

                if (webview_created_callback_) {
                    webview_created_callback_(webview_);
                }

                setup_message_handler();
                resize_webview();

                // Inject pending scripts
                for (const auto& script : pending_scripts_) {
                    std::wstring wscript = helpers::utf8_to_wide(script);
                    webview_->AddScriptToExecuteOnDocumentCreated(wscript.c_str(), nullptr);
                }
                pending_scripts_.clear();

                // Navigate if pending URL exists
                if (!pending_url_.empty()) {
                    std::wstring wurl = helpers::utf8_to_wide(pending_url_);
                    webview_->Navigate(wurl.c_str());
                    pending_url_.clear();
                }

                // Make window visible through WindowManager
                WindowManager::instance().show();

                GLOG_INFO("WebView2 initialized successfully");

                return S_OK;
            }).Get());

            return S_OK;
        }).Get()
    );

    if (FAILED(hr)) {
        GLOG_ERROR("Failed to create WebView2 environment (hr): " + std::to_string(hr));
        return false;
    }

    return true;
}

void WebView::navigate(const std::string& url) {
    if (webview_) {
        GLOG_INFO("Navigating to: " + url);
        std::wstring wurl = helpers::utf8_to_wide(url);
        webview_->Navigate(wurl.c_str());
    } else {
        pending_url_ = url;
    }
}

void WebView::inject_script(const std::string& script) {
    if (webview_) {
        std::wstring wscript = helpers::utf8_to_wide(script);
        webview_->AddScriptToExecuteOnDocumentCreated(wscript.c_str(), nullptr);
    } else {
        pending_scripts_.push_back(script);
    }
}

void WebView::emit_event(const std::string& name, const std::string& json) {
    if (webview_) {
        std::string js = "window.dispatchEvent(new CustomEvent('graft-event', { detail: { name: '" + name + "', data: " + json + " } }));";
        std::wstring wjs = helpers::utf8_to_wide(js);
        webview_->ExecuteScript(wjs.c_str(), nullptr);
    }
}

void WebView::execute_script(const std::string& js) {
    if (webview_) {
        std::wstring wjs = helpers::utf8_to_wide(js);
        webview_->ExecuteScript(wjs.c_str(), nullptr);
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
                    std::string msg = helpers::wide_to_utf8(wmsg);
                    CoTaskMemFree(message);

                    if (message_handler_) {
                        std::string response = message_handler_(msg);
                        std::string js = "window.__GRAFT_IPC_RESPONSE__(" + response + ")";
                        std::wstring wjs = helpers::utf8_to_wide(js);
                        webview_->ExecuteScript(wjs.c_str(), nullptr);
                    }
                }
                return S_OK;
            }).Get(), nullptr);
}

void WebView::resize_webview() {
    if (controller_ && window_) {
        RECT bounds;
        GetClientRect(window_, &bounds);
        controller_->put_Bounds(bounds);
    }
}

int WebView::run() {
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}

} // namespace graft
