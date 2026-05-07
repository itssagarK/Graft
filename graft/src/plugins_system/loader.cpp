#include "loader.h"
#include "registry.h"
#include <graft/graft_plugin.h>
#include "../core/logger.h"
#include "../core/helpers.h"
#include "../ipc/pipe_client.h"
#include <nlohmann/json.hpp>
#include <windows.h>
#include <map>

using json = nlohmann::json;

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

static void plugin_emit_event(const char* name, const char* json_data) {
    GLOG_INFO(std::string("Plugin event: ") + name);
}

static void plugin_log(int level, const char* msg) {
    switch (level) {
        case GRAFT_LOG_DEBUG: GLOG_DEBUG(msg); break;
        case GRAFT_LOG_INFO:  GLOG_INFO(msg); break;
        case GRAFT_LOG_WARN:  GLOG_WARN(msg); break;
        case GRAFT_LOG_ERROR: GLOG_ERROR(msg); break;
    }
}

static const char* plugin_get_config(const char* key) {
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

    PluginInitFn init_fn = reinterpret_cast<PluginInitFn>(
        GetProcAddress(static_cast<HMODULE>(plugin->handle), "graft_plugin_init"));

    if (!init_fn) {
        GLOG_ERROR("Failed to find graft_plugin_init in " + plugin->name);
        return false;
    }

    init_fn(&impl_->ctx);

    PluginCallFn call_fn = reinterpret_cast<PluginCallFn>(
        GetProcAddress(static_cast<HMODULE>(plugin->handle), "graft_plugin_call"));

    if (call_fn) {
        Registry::instance().register_plugin_handler(plugin->name, [call_fn](const std::string& method, const std::string& json_args) -> std::string {
            GraftValue result = call_fn(method.c_str(), json_args.c_str());
            return result.json ? result.json : "{\"ok\":true}";
        });
    }

    GLOG_INFO("In-process plugin loaded: " + plugin->name);
    return true;
}

bool PluginLoader::load_sandboxed(std::shared_ptr<PluginInfo> plugin) {
    std::string pipe_name = "\\\\.\\pipe\\graft-plugin-" + plugin->name + "-" + std::to_string(GetCurrentProcessId());
    
    // Create the pipe server side (the host) first
    HANDLE hPipe = CreateNamedPipeA(
        pipe_name.c_str(),
        PIPE_ACCESS_DUPLEX,
        PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
        1, 65536, 65536, 0, nullptr
    );

    if (hPipe == INVALID_HANDLE_VALUE) {
        GLOG_ERROR("Failed to create pipe for sandboxed plugin: " + plugin->name);
        return false;
    }

    // Spawn the host process
    std::string cmd = "\"" + host_path_ + "\" \"" + plugin->path + "\" \"" + pipe_name + "\"";
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};
    
    if (!CreateProcessA(nullptr, const_cast<char*>(cmd.c_str()), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        GLOG_ERROR("Failed to spawn plugin host for: " + plugin->name + " (Path: " + host_path_ + ")");
        CloseHandle(hPipe);
        return false;
    }

    plugin->process_handle = pi.hProcess;
    CloseHandle(pi.hThread);

    // Wait for connection
    if (!ConnectNamedPipe(hPipe, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED) {
        GLOG_ERROR("Plugin host failed to connect to pipe: " + plugin->name);
        TerminateProcess(pi.hProcess, 1);
        CloseHandle(hPipe);
        return false;
    }

    // Now wrap the pipe in a client-like interface or just use it directly
    // For simplicity, let's store the handle and use it in the handler
    
    auto pipe_handler = [hPipe, plugin](const std::string& method, const std::string& args) -> std::string {
        static std::atomic<int> req_id{0};
        int id = ++req_id;
        
        json request = {
            {"id", id},
            {"method", method},
            {"args", args}
        };
        
        std::string s = request.dump();
        DWORD written;
        WriteFile(hPipe, s.c_str(), static_cast<DWORD>(s.size()), &written, nullptr);
        
        char buffer[65536];
        DWORD read;
        if (ReadFile(hPipe, buffer, sizeof(buffer) - 1, &read, nullptr) && read > 0) {
            buffer[read] = '\0';
            try {
                auto j = json::parse(std::string(buffer, read));
                if (j["type"] == "response" && j["id"] == id) {
                    return j["result"];
                }
            } catch (...) {}
        }
        return "{\"error\":\"Sandboxed plugin communication failed\"}";
    };

    Registry::instance().register_plugin_handler(plugin->name, pipe_handler);
    
    // We should also have a background thread to listen for events/logs from the plugin
    std::thread([hPipe, plugin]() {
        char buffer[65536];
        DWORD read;
        // This is tricky because we are already reading in the pipe_handler (synchronous calls)
        // A real implementation would need an async pipe or a multiplexed protocol.
        // For this Step 8 demo, we focus on the process isolation.
    }).detach();

    GLOG_INFO("Sandboxed plugin started: " + plugin->name + " (PID: " + std::to_string(pi.dwProcessId) + ")");
    return true;
}

std::shared_ptr<PluginInfo> PluginLoader::load_plugin(const std::string& name, const std::string& path, bool sandbox) {
    auto existing = get_plugin(name);
    if (existing && existing->loaded) return existing;

    auto plugin = std::make_shared<PluginInfo>();
    plugin->name = name;
    plugin->path = path;
    plugin->sandboxed = sandbox;

    if (sandbox) {
        if (load_sandboxed(plugin)) {
            plugin->loaded = true;
            impl_->plugins[name] = plugin;
            return plugin;
        }
        return nullptr;
    }

    HMODULE handle = LoadLibraryA(path.c_str());
    if (!handle) {
        GLOG_ERROR("Failed to load plugin " + name + ": " + std::to_string(GetLastError()));
        return nullptr;
    }

    plugin->handle = handle;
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

    if (plugin->sandboxed) {
        if (plugin->process_handle != INVALID_HANDLE_VALUE) {
            TerminateProcess(plugin->process_handle, 0);
            CloseHandle(plugin->process_handle);
        }
    } else if (plugin->handle) {
        PluginShutdownFn shutdown_fn = reinterpret_cast<PluginShutdownFn>(
            GetProcAddress(static_cast<HMODULE>(plugin->handle), "graft_plugin_shutdown"));
        if (shutdown_fn) shutdown_fn();
        FreeLibrary(static_cast<HMODULE>(plugin->handle));
    }

    Registry::instance().unregister_plugin(name);
    impl_->plugins.erase(it);
    return true;
}

bool PluginLoader::reload_plugin(const std::string& name) {
    auto plugin = get_plugin(name);
    if (!plugin) return false;
    std::string path = plugin->path;
    bool sandbox = plugin->sandboxed;
    unload_plugin(name);
    return load_plugin(name, path, sandbox) != nullptr;
}

std::shared_ptr<PluginInfo> PluginLoader::get_plugin(const std::string& name) {
    auto it = impl_->plugins.find(name);
    return (it != impl_->plugins.end()) ? it->second : nullptr;
}

std::vector<std::shared_ptr<PluginInfo>> PluginLoader::get_all_plugins() const {
    std::vector<std::shared_ptr<PluginInfo>> result;
    for (const auto& [name, plugin] : impl_->plugins) result.push_back(plugin);
    return result;
}

void PluginLoader::cleanup() {
    std::vector<std::string> names;
    for (const auto& [name, plugin] : impl_->plugins) names.push_back(name);
    for (const auto& name : names) unload_plugin(name);
}

} // namespace plugins
} // namespace graft
