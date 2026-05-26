#ifndef GRAFT_PLUGIN_CPP_H
#define GRAFT_PLUGIN_CPP_H

/**
 * @file graft_plugin_cpp.h
 * @brief Optional C++ convenience wrappers for Graft plugin development.
 */

#include "graft_plugin.h"
#include <string>
#include <functional>
#include <unordered_map>
#include <mutex>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

// Forward declare nlohmann::json if not already included
#ifndef NLOHMANN_JSON_HPP
#include <nlohmann/json.hpp>
#endif

namespace graft {

/**
 * @brief Unicode conversion utilities.
 */
class Unicode {
public:
    static std::wstring utf8_to_wide(const std::string& utf8) {
#ifdef _WIN32
        if (utf8.empty()) return L"";
        int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
            static_cast<int>(utf8.size()), nullptr, 0);
        if (size <= 0) return L"";
        std::wstring result(size, 0);
        MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
            static_cast<int>(utf8.size()), &result[0], size);
        return result;
#else
        return std::wstring(utf8.begin(), utf8.end());
#endif
    }

    static std::string wide_to_utf8(const std::wstring& wide) {
#ifdef _WIN32
        if (wide.empty()) return "";
        int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
            static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
        if (size <= 0) return "";
        std::string result(size, 0);
        WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
            static_cast<int>(wide.size()), &result[0], size, nullptr, nullptr);
        return result;
#else
        return std::string(wide.begin(), wide.end());
#endif
    }
};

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

    std::string get_app_path() {
        if (raw_ && raw_->get_app_path) {
            const char* val = raw_->get_app_path();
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
 */
class PluginResult {
public:
    static GraftValue from_json(const std::string& json_str) {
        thread_local std::string tl_buffer;
        tl_buffer = json_str;
        return { tl_buffer.c_str() };
    }

    static GraftValue from_value(const nlohmann::json& j) {
        return from_json(j.dump());
    }

    static GraftValue ok() {
        return from_json("{\"ok\":true}");
    }

    static GraftValue error(const std::string& message) {
        nlohmann::json j = {{"error", message}};
        return from_json(j.dump());
    }
};

/**
 * @brief Base class for C++ plugins.
 */
class Plugin {
public:
    virtual ~Plugin() = default;

    virtual void on_init(PluginContext& ctx) {}
    virtual ::GraftValue on_call(const std::string& method, const nlohmann::json& args) {
        return PluginResult::error("Not implemented");
    }
    virtual void on_shutdown() {}
};

} // namespace graft

/**
 * @brief Macro to export a C++ plugin class with the required C ABI symbols.
 */
#define GRAFT_PLUGIN(PluginClass) \
    static PluginClass* g_plugin_instance = nullptr; \
    static graft::PluginContext* g_plugin_ctx = nullptr; \
    \
    extern "C" { \
        GRAFT_PLUGIN_API void graft_plugin_init(GraftContext* ctx) { \
            g_plugin_ctx = new graft::PluginContext(ctx); \
            g_plugin_instance = new PluginClass(); \
            g_plugin_instance->on_init(*g_plugin_ctx); \
        } \
        \
        GRAFT_PLUGIN_API GraftValue graft_plugin_call(const char* method, const char* json_args) { \
            if (!g_plugin_instance) { \
                return graft::PluginResult::error("Plugin not initialized"); \
            } \
            try { \
                nlohmann::json args = nlohmann::json::parse(json_args ? json_args : "{}"); \
                return g_plugin_instance->on_call(method ? method : "", args); \
            } catch (const std::exception& e) { \
                return graft::PluginResult::error(e.what()); \
            } catch (...) { \
                return graft::PluginResult::error("Unknown plugin error"); \
            } \
        } \
        \
        GRAFT_PLUGIN_API void graft_plugin_shutdown() { \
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

