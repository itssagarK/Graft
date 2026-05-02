#include "../../sdk/vela_plugin.h"
#include <nlohmann/json.hpp>
#include <windows.h>
#include <string>

using json = nlohmann::json;

static VelaContext* g_ctx = nullptr;

VelaValue make_result(const json& j) {
    static std::string last_result;
    last_result = j.dump();
    return { last_result.c_str() };
}

extern "C" {

void vela_plugin_init(VelaContext* ctx) {
    g_ctx = ctx;
}

void vela_plugin_shutdown() {}

VelaValue vela_plugin_call(const char* method, const char* json_args) {
    std::string m(method);
    json args;
    try { args = json::parse(json_args); } catch (...) { return make_result({{"error", "Invalid JSON"}}); }

    if (m == "os.getPlatform" || m == "getPlatform") {
        return make_result("windows");
    }
    else if (m == "os.getArch" || m == "getArch") {
#ifdef _M_X64
        return make_result("x64");
#else
        return make_result("x86");
#endif
    }
    else if (m == "os.getEnv" || m == "getEnv") {
        std::string key = args.value("key", "");
        char buffer[32767];
        DWORD res = GetEnvironmentVariableA(key.c_str(), buffer, 32767);
        if (res == 0) return make_result(nullptr);
        return make_result(std::string(buffer));
    }

    return make_result({{"error", "Unknown method"}});
}

}
