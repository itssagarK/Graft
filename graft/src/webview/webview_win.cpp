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

#define WM_WEBVIEW_INIT_COMPLETE (WM_APP + 1)

static std::unordered_map<HWND, WebViewWin*> g_window_map;

LRESULT CALLBACK WebViewWin::wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    auto it = g_window_map.find(hwnd);
    if (it != g_window_map.end()) {
        WebViewWin* webview = it->second;
        bool handled = false;
        LRESULT res = WindowManager::instance().handleMessage(hwnd, msg, wparam, lparam, handled);
        if (handled) return res;

        switch (msg) {
            case WM_SIZE: webview->resize_webview(); return 0;
            case WM_PAINT: { PAINTSTRUCT ps; BeginPaint(hwnd, &ps); EndPaint(hwnd, &ps); return 0; }
            case WM_DESTROY: g_window_map.erase(hwnd); if (g_window_map.empty()) PostQuitMessage(0); return 0;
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

bool WebViewWin::initialize() {
    static bool class_registered = false;
    if (!class_registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(WNDCLASSEXW);
        wc.lpfnWndProc = wnd_proc;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.lpszClassName = L"GraftWindow";
        wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
        wc.hbrBackground = CreateSolidBrush(RGB(15, 23, 42)); // Match Theme
        RegisterClassExW(&wc);
        class_registered = true;
    }

    window_ = CreateWindowExW(0, L"GraftWindow", helpers::utf8_to_wide(title_).c_str(), WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, width_, height_, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window_) return false;
    g_window_map[window_] = this;
    WindowManager::instance().registerWindow(window_id_, window_);

    wchar_t local_app_data[MAX_PATH];
    SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, local_app_data);
    std::wstring udf_path = std::wstring(local_app_data) + L"\\GraftRuntimeCache";
    CreateDirectoryW(udf_path.c_str(), NULL);

    auto options = Make<CoreWebView2EnvironmentOptions>();
    options->put_AdditionalBrowserArguments(L"--disable-features=TrackingPrevention,SmartScreen --no-sandbox --disable-web-security");

    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(nullptr, udf_path.c_str(), options.Get(),
        Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>([this](HRESULT result, ICoreWebView2Environment* env) -> HRESULT {
            if (FAILED(result)) { PostMessageW(window_, WM_WEBVIEW_INIT_COMPLETE, 0, result); return result; }
            env_ = env; env_->AddRef();
            env->CreateCoreWebView2Controller(window_, Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>([this](HRESULT result, ICoreWebView2Controller* controller) -> HRESULT {
                if (FAILED(result)) { PostMessageW(window_, WM_WEBVIEW_INIT_COMPLETE, 0, result); return result; }
                controller_ = controller;
                controller_->AddRef();
                controller_->get_CoreWebView2(&webview_);
                if (webview_) webview_->AddRef();

                controller_->put_IsVisible(TRUE);
                RECT bounds; GetClientRect(window_, &bounds);
                controller_->put_Bounds(bounds);

                // --- SMART VFS INTERCEPTOR ---
                webview_->AddWebResourceRequestedFilter(L"*", COREWEBVIEW2_WEB_RESOURCE_CONTEXT_ALL);
                webview_->add_WebResourceRequested(Callback<ICoreWebView2WebResourceRequestedEventHandler>([this](ICoreWebView2* sender, ICoreWebView2WebResourceRequestedEventArgs* args) -> HRESULT {
                    LPWSTR uri_w;
                    ICoreWebView2WebResourceRequest* request = nullptr;
                    args->get_Request(&request);
                    request->get_Uri(&uri_w);
                    std::string uri = helpers::wide_to_utf8(uri_w);
                    CoTaskMemFree(uri_w);

                    if (uri.find("graft.app") != std::string::npos || uri.find("127.0.0.1:9876") != std::string::npos) {
                        size_t path_start = uri.find("/", 8);
                        std::string path = (path_start != std::string::npos) ? uri.substr(path_start + 1) : "";
                        if (path.empty() || path == "index.html") path = "app/index.html";
                        if (path[0] == '/') path = path.substr(1);

                        // THE FIX: Ignore API reserved paths so they reach the HTTP server
                        if (path == "token" || path == "api") return S_OK;

                        std::string content = Resources::instance().read(path);
                        if (!content.empty()) {
                            std::string mime = helpers::get_content_type(helpers::get_extension(path));
                            IStream* stream = SHCreateMemStream(reinterpret_cast<const BYTE*>(content.data()), static_cast<UINT>(content.size()));
                            ComPtr<ICoreWebView2WebResourceResponse> response;
                            env_->CreateWebResourceResponse(stream, 200, L"OK", (L"Content-Type: " + helpers::utf8_to_wide(mime)).c_str(), &response);
                            args->put_Response(response.Get());
                            stream->Release();
                        }
                    }
                    return S_OK;
                }).Get(), nullptr);

                setup_message_handler();

                // Process scripts queued before initialization (e.g. token and pipe injection)
                for (const auto& script : pending_scripts_) {
                    webview_->AddScriptToExecuteOnDocumentCreated(helpers::utf8_to_wide(script).c_str(), nullptr);
                }
                pending_scripts_.clear();

                // DYNAMIC NAVIGATION
                std::wstring target_url = helpers::utf8_to_wide(pending_url_);
                if (target_url.empty()) target_url = L"http://127.0.0.1:9876/index.html";
                webview_->Navigate(target_url.c_str());
                pending_url_.clear();

                ShowWindow(window_, SW_SHOWNORMAL);
                UpdateWindow(window_);

                PostMessageW(window_, WM_WEBVIEW_INIT_COMPLETE, 1, 0);
                return S_OK;
            }).Get());
            return S_OK;
        }).Get());

    if (FAILED(hr)) return false;

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_WEBVIEW_INIT_COMPLETE) break;
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return true;
}

void WebViewWin::navigate(const std::string& url) {
    if (webview_) webview_->Navigate(helpers::utf8_to_wide(url).c_str());
    else pending_url_ = url;
}

void WebViewWin::inject_script(const std::string& script) {
    if (webview_) webview_->AddScriptToExecuteOnDocumentCreated(helpers::utf8_to_wide(script).c_str(), nullptr);
    else pending_scripts_.push_back(script);
}

void WebViewWin::emit_event(const std::string& name, const std::string& json) {
    if (webview_) {
        std::string js = "window.dispatchEvent(new CustomEvent('graft-event', { detail: { name: '" + name + "', data: " + json + " } }));";
        webview_->ExecuteScript(helpers::utf8_to_wide(js).c_str(), nullptr);
    }
}

void WebViewWin::execute_script(const std::string& js) {
    if (webview_) webview_->ExecuteScript(helpers::utf8_to_wide(js).c_str(), nullptr);
}

void WebViewWin::set_webview_created_callback(std::function<void(ICoreWebView2*)> callback) { webview_created_callback_ = callback; }
void WebViewWin::set_message_handler(MessageHandler handler) { message_handler_ = handler; }
void WebViewWin::send_response(const ipc::Response& resp) {
    if (!webview_) return;
    std::string js = "window.__GRAFT_IPC_RESPONSE__(" + resp.to_json() + ")";
    webview_->ExecuteScript(helpers::utf8_to_wide(js).c_str(), nullptr);
}

bool WebViewWin::post_shared_buffer(const std::string& shm_name,
                                    const void* data,
                                    size_t size,
                                    const std::string& metadata_json) {
    if (!webview_ || !env_ || (!data && size > 0)) return false;

    ComPtr<ICoreWebView2Environment12> env12;
    if (FAILED(env_->QueryInterface(IID_PPV_ARGS(&env12))) || !env12) {
        GLOG_WARN("WebView2 runtime does not support ICoreWebView2Environment12::CreateSharedBuffer");
        return false;
    }

    ComPtr<ICoreWebView2_17> webview17;
    if (FAILED(webview_->QueryInterface(IID_PPV_ARGS(&webview17))) || !webview17) {
        GLOG_WARN("WebView2 runtime does not support ICoreWebView2_17::PostSharedBufferToScript");
        return false;
    }

    const UINT64 alloc_size = size > 0 ? static_cast<UINT64>(size) : 1ULL;
    ComPtr<ICoreWebView2SharedBuffer> shared_buf;
    if (FAILED(env12->CreateSharedBuffer(alloc_size, &shared_buf)) || !shared_buf) {
        GLOG_ERROR("CreateSharedBuffer failed for: " + shm_name);
        return false;
    }

    BYTE* dst = nullptr;
    if (FAILED(shared_buf->get_Buffer(&dst)) || !dst) {
        GLOG_ERROR("SharedBuffer get_Buffer failed for: " + shm_name);
        return false;
    }
    if (size > 0) {
        memcpy(dst, data, size);
    }

    std::wstring wmeta = helpers::utf8_to_wide(metadata_json.empty() ? "{}" : metadata_json);
    HRESULT hr = webview17->PostSharedBufferToScript(
        shared_buf.Get(),
        COREWEBVIEW2_SHARED_BUFFER_ACCESS_READ_ONLY,
        wmeta.c_str()
    );
    if (FAILED(hr)) {
        GLOG_ERROR("PostSharedBufferToScript failed for: " + shm_name);
        return false;
    }
    return true;
}

void WebViewWin::suspend() {}
void WebViewWin::resume() {}

void WebViewWin::setup_message_handler() {
    if (!webview_) return;
    webview_->add_WebMessageReceived(Callback<ICoreWebView2WebMessageReceivedEventHandler>([this](ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
        LPWSTR msg_w;
        args->TryGetWebMessageAsString(&msg_w);
        if (msg_w) {
            std::string msg = helpers::wide_to_utf8(msg_w);
            CoTaskMemFree(msg_w);
            if (message_handler_) {
                std::string response = message_handler_(window_id_, msg);
                webview_->ExecuteScript((L"window.__GRAFT_IPC_RESPONSE__(" + helpers::utf8_to_wide(response) + L")").c_str(), nullptr);
            }
        }
        return S_OK;
    }).Get(), nullptr);
}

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
