#include "loader.h"
#include "registry.h"
#include "../ipc/pipe_client.h"
#include <graft/graft_plugin.h>
#include "../core/logger.h"
#include "../core/helpers.h"
#include <nlohmann/json.hpp>
#include <map>
#include <atomic>
#include <thread>
#include <mutex>
#include <filesystem>

#ifdef _WIN32
  #include <windows.h>
#else
  #include <dlfcn.h>
  #include <unistd.h>
  #include <sys/socket.h>
  #include <sys/un.h>
  #include <signal.h>
#endif

using json = nlohmann::json;

namespace graft {
namespace plugins {

PluginInfo::PluginInfo() = default;
PluginInfo::~PluginInfo() = default;

struct PluginLoader::Impl {
    mutable std::mutex mutex;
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

static const char* plugin_get_app_path() {
    return PluginLoader::instance().get_app_path().c_str();
}

PluginLoader::PluginLoader() : impl_(std::make_unique<Impl>()) {
    impl_->ctx.abi_version = GRAFT_ABI_VERSION;
    impl_->ctx.emit_event = plugin_emit_event;
    impl_->ctx.log = plugin_log;
    impl_->ctx.get_config = plugin_get_config;
    impl_->ctx.get_app_path = plugin_get_app_path;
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

    PluginInitFn init_fn;
#ifdef _WIN32
    init_fn = reinterpret_cast<PluginInitFn>(GetProcAddress(static_cast<HMODULE>(plugin->handle), "graft_plugin_init"));
#else
    init_fn = reinterpret_cast<PluginInitFn>(dlsym(plugin->handle, "graft_plugin_init"));
#endif

    if (!init_fn) {
        GLOG_ERROR("Failed to find graft_plugin_init in " + plugin->name);
        return false;
    }

    init_fn(&impl_->ctx);

    PluginCallFn call_fn;
#ifdef _WIN32
    call_fn = reinterpret_cast<PluginCallFn>(GetProcAddress(static_cast<HMODULE>(plugin->handle), "graft_plugin_call"));
#else
    call_fn = reinterpret_cast<PluginCallFn>(dlsym(plugin->handle, "graft_plugin_call"));
#endif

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
    std::string address;
#ifdef _WIN32
    address = "\\\\.\\pipe\\graft-plugin-" + plugin->name + "-" + std::to_string(GetCurrentProcessId());
    HANDLE hPipe = CreateNamedPipeA(address.c_str(), PIPE_ACCESS_DUPLEX, PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT, 1, 65536, 65536, 0, nullptr);
    if (hPipe == INVALID_HANDLE_VALUE) return false;
#else
    address = "/tmp/graft-plugin-" + plugin->name + "-" + std::to_string(getpid()) + ".sock";
    int server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) return false;
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, address.c_str(), sizeof(addr.sun_path) - 1);
    unlink(address.c_str());
    if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) == -1) { close(server_fd); return false; }
    listen(server_fd, 1);
#endif

    // Spawn host
#ifdef _WIN32
    std::string cmd = "\"" + host_path_ + "\" \"" + plugin->path + "\" \"" + address + "\" \"" + app_path_ + "\"";
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessA(nullptr, const_cast<char*>(cmd.c_str()), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(hPipe); return false;
    }
    plugin->process_handle = pi.hProcess;
    CloseHandle(pi.hThread);
    if (!ConnectNamedPipe(hPipe, nullptr) && GetLastError() != ERROR_PIPE_CONNECTED) {
        TerminateProcess(pi.hProcess, 1); CloseHandle(hPipe); return false;
    }
#else
    pid_t pid = fork();
    if (pid == 0) {
        execl(host_path_.c_str(), host_path_.c_str(), plugin->path.c_str(), address.c_str(), app_path_.c_str(), nullptr);
        exit(1);
    } else if (pid < 0) {
        close(server_fd); return false;
    }
    plugin->process_handle = (void*)(uintptr_t)pid;
    int client_fd = accept(server_fd, nullptr, nullptr);
    close(server_fd);
    if (client_fd == -1) { kill(pid, SIGKILL); return false; }
#endif

    auto pipe_mutex = std::make_shared<std::mutex>();
    auto handler = [
        pipe_mutex,
#ifdef _WIN32
        hPipe
#else
        client_fd
#endif
    ](const std::string& method, const std::string& args) -> std::string {
        std::lock_guard<std::mutex> lock(*pipe_mutex);
        static std::atomic<int> req_id{0};
        int id = ++req_id;
        json req = {{"id", id}, {"method", method}, {"args", args}};
        std::string s = req.dump();
#ifdef _WIN32
        DWORD written = 0;
        if (!WriteFile(hPipe, s.c_str(), static_cast<DWORD>(s.size()), &written, nullptr)) {
            return "{\"ok\":false,\"error\":\"pipe write failed\"}";
        }
        char buf[65536];
        DWORD read_bytes = 0;
        while (ReadFile(hPipe, buf, sizeof(buf) - 1, &read_bytes, nullptr) && read_bytes > 0) {
            buf[read_bytes] = '\0';
            try {
                auto j = json::parse(std::string(buf, read_bytes));
                const std::string type = j.value("type", "");
                if (type == "log") {
                    plugin_log(j.value("level", GRAFT_LOG_INFO), j.value("message", "").c_str());
                    continue;
                }
                if (type == "event") {
                    plugin_emit_event(j.value("name", "").c_str(), j.value("data", "").c_str());
                    continue;
                }
                if (type == "response" && j.value("id", -1) == id) {
                    return j.value("result", "{\"ok\":false,\"error\":\"empty plugin response\"}");
                }
            } catch (const std::exception& e) {
                return std::string("{\"ok\":false,\"error\":\"malformed host message: ") + e.what() + "\"}";
            }
        }
#else
        if (write(client_fd, s.c_str(), s.size()) < 0) {
            return "{\"ok\":false,\"error\":\"socket write failed\"}";
        }
        char buf[65536];
        ssize_t read_bytes = 0;
        while ((read_bytes = read(client_fd, buf, sizeof(buf) - 1)) > 0) {
            buf[read_bytes] = '\0';
            try {
                auto j = json::parse(std::string(buf, read_bytes));
                const std::string type = j.value("type", "");
                if (type == "log") {
                    plugin_log(j.value("level", GRAFT_LOG_INFO), j.value("message", "").c_str());
                    continue;
                }
                if (type == "event") {
                    plugin_emit_event(j.value("name", "").c_str(), j.value("data", "").c_str());
                    continue;
                }
                if (type == "response" && j.value("id", -1) == id) {
                    return j.value("result", "{\"ok\":false,\"error\":\"empty plugin response\"}");
                }
            } catch (const std::exception& e) {
                return std::string("{\"ok\":false,\"error\":\"malformed host message: ") + e.what() + "\"}";
            }
        }
#endif
        return "{\"ok\":false,\"error\":\"communication failed\"}";
    };

    Registry::instance().register_plugin_handler(plugin->name, handler);
    GLOG_INFO("Sandboxed plugin started: " + plugin->name);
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
            std::lock_guard<std::mutex> lock(impl_->mutex);
            impl_->plugins[name] = plugin;
            return plugin;
        }
        return nullptr;
    }

#ifdef _WIN32
    HMODULE handle = LoadLibraryA(path.c_str());
#else
    void* handle = dlopen(path.c_str(), RTLD_NOW);
#endif

    if (!handle) {
        GLOG_ERROR("Failed to load plugin " + name);
        return nullptr;
    }

    plugin->handle = handle;
    if (!load_symbols(plugin.get())) {
#ifdef _WIN32
        FreeLibrary(handle);
#else
        dlclose(handle);
#endif
        return nullptr;
    }

    plugin->loaded = true;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        impl_->plugins[name] = plugin;
    }
    return plugin;
}

bool PluginLoader::unload_plugin(const std::string& name) {
    std::shared_ptr<PluginInfo> plugin;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        auto it = impl_->plugins.find(name);
        if (it == impl_->plugins.end()) return false;
        plugin = it->second;
        impl_->plugins.erase(it);
    }

    Registry::instance().unregister_plugin(name);
    Registry::instance().wait_for_plugin_idle(name);

    if (plugin->sandboxed) {
#ifdef _WIN32
        if (plugin->process_handle != INVALID_HANDLE_VALUE) {
            TerminateProcess(plugin->process_handle, 0);
            CloseHandle(plugin->process_handle);
        }
#else
        if (plugin->process_handle) {
            kill((pid_t)(uintptr_t)plugin->process_handle, SIGKILL);
        }
#endif
    } else if (plugin->handle) {
        PluginShutdownFn shutdown_fn;
#ifdef _WIN32
        shutdown_fn = reinterpret_cast<PluginShutdownFn>(GetProcAddress(static_cast<HMODULE>(plugin->handle), "graft_plugin_shutdown"));
        if (shutdown_fn) shutdown_fn();
        FreeLibrary(static_cast<HMODULE>(plugin->handle));
#else
        shutdown_fn = reinterpret_cast<PluginShutdownFn>(dlsym(plugin->handle, "graft_plugin_shutdown"));
        if (shutdown_fn) shutdown_fn();
        dlclose(plugin->handle);
#endif
    }

    return true;
}

bool PluginLoader::reload_plugin(const std::string& name) {
    auto plugin = get_plugin(name);
    if (!plugin) return false;
    
    std::string path = plugin->path;
    bool sandbox = plugin->sandboxed;

    // Signal start of reload to pause new IPC calls and ensure RAII cleanup on any exit path.
    Registry::instance().set_plugin_reloading(name);
    struct ReloadGuard {
        std::string plugin_name;
        ~ReloadGuard() {
            Registry::instance().clear_plugin_reloading(plugin_name);
        }
    } guard{name};

    // Wait for any already-running calls into the old DLL to complete before unloading.
    if (!Registry::instance().wait_for_plugin_idle(name)) {
        GLOG_ERROR("Aborting reload for plugin " + name + ": active calls did not drain in time.");
        return false;
    }

    unload_plugin(name);
    return load_plugin(name, path, sandbox) != nullptr;
}

std::shared_ptr<PluginInfo> PluginLoader::get_plugin(const std::string& name) {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    auto it = impl_->plugins.find(name);
    return (it != impl_->plugins.end()) ? it->second : nullptr;
}

std::string PluginLoader::find_plugin_by_path(const std::string& filename_or_path) const {
    std::string target_name = helpers::to_lower(
        std::filesystem::path(filename_or_path).filename().string()
    );
    std::string target_norm = helpers::to_lower(helpers::normalize_path(filename_or_path));

    std::lock_guard<std::mutex> lock(impl_->mutex);
    for (const auto& [name, plugin] : impl_->plugins) {
        if (!plugin) continue;
        std::string plugin_norm = helpers::to_lower(helpers::normalize_path(plugin->path));
        std::string plugin_file = helpers::to_lower(
            std::filesystem::path(plugin->path).filename().string()
        );
        if (plugin_norm == target_norm || (!target_name.empty() && plugin_file == target_name)) {
            return name;
        }
    }
    return "";
}

std::vector<std::shared_ptr<PluginInfo>> PluginLoader::get_all_plugins() const {
    std::lock_guard<std::mutex> lock(impl_->mutex);
    std::vector<std::shared_ptr<PluginInfo>> result;
    for (const auto& [name, plugin] : impl_->plugins) result.push_back(plugin);
    return result;
}

void PluginLoader::cleanup() {
    std::vector<std::string> names;
    {
        std::lock_guard<std::mutex> lock(impl_->mutex);
        for (const auto& [name, plugin] : impl_->plugins) names.push_back(name);
    }
    for (const auto& name : names) unload_plugin(name);
}

} // namespace plugins
} // namespace graft
