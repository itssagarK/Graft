#include "registry.h"
#include "../sdk/graft_plugin.h"
#include "../core/logger.h"

namespace graft {
namespace plugins {

Registry& Registry::instance() {
    static Registry instance;
    return instance;
}

void Registry::register_handler(const std::string& method, std::function<std::string(const std::string&)> handler) {
    handlers_[method] = handler;
    GRAFT_LOG_INFO("Handler registered: " + method);
}

void Registry::register_plugin_handler(const std::string& plugin_name, PluginCallFn call_fn) {
    // Wrap the C function in a std::function
    // We store the plugin name so we can strip it from the method call if needed,
    // but usually the plugin wants the full method name like "fs.readFile".
    auto wrapper = [call_fn](const std::string& method, const std::string& json_args) -> std::string {
        GraftValue result = call_fn(method.c_str(), json_args.c_str());
        if (result.json) {
            return result.json;
        }
        return "{\"ok\":true}";
    };

    // Store as a special type of handler that knows its method name
    plugin_handlers_[plugin_name] = wrapper;
    GRAFT_LOG_INFO("Plugin registered: " + plugin_name);
}

void Registry::unregister_handler(const std::string& method) {
    handlers_.erase(method);
    GRAFT_LOG_INFO("Handler unregistered: " + method);
}

void Registry::unregister_plugin(const std::string& plugin_name) {
    plugin_handlers_.erase(plugin_name);
    GRAFT_LOG_INFO("Plugin handlers unregistered: " + plugin_name);
}

std::function<std::string(const std::string&, const std::string&)> Registry::get_handler(const std::string& method) {
    // 1. Check direct handlers (built-in)
    auto it = handlers_.find(method);
    if (it != handlers_.end()) {
        auto fn = it->second;
        return [fn](const std::string& m, const std::string& a) { return fn(a); };
    }

    // 2. Check plugin handlers
    size_t dot_pos = method.find('.');
    if (dot_pos != std::string::npos) {
        std::string plugin_name = method.substr(0, dot_pos);
        auto p_it = plugin_handlers_.find(plugin_name);
        if (p_it != plugin_handlers_.end()) {
            return p_it->second;
        }
    }

    return nullptr;
}

std::vector<std::string> Registry::get_all_methods() const {
    std::vector<std::string> result;
    for (const auto& [method, handler] : handlers_) {
        result.push_back(method);
    }
    return result;
}

bool Registry::has_method(const std::string& method) const {
    return handlers_.find(method) != handlers_.end();
}

} // namespace plugins
} // namespace graft
