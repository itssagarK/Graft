#ifndef GRAFT_ROUTER_H
#define GRAFT_ROUTER_H

#include <string>
#include <unordered_map>
#include <functional>

namespace graft {
namespace ipc {

using HandlerFn = std::function<std::string(const std::string&, const std::string&)>;

class Router {
public:
    Router();

    void register_handler(const std::string& method, HandlerFn handler);
    void register_plugin_handlers(const std::string& plugin_name,
        const std::unordered_map<std::string, HandlerFn>& handlers);

    std::string handle_request(const std::string& json_request, const std::string& origin_window_id = "");
    void set_token(const std::string& token);

private:
    std::string route(const std::string& window_id, const std::string& method, const std::string& args);
    std::string token_;
};

} // namespace ipc
} // namespace graft

#endif // GRAFT_ROUTER_H
