#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <string>
#include <filesystem>
#include <mutex>

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;
static std::mutex g_storage_mutex;

// Thread-safe result helper
static GraftValue make_result(const json& j) {
    thread_local std::string tl_buffer;
    tl_buffer = j.dump();
    return { tl_buffer.c_str() };
}

static std::filesystem::path get_storage_path() {
    if (!g_ctx || !g_ctx->get_app_path) return "storage.json";
    return std::filesystem::path(g_ctx->get_app_path()) / "graft_storage.json";
}

static json load_storage() {
    std::filesystem::path p = get_storage_path();
    if (!std::filesystem::exists(p)) return json::object();
    
    try {
        std::ifstream file(p);
        json j;
        file >> j;
        return j;
    } catch (...) {
        return json::object();
    }
}

static void save_storage(const json& j) {
    std::filesystem::path p = get_storage_path();
    try {
        std::ofstream file(p);
        file << j.dump(4);
    } catch (...) {
        // Log error via context if needed
    }
}

extern "C" {

void graft_plugin_init(GraftContext* ctx) {
    g_ctx = ctx;
    if (g_ctx) {
        g_ctx->log(GRAFT_LOG_INFO, "graft-storage plugin initialized");
    }
}

void graft_plugin_shutdown() {}

GraftValue graft_plugin_call(const char* method, const char* json_args) {
    std::string m(method);
    json args;
    try { args = json::parse(json_args); }
    catch (...) { return make_result({{"error", "Invalid JSON"}}); }

    std::lock_guard<std::mutex> lock(g_storage_mutex);

    if (m == "storage.set" || m == "set") {
        std::string key = args.value("key", "");
        if (key.empty()) return make_result({{"error", "Key is required"}});
        
        json value = args["value"];
        json store = load_storage();
        store[key] = value;
        save_storage(store);
        return make_result({{"ok", true}});
    }
    else if (m == "storage.get" || m == "get") {
        std::string key = args.value("key", "");
        if (key.empty()) return make_result({{"error", "Key is required"}});
        
        json store = load_storage();
        if (store.contains(key)) {
            return make_result({{"value", store[key]}});
        }
        return make_result({{"value", nullptr}});
    }
    else if (m == "storage.delete" || m == "delete") {
        std::string key = args.value("key", "");
        if (key.empty()) return make_result({{"error", "Key is required"}});
        
        json store = load_storage();
        if (store.contains(key)) {
            store.erase(key);
            save_storage(store);
            return make_result({{"ok", true}});
        }
        return make_result({{"ok", false}, {"message", "Key not found"}});
    }
    else if (m == "storage.clear" || m == "clear") {
        save_storage(json::object());
        return make_result({{"ok", true}});
    }
    else if (m == "storage.getAll" || m == "getAll") {
        return make_result(load_storage());
    }

    return make_result({{"error", "Unknown method: " + m}});
}

} // extern "C"
