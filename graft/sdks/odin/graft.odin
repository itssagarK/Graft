package graft

import "core:c"

Log_Level :: enum c.int {
	Debug = 0,
	Info  = 1,
	Warn  = 2,
	Error = 3,
}

Graft_Value :: struct {
	json: cstring,
}

Graft_Context :: struct {
	abi_version:  c.int,
	emit_event:   proc "c" (name, json: cstring),
	log:          proc "c" (level: c.int, msg: cstring),
	get_config:   proc "c" (key: cstring) -> cstring,
	get_app_path: proc "c" () -> cstring,
}

Context :: struct {
	raw: ^Graft_Context,
}

context_emit :: proc(ctx: Context, name, json: string) {
	ctx.raw.emit_event(cstring(raw_data(name)), cstring(raw_data(json)))
}

context_log :: proc(ctx: Context, level: Log_Level, msg: string) {
	ctx.raw.log(c.int(level), cstring(raw_data(msg)))
}

context_get_config :: proc(ctx: Context, key: string) -> string {
	res := ctx.raw.get_config(cstring(raw_data(key)))
	return string(res)
}

context_get_app_path :: proc(ctx: Context) -> string {
	res := ctx.raw.get_app_path()
	return string(res)
}
