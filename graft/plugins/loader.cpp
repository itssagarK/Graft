#include "loader.h"
#include "registry.h"
#include "../sdk/graft_plugin.h"
#include "../core/logger.h"
#include <windows.h>
#include <map>

namespace graft {
namespace plugins {

struct PluginLoader::Impl {
    std::map<std::string, std::shared_ptr<PluginInfo>> plugins;
    GraftContext ctx;
};

// Plugin function typedefs
typedef void (*PluginInitFn)(GraftContext*);
typedef GraftValue (*PluginCallFn)(const char*, const char*);
typedef void (*PluginShutdownFn)(void);

static void plugin_emit_event(const char* name, const char* json) {
    GRAFT_LOG_INFO(std::string("Plugin event: ") + name);
}

static void plugin_log(int level, const char* msg) {
    switch (level) {
        case GRAFT_LOG_DEBUG: GRAFT_LOG_DEBUG(msg); break;
        case GRAFT_LOG_INFO:  GRAFT_LOG_INFO(msg); break;
        case GRAFT_LOG_WARN:  GRAFT_LOG_WARN(msg); break;
        case GRAFT_LOG_ERROR: GRAFT_LOG_ERROR(msg); break;
    }
}

static const char* plugin_get_config(const char* key) {
    // Would access global config
    return "";
}

PluginLoader::PluginLoader() : impl_(std::make_unique<Impl>()) {
    impl_->ctx.abi_version = GRAFT_ABI_VERSION;
    impl_->ctx.emit_event = plugin_emit_event;
    impl_->ctx.log = plugin_log;
    impl_->ctx.get_config = plugin_get_config;
}

PluginLoader::~PluginLoader() {
    cleanup();
}

PluginLoader& PluginLoader::instance() {
    static PluginLoader instance;
    return instance;
}

bool PluginLoader::load_symbols(PluginInfo* plugin) {
    if (!plugin || !plugin->handle) return false;

    // Resolve init symbol
    PluginInitFn init_fn = reinterpret_cast<PluginInitFn>(
        GetProcAddress(static_cast<HMODULE>(plugin->handle), "graft_plugin_init"));

    if (!init_fn) {
        GRAFT_LOG_ERROR("Failed to find graft_plugin_init in " + plugin->name);
        return false;
    }

    // Call init
    init_fn(&impl_->ctx);

    // Resolve call symbol (optional)
    PluginCallFn call_fn = reinterpret_cast<PluginCallFn>(
        GetProcAddress(static_cast<HMODULE>(plugin->handle), "graft_plugin_call"));

    if (call_fn) {
        Registry::instance().register_plugin_handler(plugin->name, call_fn);
    }

    GRAFT_LOG_INFO("Plugin loaded: " + plugin->name);
    return true;
}

std::shared_ptr<PluginInfo> PluginLoader::load_plugin(const std::string& name, const std::string& path) {
    // Check if already loaded
    auto existing = get_plugin(name);
    if (existing && existing->loaded) {
        GRAFT_LOG_WARN("Plugin already loaded: " + name);
        return existing;
    }

    auto plugin = std::make_shared<PluginInfo>();
    plugin->name = name;
    plugin->path = path;

    // Load the DLL
    HMODULE handle = LoadLibraryA(path.c_str());
    if (!handle) {
        DWORD error = GetLastError();
        GRAFT_LOG_ERROR("Failed to load plugin " + name + ": error " + std::to_string(error));
        return nullptr;
    }

    plugin->handle = handle;

    // Load symbols
    if (!load_symbols(plugin.get())) {
        FreeLibrary(handle);
        return nullptr;
    }

    plugin->loaded = true;
    impl_->plugins[name] = plugin;

    return plugin;
}

bool PluginLoader::unload_plugin(const std::string& name) {
    auto it = impl_->plugins.find(name);
    if (it == impl_->plugins.end()) return false;

    auto plugin = it->second;

    // Try to call shutdown
    if (plugin->handle) {
        PluginShutdownFn shutdown_fn = reinterpret_cast<PluginShutdownFn>(
            GetProcAddress(static_cast<HMODULE>(plugin->handle), "graft_plugin_shutdown"));
        if (shutdown_fn) {
            try {
                shutdown_fn();
            } catch (...) {
                GRAFT_LOG_ERROR("Plugin shutdown threw exception: " + name);
            }
        }

        FreeLibrary(static_cast<HMODULE>(plugin->handle));
    }

    Registry::instance().unregister_plugin(name);

    impl_->plugins.erase(it);
    GRAFT_LOG_INFO("Plugin unloaded: " + name);

    return true;
}

bool PluginLoader::reload_plugin(const std::string& name) {
    auto plugin = get_plugin(name);
    if (!plugin) return false;

    std::string path = plugin->path;
    std::string name_copy = name;

    if (!unload_plugin(name)) return false;

    // Small delay to ensure DLL is released
    Sleep(100);

    return load_plugin(name_copy, path) != nullptr;
}

std::shared_ptr<PluginInfo> PluginLoader::get_plugin(const std::string& name) {
    auto it = impl_->plugins.find(name);
    if (it != impl_->plugins.end()) {
        return it->second;
    }
    return nullptr;
}

std::vector<std::shared_ptr<PluginInfo>> PluginLoader::get_all_plugins() const {
    std::vector<std::shared_ptr<PluginInfo>> result;
    for (const auto& [name, plugin] : impl_->plugins) {
        result.push_back(plugin);
    }
    return result;
}

void PluginLoader::cleanup() {
    std::vector<std::string> names;
    for (const auto& [name, plugin] : impl_->plugins) {
        names.push_back(name);
    }

    for (const auto& name : names) {
        unload_plugin(name);
    }
}

} // namespace plugins
} // namespace graft
