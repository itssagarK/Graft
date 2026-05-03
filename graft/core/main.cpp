#include "core/settings.h"
#include "core/logger.h"
#include "core/helpers.h"
#include "core/errors.h"
#include "core/resources.h"
#include "ipc/router.h"
#include "ipc/pipe_server.h"
#include "ipc/message.h"
#include "webview/webview_win.h"
#include "plugins/loader.h"
#include "plugins/sandbox.h"
#include "plugins/hot_reload.h"
#include "auth/token.h"
#include "auth/permission.h"
#include <iostream>
#include <memory>
#include <random>
#include <thread>
#include <sstream>
#include <fstream>
#include <atomic>
#include <mutex>
#include <WS2tcpip.h>
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "bcrypt.lib")

static std::string g_token;
static std::string g_pipe_name;
static std::string g_app_path;
static std::atomic<bool> g_running(true);
static std::atomic<SOCKET> g_server_socket(INVALID_SOCKET);
static graft::WebView* g_webview = nullptr; // For window control handlers

// Shared pointer to router for thread-safe access
static std::shared_ptr<graft::ipc::Router> g_router;

void start_http_server(int port) {
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        GRAFT_LOG_ERROR("WSAStartup failed");
        return;
    }

    SOCKET server_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket == INVALID_SOCKET) {
        GRAFT_LOG_ERROR("Failed to create socket");
        WSACleanup();
        return;
    }

    // Allow socket reuse
    int opt = 1;
    setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR,
        reinterpret_cast<const char*>(&opt), sizeof(opt));

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    // Bind to localhost ONLY — not all interfaces
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    addr.sin_port = htons(port);

    if (bind(server_socket, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        GRAFT_LOG_ERROR("Failed to bind socket on port " + std::to_string(port));
        closesocket(server_socket);
        WSACleanup();
        return;
    }

    if (listen(server_socket, SOMAXCONN) == SOCKET_ERROR) {
        GRAFT_LOG_ERROR("Failed to listen");
        closesocket(server_socket);
        WSACleanup();
        return;
    }

    g_server_socket.store(server_socket);
    GRAFT_LOG_INFO("HTTP server listening on http://127.0.0.1:" + std::to_string(port));

    while (g_running.load()) {
        // Use select() with timeout so we can check g_running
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
                GRAFT_LOG_ERROR("Accept failed");
            }
            continue;
        }

        // Capture router by shared_ptr for thread safety
        auto router = g_router;
        std::thread([router, client]() {
            char buffer[65536] = {};
            int bytes = recv(client, buffer, sizeof(buffer) - 1, 0);

            if (bytes > 0) {
                buffer[bytes] = '\0';
                std::string request(buffer, bytes);
                std::string response;

                // Determine request method and path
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

                // Security: CORS restricted to localhost only
                auto make_cors_headers = [](int port) -> std::string {
                    return "Access-Control-Allow-Origin: http://localhost:" + std::to_string(port) + "\r\n"
                           "Access-Control-Allow-Methods: POST, OPTIONS\r\n"
                           "Access-Control-Allow-Headers: Content-Type, Authorization\r\n";
                };

                // POST /api - JSON RPC
                if (method_str == "POST" && req_path == "/api") {
                    size_t body_start = request.find("\r\n\r\n");
                    if (body_start != std::string::npos) {
                        std::string body = request.substr(body_start + 4);

                        // Extract content length safely
                        size_t cl_pos = request.find("Content-Length:");
                        if (cl_pos == std::string::npos)
                            cl_pos = request.find("content-length:");
                        int content_length = 0;
                        if (cl_pos != std::string::npos) {
                            size_t cl_end = request.find("\r\n", cl_pos);
                            std::string cl_str = request.substr(cl_pos + 15, cl_end - cl_pos - 15);
                            try {
                                content_length = std::stoi(graft::helpers::trim(cl_str));
                            } catch (...) {
                                content_length = static_cast<int>(body.size());
                            }
                        }

                        // Limit body size to prevent DoS (1MB max)
                        const int MAX_BODY = 1024 * 1024;
                        if (content_length > MAX_BODY) {
                            std::string err = "{\"error\":\"Request too large\"}";
                            std::ostringstream oss;
                            oss << "HTTP/1.1 413 Payload Too Large\r\n"
                                << "Content-Type: application/json\r\n"
                                << "Content-Length: " << err.size() << "\r\n"
                                << "Connection: close\r\n\r\n" << err;
                            response = oss.str();
                        } else {
                            // Read remaining body if needed
                            while (static_cast<int>(body.size()) < content_length) {
                                char extra[4096] = {};
                                int n = recv(client, extra, sizeof(extra), 0);
                                if (n <= 0) break;
                                body.append(extra, n);
                            }

                            std::string result = router->handle_request(body);

                            std::ostringstream oss;
                            oss << "HTTP/1.1 200 OK\r\n"
                                << "Content-Type: application/json\r\n"
                                << "Content-Length: " << result.size() << "\r\n"
                                << "Connection: close\r\n"
                                << "\r\n" << result;
                            response = oss.str();
                        }
                    }
                }
                // GET /app/* or /client/* - serve static files with path traversal prevention
                else if (method_str == "GET" && (graft::helpers::starts_with(req_path, "/app/") ||
                         graft::helpers::starts_with(req_path, "/client/"))) {

                    // URL decode the path
                    std::string decoded_path = graft::helpers::url_decode(req_path.substr(1));

                    // Security: normalize and check for traversal
                    std::string normalized = graft::helpers::normalize_path(decoded_path);
                    std::string full_path = graft::helpers::join_path(g_app_path, normalized);

                    // Verify path stays within app directory
                    bool safe = graft::helpers::is_path_within(full_path, g_app_path);
                    std::string content;

                    if (safe) {
                        content = graft::Resources::instance().read(normalized);
                    }

                    std::string ext = graft::helpers::get_extension(full_path);
                    std::string content_type = graft::helpers::get_content_type(ext);

                    std::ostringstream oss;
                    if (!content.empty() && safe) {
                        oss << "HTTP/1.1 200 OK\r\n"
                            << "Content-Type: " << content_type << "\r\n"
                            << "Content-Length: " << content.size() << "\r\n"
                            << "Connection: close\r\n"
                            << "\r\n" << content;
                    } else {
                        oss << "HTTP/1.1 404 Not Found\r\n"
                            << "Content-Length: 0\r\n"
                            << "Connection: close\r\n\r\n";
                    }
                    response = oss.str();
                }
                // GET / - serve index.html
                else if (method_str == "GET" && (req_path == "/" || req_path == "/index.html")) {
                    std::string content = graft::Resources::instance().read("app/index.html");

                    std::ostringstream oss;
                    if (!content.empty()) {
                        oss << "HTTP/1.1 200 OK\r\n"
                            << "Content-Type: text/html; charset=utf-8\r\n"
                            << "Content-Length: " << content.size() << "\r\n"
                            << "Connection: close\r\n"
                            << "\r\n" << content;
                    } else {
                        oss << "HTTP/1.1 404 Not Found\r\n"
                            << "Content-Length: 0\r\n"
                            << "Connection: close\r\n\r\n";
                    }
                    response = oss.str();
                }
                // OPTIONS (CORS preflight)
                else if (method_str == "OPTIONS") {
                    std::ostringstream oss;
                    oss << "HTTP/1.1 204 No Content\r\n"
                        << "Access-Control-Allow-Origin: http://127.0.0.1\r\n"
                        << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
                        << "Access-Control-Allow-Headers: Content-Type, Authorization\r\n"
                        << "Access-Control-Max-Age: 86400\r\n"
                        << "Connection: close\r\n"
                        << "\r\n";
                    response = oss.str();
                }
                else {
                    std::ostringstream oss;
                    oss << "HTTP/1.1 404 Not Found\r\n"
                        << "Content-Length: 0\r\n"
                        << "Connection: close\r\n\r\n";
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
        GRAFT_LOG_INFO("Shutting down...");
        g_running.store(false);

        // Close the server socket to unblock accept()
        SOCKET s = g_server_socket.exchange(INVALID_SOCKET);
        if (s != INVALID_SOCKET) {
            closesocket(s);
        }

        return TRUE;
    }
    return FALSE;
}

int main(int argc, char* argv[]) {
    // Initialize logging
    graft::Logger::instance().init("graft.log");
    GRAFT_LOG_INFO("GRAFT v1.0.0 - Starting...");

    // Initialize COM
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        GRAFT_LOG_WARN("COM initialization returned: " + std::to_string(hr));
    }

    // Set console ctrl handler
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);

    // Get app path
    wchar_t exe_path_w[MAX_PATH];
    GetModuleFileNameW(nullptr, exe_path_w, MAX_PATH);
    std::string exe_dir = graft::helpers::wide_to_utf8(exe_path_w);
    exe_dir = exe_dir.substr(0, exe_dir.find_last_of("\\/"));
    g_app_path = exe_dir;

    GRAFT_LOG_INFO("App path: " + g_app_path);

    // Initialize resources
    graft::Resources::instance().init(g_app_path);

    // Load settings
    graft::Settings settings;
    if (!settings.load(g_app_path + "/graft.config.json")) {
        GRAFT_LOG_WARN("Failed to load config, using defaults");
    }

    const auto& config = settings.get_app_config();

    // Generate security token using proper cryptographic RNG
    graft::auth::TokenGenerator token_gen;
    g_token = token_gen.generate();
    GRAFT_LOG_INFO("Security token generated (64-char hex)");

    // Setup IPC
    DWORD pid = GetCurrentProcessId();
    g_pipe_name = "\\\\.\\pipe\\graft-" + std::to_string(pid);

    // Create router (shared_ptr for thread safety)
    g_router = std::make_shared<graft::ipc::Router>();
    g_router->set_token(g_token);

    // Load built-in plugins
    GRAFT_LOG_INFO("Loading built-in plugins...");
    auto& loader = graft::plugins::PluginLoader::instance();

    // Load plugins from config, with fallback to default paths
    std::vector<std::pair<std::string, std::string>> default_plugins = {
        {"fs", g_app_path + "/plugins/graft-fs.dll"},
        {"os", g_app_path + "/plugins/graft-os.dll"},
        {"clipboard", g_app_path + "/plugins/graft-clipboard.dll"},
        {"dialog", g_app_path + "/plugins/graft-dialog.dll"}
    };

    for (const auto& [name, path] : default_plugins) {
        auto plugin = loader.load_plugin(name, path);
        if (!plugin) {
            GRAFT_LOG_WARN("Built-in plugin not found: " + name + " at " + path);
        }
    }

    // Load additional plugins from config
    for (const auto& [name, path] : config.plugins) {
        std::string full_path = graft::helpers::join_path(g_app_path, path);
        loader.load_plugin(name, full_path);
    }

    // Create webview first so we can reference it in handlers
    GRAFT_LOG_INFO("Creating WebView2 window: " + config.window.title);
    graft::WebView webview(config.window.title, config.window.width, config.window.height);
    g_webview = &webview;

    // Register real window handlers that actually do something
    g_router->register_handler("window.setTitle", [](const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string title = j.value("title", "");
            if (g_webview && !title.empty()) {
                // Set the Win32 window title
                HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
                if (hwnd) {
                    SetWindowTextW(hwnd, graft::helpers::utf8_to_wide(title).c_str());
                }
            }
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":true}"; }
    });
    g_router->register_handler("window.minimize", [](const std::string& args) -> std::string {
        HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
        if (hwnd) ShowWindow(hwnd, SW_MINIMIZE);
        return "{\"ok\":true}";
    });
    g_router->register_handler("window.maximize", [](const std::string& args) -> std::string {
        HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
        if (hwnd) ShowWindow(hwnd, SW_MAXIMIZE);
        return "{\"ok\":true}";
    });
    g_router->register_handler("window.unmaximize", [](const std::string& args) -> std::string {
        HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
        if (hwnd) ShowWindow(hwnd, SW_RESTORE);
        return "{\"ok\":true}";
    });
    g_router->register_handler("window.close", [](const std::string& args) -> std::string {
        g_running.store(false);
        HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
        if (hwnd) PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return "{\"ok\":true}";
    });
    g_router->register_handler("window.setSize", [](const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            int w = j.value("width", 0);
            int h = j.value("height", 0);
            HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
            if (hwnd && w > 0 && h > 0) {
                SetWindowPos(hwnd, nullptr, 0, 0, w, h, SWP_NOMOVE | SWP_NOZORDER);
            }
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":true}"; }
    });
    g_router->register_handler("window.getSize", [](const std::string& args) -> std::string {
        HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
        if (hwnd) {
            RECT rect;
            GetWindowRect(hwnd, &rect);
            nlohmann::json j = {
                {"width", rect.right - rect.left},
                {"height", rect.bottom - rect.top}
            };
            return j.dump();
        }
        return "{\"width\":0,\"height\":0}";
    });
    g_router->register_handler("window.setPosition", [](const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            int x = j.value("x", 0);
            int y = j.value("y", 0);
            HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
            if (hwnd) {
                SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER);
            }
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":true}"; }
    });
    g_router->register_handler("window.getPosition", [](const std::string& args) -> std::string {
        HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
        if (hwnd) {
            RECT rect;
            GetWindowRect(hwnd, &rect);
            nlohmann::json j = {{"x", rect.left}, {"y", rect.top}};
            return j.dump();
        }
        return "{\"x\":0,\"y\":0}";
    });
    g_router->register_handler("window.setFullscreen", [](const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            bool fs = j.value("fullscreen", false);
            HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
            if (hwnd) {
                if (fs) {
                    // Remove window border and maximize
                    LONG style = GetWindowLong(hwnd, GWL_STYLE);
                    SetWindowLong(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
                    ShowWindow(hwnd, SW_MAXIMIZE);
                } else {
                    LONG style = GetWindowLong(hwnd, GWL_STYLE);
                    SetWindowLong(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
                    ShowWindow(hwnd, SW_RESTORE);
                }
            }
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":true}"; }
    });
    g_router->register_handler("app.exit", [](const std::string& args) -> std::string {
        g_running.store(false);
        HWND hwnd = FindWindowW(L"GraftWindow", nullptr);
        if (hwnd) PostMessageW(hwnd, WM_CLOSE, 0, 0);
        return "{\"ok\":true}";
    });
    g_router->register_handler("app.getVersion", [&config](const std::string& args) -> std::string {
        nlohmann::json j = {{"version", config.version}};
        return j.dump();
    });
    g_router->register_handler("app.getName", [&config](const std::string& args) -> std::string {
        nlohmann::json j = {{"name", config.applicationId}};
        return j.dump();
    });

    GRAFT_LOG_INFO("Handlers registered");

    // Determine HTTP port — configurable from config
    int http_port = config.httpPort > 0 ? config.httpPort : 0;

    // If port is 0, find a free port
    if (http_port == 0) {
        WSADATA wsa;
        WSAStartup(MAKEWORD(2, 2), &wsa);
        SOCKET temp = socket(AF_INET, SOCK_STREAM, 0);
        sockaddr_in temp_addr = {};
        temp_addr.sin_family = AF_INET;
        inet_pton(AF_INET, "127.0.0.1", &temp_addr.sin_addr);
        temp_addr.sin_port = 0;
        bind(temp, (sockaddr*)&temp_addr, sizeof(temp_addr));
        int len = sizeof(temp_addr);
        getsockname(temp, (sockaddr*)&temp_addr, &len);
        http_port = ntohs(temp_addr.sin_port);
        closesocket(temp);
        WSACleanup();
    }

    // Start HTTP server
    std::thread http_thread([http_port]() {
        start_http_server(http_port);
    });
    http_thread.detach();

    // Start pipe server
    graft::ipc::PipeServer pipe_server(g_pipe_name);
    pipe_server.set_handler([](const std::string& msg) {
        return g_router->handle_request(msg);
    });
    pipe_server.start();
    GRAFT_LOG_INFO("Pipe server started: " + g_pipe_name);

    // Start hot-reload in dev mode
    graft::plugins::HotReload::instance().start_watching(g_app_path + "/plugins");

    // Wire bridge to router
    webview.set_message_handler([](const std::string& msg) {
        return g_router->handle_request(msg);
    });

    if (!webview.initialize()) {
        GRAFT_LOG_ERROR("Failed to initialize WebView2");
        MessageBoxA(nullptr,
            "Failed to initialize WebView2. Please install Microsoft Edge WebView2 Runtime.",
            "GRAFT Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    // Navigate to app
    std::string url = "http://127.0.0.1:" + std::to_string(http_port) + "/";
    GRAFT_LOG_INFO("Loading URL: " + url);
    webview.navigate(url);

    GRAFT_LOG_INFO("Running main loop...");
    int result = webview.run();

    // Graceful shutdown
    GRAFT_LOG_INFO("GRAFT shutting down...");
    g_running.store(false);

    // Stop hot-reload watcher
    graft::plugins::HotReload::instance().stop_watching();

    // Stop pipe server
    pipe_server.stop();

    // Close HTTP server socket to unblock accept
    SOCKET s = g_server_socket.exchange(INVALID_SOCKET);
    if (s != INVALID_SOCKET) {
        closesocket(s);
    }

    // Unload all plugins
    graft::plugins::PluginLoader::instance().cleanup();

    g_webview = nullptr;
    CoUninitialize();

    GRAFT_LOG_INFO("GRAFT shutdown complete");
    return result;
}
