#include "webview/webview_win.h"
#include "webview/window_manager.h"
#include "core/helpers.h"
#include "core/logger.h"
#include "core/resources.h"
#include <string>
#include <unordered_map>
#include <wrl.h>
#include <webview2.h>
#include <ShlObj.h>
#include <shlwapi.h>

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

        if (msg == WM_SIZE) {
            webview->resize_webview();
        } else if (msg == WM_DESTROY) {
            g_window_map.erase(hwnd);
            if (g_window_map.empty()) {
                PostQuitMessage(0);
            }
            return 0;
        }
    }
    return DefWindowProcW(hwnd, msg, wparam, lparam);
}

WebViewWin::WebViewWin(const std::string& window_id, const std::string& title, int width, int height)
    : window_id_(window_id), title_(title), width_(width), height_(height),
      window_(nullptr), webview_(nullptr), controller_(nullptr), env_(nullptr) {
}

WebViewWin::~WebViewWin() {
    if (window_) {
        g_window_map.erase(window_);
        WindowManager::instance().unregisterWindow(window_id_);
    }
    if (webview_) {
        webview_->Release();
        webview_ = nullptr;
    }
    if (controller_) {
        controller_->Release();
        controller_ = nullptr;
    }
    if (env_) {
        env_->Release();
        env_ = nullptr;
    }
    if (window_) {
        DestroyWindow(window_);
        window_ = nullptr;
    }
}

bool WebViewWin::initialize() {
    // Register window class
    static bool class_registered = false;
    if (!class_registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = wnd_proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"GraftWindow";
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        wc.hIcon = LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION);
        RegisterClassExW(&wc);
        class_registered = true;
    }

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

    g_window_map[window_] = this;

    // Initialize WindowManager for this window
    WindowManager::instance().registerWindow(window_id_, window_);
    
    // Set up window event dispatching to JavaScript
    WindowManager::instance().setEventHandler(window_id_, [this](WindowEvent event, const std::string& jsonData) {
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
            case WindowEvent::TrayClick:        eventName = "trayClick"; break;
            case WindowEvent::MenuClick:        eventName = "menuClick"; break;
            case WindowEvent::Broadcast:       eventName = "appBroadcast"; break;
            default:                            eventName = "unknown"; break;
        }
        emit_event(eventName, jsonData);
    });

    GLOG_INFO("Window created: " + window_id_ + ", initializing WebView2...");

    // Create WebView2 environment
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, nullptr, nullptr,
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(result)) {
                GLOG_ERROR("Failed to create WebView2 environment: " + std::to_string(result));
                return result;
            }

            env_ = env;
            env_->AddRef();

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

                if (webview_created_callback_) {
                    webview_created_callback_(webview_);
                }

                setup_message_handler();
                resize_webview();

                // Set transparent background for vibrancy
                ComPtr<ICoreWebView2Controller2> controller2;
                if (SUCCEEDED(controller_->QueryInterface(IID_PPV_ARGS(&controller2)))) {
                    COREWEBVIEW2_COLOR transparent = {0, 0, 0, 0};
                    controller2->put_DefaultBackgroundColor(transparent);
                }

                // --- graft:// Protocol Interception (Roadmap Step #7) ---
                webview_->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
                webview_->add_WebResourceRequested(
                    Callback<ICoreWebView2WebResourceRequestedEventHandler>(
                        [this](ICoreWebView2* sender, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                            ICoreWebView2WebResourceRequest* request = nullptr;
                            args->get_Request(&request);
                            if (!request) return S_OK;

                            LPWSTR uri_w;
                            request->get_Uri(&uri_w);
                            std::string uri = helpers::wide_to_utf8(uri_w);
                            CoTaskMemFree(uri_w);

                            if (helpers::starts_with(uri, "graft://")) {
                                // Extract path: graft://app/index.html -> app/index.html
                                std::string path = uri.substr(8);
                                if (path.empty() || path == "app" || path == "app/") path = "app/index.html";
                                if (helpers::starts_with(path, "app/")) {
                                    // OK
                                } else if (helpers::starts_with(path, "client/")) {
                                    // OK
                                } else {
                                    // Default to app
                                    path = "app/" + path;
                                }

                                std::string content = Resources::instance().read(path);
                                if (!content.empty()) {
                                    std::string ext = helpers::get_extension(path);
                                    std::string mime = helpers::get_content_type(ext);
                                    std::wstring wmime = helpers::utf8_to_wide(mime);

                                    // Create IStream from content
                                    IStream* stream = SHCreateMemStream(
                                        reinterpret_cast<const BYTE*>(content.data()),
                                        static_cast<UINT>(content.size())
                                    );

                                    if (stream && env_) {
                                        ComPtr<ICoreWebView2WebResourceResponse> response;
                                        HRESULT hr = env_->CreateWebResourceResponse(
                                            stream, 200, L"OK",
                                            (L"Content-Type: " + wmime).c_str(),
                                            &response
                                        );

                                        if (SUCCEEDED(hr)) {
                                            args->put_Response(response.Get());
                                        }
                                        stream->Release();
                                    }
                                }
                            }
                            return S_OK;
                        }).Get(), nullptr);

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
                WindowManager::instance().show(window_id_);

                GLOG_INFO("WebView2 initialized for window: " + window_id_);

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

void WebViewWin::navigate(const std::string& url) {
    if (webview_) {
        std::wstring wurl = helpers::utf8_to_wide(url);
        webview_->Navigate(wurl.c_str());
    } else {
        pending_url_ = url;
    }
}

void WebViewWin::inject_script(const std::string& script) {
    if (webview_) {
        std::wstring wscript = helpers::utf8_to_wide(script);
        webview_->AddScriptToExecuteOnDocumentCreated(wscript.c_str(), nullptr);
    } else {
        pending_scripts_.push_back(script);
    }
}

void WebViewWin::emit_event(const std::string& name, const std::string& json) {
    if (webview_) {
        std::string js = "window.dispatchEvent(new CustomEvent('graft-event', { detail: { name: '" + name + "', data: " + json + " } }));";
        std::wstring wjs = helpers::utf8_to_wide(js);
        webview_->ExecuteScript(wjs.c_str(), nullptr);
    }
}

void WebViewWin::execute_script(const std::string& js) {
    if (webview_) {
        std::wstring wjs = helpers::utf8_to_wide(js);
        webview_->ExecuteScript(wjs.c_str(), nullptr);
    }
}

void WebViewWin::set_webview_created_callback(std::function<void(ICoreWebView2*)> callback) {
    webview_created_callback_ = callback;
}

void WebViewWin::set_message_handler(MessageHandler handler) {
    message_handler_ = handler;
}

void WebViewWin::setup_message_handler() {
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
                        std::string response = message_handler_(window_id_, msg);
                        std::string js = "window.__GRAFT_IPC_RESPONSE__(" + response + ")";
                        std::wstring wjs = helpers::utf8_to_wide(js);
                        webview_->ExecuteScript(wjs.c_str(), nullptr);
                    }
                }
                return S_OK;
            }).Get(), nullptr);
}

void WebViewWin::resize_webview() {
    if (controller_ && window_) {
        RECT bounds;
        GetClientRect(window_, &bounds);
        controller_->put_Bounds(bounds);
    }
}

int WebViewWin::run() {
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}

std::unique_ptr<WebView> WebView::create(const std::string& window_id, const std::string& title, int width, int height) {
    return std::make_unique<WebViewWin>(window_id, title, width, height);
}

} // namespace graft
