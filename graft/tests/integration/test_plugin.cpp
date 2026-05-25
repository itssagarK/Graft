#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>
#include <string>

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;

extern "C" {

GRAFT_PLUGIN_API void graft_plugin_init(GraftContext* ctx) {
    g_ctx = ctx;
    if (g_ctx) {
        g_ctx->log(GRAFT_LOG_INFO, "Integration Test Plugin Initialized");
    }
}

GRAFT_PLUGIN_API GraftValue graft_plugin_call(const char* method, const char* json_args) {
    std::string m = method;
    
    if (m == "echo") {
        try {
            auto j = json::parse(json_args);
            std::string msg = j.value("message", "");
            json res = {{"echo", msg}};
            
            // Allocate static buffer for simplicity in test
            static std::string result_cache;
            result_cache = res.dump();
            return { result_cache.c_str() };
        } catch (...) {
            return { "{\"error\":\"parse error\"}" };
        }
    }

    if (m == "ping") {
        return { "{\"pong\":true}" };
    }

    return { "{\"error\":\"unknown method\"}" };
}

GRAFT_PLUGIN_API void graft_plugin_shutdown(void) {
    if (g_ctx) {
        g_ctx->log(GRAFT_LOG_INFO, "Integration Test Plugin Shutdown");
    }
}

} // extern "C"
