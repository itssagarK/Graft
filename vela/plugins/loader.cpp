#include "loader.h"
#include "registry.h"
#include "../sdk/vela_plugin.h"
#include "../core/logger.h"
#include <windows.h>
#include <map>

namespace vela {
namespace plugins {

struct PluginLoader::Impl {
    std::map<std::string, std::shared_ptr<PluginInfo>> plugins;
    VelaContext ctx;
};

// Plugin function typedefs
typedef void (*PluginInitFn)(VelaContext*);
typedef VelaValue (*PluginCallFn)(const char*, const char*);
typedef void (*PluginShutdownFn)(void);

static void plugin_emit_event(const char* name, const char* json) {
    VELA_LOG_INFO(std::string("Plugin event: ") + name);
}

static void plugin_log(int level, const char* msg) {
    switch (level) {
        case VELA_LOG_DEBUG: VELA_LOG_DEBUG(msg); break;
        case VELA_LOG_INFO:  VELA_LOG_INFO(msg); break;
        case VELA_LOG_WARN:  VELA_LOG_WARN(msg); break;
        case VELA_LOG_ERROR: VELA_LOG_ERROR(msg); break;
    }
}

static const char* plugin_get_config(const char* key) {
    // Would access global config
    return "";
}

PluginLoader::PluginLoader() : impl_(std::make_unique<Impl>()) {
    impl_->ctx.abi_version = VELA_ABI_VERSION;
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
        GetProcAddress(static_cast<HMODULE>(plugin->handle), "vela_plugin_init"));

    if (!init_fn) {
        VELA_LOG_ERROR("Failed to find vela_plugin_init in " + plugin->name);
        return false;
    }

    // Call init
    init_fn(&impl_->ctx);

    // Resolve call symbol (optional)
    PluginCallFn call_fn = reinterpret_cast<PluginCallFn>(
        GetProcAddress(static_cast<HMODULE>(plugin->handle), "vela_plugin_call"));

    if (call_fn) {
        Registry::instance().register_plugin_handler(plugin->name, call_fn);
    }

    VELA_LOG_INFO("Plugin loaded: " + plugin->name);
    return true;
}

std::shared_ptr<PluginInfo> PluginLoader::load_plugin(const std::string& name, const std::string& path) {
    // Check if already loaded
    auto existing = get_plugin(name);
    if (existing && existing->loaded) {
        VELA_LOG_WARN("Plugin already loaded: " + name);
        return existing;
    }

    auto plugin = std::make_shared<PluginInfo>();
    plugin->name = name;
    plugin->path = path;

    // Load the DLL
    HMODULE handle = LoadLibraryA(path.c_str());
    if (!handle) {
        DWORD error = GetLastError();
        VELA_LOG_ERROR("Failed to load plugin " + name + ": error " + std::to_string(error));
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
            GetProcAddress(static_cast<HMODULE>(plugin->handle), "vela_plugin_shutdown"));
        if (shutdown_fn) {
            try {
                shutdown_fn();
            } catch (...) {
                VELA_LOG_ERROR("Plugin shutdown threw exception: " + name);
            }
        }

        FreeLibrary(static_cast<HMODULE>(plugin->handle));
    }

    Registry::instance().unregister_plugin(name);

    impl_->plugins.erase(it);
    VELA_LOG_INFO("Plugin unloaded: " + name);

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
} // namespace vela