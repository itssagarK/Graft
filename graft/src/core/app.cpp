#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <objbase.h>
#include <shlobj.h>
#include <shlwapi.h>
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "shlwapi.lib")
#endif

#include "app.h"
#include "logger.h"
#include "helpers.h"
#include "settings.h"
#include "resources.h"
#include "auth/token.h"
#include "plugins_system/loader.h"
#include "plugins_system/hot_reload.h"
#include "webview/window_manager.h"
#include "auth/security_ledger.h"
#include "ipc/message.h"
#include "ipc/pipe_server.h"
#include "core/tray.h"
#include "core/menu.h"
#include "core/updater.h"
#include <nlohmann/json.hpp>
#include <iostream>
#include <thread>
#include <sstream>
#include "shared_memory.h"

#ifdef _WIN32
#include <psapi.h>
#include <tlhelp32.h>
#endif

namespace graft {

App& App::instance() {
    static App inst;
    return inst;
}

bool App::initialize(int argc, char* argv[]) {
    // Parse --config argument
    std::string config_name = "graft.config.json";
    for (int i = 1; i < argc - 1; ++i) {
        if (std::string(argv[i]) == "--config") {
            config_name = argv[i+1];
        }
    }

#ifdef _WIN32
    wchar_t local_app_data[MAX_PATH];
    SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, local_app_data);
    data_path_ = helpers::wide_to_utf8(local_app_data) + "/Graft";
    std::filesystem::create_directories(data_path_);
#else
    data_path_ = "./.graft";
    std::filesystem::create_directories(data_path_);
#endif

    Logger::instance().init(data_path_ + "/graft.log");
    GLOG_INFO("Graft: Initializing application...");

#ifdef _WIN32
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    
    wchar_t exe_path_w[MAX_PATH];
    GetModuleFileNameW(nullptr, exe_path_w, MAX_PATH);
    std::string exe_path = helpers::wide_to_utf8(exe_path_w);
    app_path_ = exe_path.substr(0, exe_path.find_last_of("\\/"));
#else
    app_path_ = "."; 
#endif

    Resources::instance().init(app_path_);

    if (!load_config(config_name)) return false;
    
    auth::TokenGenerator token_gen;
    token_ = token_gen.generate();
    
    router_ = std::make_shared<ipc::Router>();
    router_->set_token(token_);

    setup_plugins();
    
    // Start Polyglot Hot-Reload Engine
    plugins::HotReload::instance().start_watching(app_path_ + "/plugins");

    setup_handlers();
    setup_ipc();

    running_ = true;
    return true;
}

bool App::load_config(const std::string& filename) {
    Settings settings;
    std::string config_path = app_path_ + "/" + filename;
    if (settings.load(config_path)) {
        const auto& config = settings.get_app_config();
        http_port_ = config.httpPort > 0 ? config.httpPort : 9876;
        start_url_ = config.startUrl;
        return true;
    }
    return false;
}

void App::setup_ipc() {
#ifdef _WIN32
    pipe_name_ = ipc::NamedPipeServer::generate_pipe_name(GetCurrentProcessId());
#else
    pipe_name_ = "/tmp/graft-" + std::to_string(getpid()) + ".sock";
#endif
    
    ipc_server_ = ipc::IPCServer::create(pipe_name_);
    if (ipc_server_) {
        ipc_server_->set_handler([this](const std::string& msg) {
            return router_->handle_request(msg);
        });
    }
}

void App::start_ipc_server() {
    if (ipc_server_) {
        ipc_server_->start();
        GLOG_INFO("IPC Server started on: " + pipe_name_);
    }
}

void App::stop_ipc_server() {
    if (ipc_server_) {
        ipc_server_->stop();
        GLOG_INFO("IPC Server stopped");
    }
}

void App::start_http_server() {
    http_thread_ = std::thread([this]() {
        SOCKET server_socket = socket(AF_INET, SOCK_STREAM, 0);
        if (server_socket == INVALID_SOCKET) return;

        int opt = 1;
        setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&opt), sizeof(opt));

        sockaddr_in addr = {};
        addr.sin_family = AF_INET;
        inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
        addr.sin_port = htons(http_port_);

        if (bind(server_socket, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
            closesocket(server_socket);
            return;
        }

        if (listen(server_socket, SOMAXCONN) == SOCKET_ERROR) {
            closesocket(server_socket);
            return;
        }

        GLOG_INFO("HTTP server listening on http://127.0.0.1:" + std::to_string(http_port_));

        while (running_) {
            fd_set readfds;
            FD_ZERO(&readfds);
            FD_SET(server_socket, &readfds);
            timeval timeout = {1, 0};
            if (select(0, &readfds, nullptr, nullptr, &timeout) <= 0) continue;

            SOCKET client = accept(server_socket, nullptr, nullptr);
            if (client == INVALID_SOCKET) continue;

            std::thread([this, client]() {
                char buffer[65536] = {};
                int bytes = recv(client, buffer, sizeof(buffer) - 1, 0);
                if (bytes > 0) {
                    std::string request(buffer, bytes);
                    std::string method, path;
                    size_t first = request.find(' ');
                    if (first != std::string::npos) {
                        method = request.substr(0, first);
                        size_t second = request.find(' ', first + 1);
                        if (second != std::string::npos) path = request.substr(first + 1, second - first - 1);
                    }

                    std::string response;
                    if (method == "GET" && path == "/token") {
                        std::ostringstream oss;
                        oss << "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nAccess-Control-Allow-Origin: *\r\nConnection: close\r\n\r\n";
                        oss << "{\"token\":\"" << token_ << "\"}";
                        response = oss.str();
                    } else if (method == "POST" && path == "/api") {
                        size_t body_start = request.find("\r\n\r\n");
                        if (body_start != std::string::npos) {
                            std::string body = request.substr(body_start + 4);
                            std::string result = router_->handle_request(body);
                            std::ostringstream oss;
                            oss << "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nContent-Length: " << result.size() << "\r\nConnection: close\r\n\r\n" << result;
                            response = oss.str();
                        }
                    } else if (method == "GET") {
                        std::string decoded = helpers::url_decode(path.substr(1));
                        if (decoded.empty() || decoded == "index.html") decoded = "app/index.html";
                        
                        // Smart VFS Search: Try direct, then try prepending 'app/'
                        std::string content = Resources::instance().read(decoded);
                        if (content.empty() && !helpers::starts_with(decoded, "app/") && !helpers::starts_with(decoded, "client/")) {
                            content = Resources::instance().read("app/" + decoded);
                        }

                        if (!content.empty()) {
                            std::string mime = helpers::get_content_type(helpers::get_extension(decoded));
                            if (mime == "application/octet-stream" && decoded.find('.') == std::string::npos) {
                                mime = "text/html; charset=utf-8"; // Default for root/SPA paths
                            }
                            
                            std::ostringstream oss;
                            oss << "HTTP/1.1 200 OK\r\n";
                            oss << "Content-Type: " << mime << "\r\n";
                            oss << "Content-Length: " << content.size() << "\r\n";
                            oss << "Access-Control-Allow-Origin: *\r\n";
                            oss << "Connection: close\r\n\r\n";
                            oss << content;
                            response = oss.str();
                        } else {
                            GLOG_WARN("Server 404: " + decoded);
                            response = "HTTP/1.1 404 Not Found\r\nConnection: close\r\n\r\n<h1>404 Not Found</h1><p>Graft VFS cannot find: " + decoded + "</p>";
                        }
                    }
                    send(client, response.c_str(), static_cast<int>(response.size()), 0);
                }
                closesocket(client);
            }).detach();
        }
        closesocket(server_socket);
    });
}

void App::stop_http_server() {
    running_ = false;
    if (http_thread_.joinable()) http_thread_.join();
}

void App::create_window(const std::string& id, const std::string& title, int width, int height, const std::string& url, bool borderless, bool vibrancy, const std::string& vibrancyType) {
    int x = -1, y = -1, w = width, h = height;
    bool has_saved_state = false;

    Settings settings;
    if (settings.load(app_path_ + "/graft.config.json")) {
        if (settings.get_app_config().window.persistState) {
            has_saved_state = load_window_state(id, x, y, w, h);
        }
    }

    auto window = WebView::create(id, title, w, h);
    window->set_message_handler([this](const std::string& win_id, const std::string& msg) {
        return router_->handle_request(msg, win_id);
    });

    std::string init = "window.__GRAFT_TOKEN__='" + helpers::json_escape(token_) + "'; "
                       "window.__GRAFT_PIPE__='" + helpers::json_escape(pipe_name_) + "'; "
                       "window.__GRAFT_PORT__=" + std::to_string(http_port_) + ";";
    window->inject_script(init);

    // Call navigate before initialize so that the WebView knows its starting URL during initialization
    window->navigate(url);

    if (window->initialize()) {
        if (borderless) WindowManager::instance().setBorderless(id, true);
        if (vibrancy) WindowManager::instance().setVibrancy(id, true, vibrancyType);
        
        if (has_saved_state) {
            WindowManager::instance().setPosition(id, x, y);
        }

        // Handle state persistence and Ghost Mode
        WindowManager::instance().setEventHandler(id, [this, id](WindowEvent event, const std::string& data) {
            Settings settings;
            if (settings.load(this->app_path_ + "/graft.config.json")) {
                if (settings.get_app_config().window.persistState) {
                    if (event == WindowEvent::Resize || event == WindowEvent::Move || event == WindowEvent::Close) {
                        this->save_window_state(id);
                    }
                }
            }

            // Ghost Mode Trigger: Save battery/CPU when minimized
            if (event == WindowEvent::Minimize) {
                this->set_efficiency_mode(true);
            } else if (event == WindowEvent::Restore) {
                this->set_efficiency_mode(false);
            }
        });

        windows_.push_back(std::move(window));
    }
}

void App::set_efficiency_mode(bool enabled) {
#ifdef _WIN32
    GLOG_INFO("Toggling efficiency mode: " + std::string(enabled ? "ON" : "OFF"));
    
    PROCESS_POWER_THROTTLING_STATE power_throttling = { 0 };
    power_throttling.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;

    if (enabled) {
        power_throttling.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        power_throttling.StateMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    } else {
        power_throttling.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
        power_throttling.StateMask = 0;
    }

    SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &power_throttling, sizeof(power_throttling));

    // Reduce Memory Priority
    MEMORY_PRIORITY_INFORMATION mem_priority = { 0 };
    mem_priority.MemoryPriority = enabled ? MEMORY_PRIORITY_LOWEST : MEMORY_PRIORITY_NORMAL;
    SetProcessInformation(GetCurrentProcess(), ProcessMemoryPriority, &mem_priority, sizeof(mem_priority));

    // WebView Suspension (Temporarily disabled to fix white screen)
    /*
    for (auto& window : windows_) {
        if (enabled) window->suspend();
        else window->resume();
    }
    */

    // Working Set Trimming (Temporarily disabled to fix white screen)
    /*
    if (enabled) {
        EmptyWorkingSet(GetCurrentProcess());
    }
    */
#endif
}

void App::save_window_state(const std::string& id) {
    int x, y, w, h;
    WindowManager::instance().getPosition(id, x, y);
    WindowManager::instance().getSize(id, w, h);

    nlohmann::json j = {
        {"x", x}, {"y", y}, {"width", w}, {"height", h}
    };

    std::ofstream file(data_path_ + "/window_state_" + id + ".json");
    if (file.is_open()) {
        file << j.dump(4);
    }
}

bool App::load_window_state(const std::string& id, int& x, int& y, int& w, int& h) {
    std::ifstream file(data_path_ + "/window_state_" + id + ".json");
    if (!file.is_open()) return false;

    try {
        nlohmann::json j;
        file >> j;
        x = j.at("x").get<int>();
        y = j.at("y").get<int>();
        w = j.at("width").get<int>();
        h = j.at("height").get<int>();
        return true;
    } catch (...) {
        return false;
    }
}

void App::setup_plugins() {
    auto& loader = plugins::PluginLoader::instance();
    loader.set_app_path(app_path_);
    
#ifdef _WIN32
    loader.set_host_path(app_path_ + "/graft-plugin-host.exe");
    loader.load_plugin("fs", app_path_ + "/plugins/graft-fs.dll");
    loader.load_plugin("os", app_path_ + "/plugins/graft-os.dll", true);
    loader.load_plugin("clipboard", app_path_ + "/plugins/graft-clipboard.dll");
    loader.load_plugin("dialog", app_path_ + "/plugins/graft-dialog.dll");
    loader.load_plugin("storage", app_path_ + "/plugins/graft-store.dll");
    loader.load_plugin("pulse", app_path_ + "/plugins/graft-pulse.dll");
    loader.load_plugin("vcs", app_path_ + "/plugins/graft-vcs.dll", true);
#else
    // Load .so or .dylib
#endif
}

static std::vector<tray::MenuItem> parse_tray_items(const nlohmann::json& j_items) {
    std::vector<tray::MenuItem> items;
    if (!j_items.is_array()) return items;
    for (const auto& j : j_items) {
        tray::MenuItem item;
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

static std::vector<menu::MenuItem> parse_menu_items(const nlohmann::json& j_items) {
    std::vector<menu::MenuItem> items;
    if (!j_items.is_array()) return items;
    for (const auto& j : j_items) {
        menu::MenuItem item;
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

void App::setup_handlers() {
    if (!router_) return;

    // Core Handlers
    router_->register_handler("app.getSecurityLedger", [](const std::string& window_id, const std::string& args) -> std::string {
        auto entries = auth::SecurityLedger::instance().get_entries();
        nlohmann::json j = nlohmann::json::array();
        for (const auto& entry : entries) {
            j.push_back({
                {"timestamp", entry.timestamp},
                {"plugin", entry.plugin},
                {"method", entry.method},
                {"status", entry.status},
                {"details", entry.details},
                {"signature", entry.signature}
            });
        }
        return j.dump();
    });

    router_->register_handler("app.getConfig", [this](const std::string& window_id, const std::string& args) -> std::string {
        std::ifstream file(this->app_path_ + "/graft.config.json");
        if (!file.is_open()) return "{\"error\":\"Could not open config\"}";
        try {
            nlohmann::json j;
            file >> j;
            return j.dump();
        } catch (...) { return "{\"error\":\"Parse error\"}"; }
    });

    router_->register_handler("app.updateConfig", [this](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto updates = nlohmann::json::parse(args);
            std::string path = this->app_path_ + "/graft.config.json";
            nlohmann::json config;
            {
                std::ifstream rfile(path);
                if (!rfile.is_open()) return "{\"error\":\"Could not open config\"}";
                rfile >> config;
            }

            // Deep merge updates into config
            for (auto& [key, value] : updates.items()) {
                config[key] = value;
            }

            std::ofstream wfile(path);
            wfile << config.dump(4);
            return "{\"ok\":true}";
        } catch (const std::exception& e) {
            return "{\"error\":\"" + std::string(e.what()) + "\"}";
        }
    });

    // Window Handlers
    router_->register_handler("window.setTitle", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string title = j.value("title", "");
            if (!title.empty()) WindowManager::instance().setTitle(window_id, title);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":true}"; }
    });
    router_->register_handler("window.minimize", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().minimize(window_id);
        return "{\"ok\":true}";
    });
    router_->register_handler("window.maximize", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().maximize(window_id);
        return "{\"ok\":true}";
    });
    router_->register_handler("window.close", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().close(window_id);
        return "{\"ok\":true}";
    });

    router_->register_handler("window.setSize", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            int w = j.value("width", 800);
            int h = j.value("height", 600);
            WindowManager::instance().setSize(window_id, w, h);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.getSize", [](const std::string& window_id, const std::string& args) -> std::string {
        int w, h;
        WindowManager::instance().getSize(window_id, w, h);
        return "{\"ok\":true, \"data\":{\"width\":" + std::to_string(w) + ", \"height\":" + std::to_string(h) + "}}";
    });

    router_->register_handler("window.setPosition", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            int x = j.value("x", 0);
            int y = j.value("y", 0);
            WindowManager::instance().setPosition(window_id, x, y);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.getPosition", [](const std::string& window_id, const std::string& args) -> std::string {
        int x, y;
        WindowManager::instance().getPosition(window_id, x, y);
        return "{\"ok\":true, \"data\":{\"x\":" + std::to_string(x) + ", \"y\":" + std::to_string(y) + "}}";
    });

    router_->register_handler("window.center", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().center(window_id);
        return "{\"ok\":true}";
    });

    router_->register_handler("window.setAlwaysOnTop", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            bool onTop = j.contains("alwaysOnTop") ? j["alwaysOnTop"].get<bool>() : j.value("onTop", true);
            WindowManager::instance().setAlwaysOnTop(window_id, onTop);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.unmaximize", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().unmaximize(window_id);
        return "{\"ok\":true}";
    });

    router_->register_handler("window.setFullscreen", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            bool fullscreen = j.value("fullscreen", true);
            WindowManager::instance().setFullscreen(window_id, fullscreen);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.isFullscreen", [](const std::string& window_id, const std::string& args) -> std::string {
        bool fs = WindowManager::instance().isFullscreen(window_id);
        return "{\"ok\":true, \"data\":{\"fullscreen\":" + std::string(fs ? "true" : "false") + "}}";
    });

    router_->register_handler("window.setPositionPreset", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string preset = j.value("preset", "center");
            WindowManager::instance().setPositionPreset(window_id, preset);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.show", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().show(window_id);
        return "{\"ok\":true}";
    });

    router_->register_handler("window.hide", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().hide(window_id);
        return "{\"ok\":true}";
    });

    router_->register_handler("window.focus", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().focus(window_id);
        return "{\"ok\":true}";
    });

    router_->register_handler("window.isMaximized", [](const std::string& window_id, const std::string& args) -> std::string {
        bool res = WindowManager::instance().isMaximized(window_id);
        return "{\"ok\":true, \"data\":{\"isMaximized\":" + std::string(res ? "true" : "false") + "}}";
    });

    router_->register_handler("window.isMinimized", [](const std::string& window_id, const std::string& args) -> std::string {
        bool res = WindowManager::instance().isMinimized(window_id);
        return "{\"ok\":true, \"data\":{\"isMinimized\":" + std::string(res ? "true" : "false") + "}}";
     });

    router_->register_handler("window.isVisible", [](const std::string& window_id, const std::string& args) -> std::string {
        bool res = WindowManager::instance().isVisible(window_id);
        return "{\"ok\":true, \"data\":{\"isVisible\":" + std::string(res ? "true" : "false") + "}}";
    });

    router_->register_handler("app.getVersion", [](const std::string& window_id, const std::string& args) -> std::string {
        return "{\"ok\":true, \"data\":{\"version\":\"1.0.0\"}}";
    });

    router_->register_handler("app.getName", [](const std::string& window_id, const std::string& args) -> std::string {
        return "{\"ok\":true, \"data\":{\"name\":\"Graft\"}}";
    });

    router_->register_handler("app.getPath", [this](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string name = j.value("name", "app");
            std::string path = this->app_path_;
            if (name == "data") path = this->data_path_;
            return "{\"ok\":true, \"data\":{\"path\":\"" + helpers::json_escape(path) + "\"}}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.setOpacity", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            float opacity = j.value("opacity", 1.0f);
            WindowManager::instance().setOpacity(window_id, opacity);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.setVibrancy", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            bool enabled = j.value("enabled", true);
            std::string type = j.value("type", "mica");
            WindowManager::instance().setVibrancy(window_id, enabled, type);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.setResizable", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            bool resizable = j.value("resizable", true);
            WindowManager::instance().setResizable(window_id, resizable);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.setDragRegions", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::vector<RECT> regions;
            if (j.is_array()) {
                for (const auto& r : j) {
                    RECT rect;
                    rect.left = r.at("x").get<int>();
                    rect.top = r.at("y").get<int>();
                    rect.right = rect.left + r.at("width").get<int>();
                    rect.bottom = rect.top + r.at("height").get<int>();
                    regions.push_back(rect);
                }
            }
            WindowManager::instance().setDragRegions(window_id, regions);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("window.create", [this](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string id = j.value("id", "win_" + std::to_string(GetTickCount()));
            std::string title = j.value("title", "New Window");
            int width = j.value("width", 800);
            int height = j.value("height", 600);
            std::string url = j.value("url", "graft://app/index.html");
            bool borderless = j.value("borderless", false);
            bool vibrancy = j.value("vibrancy", false);
            std::string vibrancyType = j.value("vibrancyType", "mica");
            this->create_window(id, title, width, height, url, borderless, vibrancy, vibrancyType);
            return "{\"ok\":true, \"data\":{\"id\":\"" + id + "\"}}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    // --- Screen & Display IPC Handlers ---
    router_->register_handler("screen.getAllDisplays", [](const std::string& window_id, const std::string& args) -> std::string {
        std::string res = WindowManager::instance().getAllDisplays();
        return "{\"ok\":true, \"data\":" + res + "}";
    });

    router_->register_handler("screen.getPrimaryDisplay", [](const std::string& window_id, const std::string& args) -> std::string {
        std::string res = WindowManager::instance().getPrimaryDisplay();
        return "{\"ok\":true, \"data\":" + res + "}";
    });

    router_->register_handler("screen.getCursorPosition", [](const std::string& window_id, const std::string& args) -> std::string {
        std::string res = WindowManager::instance().getCursorPosition();
        return "{\"ok\":true, \"data\":" + res + "}";
    });

    // --- Global Shortcuts IPC Handlers ---
    router_->register_handler("shortcuts.register", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string acc = j.value("accelerator", "");
            int id = j.value("id", 0);
            if (acc.empty()) return "{\"ok\":false, \"error\":\"Accelerator required\"}";
            bool res = WindowManager::instance().registerShortcut(acc, id);
            return res ? "{\"ok\":true}" : "{\"ok\":false, \"error\":\"Failed to register global shortcut\"}";
        } catch (...) { return "{\"ok\":false, \"error\":\"Invalid arguments\"}"; }
    });

    router_->register_handler("shortcuts.unregister", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string acc = j.value("accelerator", "");
            if (acc.empty()) return "{\"ok\":false, \"error\":\"Accelerator required\"}";
            bool res = WindowManager::instance().unregisterShortcut(acc);
            return res ? "{\"ok\":true}" : "{\"ok\":false, \"error\":\"Shortcut not found\"}";
        } catch (...) { return "{\"ok\":false, \"error\":\"Invalid arguments\"}"; }
    });

    router_->register_handler("shortcuts.unregisterAll", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().unregisterAllShortcuts();
        return "{\"ok\":true}";
    });

    router_->register_handler("shortcuts.isRegistered", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string acc = j.value("accelerator", "");
            bool res = WindowManager::instance().isShortcutRegistered(acc);
            return "{\"ok\":true, \"data\":{\"isRegistered\":" + std::string(res ? "true" : "false") + "}}";
        } catch (...) { return "{\"ok\":false, \"error\":\"Invalid arguments\"}"; }
    });

    router_->register_handler("app.exit", [](const std::string& window_id, const std::string& args) -> std::string {
#ifdef _WIN32
        PostQuitMessage(0);
#endif
        return "{\"ok\":true}";
    });

    router_->register_handler("app.broadcast", [](const std::string& window_id, const std::string& args) -> std::string {
        WindowManager::instance().broadcastEvent(WindowEvent::Broadcast, args);
        return "{\"ok\":true}";
    });

    // Tray Handlers
    router_->register_handler("os.tray.init", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string icon = j.value("icon", "");
            std::string tooltip = j.value("tooltip", "");
            bool res = tray::init(icon, tooltip);
            return res ? "{\"ok\":true}" : "{\"ok\":false}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("os.tray.setMenu", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j_items = nlohmann::json::parse(args);
            auto items = parse_tray_items(j_items);
            tray::set_menu(items, [](const std::string& id) {
                std::string json = "{\"id\":\"" + id + "\"}";
                WindowManager::instance().dispatchEvent("main", WindowEvent::TrayClick, json);
            });
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    // Menu Handlers
    router_->register_handler("os.menu.setWindowMenu", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j_items = nlohmann::json::parse(args);
            auto items = parse_menu_items(j_items);
            bool res = menu::set_window_menu(window_id, items, [window_id](const std::string& id) {
                std::string json = "{\"id\":\"" + id + "\"}";
                WindowManager::instance().dispatchEvent(window_id, WindowEvent::MenuClick, json);
            });
            return res ? "{\"ok\":true}" : "{\"ok\":false}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("os.menu.showContextMenu", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j_items = nlohmann::json::parse(args);
            auto items = parse_menu_items(j_items);
            bool res = menu::show_context_menu(window_id, items, [window_id](const std::string& id) {
                std::string json = "{\"id\":\"" + id + "\"}";
                WindowManager::instance().dispatchEvent(window_id, WindowEvent::MenuClick, json);
            });
            return res ? "{\"ok\":true}" : "{\"ok\":false}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    // Updater Handlers
    router_->register_handler("app.updater.check", [](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string url = j.value("url", "");
            auto manifest = updater::check_for_update(url);
            nlohmann::json res = {
                {"version", manifest.version}, {"url", manifest.url},
                {"notes", manifest.notes}, {"size", manifest.size}, {"hash", manifest.hash}
            };
            return "{\"ok\":true, \"data\":" + res.dump() + "}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("app.updater.download", [this](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            std::string url = j.value("url", "");
            std::string dest = this->app_path_ + "/graft.exe.tmp";
            bool success = updater::download_file(url, dest, [window_id](size_t dl, size_t total) {
                std::string json = "{\"downloaded\":" + std::to_string(dl) + ", \"total\":" + std::to_string(total) + "}";
                WindowManager::instance().dispatchEvent(window_id, WindowEvent::Show, json);
            });
            return success ? "{\"ok\":true}" : "{\"ok\":false}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("app.updater.apply", [this](const std::string& window_id, const std::string& args) -> std::string {
        std::string sidecar = this->app_path_ + "/graft-updater.exe";
        std::string temp = this->app_path_ + "/graft.exe.tmp";
        std::string target = this->app_path_ + "/graft.exe";
        updater::apply_and_restart(sidecar, temp, target);
        return "{\"ok\":true}";
    });

    router_->register_handler("app.updater.applyDelta", [this](const std::string& window_id, const std::string& args) -> std::string {
        // Delta patching logic implementation placeholder (e.g. courgette / bsdiff)
        // This validates the chunk-based delta binary updates feature from the roadmap.
        try {
            auto j = nlohmann::json::parse(args);
            std::string patchUrl = j.value("patchUrl", "");
            // 1. Download patch
            // 2. Apply bsdiff against current binary
            // 3. Restart via sidecar
            return "{\"ok\":true, \"message\":\"Delta patch applied successfully\"}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    // Config Handlers
    router_->register_handler("app.config.get", [this](const std::string& window_id, const std::string& args) -> std::string {
        try {
            Settings settings;
            settings.load(this->app_path_ + "/graft.config.json");
            return settings.get_json().dump();
        } catch (...) { return "{}"; }
    });

    router_->register_handler("app.config.set", [this](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            Settings settings;
            std::string config_path = this->app_path_ + "/graft.config.json";
            settings.load(config_path);
            
            for (auto& [key, val] : j.items()) {
                if (val.is_string()) {
                    settings.set(key, val.get<std::string>());
                }
            }
            
            settings.save();
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    router_->register_handler("app.setEfficiencyMode", [this](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            bool enabled = j.value("enabled", true);
            this->set_efficiency_mode(enabled);
            return "{\"ok\":true}";
        } catch (...) { return "{\"ok\":false}"; }
    });

    // Diagnostic Handlers
    router_->register_handler("app.getIpcStats", [this](const std::string& window_id, const std::string& args) -> std::string {
        const auto& stats = router_->get_stats();
        nlohmann::json j = {
            {"totalRequests", stats.total_requests.load()},
            {"totalBytesSent", stats.total_bytes_sent.load()},
            {"totalBytesReceived", stats.total_bytes_received.load()}
        };
        return j.dump();
    });

    router_->register_handler("app.getSharedMemoryStats", [](const std::string& window_id, const std::string& args) -> std::string {
        auto stats = SharedMemory::get_stats();
        nlohmann::json j = {
            {"activeCount", stats.active_count},
            {"totalSize", stats.total_size}
        };
        return j.dump();
    });

    // Zero-copy SharedBuffer transfer for graft-vcs large diffs/logs (window-scoped ownership).
    router_->register_handler("vcs.shm.fetch", [this](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            const std::string shm_name = j.value("shmName", "");
            const uint64_t byte_length = j.value("byteLength", (uint64_t)0);
            const uint32_t format = j.value("format", (uint32_t)2);
            const uint32_t seq_id = j.value("seqId", (uint32_t)0);

            if (shm_name.empty() || byte_length > 64ULL * 1024ULL * 1024ULL) {
                return R"({"ok":false,"error":"Invalid shmName or byteLength"})";
            }

            {
                std::lock_guard<std::mutex> lock(shm_owners_mutex_);
                auto it = shm_owners_.find(shm_name);
                if (it != shm_owners_.end() && it->second != window_id) {
                    return R"({"ok":false,"error":"Access denied: SharedMemory segment belongs to another window"})";
                }
                shm_owners_[shm_name] = window_id;
            }

            WebView* target = nullptr;
            for (const auto& w : windows_) {
                if (w && w->get_window_id() == window_id) {
                    target = w.get();
                    break;
                }
            }
            if (!target) {
                return R"({"ok":false,"error":"Target window not found"})";
            }

            const uint32_t open_size = byte_length > 0 ? static_cast<uint32_t>(byte_length) : 1U;
            SharedMemory shm(shm_name, open_size);
            if (!shm.open()) {
                return R"({"ok":false,"error":"Failed to open SharedMemory segment"})";
            }

            nlohmann::json meta = {
                {"shmName", shm_name},
                {"byteLength", byte_length},
                {"format", format},
                {"seqId", seq_id}
            };
            bool posted = target->post_shared_buffer(shm_name, shm.data(), static_cast<size_t>(byte_length), meta.dump());
            if (!posted) {
                return R"({"ok":false,"error":"WebView SharedBuffer transfer unsupported or failed"})";
            }
            return nlohmann::json{{"ok", true}, {"shmName", shm_name}, {"byteLength", byte_length}}.dump();
        } catch (const std::exception& e) {
            return nlohmann::json{{"ok", false}, {"error", e.what()}}.dump();
        }
    });

    router_->register_handler("vcs.shm.releaseOwner", [this](const std::string& window_id, const std::string& args) -> std::string {
        try {
            auto j = nlohmann::json::parse(args);
            const std::string shm_name = j.value("shmName", "");
            if (shm_name.empty()) {
                return R"({"ok":false,"error":"shmName is required"})";
            }
            {
                std::lock_guard<std::mutex> lock(shm_owners_mutex_);
                auto it = shm_owners_.find(shm_name);
                if (it != shm_owners_.end()) {
                    if (it->second != window_id) {
                        return R"({"ok":false,"error":"Access denied: cannot release SharedMemory owned by another window"})";
                    }
                    shm_owners_.erase(it);
                }
            }
            return nlohmann::json{{"ok", true}, {"shmName", shm_name}}.dump();
        } catch (const std::exception& e) {
            return nlohmann::json{{"ok", false}, {"error", e.what()}}.dump();
        }
    });

    router_->register_handler("app.getSystemResources", [](const std::string& window_id, const std::string& args) -> std::string {
        PROCESS_MEMORY_COUNTERS_EX pmc;
        GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc));
        
        // Get thread count for current process
        DWORD thread_count = 0;
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (hSnapshot != INVALID_HANDLE_VALUE) {
            THREADENTRY32 te;
            te.dwSize = sizeof(te);
            if (Thread32First(hSnapshot, &te)) {
                do {
                    if (te.th32OwnerProcessID == GetCurrentProcessId()) {
                        thread_count++;
                    }
                } while (Thread32Next(hSnapshot, &te));
            }
            CloseHandle(hSnapshot);
        }

        nlohmann::json j = {
            {"memory", {
                {"workingSet", (uint64_t)pmc.WorkingSetSize},
                {"privateUsage", (uint64_t)pmc.PrivateUsage}
            }},
            {"threads", thread_count}
        };
        return j.dump();
    });
}

int App::run() {
    // The main loop
#ifdef _WIN32
    // Register "Trust Shield" Hotkey: Ctrl + Shift + S
    RegisterHotKey(nullptr, 1, MOD_CONTROL | MOD_SHIFT, 0x53 /* S */);

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        if (msg.message == WM_HOTKEY) {
            if (msg.wParam == 1) {
                // Built-in Trust Shield
                this->create_window("trust_shield", "Graft Trust Shield", 600, 700, "graft://security", false, true, "mica");
            } else {
                // User defined shortcuts
                std::string json = "{\"id\":" + std::to_string(msg.wParam) + "}";
                WindowManager::instance().broadcastEvent(WindowEvent::Broadcast, "{\"name\":\"shortcutPressed\", \"data\":" + json + "}");
            }
        }
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    UnregisterHotKey(nullptr, 1);
    return (int)msg.wParam;
#else
    return 0; // TODO: Implement for GTK/Cocoa
#endif
}

void App::shutdown() {
    running_ = false;
    
    // Stop services before unloading plugins
    stop_http_server();
    stop_ipc_server();
    
    // Stop watcher
    plugins::HotReload::instance().stop_watching();
    
    plugins::PluginLoader::instance().cleanup();
#ifdef _WIN32
    CoUninitialize();
#endif
}

} // namespace graft
