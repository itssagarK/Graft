#include <iostream>
#include <string>
#include <vector>
#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>

#ifdef _WIN32
  #include <windows.h>
  #include <Shlwapi.h>
  #pragma comment(lib, "shlwapi.lib")
  typedef HMODULE LibHandle;
#else
  #include <dlfcn.h>
  #include <unistd.h>
  #include <sys/socket.h>
  #include <sys/un.h>
  typedef void* LibHandle;
#endif

using json = nlohmann::json;

// Plugin function typedefs
typedef void (*PluginInitFn)(GraftContext*);
typedef GraftValue (*PluginCallFn)(const char*, const char*);
typedef void (*PluginShutdownFn)(void);

#ifdef _WIN32
static HANDLE g_pipe = INVALID_HANDLE_VALUE;
#else
static int g_socket = -1;
#endif

static void write_to_host(const std::string& data) {
#ifdef _WIN32
    DWORD written;
    WriteFile(g_pipe, data.c_str(), static_cast<DWORD>(data.size()), &written, nullptr);
#else
    write(g_socket, data.c_str(), data.size());
#endif
}

static void host_emit_event(const char* name, const char* json_data) {
    json msg = {
        {"type", "event"},
        {"name", name},
        {"data", json_data}
    };
    write_to_host(msg.dump());
}

static void host_log(int level, const char* msg) {
    json jmsg = {
        {"type", "log"},
        {"level", level},
        {"message", msg}
    };
    write_to_host(jmsg.dump());
}

static const char* host_get_config(const char* key) {
    return "";
}

static std::string g_app_path = "";

static const char* host_get_app_path() {
    return g_app_path.c_str();
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: graft-plugin-host <plugin_path> <ipc_address> [app_path]" << std::endl;
        return 1;
    }

    std::string plugin_path = argv[1];
    std::string ipc_address = argv[2];
    if (argc >= 4) {
        g_app_path = argv[3];
    }

#ifdef _WIN32
    g_pipe = CreateFileA(
        ipc_address.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0, nullptr, OPEN_EXISTING, 0, nullptr
    );
    if (g_pipe == INVALID_HANDLE_VALUE) return 2;
#else
    g_socket = socket(AF_UNIX, SOCK_STREAM, 0);
    if (g_socket == -1) return 2;

    struct sockaddr_un addr;
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, ipc_address.c_str(), sizeof(addr.sun_path) - 1);

    if (connect(g_socket, (struct sockaddr*)&addr, sizeof(addr)) == -1) {
        close(g_socket);
        return 2;
    }
#endif

    // Load the plugin
    LibHandle hPlugin;
#ifdef _WIN32
    hPlugin = LoadLibraryA(plugin_path.c_str());
#else
    hPlugin = dlopen(plugin_path.c_str(), RTLD_NOW);
#endif

    if (!hPlugin) {
        host_log(GRAFT_LOG_ERROR, "Failed to load plugin library");
        return 3;
    }

    PluginInitFn init_fn;
    PluginCallFn call_fn;
    PluginShutdownFn shutdown_fn;

#ifdef _WIN32
    init_fn = (PluginInitFn)GetProcAddress(hPlugin, "graft_plugin_init");
    call_fn = (PluginCallFn)GetProcAddress(hPlugin, "graft_plugin_call");
    shutdown_fn = (PluginShutdownFn)GetProcAddress(hPlugin, "graft_plugin_shutdown");
#else
    init_fn = (PluginInitFn)dlsym(hPlugin, "graft_plugin_init");
    call_fn = (PluginCallFn)dlsym(hPlugin, "graft_plugin_call");
    shutdown_fn = (PluginShutdownFn)dlsym(hPlugin, "graft_plugin_shutdown");
#endif

    if (!init_fn) return 4;

    GraftContext ctx = {
        GRAFT_ABI_VERSION,
        host_emit_event,
        host_log,
        host_get_config,
        host_get_app_path
    };

    init_fn(&ctx);

    char buffer[65536];
#ifdef _WIN32
    DWORD read_bytes;
    while (ReadFile(g_pipe, buffer, sizeof(buffer) - 1, &read_bytes, nullptr) && read_bytes > 0) {
#else
    ssize_t read_bytes;
    while ((read_bytes = read(g_socket, buffer, sizeof(buffer) - 1)) > 0) {
#endif
        buffer[read_bytes] = '\0';
        try {
            auto j = json::parse(std::string(buffer, read_bytes));
            std::string method = j["method"];
            std::string args = j["args"];
            int req_id = j["id"];

            GraftValue res = { "{ \"error\": \"Method not found\" }" };
            if (call_fn) {
                res = call_fn(method.c_str(), args.c_str());
            }

            json response = {
                {"type", "response"},
                {"id", req_id},
                {"result", res.json}
            };
            write_to_host(response.dump());
        } catch (...) {}
    }

    if (shutdown_fn) shutdown_fn();

#ifdef _WIN32
    FreeLibrary(hPlugin);
    CloseHandle(g_pipe);
#else
    dlclose(hPlugin);
    close(g_socket);
#endif

    return 0;
}
