#include "router.h"
#include "message.h"
#include "../plugins/registry.h"
#include <nlohmann/json.hpp>
#include <iostream>

using json = nlohmann::json;

namespace graft {
namespace ipc {

Router::Router() {}

void Router::register_handler(const std::string& method, HandlerFn handler) {
    plugins::Registry::instance().register_handler(method, handler);
}

void Router::register_plugin_handlers(const std::string& plugin_name,
    const std::unordered_map<std::string, HandlerFn>& handlers) {
    for (const auto& [method, fn] : handlers) {
        plugins::Registry::instance().register_handler(plugin_name + "." + method, fn);
    }
}

void Router::set_token(const std::string& token) {
    token_ = token;
}

std::string Router::handle_request(const std::string& json_request) {
    try {
        Message req = Message::parse(json_request);

        if (req.token != token_) {
            Response resp{req.id, false, "", "Invalid token"};
            return resp.to_json();
        }

        std::string result = route(req.method, req.args);
        Response resp{req.id, true, result, ""};
        return resp.to_json();
    } catch (const std::exception& e) {
        Response resp{0, false, "", e.what()};
        return resp.to_json();
    }
}

std::string Router::route(const std::string& method, const std::string& args) {
    auto handler = plugins::Registry::instance().get_handler(method);
    if (!handler) {
        return "{\"error\": \"Method not found: " + method + "\"}";
    }

    try {
        return handler(method, args);
    } catch (const std::exception& e) {
        return "{\"error\": \"" + std::string(e.what()) + "\"}";
    }
}

} // namespace ipc
} // namespace graft
