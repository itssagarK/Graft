#ifndef GRAFT_PLUGIN_REGISTRY_H
#define GRAFT_PLUGIN_REGISTRY_H

#include <string>
#include <unordered_map>
#include <vector>
#include <functional>
#include <condition_variable>
#include <mutex>
#include <set>

struct GraftValue;

namespace graft {
namespace plugins {

using PluginCallFn = GraftValue(*)(const char*, const char*);

class Registry {
public:
    static Registry& instance();

    void register_handler(const std::string& method, std::function<std::string(const std::string&, const std::string&)> handler);
    void register_plugin_handler(const std::string& plugin_name, std::function<std::string(const std::string&, const std::string&)> handler);

    void unregister_handler(const std::string& method);
    void unregister_plugin(const std::string& plugin_name);

    std::function<std::string(const std::string&, const std::string&)> get_handler(const std::string& method);

    std::vector<std::string> get_all_methods() const;
    bool has_method(const std::string& method) const;

    // Hot-Reload State Management (IPC Queuing)
    void set_plugin_reloading(const std::string& plugin_name);
    void clear_plugin_reloading(const std::string& plugin_name);
    void wait_for_plugin(const std::string& plugin_name);

private:
    Registry() = default;

    std::unordered_map<std::string, std::function<std::string(const std::string&, const std::string&)>> handlers_;
    std::unordered_map<std::string, std::function<std::string(const std::string&, const std::string&)>> plugin_handlers_;
    
    std::set<std::string> reloading_plugins_;
    std::condition_variable cv_;
    mutable std::mutex mutex_;
};

} // namespace plugins
} // namespace graft

#endif // GRAFT_PLUGIN_REGISTRY_H
