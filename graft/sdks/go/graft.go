package graft

/*
#include <stdint.h>

typedef struct GraftValue {
    const char* json;
} GraftValue;

typedef struct GraftContext {
    int abi_version;
    void (*emit_event)(const char* name, const char* json);
    void (*log)(int level, const char* msg);
    const char* (*get_config)(const char* key);
    const char* (*get_app_path)(void);
} GraftContext;
*/
import "C"
import "unsafe"

type LogLevel int

const (
	LogDebug LogLevel = 0
	LogInfo  LogLevel = 1
	LogWarn  LogLevel = 2
	LogError LogLevel = 3
)

type Context struct {
	raw *C.GraftContext
}

func (ctx *Context) Emit(name, json string) {
	cName := C.CString(name)
	cJson := C.CString(json)
	defer C.free(unsafe.Pointer(cName))
	defer C.free(unsafe.Pointer(cJson))
	C.emit_event(ctx.raw.emit_event, cName, cJson)
}

func (ctx *Context) Log(level LogLevel, msg string) {
	cMsg := C.CString(msg)
	defer C.free(unsafe.Pointer(cMsg))
	C.log(ctx.raw.log, C.int(level), cMsg)
}

func (ctx *Context) GetConfig(key string) string {
	cKey := C.CString(key)
	defer C.free(unsafe.Pointer(cKey))
	res := C.get_config(ctx.raw.get_config, cKey)
	return C.GoString(res)
}

func (ctx *Context) GetAppPath() string {
	res := C.get_app_path(ctx.raw.get_app_path)
	return C.GoString(res)
}

// Result creates a GraftValue from a string.
// Note: The string should be persistent or copied by the host.
func Result(json string) C.GraftValue {
	return C.GraftValue{json: C.CString(json)}
}
