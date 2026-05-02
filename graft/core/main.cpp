#include "core/settings.h"
#include "core/logger.h"
#include "ipc/router.h"
#include "ipc/pipe_server.h"
#include "ipc/message.h"
#include "webview/webview_win.h"
#include "plugins/loader.h"
#include <iostream>
#include <memory>
#include <random>
#include <thread>
#include <sstream>
#include <fstream>
#include <WS2tcpip.h>
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>

#pragma comment(lib, "ws2_32.lib")

static std::string g_token;
static std::string g_pipe_name;
static std::string g_app_path;
static bool g_running = true;

std::string generate_hex_token() {
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<> dis(0, 15);
    const char* hex = "0123456789abcdef";
    std::string result;
    for (int i = 0; i < 32; i++) {
        result += hex[dis(gen)];
    }
    return result;
}

std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file.is_open()) return "";
    std::string content((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
    return content;
}

bool starts_with(const std::string& str, const std::string& prefix) {
    return str.size() >= prefix.size() &&
           str.compare(0, prefix.size(), prefix) == 0;
}

void start_http_server(graft::ipc::Router& router, int port) {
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

    sockaddr_in addr = {};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(port);

    if (bind(server_socket, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
        GRAFT_LOG_ERROR("Failed to bind socket");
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

    GRAFT_LOG_INFO("HTTP server listening on http://localhost:" + std::to_string(port));

    while (g_running) {
        sockaddr_in client_addr;
        int client_len = sizeof(client_addr);
        SOCKET client = accept(server_socket, (sockaddr*)&client_addr, &client_len);

        if (client == INVALID_SOCKET) {
            if (g_running) {
                GRAFT_LOG_ERROR("Accept failed");
            }
            continue;
        }

        std::thread([&router, client]() {
            char buffer[16384] = {};
            int bytes = recv(client, buffer, sizeof(buffer) - 1, 0);

            if (bytes > 0) {
                buffer[bytes] = '\0';
                std::string request(buffer);
                std::string response;

                // POST /api - JSON RPC
                if (starts_with(request, "POST /api")) {
                    size_t body_start = request.find("\r\n\r\n");
                    if (body_start != std::string::npos) {
                        std::string body = request.substr(body_start + 4);
                        // Extract content length
                        size_t cl_pos = request.find("Content-Length:");
                        int content_length = 0;
                        if (cl_pos != std::string::npos) {
                            size_t cl_end = request.find("\r\n", cl_pos);
                            std::string cl_str = request.substr(cl_pos + 15, cl_end - cl_pos - 15);
                            content_length = std::stoi(cl_str);
                        }
                        // Read remaining body if needed
                        while ((int)body.size() < content_length) {
                            char extra[4096] = {};
                            int n = recv(client, extra, sizeof(extra), 0);
                            if (n <= 0) break;
                            body.append(extra, n);
                        }

                        std::string result = router.handle_request(body);

                        std::ostringstream oss;
                        oss << "HTTP/1.1 200 OK\r\n"
                            << "Content-Type: application/json\r\n"
                            << "Content-Length: " << result.size() << "\r\n"
                            << "Access-Control-Allow-Origin: *\r\n"
                            << "Access-Control-Allow-Methods: POST, OPTIONS\r\n"
                            << "Access-Control-Allow-Headers: Content-Type\r\n"
                            << "Connection: close\r\n"
                            << "\r\n" << result;
                        response = oss.str();
                    }
                }
                // GET /api/pipe - get pipe name
                else if (starts_with(request, "GET /api/pipe")) {
                    std::ostringstream oss;
                    oss << "HTTP/1.1 200 OK\r\n"
                        << "Content-Type: text/plain\r\n"
                        << "Content-Length: " << g_pipe_name.size() << "\r\n"
                        << "Access-Control-Allow-Origin: *\r\n"
                        << "Connection: close\r\n"
                        << "\r\n" << g_pipe_name;
                    response = oss.str();
                }
                // GET /api/token - get token
                else if (starts_with(request, "GET /api/token")) {
                    std::ostringstream oss;
                    oss << "HTTP/1.1 200 OK\r\n"
                        << "Content-Type: text/plain\r\n"
                        << "Content-Length: " << g_token.size() << "\r\n"
                        << "Access-Control-Allow-Origin: *\r\n"
                        << "Connection: close\r\n"
                        << "\r\n" << g_token;
                    response = oss.str();
                }
                // GET /app/* or /client/* - serve static files
                else if (starts_with(request, "GET /app/") || starts_with(request, "GET /client/")) {
                    size_t path_start = 5; // After "GET /"
                    size_t path_end = request.find(" ", path_start);
                    std::string req_path = request.substr(path_start, path_end - path_start);

                    std::string file_path = g_app_path + "/" + req_path;
                    std::string content = read_file(file_path);

                    std::string content_type = "text/plain";
                    if (req_path.find(".html") != std::string::npos) content_type = "text/html";
                    else if (req_path.find(".js") != std::string::npos) content_type = "application/javascript";
                    else if (req_path.find(".css") != std::string::npos) content_type = "text/css";
                    else if (req_path.find(".json") != std::string::npos) content_type = "application/json";
                    else if (req_path.find(".png") != std::string::npos) content_type = "image/png";
                    else if (req_path.find(".jpg") != std::string::npos) content_type = "image/jpeg";
                    else if (req_path.find(".ico") != std::string::npos) content_type = "image/x-icon";

                    std::ostringstream oss;
                    if (!content.empty()) {
                        oss << "HTTP/1.1 200 OK\r\n"
                            << "Content-Type: " << content_type << "\r\n"
                            << "Content-Length: " << content.size() << "\r\n"
                            << "Access-Control-Allow-Origin: *\r\n"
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
                else if (starts_with(request, "GET / " ) || starts_with(request, "GET /")) {
                    std::string content = read_file(g_app_path + "/app/index.html");

                    std::ostringstream oss;
                    if (!content.empty()) {
                        oss << "HTTP/1.1 200 OK\r\n"
                            << "Content-Type: text/html\r\n"
                            << "Content-Length: " << content.size() << "\r\n"
                            << "Access-Control-Allow-Origin: *\r\n"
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
                else if (starts_with(request, "OPTIONS ")) {
                    std::ostringstream oss;
                    oss << "HTTP/1.1 204 No Content\r\n"
                        << "Access-Control-Allow-Origin: *\r\n"
                        << "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\n"
                        << "Access-Control-Allow-Headers: Content-Type\r\n"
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
        g_running = false;
        return TRUE;
    }
    return FALSE;
}

int main(int argc, char* argv[]) {
    // Initialize logging
    GRAFT_LOG_INFO("GRAFT v1.0.0 - Starting...");

    // Initialize COM
    HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) {
        GRAFT_LOG_WARN("COM initialization returned: " + std::to_string(hr));
    }

    // Set console ctrl handler
    SetConsoleCtrlHandler(console_ctrl_handler, TRUE);

    // Get app path
    char exe_path[MAX_PATH];
    GetModuleFileNameA(nullptr, exe_path, MAX_PATH);
    std::string exe_dir = exe_path;
    exe_dir = exe_dir.substr(0, exe_dir.find_last_of("\\/"));
    g_app_path = exe_dir;

    GRAFT_LOG_INFO("App path: " + g_app_path);

    // Load settings
    graft::Settings settings;
    if (!settings.load(g_app_path + "/graft.config.json")) {
        GRAFT_LOG_WARN("Failed to load config, using defaults");
    }

    const auto& config = settings.get_app_config();

    // Generate security token
    g_token = generate_hex_token();
    GRAFT_LOG_INFO("Security token generated");

    // Setup IPC
    DWORD pid = GetCurrentProcessId();
    g_pipe_name = "\\\\.\\pipe\\graft-" + std::to_string(pid);

    // Create router
    graft::ipc::Router router;
    router.set_token(g_token);

    // Load built-in plugins
    GRAFT_LOG_INFO("Loading built-in plugins...");
    auto& loader = graft::plugins::PluginLoader::instance();
    
    // In production, we'd load these based on config
    loader.load_plugin("fs", g_app_path + "/plugins/graft-fs.dll");
    loader.load_plugin("os", g_app_path + "/plugins/graft-os.dll");
    loader.load_plugin("clipboard", g_app_path + "/plugins/graft-clipboard.dll");

    // Register built-in native handlers
    router.register_handler("window.setTitle", [](const std::string& args) {
        return "{\"ok\":true}";
    });
    router.register_handler("window.minimize", [](const std::string& args) {
        return "{\"ok\":true}";
    });
    router.register_handler("window.maximize", [](const std::string& args) {
        return "{\"ok\":true}";
    });
    router.register_handler("window.close", [](const std::string& args) {
        g_running = false;
        PostQuitMessage(0);
        return "{\"ok\":true}";
    });
    router.register_handler("app.exit", [](const std::string& args) {
        g_running = false;
        PostQuitMessage(0);
        return "{\"ok\":true}";
    });

    GRAFT_LOG_INFO("Handlers registered");

    // Start HTTP server
    int http_port = 9876;
    std::thread http_thread([&]() {
        start_http_server(router, http_port);
    });
    http_thread.detach();

    // Create webview
    GRAFT_LOG_INFO("Creating WebView2 window: " + config.window.title);
    graft::WebView webview(config.window.title, config.window.width, config.window.height);

    // Wire bridge to router
    webview.set_message_handler([&router](const std::string& msg) {
        return router.handle_request(msg);
    });

    if (!webview.initialize()) {
        GRAFT_LOG_ERROR("Failed to initialize WebView2");
        MessageBoxA(nullptr, "Failed to initialize WebView2. Please install Microsoft Edge WebView2 Runtime.", "GRAFT Error", MB_OK | MB_ICONERROR);
        return 1;
    }

    // Navigate to app
    std::string url = "http://localhost:" + std::to_string(http_port) + "/";
    GRAFT_LOG_INFO("Loading URL: " + url);
    webview.navigate(url);

    GRAFT_LOG_INFO("Running main loop...");
    int result = webview.run();

    GRAFT_LOG_INFO("GRAFT shutting down");
    CoUninitialize();

    return result;
}
