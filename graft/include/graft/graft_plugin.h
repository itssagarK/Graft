#ifndef GRAFT_PLUGIN_H
#define GRAFT_PLUGIN_H

#include <stdint.h>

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
  #define GRAFT_PLUGIN_API
#endif

#define GRAFT_ABI_VERSION 2

/**
 * @brief Represents a value passed between the host and plugin.
 * Currently all data is exchanged as JSON strings.
 */
typedef struct GraftValue {
    const char* json;
} GraftValue;

/**
 * @brief Context provided to the plugin by the host.
 */
typedef struct GraftContext {
    int abi_version;
    void (*emit_event)(const char* name, const char* json);
    void (*log)(int level, const char* msg);
    const char* (*get_config)(const char* key);
    const char* (*get_app_path)(void);
} GraftContext;

#define GRAFT_LOG_DEBUG 0
#define GRAFT_LOG_INFO  1
#define GRAFT_LOG_WARN  2
#define GRAFT_LOG_ERROR 3

/**
 * @brief Every plugin must export these symbols.
 */
GRAFT_PLUGIN_API void      graft_plugin_init(GraftContext* ctx);
GRAFT_PLUGIN_API GraftValue graft_plugin_call(const char* method, const char* json_args);
GRAFT_PLUGIN_API void      graft_plugin_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif
