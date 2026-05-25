#include "registry.h"
#include <graft/graft_plugin.h>
#include "../core/logger.h"
#include <mutex>

namespace graft {
namespace plugins {

static std::mutex g_registry_mutex;

Registry& Registry::instance() {
    static Registry instance;
    return instance;
}

void Registry::register_handler(const std::string& method, std::function<std::string(const std::string&, const std::string&)> handler) {
    std::lock_guard<std::mutex> lock(g_registry_mutex);
    handlers_[method] = handler;
    GLOG_INFO("Handler registered: " + method);
}

void Registry::register_plugin_handler(const std::string& plugin_name, std::function<std::string(const std::string&, const std::string&)> handler) {
    std::lock_guard<std::mutex> lock(g_registry_mutex);
    plugin_handlers_[plugin_name] = handler;
    GLOG_INFO("Plugin registered: " + plugin_name);
}

void Registry::unregister_handler(const std::string& method) {
    std::lock_guard<std::mutex> lock(g_registry_mutex);
    handlers_.erase(method);
    GLOG_INFO("Handler unregistered: " + method);
}

void Registry::unregister_plugin(const std::string& plugin_name) {
    std::lock_guard<std::mutex> lock(g_registry_mutex);
    plugin_handlers_.erase(plugin_name);
    GLOG_INFO("Plugin handlers unregistered: " + plugin_name);
}

std::function<std::string(const std::string&, const std::string&)> Registry::get_handler(const std::string& method) {
    std::lock_guard<std::mutex> lock(g_registry_mutex);
    // 1. Check direct handlers (built-in)
    auto it = handlers_.find(method);
    if (it != handlers_.end()) {
        return it->second;
    }

    // 2. Check plugin handlers
    size_t dot_pos = method.find('.');
    if (dot_pos != std::string::npos) {
        std::string plugin_name = method.substr(0, dot_pos);
        auto p_it = plugin_handlers_.find(plugin_name);
        if (p_it != plugin_handlers_.end()) {
            auto handler = p_it->second;
            // The stored handler takes (method, args)
            return [handler, method](const std::string& window_id, const std::string& args) {
                return handler(method, args);
            };
        }
    }

    return nullptr;
}

std::vector<std::string> Registry::get_all_methods() const {
    std::lock_guard<std::mutex> lock(g_registry_mutex);
    std::vector<std::string> result;
    for (const auto& [method, handler] : handlers_) {
        result.push_back(method);
    }
    return result;
}

bool Registry::has_method(const std::string& method) const {
    std::lock_guard<std::mutex> lock(g_registry_mutex);
    if (handlers_.find(method) != handlers_.end()) return true;
    
    size_t dot_pos = method.find('.');
    if (dot_pos != std::string::npos) {
        std::string plugin_name = method.substr(0, dot_pos);
        return plugin_handlers_.find(plugin_name) != plugin_handlers_.end();
    }
    
    return false;
}

} // namespace plugins
} // namespace graft
