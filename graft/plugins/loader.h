#ifndef GRAFT_PLUGIN_LOADER_H
#define GRAFT_PLUGIN_LOADER_H

#include <string>
#include <memory>
#include <vector>

struct GraftContext;

namespace graft {
namespace plugins {

struct PluginInfo {
    std::string name;
    std::string path;
    std::string version;
    void* handle = nullptr;
    bool loaded = false;
};

class PluginLoader {
public:
    PluginLoader();
    ~PluginLoader();

    std::shared_ptr<PluginInfo> load_plugin(const std::string& name, const std::string& path);
    bool unload_plugin(const std::string& name);
    bool reload_plugin(const std::string& name);
    std::shared_ptr<PluginInfo> get_plugin(const std::string& name);

    std::vector<std::shared_ptr<PluginInfo>> get_all_plugins() const;

    void cleanup();
    static PluginLoader& instance();

private:
    bool load_symbols(PluginInfo* plugin);

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace plugins
} // namespace graft

#endif
