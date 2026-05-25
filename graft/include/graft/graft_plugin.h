#ifndef GRAFT_PLUGIN_H
#define GRAFT_PLUGIN_H

#include <stdint.h>

/**
 * @file graft_plugin.h
 * @brief The Graft Plugin SDK Header.
 * 
 * This file defines the C-ABI (Application Binary Interface) that all Graft 
 * plugins must implement to communicate with the Graft host process.
 */

#ifdef __cplusplus
extern "C" {
#endif

#ifdef _WIN32
  #ifdef GRAFT_PLUGIN_BUILDING
    #define GRAFT_PLUGIN_API __declspec(dllexport)
  #else
    #define GRAFT_PLUGIN_API __declspec(dllimport)
  #endif
#else
  #define GRAFT_PLUGIN_API __attribute__((visibility("default")))
#endif

/**
 * @brief Current version of the Graft Plugin ABI.
 * Used for compatibility checks during plugin loading.
 */
#define GRAFT_ABI_VERSION 1
#define GRAFT_ABI_VERSION 2

/**
 * @brief Represents a value passed between the host and plugin.
 * 
 * Data is currently exchanged as null-terminated UTF-8 JSON strings.
 * The memory for the string is typically owned by the plugin and should
 * be persistent until the next call.
 */
typedef struct GraftValue {
    const char* json; /**< Pointer to a JSON-formatted string */
} GraftValue;

/**
 * @brief Context provided to the plugin by the host during initialization.
 * 
 * This structure contains function pointers that allow the plugin to 
 * communicate back to the host (e.g., logging or emitting events).
 */
typedef struct GraftContext {
    int abi_version; /**< The ABI version supported by the host */
    
    /**
     * @brief Emit a global event to all open webview windows.
     * @param name The name of the event (e.g., "myplugin.update")
     * @param json JSON payload for the event
     */
    void (*emit_event)(const char* name, const char* json);
    
    /**
     * @brief Log a message to the host's log file/console.
     * @param level The log level (GRAFT_LOG_DEBUG to GRAFT_LOG_ERROR)
     * @param msg The message to log
     */
    void (*log)(int level, const char* msg);
    
    /**
     * @brief Get a value from the application configuration.
     * @param key The configuration key (e.g., "plugins.myplugin.setting")
     * @return The configuration value as a JSON string, or NULL if not found
     */
    const char* (*get_config)(const char* key);
    const char* (*get_app_path)(void);
} GraftContext;

/** @name Log Levels */
/** @{ */
#define GRAFT_LOG_DEBUG 0 /**< Detailed debugging information */
#define GRAFT_LOG_INFO  1 /**< General operational information */
#define GRAFT_LOG_WARN  2 /**< Potential issues that do not stop operation */
#define GRAFT_LOG_ERROR 3 /**< Critical errors that may require attention */
/** @} */

/**
 * @brief Initialize the plugin.
 * 
 * This is called immediately after the plugin is loaded into memory.
 * The plugin should store the provided GraftContext pointer if it needs
 * to call host functions later.
 * 
 * @param ctx Pointer to the host-provided context.
 */
GRAFT_PLUGIN_API void      graft_plugin_init(GraftContext* ctx);

/**
 * @brief Execute a plugin method.
 * 
 * This is the primary entry point for IPC calls from the webview.
 * 
 * @param method The name of the method to call.
 * @param json_args The arguments for the call, formatted as a JSON string.
 * @return A GraftValue containing the JSON result of the call.
 */
GRAFT_PLUGIN_API GraftValue graft_plugin_call(const char* method, const char* json_args);

/**
 * @brief Shutdown and cleanup the plugin.
 * 
 * This is called before the plugin is unloaded or the application exits.
 * Perform any necessary resource cleanup here.
 */
GRAFT_PLUGIN_API void      graft_plugin_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif
