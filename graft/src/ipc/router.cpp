#include "router.h"
#include "message.h"
#include "plugins_system/registry.h"
#include "../auth/permission.h"
#include "../auth/security_ledger.h"
#include "../core/errors.h"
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

std::string Router::handle_request(const std::string& json_request, const std::string& origin_window_id) {
    try {
        Message req = Message::parse(json_request);

        // Validate token
        if (req.token != token_) {
            return GraftError::make_json(ErrorCode::GE_RT_INVTOKN, "Invalid authentication token");
        }

        // Use origin_window_id if provided and not present in request
        std::string target_window_id = req.window_id.empty() ? origin_window_id : req.window_id;

        // Check permissions & Log to Security Ledger
        bool allowed = auth::PermissionManager::instance().is_allowed(req.method);
        
        size_t dot = req.method.find('.');
        std::string plugin_name = (dot != std::string::npos) ? req.method.substr(0, dot) : "core";
        auth::SecurityLedger::instance().log(plugin_name, req.method, allowed, req.args);

        if (!allowed) {
            return GraftError::make_json(ErrorCode::GE_RT_NOPERM,
                "Permission denied for method: " + req.method);
        }

        std::string result = route(target_window_id, req.method, req.args);
        Response resp{req.id, true, result, ""};
        return resp.to_json();
    } catch (const nlohmann::json::exception& e) {
        return GraftError::make_json(ErrorCode::GE_RT_JSONERR,
            std::string("JSON parse error: ") + e.what());
    } catch (const std::exception& e) {
        return GraftError::make_json(ErrorCode::GE_RT_UNKNOWN, e.what());
    }
}

std::string Router::route(const std::string& window_id, const std::string& method, const std::string& args) {
    auto handler = plugins::Registry::instance().get_handler(method);
    if (!handler) {
        return GraftError::make_json(ErrorCode::GE_RT_NOTFOUND,
            "Method not found: " + method);
    }

    try {
        return handler(window_id, args);
    } catch (const std::exception& e) {
        return GraftError::make_json(ErrorCode::GE_RT_UNKNOWN, e.what());
    }
}

} // namespace ipc
} // namespace graft
