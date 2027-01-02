#ifndef GRAFT_APP_H
#define GRAFT_APP_H

#include <string>
#include <memory>
#include <vector>
#include <atomic>
#include <mutex>
#include <thread>
#include <unordered_map>
#include "ipc/router.h"
#include "ipc/ipc_server.h"
#include "webview/webview.h"

namespace graft {

class App {
public:
    static App& instance();

    bool initialize(int argc, char* argv[]);
    int run();
    void shutdown();

    void start_ipc_server();
    void stop_ipc_server();

    void start_http_server();
    void stop_http_server();

    void create_window(const std::string& id, const std::string& title, int width, int height, const std::string& url, bool borderless = false, bool vibrancy = false, const std::string& vibrancyType = "mica");

    void set_efficiency_mode(bool enabled);

    void save_window_state(const std::string& id);
    bool load_window_state(const std::string& id, int& x, int& y, int& w, int& h);

    const std::string& get_app_path() const { return app_path_; }
    const std::string& get_token() const { return token_; }
    const std::string& get_pipe_name() const { return pipe_name_; }
    const std::string& get_start_url() const { return start_url_; }
    int get_http_port() const { return http_port_; }
    std::shared_ptr<ipc::Router> get_router() const { return router_; }

private:
    App() = default;
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    bool load_config(const std::string& filename);
    void setup_ipc();
    void setup_plugins();
    void setup_handlers();

    std::string app_path_;
    std::string data_path_;
    std::string token_;
    std::string pipe_name_;
    int http_port_ = 9876;
    
    std::shared_ptr<ipc::Router> router_;
    std::unique_ptr<ipc::IPCServer> ipc_server_;
    std::vector<std::unique_ptr<WebView>> windows_;

    std::string start_url_;
    std::atomic<bool> running_{false};
    std::thread http_thread_;

    // Tracks which window owns each active plugin-allocated SharedMemory segment.
    std::mutex shm_owners_mutex_;
    std::unordered_map<std::string, std::string> shm_owners_;
};

} // namespace graft

#endif
