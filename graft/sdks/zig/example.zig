const std = @import("std");
const graft = @import("graft.zig");

var g_ctx: ?graft.Context = null;

export fn graft_plugin_init(ctx: *graft.GraftContext) void {
    g_ctx = graft.Context{ .raw = ctx };
    g_ctx.?.log(.info, "Zig plugin initialized!");
}

export fn graft_plugin_call(method: [*c]const u8, json_args: [*c]const u8) graft.GraftValue {
    _ = json_args;
    const m = std.mem.span(method);
    
    if (std.mem.eql(u8, m, "hello")) {
        return .{ .json = "{\"message\":\"Hello from Zig!\"}" };
    }
    
    return .{ .json = "{\"error\":\"Unknown method\"}" };
}

export fn graft_plugin_shutdown() void {
    if (g_ctx) |ctx| {
        ctx.log(.info, "Zig plugin shutting down");
    }
}
