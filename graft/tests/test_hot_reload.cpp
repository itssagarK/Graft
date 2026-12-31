#include <iostream>
#include <thread>
#include <atomic>
#include <chrono>
#include <cassert>
#include <string>
#include <vector>
#include "plugins_system/registry.h"
#include "plugins_system/loader.h"

using graft::plugins::Registry;
using graft::plugins::PluginLoader;

static int tests_run = 0;
static int tests_passed = 0;

#define CHECK(expr, msg) do { \
    ++tests_run; \
    if (!(expr)) { \
        std::cerr << "FAIL: " << msg << " (" << #expr << ") at line " << __LINE__ << "\n"; \
        return false; \
    } \
    ++tests_passed; \
} while (0)

static bool test_queued_ipc_invokes_new_handler() {
    auto& reg = Registry::instance();
    const std::string plugin = "hr_swap";
    const std::string method = plugin + ".ping";

    std::atomic<int> v1_calls{0};
    std::atomic<int> v2_calls{0};
    reg.register_plugin_handler(plugin, [&](const std::string&, const std::string&) {
        v1_calls++;
        return std::string("{\"ok\":true,\"version\":1}");
    });

    // Grab wrapper BEFORE reload starts (simulates IPC thread racing with reload).
    auto wrapper = reg.get_handler(method);
    CHECK(static_cast<bool>(wrapper), "wrapper should exist for registered plugin");

    // Begin reload: unregister v1, keep plugin in reloading state.
    reg.set_plugin_reloading(plugin);
    CHECK(reg.is_plugin_reloading(plugin), "plugin should be marked reloading");
    reg.unregister_plugin(plugin);
    CHECK(reg.has_method(method), "has_method should remain true while reloading");

    // Wrapper fetched DURING the unload->load gap should also queue instead of returning null.
    auto mid_reload_wrapper = reg.get_handler(method);
    CHECK(static_cast<bool>(mid_reload_wrapper), "mid-reload get_handler should return waiting wrapper");

    std::string res1;
    std::string res2;
    std::atomic<int> completed{0};
    std::thread t1([&]() { res1 = wrapper("main", "{}"); completed++; });
    std::thread t2([&]() { res2 = mid_reload_wrapper("main", "{}"); completed++; });

    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    CHECK(completed.load() == 0, "queued IPC calls must block while plugin is reloading");

    // Finish reload with v2 handler.
    reg.register_plugin_handler(plugin, [&](const std::string&, const std::string&) {
        v2_calls++;
        return std::string("{\"ok\":true,\"version\":2}");
    });
    reg.clear_plugin_reloading(plugin);

    t1.join();
    t2.join();

    CHECK(v1_calls.load() == 0, "stale v1 handler must NOT be invoked after reload");
    CHECK(v2_calls.load() == 2, "both queued calls must invoke v2 handler");
    CHECK(res1.find("\"version\":2") != std::string::npos, "pre-reload wrapper returned v2");
    CHECK(res2.find("\"version\":2") != std::string::npos, "mid-reload wrapper returned v2");

    reg.unregister_plugin(plugin);
    return true;
}

static bool test_failed_reload_returns_error() {
    auto& reg = Registry::instance();
    const std::string plugin = "hr_fail";
    const std::string method = plugin + ".op";

    reg.register_plugin_handler(plugin, [](const std::string&, const std::string&) {
        return std::string("{\"ok\":true}");
    });
    auto wrapper = reg.get_handler(method);
    CHECK(static_cast<bool>(wrapper), "wrapper should exist");

    reg.set_plugin_reloading(plugin);
    reg.unregister_plugin(plugin);

    std::string result;
    std::thread caller([&]() { result = wrapper("main", "{}"); });

    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    // Simulate reload failing without re-registering plugin.
    reg.clear_plugin_reloading(plugin);
    caller.join();

    CHECK(result.find("\"ok\":false") != std::string::npos, "failed reload should return error JSON");
    CHECK(result.find("unavailable") != std::string::npos, "error JSON should mention unavailable plugin");
    CHECK(!reg.has_method(method), "has_method should be false after failed reload clears");
    return true;
}

static bool test_in_flight_drain_blocks_unload() {
    auto& reg = Registry::instance();
    const std::string plugin = "hr_drain";
    const std::string method = plugin + ".slow";

    std::atomic<bool> entered{false};
    std::atomic<bool> allow_exit{false};
    std::atomic<bool> drain_done{false};

    reg.register_plugin_handler(plugin, [&](const std::string&, const std::string&) {
        entered = true;
        while (!allow_exit.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        return std::string("{\"ok\":true}");
    });

    auto wrapper = reg.get_handler(method);
    std::string call_result;
    std::thread caller([&]() { call_result = wrapper("main", "{}"); });

    while (!entered.load()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    reg.set_plugin_reloading(plugin);
    std::thread drainer([&]() {
        bool ok = reg.wait_for_plugin_idle(plugin, std::chrono::milliseconds(2000));
        drain_done = ok;
    });

    std::this_thread::sleep_for(std::chrono::milliseconds(80));
    CHECK(!drain_done.load(), "wait_for_plugin_idle must block while call is in flight");

    allow_exit = true;
    caller.join();
    drainer.join();
    reg.clear_plugin_reloading(plugin);
    reg.unregister_plugin(plugin);

    CHECK(drain_done.load(), "wait_for_plugin_idle should return true after call exits");
    CHECK(call_result.find("\"ok\":true") != std::string::npos, "in-flight call should succeed");
    return true;
}

static bool test_find_plugin_by_path_unloaded() {
    auto& loader = PluginLoader::instance();
    // With no plugins loaded, lookup should return empty string safely.
    CHECK(loader.find_plugin_by_path("graft-fs.dll").empty(), "empty loader returns empty name");
    return true;
}

static bool test_wait_timeout() {
    auto& reg = Registry::instance();
    const std::string plugin = "hr_timeout";
    reg.set_plugin_reloading(plugin);
    auto start = std::chrono::steady_clock::now();
    bool ready = reg.wait_for_plugin(plugin, std::chrono::milliseconds(60));
    auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
    reg.clear_plugin_reloading(plugin);

    CHECK(!ready, "wait_for_plugin should return false on timeout");
    CHECK(elapsed.count() >= 40, "wait_for_plugin should wait for timeout window");
    return true;
}

int main() {
    bool ok = true;
    ok &= test_queued_ipc_invokes_new_handler();
    ok &= test_failed_reload_returns_error();
    ok &= test_in_flight_drain_blocks_unload();
    ok &= test_find_plugin_by_path_unloaded();
    ok &= test_wait_timeout();

    std::cout << "Hot-Reload tests: " << tests_passed << "/" << tests_run << " passed.\n";
    return ok ? 0 : 1;
}
