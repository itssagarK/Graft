#ifndef GRAFT_PLUGIN_CPP_H
#define GRAFT_PLUGIN_CPP_H

/**
 * @file graft_plugin_cpp.h
 * @brief Optional C++ convenience wrappers for Graft plugin development.
 *
 * Plugin authors who use C++ can include this header for a nicer API
 * on top of the raw C ABI defined in graft_plugin.h.
 *
 * Usage:
 *   #include "graft_plugin_cpp.h"
 *
 *   class MyPlugin : public graft::Plugin {
 *   public:
 *       void on_init(graft::PluginContext& ctx) override { ... }
 *       std::string on_call(const std::string& method, const nlohmann::json& args) override { ... }
 *       void on_shutdown() override { ... }
 *   };
 *
 *   GRAFT_PLUGIN(MyPlugin)
 */

#include "graft_plugin.h"
#include <string>
#include <functional>
#include <unordered_map>
#include <mutex>

// Forward declare nlohmann::json if not already included
#ifndef NLOHMANN_JSON_HPP
namespace nlohmann { class json; }
#endif

namespace graft {

/**
 * @brief RAII wrapper around GraftContext.
 */
class PluginContext {
public:
    explicit PluginContext(GraftContext* raw) : raw_(raw) {}

    void emit(const std::string& event, const std::string& json_payload) {
        if (raw_ && raw_->emit_event) {
            raw_->emit_event(event.c_str(), json_payload.c_str());
        }
    }

    void log_debug(const std::string& msg) { log(GRAFT_LOG_DEBUG, msg); }
    void log_info(const std::string& msg)  { log(GRAFT_LOG_INFO, msg); }
    void log_warn(const std::string& msg)  { log(GRAFT_LOG_WARN, msg); }
    void log_error(const std::string& msg) { log(GRAFT_LOG_ERROR, msg); }

    std::string get_config(const std::string& key) {
        if (raw_ && raw_->get_config) {
            const char* val = raw_->get_config(key.c_str());
            return val ? val : "";
        }
        return "";
    }

    int abi_version() const { return raw_ ? raw_->abi_version : 0; }

private:
    void log(int level, const std::string& msg) {
        if (raw_ && raw_->log) {
            raw_->log(level, msg.c_str());
        }
    }

    GraftContext* raw_;
};

/**
 * @brief Thread-safe result builder for plugin responses.
 * Each call gets its own string allocation, avoiding the
 * static-local-string race condition.
 */
class PluginResult {
public:
    /**
     * Create a GraftValue from a JSON string.
     * The string is stored in a thread-local buffer to ensure
     * the pointer remains valid until the next call on the same thread.
     */
    static GraftValue from_json(const std::string& json_str) {
        thread_local std::string tl_buffer;
        tl_buffer = json_str;
        return { tl_buffer.c_str() };
    }

    static GraftValue ok() {
        return from_json("{\"ok\":true}");
    }

    static GraftValue error(const std::string& message) {
        // Manual JSON escape for the error message
        std::string escaped;
        for (char c : message) {
            switch (c) {
                case '"':  escaped += "\\\""; break;
                case '\\': escaped += "\\\\"; break;
                case '\n': escaped += "\\n"; break;
                case '\r': escaped += "\\r"; break;
                case '\t': escaped += "\\t"; break;
                default: escaped += c;
            }
        }
        return from_json("{\"error\":\"" + escaped + "\"}");
    }
};

/**
 * @brief Base class for C++ plugins.
 */
class Plugin {
public:
    virtual ~Plugin() = default;

    virtual void on_init(PluginContext& ctx) {}
    virtual std::string on_call(const std::string& method, const std::string& json_args) {
        return "{\"error\":\"Not implemented\"}";
    }
    virtual void on_shutdown() {}
};

} // namespace graft

/**
 * @brief Macro to export a C++ plugin class with the required C ABI symbols.
 *
 * Usage: GRAFT_PLUGIN(MyPluginClass)
 *
 * This generates the three required extern "C" functions:
 *   graft_plugin_init, graft_plugin_call, graft_plugin_shutdown
 */
#define GRAFT_PLUGIN(PluginClass) \
    static PluginClass* g_plugin_instance = nullptr; \
    static graft::PluginContext* g_plugin_ctx = nullptr; \
    \
    extern "C" { \
        void graft_plugin_init(GraftContext* ctx) { \
            g_plugin_ctx = new graft::PluginContext(ctx); \
            g_plugin_instance = new PluginClass(); \
            g_plugin_instance->on_init(*g_plugin_ctx); \
        } \
        \
        GraftValue graft_plugin_call(const char* method, const char* json_args) { \
            if (!g_plugin_instance) { \
                return graft::PluginResult::error("Plugin not initialized"); \
            } \
            try { \
                std::string result = g_plugin_instance->on_call( \
                    method ? method : "", json_args ? json_args : "{}"); \
                return graft::PluginResult::from_json(result); \
            } catch (const std::exception& e) { \
                return graft::PluginResult::error(e.what()); \
            } catch (...) { \
                return graft::PluginResult::error("Unknown plugin error"); \
            } \
        } \
        \
        void graft_plugin_shutdown() { \
            if (g_plugin_instance) { \
                g_plugin_instance->on_shutdown(); \
                delete g_plugin_instance; \
                g_plugin_instance = nullptr; \
            } \
            delete g_plugin_ctx; \
            g_plugin_ctx = nullptr; \
        } \
    }

#endif // GRAFT_PLUGIN_CPP_H
