#include "registry.h"
#include <graft/graft_plugin.h>
#include "../core/logger.h"

namespace graft {
namespace plugins {

Registry& Registry::instance() {
    static Registry instance;
    return instance;
}

void Registry::register_handler(const std::string& method, std::function<std::string(const std::string&, const std::string&)> handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    handlers_[method] = handler;
    GLOG_INFO("Handler registered: " + method);
}

void Registry::register_plugin_handler(const std::string& plugin_name, std::function<std::string(const std::string&, const std::string&)> handler) {
    std::lock_guard<std::mutex> lock(mutex_);
    plugin_handlers_[plugin_name] = handler;
    GLOG_INFO("Plugin registered: " + plugin_name);
}

void Registry::unregister_handler(const std::string& method) {
    std::lock_guard<std::mutex> lock(mutex_);
    handlers_.erase(method);
    GLOG_INFO("Handler unregistered: " + method);
}

void Registry::unregister_plugin(const std::string& plugin_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    plugin_handlers_.erase(plugin_name);
    GLOG_INFO("Plugin handlers unregistered: " + plugin_name);
}

void Registry::set_plugin_reloading(const std::string& plugin_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    reloading_plugins_.insert(plugin_name);
    GLOG_INFO("Plugin state: RELOADING (" + plugin_name + ")");
}

void Registry::clear_plugin_reloading(const std::string& plugin_name) {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        reloading_plugins_.erase(plugin_name);
    }
    cv_.notify_all();
    GLOG_INFO("Plugin state: READY (" + plugin_name + ")");
}

void Registry::wait_for_plugin(const std::string& plugin_name) {
    std::unique_lock<std::mutex> lock(mutex_);
    if (reloading_plugins_.find(plugin_name) != reloading_plugins_.end()) {
        GLOG_INFO("IPC Queued: Waiting for plugin " + plugin_name + " to finish reloading...");
        cv_.wait(lock, [this, plugin_name] {
            return reloading_plugins_.find(plugin_name) == reloading_plugins_.end();
        });
        GLOG_INFO("IPC Resumed: Plugin " + plugin_name + " is ready.");
    }
}

std::function<std::string(const std::string&, const std::string&)> Registry::get_handler(const std::string& method) {
    std::lock_guard<std::mutex> lock(mutex_);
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
            return [this, plugin_name, handler, method](const std::string& window_id, const std::string& args) {
                // Wait if the plugin is reloading (IPC Queuing)
                this->wait_for_plugin(plugin_name);
                return handler(method, args);
            };
        }
    }

    return nullptr;
}

std::vector<std::string> Registry::get_all_methods() const {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> result;
    for (const auto& [method, handler] : handlers_) {
        result.push_back(method);
    }
    return result;
}

bool Registry::has_method(const std::string& method) const {
    std::lock_guard<std::mutex> lock(mutex_);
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
