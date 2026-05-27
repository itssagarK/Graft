#ifndef GRAFT_ROUTER_H
#define GRAFT_ROUTER_H

#include <string>
#include <unordered_map>
#include <functional>
#include <atomic>
#include <vector>

namespace graft {
namespace ipc {

struct IpcStats {
    std::atomic<uint64_t> total_requests{0};
    std::atomic<uint64_t> total_bytes_sent{0};
    std::atomic<uint64_t> total_bytes_received{0};
    std::atomic<uint32_t> active_connections{0};
};

using HandlerFn = std::function<std::string(const std::string&, const std::string&)>;

class Router {
public:
    Router();

    void register_handler(const std::string& method, HandlerFn handler);
    void register_plugin_handlers(const std::string& plugin_name, 
        const std::unordered_map<std::string, HandlerFn>& handlers);

    std::string handle_request(const std::string& json_request, const std::string& origin_window_id = "");
    void set_token(const std::string& token);

    const IpcStats& get_stats() const { return stats_; }

private:
    std::string route(const std::string& window_id, const std::string& method, const std::string& args);
    std::string token_;
    IpcStats stats_;
};
} // namespace ipc
} // namespace graft

#endif // GRAFT_ROUTER_H
