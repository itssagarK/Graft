const std = @import("std");

pub const LogLevel = enum(c_int) {
    debug = 0,
    info = 1,
    warn = 2,
    error = 3,
};

pub const GraftValue = extern struct {
    json: [*c]const u8,
};

pub const GraftContext = extern struct {
    abi_version: c_int,
    emit_event: ?*const fn ([*c]const u8, [*c]const u8) callconv(.C) void,
    log: ?*const fn (c_int, [*c]const u8) callconv(.C) void,
    get_config: ?*const fn ([*c]const u8) callconv(.C) [*c]const u8,
    get_app_path: ?*const fn () callconv(.C) [*c]const u8,
};

pub const Context = struct {
    raw: *GraftContext,

    pub fn emit(self: Context, name: []const u8, json: []const u8) void {
        if (self.raw.emit_event) |func| {
            func(name.ptr, json.ptr);
        }
    }

    pub fn log(self: Context, level: LogLevel, msg: []const u8) void {
        if (self.raw.log) |func| {
            func(@intFromEnum(level), msg.ptr);
        }
    }

    pub fn getConfig(self: Context, key: []const u8) []const u8 {
        if (self.raw.get_config) |func| {
            const val = func(key.ptr);
            return std.mem.span(val);
        }
        return "";
    }

    pub fn getAppPath(self: Context) []const u8 {
        if (self.raw.get_app_path) |func| {
            const val = func();
            return std.mem.span(val);
        }
        return "";
    }
};
