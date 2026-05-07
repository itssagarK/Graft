#include <iostream>
#include <string>
#include <windows.h>
#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>
#include <Shlwapi.h>

#pragma comment(lib, "shlwapi.lib")

using json = nlohmann::json;

// Plugin function typedefs
typedef void (*PluginInitFn)(GraftContext*);
typedef GraftValue (*PluginCallFn)(const char*, const char*);
typedef void (*PluginShutdownFn)(void);

static HANDLE g_pipe = INVALID_HANDLE_VALUE;

static void host_emit_event(const char* name, const char* json_data) {
    json msg = {
        {"type", "event"},
        {"name", name},
        {"data", json_data}
    };
    std::string s = msg.dump();
    DWORD written;
    WriteFile(g_pipe, s.c_str(), static_cast<DWORD>(s.size()), &written, nullptr);
}

static void host_log(int level, const char* msg) {
    json jmsg = {
        {"type", "log"},
        {"level", level},
        {"message", msg}
    };
    std::string s = jmsg.dump();
    DWORD written;
    WriteFile(g_pipe, s.c_str(), static_cast<DWORD>(s.size()), &written, nullptr);
}

static const char* host_get_config(const char* key) {
    // This would require a synchronous request back to the host, 
    // which is complicated. For now, return empty.
    return "";
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        return 1;
    }

    std::string plugin_path = argv[1];
    std::string pipe_name = argv[2];

    // Connect to the pipe provided by the parent
    g_pipe = CreateFileA(
        pipe_name.c_str(),
        GENERIC_READ | GENERIC_WRITE,
        0, nullptr, OPEN_EXISTING, 0, nullptr
    );

    if (g_pipe == INVALID_HANDLE_VALUE) {
        return 2;
    }

    // Load the plugin DLL
    HMODULE hPlugin = LoadLibraryA(plugin_path.c_str());
    if (!hPlugin) {
        host_log(GRAFT_LOG_ERROR, ("Failed to load plugin DLL: " + plugin_path).c_str());
        return 3;
    }

    PluginInitFn init_fn = (PluginInitFn)GetProcAddress(hPlugin, "graft_plugin_init");
    PluginCallFn call_fn = (PluginCallFn)GetProcAddress(hPlugin, "graft_plugin_call");
    PluginShutdownFn shutdown_fn = (PluginShutdownFn)GetProcAddress(hPlugin, "graft_plugin_shutdown");

    if (!init_fn) {
        return 4;
    }

    GraftContext ctx = {
        GRAFT_ABI_VERSION,
        host_emit_event,
        host_log,
        host_get_config
    };

    init_fn(&ctx);

    char buffer[65536];
    DWORD read;
    while (ReadFile(g_pipe, buffer, sizeof(buffer) - 1, &read, nullptr) && read > 0) {
        buffer[read] = '\0';
        try {
            auto j = json::parse(std::string(buffer, read));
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
            std::string s = response.dump();
            DWORD written;
            WriteFile(g_pipe, s.c_str(), static_cast<DWORD>(s.size()), &written, nullptr);
        } catch (...) {
            // Ignore parse errors
        }
    }

    if (shutdown_fn) {
        shutdown_fn();
    }

    FreeLibrary(hPlugin);
    CloseHandle(g_pipe);
    return 0;
}
