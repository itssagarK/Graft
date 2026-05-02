#ifndef VELA_PLUGIN_H
#define VELA_PLUGIN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VELA_ABI_VERSION 1

/**
 * @brief Represents a value passed between the host and plugin.
 * Currently all data is exchanged as JSON strings.
 */
typedef struct VelaValue {
    const char* json;
} VelaValue;

/**
 * @brief Context provided to the plugin by the host.
 */
typedef struct VelaContext {
    int abi_version;
    void (*emit_event)(const char* name, const char* json);
    void (*log)(int level, const char* msg);
    const char* (*get_config)(const char* key);
} VelaContext;

#define VELA_LOG_DEBUG 0
#define VELA_LOG_INFO  1
#define VELA_LOG_WARN  2
#define VELA_LOG_ERROR 3

/**
 * @brief Every plugin must export these symbols.
 */
void      vela_plugin_init(VelaContext* ctx);
VelaValue vela_plugin_call(const char* method, const char* json_args);
void      vela_plugin_shutdown(void);

#ifdef __cplusplus
}
#endif

#endif