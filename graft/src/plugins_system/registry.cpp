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

bool Registry::is_plugin_reloading(const std::string& plugin_name) const {
    std::lock_guard<std::mutex> lock(mutex_);
    return reloading_plugins_.find(plugin_name) != reloading_plugins_.end();
}

bool Registry::wait_for_plugin(const std::string& plugin_name, std::chrono::milliseconds timeout) {
    std::unique_lock<std::mutex> lock(mutex_);
    if (reloading_plugins_.find(plugin_name) == reloading_plugins_.end()) {
        return true;
    }

    GLOG_INFO("IPC Queued: Waiting for plugin " + plugin_name + " to finish reloading...");
    bool ready = cv_.wait_for(lock, timeout, [this, &plugin_name] {
        return reloading_plugins_.find(plugin_name) == reloading_plugins_.end();
    });

    if (ready) {
        GLOG_INFO("IPC Resumed: Plugin " + plugin_name + " is ready.");
    } else {
        GLOG_WARN("IPC Queue Timeout: Timed out waiting for plugin " + plugin_name + " reload.");
    }
    return ready;
}

bool Registry::wait_for_plugin_idle(const std::string& plugin_name, std::chrono::milliseconds timeout) {
    std::unique_lock<std::mutex> lock(mutex_);
    auto is_idle = [this, &plugin_name] {
        auto it = in_flight_calls_.find(plugin_name);
        return it == in_flight_calls_.end() || it->second == 0;
    };

    if (is_idle()) {
        return true;
    }

    GLOG_INFO("Hot-Reload: Waiting for in-flight calls to finish for plugin " + plugin_name + "...");
    bool drained = cv_.wait_for(lock, timeout, is_idle);
    if (!drained) {
        GLOG_WARN("Hot-Reload: Timed out draining in-flight calls for plugin " + plugin_name);
    }
    return drained;
}

std::function<std::string(const std::string&, const std::string&)> Registry::get_handler(const std::string& method) {
    std::lock_guard<std::mutex> lock(mutex_);
    // 1. Check direct handlers (built-in)
    auto it = handlers_.find(method);
    if (it != handlers_.end()) {
        return it->second;
    }

    // 2. Check plugin handlers (also match plugins temporarily unregistered mid-reload)
    size_t dot_pos = method.find('.');
    if (dot_pos != std::string::npos) {
        std::string plugin_name = method.substr(0, dot_pos);
        bool registered = plugin_handlers_.find(plugin_name) != plugin_handlers_.end();
        bool reloading = reloading_plugins_.find(plugin_name) != reloading_plugins_.end();

        if (registered || reloading) {
            return [this, plugin_name, method](const std::string& /*window_id*/, const std::string& args) -> std::string {
                std::function<std::string(const std::string&, const std::string&)> current_handler;
                {
                    std::unique_lock<std::mutex> call_lock(mutex_);
                    if (reloading_plugins_.find(plugin_name) != reloading_plugins_.end()) {
                        GLOG_INFO("IPC Queued: Waiting for plugin " + plugin_name + " to finish reloading...");
                        bool ready = cv_.wait_for(call_lock, std::chrono::milliseconds(10000), [this, &plugin_name] {
                            return reloading_plugins_.find(plugin_name) == reloading_plugins_.end();
                        });
                        if (!ready) {
                            GLOG_WARN("IPC Queue Timeout: Timed out waiting for plugin " + plugin_name + " reload.");
                            return "{\"ok\":false,\"error\":\"Plugin reload timed out: " + plugin_name + "\"}";
                        }
                        GLOG_INFO("IPC Resumed: Plugin " + plugin_name + " is ready.");
                    }

                    // Always re-lookup the handler AFTER reload finishes to avoid calling an unloaded DLL.
                    auto current_it = plugin_handlers_.find(plugin_name);
                    if (current_it == plugin_handlers_.end()) {
                        return "{\"ok\":false,\"error\":\"Plugin unavailable: " + plugin_name + "\"}";
                    }
                    current_handler = current_it->second;
                    in_flight_calls_[plugin_name]++;
                }

                struct InFlightGuard {
                    Registry* reg;
                    std::string name;
                    ~InFlightGuard() {
                        {
                            std::lock_guard<std::mutex> g_lock(reg->mutex_);
                            auto it = reg->in_flight_calls_.find(name);
                            if (it != reg->in_flight_calls_.end()) {
                                if (--it->second == 0) {
                                    reg->in_flight_calls_.erase(it);
                                }
                            }
                        }
                        reg->cv_.notify_all();
                    }
                } guard{this, plugin_name};

                return current_handler(method, args);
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
        return plugin_handlers_.find(plugin_name) != plugin_handlers_.end()
            || reloading_plugins_.find(plugin_name) != reloading_plugins_.end();
    }
    
    return false;
}

} // namespace plugins
} // namespace graft
