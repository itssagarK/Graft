#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <objbase.h>

#include "core/settings.h"
#include "core/logger.h"
#include "core/helpers.h"
#include "core/errors.h"
#include "core/resources.h"
#include "ipc/router.h"
#include "ipc/pipe_server.h"
#include "ipc/message.h"
#include "webview/webview_win.h"
#include "webview/window_manager.h"
#include "plugins_system/loader.h"
#include "plugins_system/sandbox.h"
#include "plugins_system/hot_reload.h"
#include "auth/token.h"
#include "auth/permission.h"
#include "core/tray.h"
#include "core/menu.h"
#include "core/updater.h"
#include <iostream>
#include <memory>
#include <random>
#include <thread>
#include <sstream>
#include <fstream>
#include <atomic>
#include <mutex>
#include <shellapi.h>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "bcrypt.lib")

static std::string g_token;
static std::string g_pipe_name;
static std::string g_app_path;
static int g_http_port;
static std::atomic<bool> g_running(true);
static std::atomic<SOCKET> g_server_socket(INVALID_SOCKET);
static DWORD g_main_thread_id;

// Custom Win32 message for window creation
#define WM_GRAFT_CREATE_WINDOW (WM_USER + 1)

struct PendingWindow {
    std::string id;
    std::string title;
    int width;
    int height;
    std::string url;
    bool borderless = false;
};

static std::vector<std::unique_ptr<graft::WebView>> g_windows;
static std::vector<PendingWindow> g_pending_windows;
static std::mutex g_windows_mutex;

// Shared pointer to router for thread-safe access
static std::shared_ptr<graft::ipc::Router> g_router;

void create_window_internal(const PendingWindow& pending) {
    auto window = graft::WebView::create(pending.id, pending.title, pending.width, pending.height);
    window->set_message_handler([](const std::string& window_id, const std::string& msg) {
        return g_router->handle_request(msg, window_id);
    });

    std::string init_script = "window.__GRAFT_TOKEN__='" + graft::helpers::json_escape(g_token) + "'; "
                              "window.__GRAFT_PIPE__='" + graft::helpers::json_escape(g_pipe_name) + "'; "
                              "window.__GRAFT_PORT__=" + std::to_string(g_http_port) + ";";
    window->inject_script(init_script);

    if (window->initialize()) {
        if (pending.borderless) {
            graft::WindowManager::instance().setBorderless(pending.id, true);
        }
        window->navigate(pending.url);
        std::lock_guard<std::mutex> lock(g_windows_mutex);
        g_windows.push_back(std::move(window));
    }
}

// Helper for parsing menu items
static std::vector<graft::menu::MenuItem> parse_menu_items(const nlohmann::json& j_items) {
    std::vector<graft::menu::MenuItem> items;
    if (!j_items.is_array()) return items;
    for (const auto& j : j_items) {
        graft::menu::MenuItem item;
        item.id = j.value("id", "");
        item.text = j.value("text", "");
        item.accelerator = j.value("accelerator", "");
        item.is_separator = j.value("isSeparator", false);
        item.is_disabled = j.value("isDisabled", false);
        item.is_checked = j.value("isChecked", false);
        if (j.contains("submenu") && j["submenu"].is_array()) {
            item.submenu = parse_menu_items(j["submenu"]);
        }
        items.push_back(item);
    }
    return items;
}

static std::vector<graft::tray::MenuItem> parse_tray_items(const nlohmann::json& j_items) {
    std::vector<graft::tray::MenuItem> items;
    if (!j_items.is_array()) return items;
    for (const auto& j : j_items) {
        graft::tray::MenuItem item;
        item.id = j.value("id", "");
        item.text = j.value("text", "");
        item.is_separator = j.value("isSeparator", false);
        item.is_disabled = j.value("isDisabled", false);
        item.is_checked = j.value("isChecked", false);
        if (j.contains("submenu") && j["submenu"].is_array()) {
            item.submenu = parse_tray_items(j["submenu"]);
        }
        items.push_back(item);
    }
    return items;
}

void start_http_server(int port, const std::string& start_url) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        GLOG_ERROR("WSAStartup failed");
        return;
    }

    SOCKET server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == INVALID_SOCKET) {
        GLOG_ERROR("Failed to create socket");
        WSACleanup();
        return;
    }

    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR,
        reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    addr.sin_port = htons(port);

    if (bind(server_socket, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        GLOG_ERROR("Failed to bind socket on port " + std::to_string(port));
        closesocket(server_socket);
        WSACleanup();
        return;
    }

    if (listen(server_socket, SOMAXCONN) == SOCKET_ERROR) {
        GLOG_ERROR("Failed to listen");
        closesocket(server_socket);
        WSACleanup();
        return;
    }

    g_server_socket.store(server_socket);
    GLOG_INFO("HTTP server listening on http://127.0.0.1:" + std::to_string(port));

    while (g_running.load()) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(server_socket, &readfds);

        timeval timeout = {};
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int sel = select(0, &readfds, nullptr, nullptr, &timeout);
        if (sel <= 0) continue;

        sockaddr_in client_addr;
        int client_len = sizeof(client_addr);
        SOCKET client = accept(server_socket, (sockaddr*)&client_addr, &client_len);

        if (client == INVALID_SOCKET) {
            if (g_running.load()) {
                GLOG_ERROR("Accept failed");
            }
            continue;
        }

        auto router = g_router;
        std::thread([router, client, start_url]() {
            char buffer[65536] = {};
            int bytes = recv(client, buffer, sizeof(buffer) - 1, 0);

            if (bytes > 0) {
                buffer[bytes] = '\0';
                std::string request(buffer, bytes);
                std::string response;

                std::string method_str;
                std::string req_path;
                {
                    size_t first_space = request.find(' ');
                    if (first_space != std::string::npos) {
                        method_str = request.substr(0, first_space);
                        size_t second_space = request.find(' ', first_space + 1);
                        if (second_space != std::string::npos) {
                            req_path = request.substr(first_space + 1, second_space - first_space - 1);
                        }
                    }
                }

                if (method_str == "POST" && req_path == "/api") {
                    size_t body_start = request.find("\r\n\r\n");
                    if (body_start != std::string::npos) {
                        std::string body = request.substr(body_start + 4);
                        std::string result = router->handle_request(body);

                        std::ostringstream oss;
                        oss << "HTTP/1.1 200 OK\r\n"
                            << "Content-Type: application/json\r\n"
                            << "Content-Length: " << result.size() << "\r\n"
                            << "Connection: close\r\n"
                            << "\r\n" << result;
                        response = oss.str();
                    }
                } else if (method_str == "GET") {
                    std::string decoded_path = graft::helpers::url_decode(req_path.substr(1));
                    if (decoded_path.empty() || decoded_path == "index.html") decoded_path = start_url;
                    
                    std::string content = graft::Resources::instance().read(decoded_path);
                    std::string ext = graft::helpers::get_extension(decoded_path);
                    std::string content_type = graft::helpers::get_content_type(ext);

                    std::ostringstream oss;
                    if (!content.empty()) {
                        oss << "HTTP/1.1 200 OK\r\n"
                            << "Content-Type: " << content_type << "\r\n"
                            << "Content-Length: " << content.size() << "\r\n"
                            << "Connection: close\r\n"
                            << "\r\n" << content;
                    } else {
                        oss << "HTTP/1.1 404 Not Found\r\n" << "Connection: close\r\n\r\n";
                    }
                    response = oss.str();
                }

                send(client, response.c_str(), static_cast<int>(response.size()), 0);
            }
            closesocket(client);
        }).detach();
    }

    closesocket(server_socket);
    WSACleanup();
}

BOOL WINAPI console_ctrl_handler(DWORD dwCtrlType) {
    if (dwCtrlType == CTRL_C_EVENT || dwCtrlType == CTRL_BREAK_EVENT) {
        g_running.store(false);
        SOCKET s = g_server_socket.exchange(INVALID_SOCKET);
        if (s != INVALID_SOCKET) closesocket(s);
        return TRUE;
    }
    return FALSE;
}

int main(int argc, char* argv[]) {
    graft::Logger::instance().init("graft.log");
    GLOG_INFO("GRAFT v1.0.0 - Starting...");

    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);

    wchar_t exe_path_w[MAX_PATH];
    GetModuleFileNameW(nullptr, exe_path_w, MAX_PATH);
    std::string exe_dir = graft::helpers::wide_to_utf8(exe_path_w);
    exe_dir = exe_dir.substr(0, exe_dir.find_last_of("\\/"));
    g_app_path = exe_dir;

    graft::Resources::instance().init(g_app_path);

    graft::Settings settings;
    settings.load(g_app_path + "/graft.config.json");
    const auto& config = settings.get_app_config();

    graft::auth::TokenGenerator token_gen;
    g_token = token_gen.generate();

    g_pipe_name = "\\\\.\\pipe\\graft-" + std::to_string(GetCurrentProcessId());
    g_router = std::make_shared<graft::ipc::Router>();
    g_router->set_token(g_token);

    // Load built-in plugins
    auto& loader = graft::plugins::PluginLoader::instance();
    loader.set_host_path(g_app_path + "/graft-plugin-host.exe");

    loader.load_plugin("fs", g_app_path + "/plugins/graft-fs.dll");
    loader.load_plugin("os", g_app_path + "/plugins/graft-os.dll", true); // Enabled Sandbox for OS plugin
    loader.load_plugin("clipboard", g_app_path + "/plugins/graft-clipboard.dll");
    loader.load_plugin("dialog", g_app_path + "/plugins/graft-dialog.dll");

    // Window Handlers (Multi-Window Aware)
    g_router->register_handler("window.setTitle", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string title = j.value("title", "");
            if (!title.empty()) graft::WindowManager::instance().setTitle(window_id, title);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":true}"; }
    });
    g_router->register_handler("window.minimize", [](const std::string& window_id, const std::string& args) -> std::string {
        graft::WindowManager::instance().minimize(window_id);
        return "{\"ok\":true}";
    });
    g_router->register_handler("window.maximize", [](const std::string& window_id, const std::string& args) -> std::string {
        graft::WindowManager::instance().maximize(window_id);
        return "{\"ok\":true}";
    });
    g_router->register_handler("window.close", [](const std::string& window_id, const std::string& args) -> std::string {
        graft::WindowManager::instance().close(window_id);
        return "{\"ok\":true}";
    });
    g_router->register_handler("window.create", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            PendingWindow pending;
            pending.id = j.value("id", "win_" + std::to_string(GetTickCount()));
            pending.title = j.value("title", "New Window");
            pending.width = j.value("width", 800);
            pending.height = j.value("height", 600);
            pending.url = j.value("url", "graft://app/index.html");
            pending.borderless = j.value("borderless", false);

            {
                std::lock_guard<std::mutex> lock(g_windows_mutex);
                g_pending_windows.push_back(pending);
            }
            PostThreadMessage(g_main_thread_id, WM_GRAFT_CREATE_WINDOW, 0, 0);
            
            return "{\"ok\":true, \"data\":{\"id\":\"" + pending.id + "\"}}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    g_router->register_handler("app.exit", [](const std::string& window_id, const std::string& args) -> std::string {
        g_running.store(false);
        PostThreadMessage(g_main_thread_id, WM_QUIT, 0, 0);
        return "{\"ok\":true}";
    });

    g_router->register_handler("app.broadcast", [](const std::string& window_id, const std::string& args) -> std::string {
        graft::WindowManager::instance().broadcastEvent(graft::WindowEvent::Broadcast, args);
        return "{\"ok\":true}";
    });

    // Tray & Menu Handlers
    g_router->register_handler("os.tray.init", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string icon = j.value("icon", "");
            std::string tooltip = j.value("tooltip", "");
            bool res = graft::tray::init(icon, tooltip);
            return res ? "{\"ok\":true}" : "{\"ok\":false}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    g_router->register_handler("os.tray.setMenu", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j_items = nlohmann::json::parse(args);
            auto items = parse_tray_items(j_items);
            graft::tray::set_menu(items, [](const std::string& id) {
                // Send event to JS
                std::string json = "{\"id\":\"" + id + "\"}";
                graft::WindowManager::instance().dispatchEvent("main", graft::WindowEvent::TrayClick, json);
            });
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    g_router->register_handler("os.menu.setWindowMenu", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j_items = nlohmann::json::parse(args);
            auto items = parse_menu_items(j_items);
            bool res = graft::menu::set_window_menu(window_id, items, [window_id](const std::string& id) {
                // Dispatch event to JS
                std::string json = "{\"id\":\"" + id + "\"}";
                graft::WindowManager::instance().dispatchEvent(window_id, graft::WindowEvent::MenuClick, json);
            });
            return res ? "{\"ok\":true}" : "{\"ok\":false}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    g_router->register_handler("os.menu.showContextMenu", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j_items = nlohmann::json::parse(args);
            auto items = parse_menu_items(j_items);
            bool res = graft::menu::show_context_menu(window_id, items, [window_id](const std::string& id) {
                std::string json = "{\"id\":\"" + id + "\"}";
                graft::WindowManager::instance().dispatchEvent(window_id, graft::WindowEvent::MenuClick, json);
            });
            return res ? "{\"ok\":true}" : "{\"ok\":false}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    // Updater Handlers
    g_router->register_handler("app.updater.check", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string url = j.value("url", "");
            auto manifest = graft::updater::check_for_update(url);
            
            nlohmann::json res;
            res["version"] = manifest.version;
            res["url"] = manifest.url;
            res["notes"] = manifest.notes;
            res["size"] = manifest.size;
            res["hash"] = manifest.hash;
            
            return "{\"ok\":true, \"data\":" + res.dump() + "}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    g_router->register_handler("app.updater.download", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string url = j.value("url", "");
            std::string dest = g_app_path + "/graft.exe.tmp";
            
            bool success = graft::updater::download_file(url, dest, [window_id](size_t dl, size_t total) {
                std::string json = "{\"downloaded\":" + std::to_string(dl) + ", \"total\":" + std::to_string(total) + "}";
                graft::WindowManager::instance().dispatchEvent(window_id, graft::WindowEvent::Show, json);
            });
            
            return success ? "{\"ok\":true}" : "{\"ok\":false}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    g_router->register_handler("app.updater.apply", [](const std::string& window_id, const std::string& args) -> std::string {
        std::string sidecar = g_app_path + "/graft-updater.exe";
        std::string temp = g_app_path + "/graft.exe.tmp";
        std::string target = g_app_path + "/graft.exe";
        
        graft::updater::apply_and_restart(sidecar, temp, target);
        return "{\"ok\":true}";
    });

    g_http_port = config.httpPort > 0 ? config.httpPort : 9876;
    std::string start_url = config.startUrl;
    std::thread([start_url]() { start_http_server(g_http_port, start_url); }).detach();

    g_main_thread_id = GetCurrentThreadId();

    graft::ipc::PipeServer pipe_server(g_pipe_name);
    pipe_server.set_handler([](const std::string& msg) { return g_router->handle_request(msg); });
    pipe_server.start();

    // Create main window
    create_window_internal({"main", config.window.title, config.window.width, config.window.height, "graft://app/index.html"});

    // Custom message loop to handle window creation requests
    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_GRAFT_CREATE_WINDOW) {
            std::vector<PendingWindow> to_create;
            {
                std::lock_guard<std::mutex> lock(g_windows_mutex);
                to_create = std::move(g_pending_windows);
            }
            for (const auto& p : to_create) {
                create_window_internal(p);
            }
        } else {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    g_running.store(false);
    pipe_server.stop();
    
    {
        std::lock_guard<std::mutex> lock(g_windows_mutex);
        g_windows.clear();
    }
    
    graft::plugins::PluginLoader::instance().cleanup();
    CoUninitialize();

    return (int)msg.wParam;
}
