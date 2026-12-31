#ifndef GRAFT_PLUGIN_LOADER_H
#define GRAFT_PLUGIN_LOADER_H

#include <string>
#include <memory>
#include <vector>
#include <windows.h>

struct GraftContext;

namespace graft {
namespace ipc { class PipeClient; }

namespace plugins {

struct PluginInfo {
    PluginInfo();
    ~PluginInfo();

    std::string name;
    std::string path;
    std::string version;
    void* handle = nullptr;
    bool loaded = false;
    bool sandboxed = false;
    
    // Sandboxing fields
    HANDLE process_handle = INVALID_HANDLE_VALUE;
    std::unique_ptr<graft::ipc::PipeClient> pipe_client;
};

class PluginLoader {
public:
    PluginLoader();
    ~PluginLoader();

    void set_host_path(const std::string& path) { host_path_ = path; }
    void set_app_path(const std::string& path) { app_path_ = path; }
    const std::string& get_app_path() const { return app_path_; }

    std::shared_ptr<PluginInfo> load_plugin(const std::string& name, const std::string& path, bool sandbox = false);
    bool unload_plugin(const std::string& name);
    bool reload_plugin(const std::string& name);
    std::shared_ptr<PluginInfo> get_plugin(const std::string& name);
    std::string find_plugin_by_path(const std::string& filename_or_path) const;

    std::vector<std::shared_ptr<PluginInfo>> get_all_plugins() const;

    void cleanup();
    static PluginLoader& instance();

private:
    bool load_symbols(PluginInfo* plugin);
    bool load_sandboxed(std::shared_ptr<PluginInfo> plugin);

    std::string host_path_;
    std::string app_path_;
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace plugins
} // namespace graft

#endif
