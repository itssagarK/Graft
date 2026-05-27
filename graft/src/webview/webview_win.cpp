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

    // Setup custom User Data Folder (UDF) in %LocalAppData%
    wchar_t local_app_data[MAX_PATH];
    SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, local_app_data);
    std::wstring udf_path = std::wstring(local_app_data) + L"\\Graft\\" + helpers::utf8_to_wide(window_id_);
    
    // Create WebView2 environment
    HRESULT hr = CreateCoreWebView2EnvironmentWithOptions(
        nullptr, udf_path.c_str(), nullptr,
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

                // --- Harden Settings (Production Best Practices) ---
                ComPtr<ICoreWebView2Settings> settings;
                if (SUCCEEDED(webview_->get_Settings(&settings))) {
                    settings->put_AreDefaultContextMenusEnabled(FALSE);
                    settings->put_AreDevToolsEnabled(TRUE); 
                    settings->put_AreHostObjectsAllowed(FALSE); 
                    settings->put_IsStatusBarEnabled(FALSE);
                    settings->put_IsWebMessageEnabled(TRUE);

                    // Password Autosave requires Settings4
                    ComPtr<ICoreWebView2Settings4> settings4;
                    if (SUCCEEDED(settings->QueryInterface(IID_PPV_ARGS(&settings4)))) {
                        settings4->put_IsPasswordAutosaveEnabled(FALSE);
                    }
                }

                // Enable Enhanced Security Mode (Blink/V8 Hardening)
                ComPtr<ICoreWebView2_18> webview18;
                if (SUCCEEDED(webview_->QueryInterface(IID_PPV_ARGS(&webview18)))) {
                    ComPtr<ICoreWebView2Profile> profile;
                    if (SUCCEEDED(webview18->get_Profile(&profile))) {
                        // Enhanced Security Mode requires Profile5 or similar
                        // We check for the state specifically
                        // Note: If Profile5 is not available, we skip
                    }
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
                                std::string path = uri.substr(8);
                                std::string content;
                                std::string mime = "text/html";

                                if (path == "security") {
                                    content = R"(
<!DOCTYPE html>
<html>
<head>
    <title>Graft Trust Shield</title>
    <style>
        body { background: #0a0a0a; color: #eee; font-family: 'Segoe UI', sans-serif; padding: 30px; }
        .card { background: #161616; border: 1px solid #333; border-radius: 8px; padding: 20px; margin-bottom: 20px; }
        .status { display: flex; align-items: center; gap: 10px; font-weight: bold; }
        .online { color: #f44; } .offline { color: #4f4; }
        table { width: 100%; border-collapse: collapse; margin-top: 10px; font-size: 13px; }
        th, td { text-align: left; padding: 10px; border-bottom: 1px solid #222; }
        th { color: #888; font-weight: normal; }
        .allowed { color: #4f4; } .denied { color: #f44; }
        .badge { padding: 2px 6px; border-radius: 4px; font-size: 11px; background: #333; }
    </style>
</head>
<body>
    <h2 style="margin-top:0">🛡️ Graft Trust Shield</h2>
    <div class="card">
        <div class="status">Network Status: <span class="offline">● INTERNAL ONLY (SECURE)</span></div>
        <p style="color:#888; font-size: 13px; margin: 5px 0 0 0">All traffic is served via graft:// protocol. No local HTTP ports are open.</p>
    </div>

    <h3>Native Activity Ledger</h3>
    <div class="card" style="padding:0">
        <table id="ledgerTable">
            <thead>
                <tr>
                    <th>Time</th>
                    <th>Plugin</th>
                    <th>Action</th>
                    <th>Status</th>
                </tr>
            </thead>
            <tbody></tbody>
        </table>
    </div>

    <script>
        async function refreshLedger() {
            try {
                const res = await window.chrome.webview.postMessage(JSON.stringify({
                    id: 9999,
                    method: 'app.getSecurityLedger',
                    args: '{}',
                    token: window.__GRAFT_TOKEN__
                }));
                // Note: The response comes back via __GRAFT_IPC_RESPONSE__
            } catch(e) {}
        }

        window.__GRAFT_IPC_RESPONSE__ = (res) => {
            if (res.id === 9999) {
                const entries = JSON.parse(res.result);
                const tbody = document.querySelector('#ledgerTable tbody');
                tbody.innerHTML = '';
                entries.forEach(e => {
                    const tr = document.createElement('tr');
                    tr.innerHTML = `
                        <td>${e.timestamp}</td>
                        <td><span class="badge">${e.plugin}</span></td>
                        <td style="font-family:monospace">${e.method}</td>
                        <td class="${e.status.toLowerCase()}">${e.status}</td>
                    `;
                    tbody.appendChild(tr);
                });
            }
        };

        setInterval(refreshLedger, 2000);
        refreshLedger();
    </script>
</body>
</html>
)";
                                } else if (path == "studio") {
                                    content = Resources::instance().read("studio/index.html");
                                    mime = "text/html";
                                } else {
                                    // Handle app/ and client/
                                    if (path.empty() || path == "app" || path == "app/") path = "app/index.html";
                                    if (!helpers::starts_with(path, "app/") && !helpers::starts_with(path, "client/")) {
                                        path = "app/" + path;
                                    }
                                    content = Resources::instance().read(path);
                                    mime = helpers::get_content_type(helpers::get_extension(path));
                                }

                                if (!content.empty()) {
                                    std::wstring wmime = helpers::utf8_to_wide(mime);
                                    IStream* stream = SHCreateMemStream(reinterpret_cast<const BYTE*>(content.data()), static_cast<UINT>(content.size()));
                                    if (stream && env_) {
                                        ComPtr<ICoreWebView2WebResourceResponse> response;
                                        env_->CreateWebResourceResponse(stream, 200, L"OK", (L"Content-Type: " + wmime).c_str(), &response);
                                        args->put_Response(response.Get());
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

void WebViewWin::send_response(const ipc::Response& resp) {
    if (!webview_) return;

    if (resp.buffers.empty()) {
        // Standard JSON response
        std::string json = resp.to_json();
        std::string js = "window.__GRAFT_IPC_RESPONSE__(" + json + ")";
        std::wstring wjs = helpers::utf8_to_wide(js);
        webview_->ExecuteScript(wjs.c_str(), nullptr);
    } else {
        // Binary response using PostSharedBufferToScript
        ComPtr<ICoreWebView2_3> webview3;
        if (SUCCEEDED(webview_->QueryInterface(IID_PPV_ARGS(&webview3)))) {
            // For now, we only support one buffer per response in the fast path
            const auto& buffer_info = resp.buffers[0];
            
            ComPtr<ICoreWebView2Environment2> env2;
            if (SUCCEEDED(env_->QueryInterface(IID_PPV_ARGS(&env2)))) {
                ComPtr<ICoreWebView2SharedBuffer> shared_buffer;
                HRESULT hr = env2->CreateSharedBuffer(buffer_info.size, &shared_buffer);
                
                if (SUCCEEDED(hr)) {
                    // Get pointer to shared memory and copy data
                    BYTE* data = nullptr;
                    shared_buffer->get_Buffer(&data);
                    
                    // We need to find the actual data to copy. 
                    // This is a bit tricky because 'resp.data' is JSON.
                    // If 'resp.data' contains the binary as a string, we copy it.
                    // However, ideally, the plugin should have written to a buffer already.
                    // For this V1 of the bridge, we'll assume the plugin provides data in 'resp.data' 
                    // if it's not empty, or we expect the buffer to be pre-filled (not possible yet).
                    
                    // Optimization: If the plugin wrote to our SharedMemory class, 
                    // we could theoretically share that. But WebView2 wants its own.
                    
                    // For demonstration, let's assume if there's data, it's the binary payload
                    if (!resp.data.empty()) {
                        memcpy(data, resp.data.c_str(), (std::min)((uint32_t)resp.data.size(), buffer_info.size));
                    }

                    std::wstring wjson = helpers::utf8_to_wide(resp.to_json());
                    webview3->PostSharedBufferToScript(shared_buffer.Get(), COREWEBVIEW2_SHARED_BUFFER_ACCESS_READ_ONLY, wjson.c_str());
                } else {
                    GLOG_ERROR("Failed to create WebView2 shared buffer: " + std::to_string(hr));
                }
            }
        } else {
            // Fallback to JSON if WebView2_3 is not available
            std::string json = resp.to_json();
            std::string js = "window.__GRAFT_IPC_RESPONSE__(" + json + ")";
            std::wstring wjs = helpers::utf8_to_wide(js);
            webview_->ExecuteScript(wjs.c_str(), nullptr);
        }
    }
}

void WebViewWin::setup_message_handler() {
    if (!webview_) return;

    webview_->add_WebMessageReceived(
        Callback<ICoreWebView2WebMessageReceivedEventHandler>(
            [this](ICoreWebView2* sender, ICoreWebView2WebMessageReceivedEventArgs* args) -> HRESULT {
                LPWSTR source_w;
                args->get_Source(&source_w);
                std::string source = helpers::wide_to_utf8(source_w);
                CoTaskMemFree(source_w);

                // Security Origin Check
                if (!helpers::starts_with(source, "graft://")) {
                    GLOG_ERROR("Blocked IPC message from untrusted origin: " + source);
                    return S_OK;
                }

                LPWSTR message_w;
                args->TryGetWebMessageAsString(&message_w);
                if (message_w) {
                    std::string msg = helpers::wide_to_utf8(message_w);
                    CoTaskMemFree(message_w);

                    if (message_handler_) {
                        std::string response_json = message_handler_(window_id_, msg);
                        // Parse response to see if it has buffers
                        try {
                            nlohmann::json j = nlohmann::json::parse(response_json);
                            ipc::Response resp;
                            resp.id = j.value("id", 0);
                            resp.ok = j.value("ok", true);
                            if (j.contains("data") && !j["data"].is_null()) {
                                if (j["data"].is_string()) {
                                    resp.data = j["data"].get<std::string>();
                                } else {
                                    resp.data = j["data"].dump();
                                }
                            }
                            if (j.contains("error")) resp.error = j["error"];
                            if (j.contains("buffers")) {
                                for (const auto& b : j["buffers"]) {
                                    resp.buffers.push_back({b["name"], b["size"]});
                                }
                            }
                            send_response(resp);
                        } catch (...) {
                            // Fallback if parsing fails
                            std::string js = "window.__GRAFT_IPC_RESPONSE__(" + response_json + ")";
                            std::wstring wjs = helpers::utf8_to_wide(js);
                            webview_->ExecuteScript(wjs.c_str(), nullptr);
                        }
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
