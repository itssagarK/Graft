#include "registry.h"
#include "../sdk/graft_plugin.h"
#include "../core/logger.h"

namespace graft {
namespace plugins {

Registry& Registry::instance() {
    static Registry instance;
    return instance;
}

void Registry::register_handler(const std::string& method, std::function<std::string(const std::string&, const std::string&)> handler) {
    handlers_[method] = handler;
    GLOG_INFO("Handler registered: " + method);
}

void Registry::register_plugin_handler(const std::string& plugin_name, PluginCallFn call_fn) {
    auto wrapper = [call_fn](const std::string& method, const std::string& json_args) -> std::string {
        GraftValue result = call_fn(method.c_str(), json_args.c_str());
        if (result.json) {
            return result.json;
        }
        return "{\"ok\":true}";
    };

    plugin_handlers_[plugin_name] = wrapper;
    GLOG_INFO("Plugin registered: " + plugin_name);
}

void Registry::unregister_handler(const std::string& method) {
    handlers_.erase(method);
    GLOG_INFO("Handler unregistered: " + method);
}

void Registry::unregister_plugin(const std::string& plugin_name) {
    plugin_handlers_.erase(plugin_name);
    GLOG_INFO("Plugin handlers unregistered: " + plugin_name);
}

std::function<std::string(const std::string&, const std::string&)> Registry::get_handler(const std::string& method) {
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
            auto wrapped_call = p_it->second;
            // The handler returned must take (window_id, args)
            // But wrapped_call in p_it->second was (method, args)? 
            // Let's look at how register_plugin_handler was supposed to work.
            
            // Re-implementing correctly:
            return [wrapped_call, method](const std::string& window_id, const std::string& args) {
                // Here we might want to inject window_id into the args if the plugin needs it
                return wrapped_call(method, args); 
            };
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
