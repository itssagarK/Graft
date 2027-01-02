#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

#include "diff_engine.h"
#include "shm_writer.h"
#include "vcs_repo.h"
#include "core/shared_memory.h"
#include "plugins_system/loader.h"
#include "plugins_system/registry.h"

namespace fs = std::filesystem;
using json = nlohmann::json;
using graft::vcs::DiffEngine;
using graft::vcs::DiffResult;
using graft::vcs::ShmDescriptor;
using graft::vcs::ShmWriter;
using graft::plugins::PluginLoader;
using graft::plugins::Registry;

static int g_run = 0;
static int g_pass = 0;

#define CHECK(expr, msg) do { \
    ++g_run; \
    if (!(expr)) { \
        std::cerr << "FAIL: " << msg << " (" << #expr << ") at line " << __LINE__ << "\n"; \
        return false; \
    } \
    ++g_pass; \
} while (0)

static fs::path make_temp_dir(const std::string& tag) {
    auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    fs::path dir = fs::temp_directory_path() / ("graft_vcs_p3_" + tag + "_" + std::to_string(stamp));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir, ec);
    return dir;
}

static void write_text(const fs::path& p, const std::string& text) {
    fs::create_directories(p.parent_path());
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    f << text;
}

static bool test_diff_engine_basics_and_binary() {
    DiffResult same = DiffEngine::unified_diff("a.txt", "line1\nline2\n", "line1\nline2\n");
    CHECK(same.files_changed == 0 && same.unified.empty(), "identical text has empty diff");

    DiffResult edited = DiffEngine::unified_diff(
        "src/app.cpp",
        "int a = 1;\nint b = 2;\nint c = 3;\n",
        "int a = 1;\nint b = 42;\nint c = 3;\nint d = 4;\n",
        3
    );
    CHECK(edited.files_changed == 1, "one file changed");
    CHECK(edited.additions == 2, "two lines added");
    CHECK(edited.deletions == 1, "one line deleted");
    CHECK(edited.unified.find("--- a/src/app.cpp") != std::string::npos, "unified old header present");
    CHECK(edited.unified.find("+++ b/src/app.cpp") != std::string::npos, "unified new header present");
    CHECK(edited.unified.find("-int b = 2;") != std::string::npos, "deleted line present");
    CHECK(edited.unified.find("+int b = 42;") != std::string::npos, "added line present");

    std::vector<uint8_t> bin1 = {0x89, 'P', 'N', 'G', 0x00, 0x01};
    std::vector<uint8_t> bin2 = {0x89, 'P', 'N', 'G', 0x00, 0x02};
    CHECK(DiffEngine::is_binary(bin1), "NUL byte detected as binary");
    DiffResult bin_diff = DiffEngine::diff_bytes("logo.png", bin1, bin2);
    CHECK(bin_diff.files_changed == 1, "binary diff marks file changed");
    CHECK(bin_diff.unified.find("Binary files") != std::string::npos, "binary marker emitted");
    return true;
}

static bool test_shm_writer_roundtrip_and_leak_free() {
    auto before = graft::SharedMemory::get_stats();
    ShmWriter writer;

    // 5 MiB payload
    std::string payload(5ULL * 1024ULL * 1024ULL, 'X');
    for (size_t i = 0; i < payload.size(); i += 64) {
        payload[i] = static_cast<char>('A' + (i / 64) % 26);
    }

    ShmDescriptor desc;
    std::string err;
    CHECK(writer.write_payload(payload.data(), payload.size(), graft::vcs::kShmFormatUnifiedDiff, desc, &err),
          "5 MiB payload written to SharedMemory");
    CHECK(desc.byte_length == payload.size(), "descriptor byte length matches");
    CHECK(writer.active_count() == 1, "one active writer segment");

    {
        graft::SharedMemory reader(desc.shm_name, static_cast<uint32_t>(desc.byte_length));
        CHECK(reader.open(), "reader opens named SharedMemory segment");
        CHECK(std::memcmp(reader.data(), payload.data(), payload.size()) == 0,
              "5 MiB SharedMemory contents match byte-for-byte");
    }

    CHECK(writer.release(desc.shm_name), "release returns true");
    CHECK(writer.active_count() == 0, "writer active_count drops to 0");
    auto after = graft::SharedMemory::get_stats();
    CHECK(after.active_count == before.active_count, "no SharedMemory leak after release");
    return true;
}

static bool test_sandboxed_large_diff_over_shm(const std::string& dll_path, const std::string& host_path) {
    fs::path sandbox = make_temp_dir("shm_sandbox");
    fs::path repo = sandbox / "big-repo";

    auto& loader = PluginLoader::instance();
    loader.set_app_path(sandbox.generic_u8string());
    loader.set_host_path(host_path);

    auto plugin = loader.load_plugin("vcs", dll_path, true);
    CHECK(plugin != nullptr && plugin->loaded && plugin->sandboxed, "graft-vcs.dll loads sandboxed");

    struct UnloadGuard {
        PluginLoader& ldr;
        fs::path root;
        ~UnloadGuard() {
            ldr.unload_plugin("vcs");
            std::error_code ec;
            fs::remove_all(root, ec);
        }
    } guard{loader, sandbox};

    auto call = [](const std::string& method, const json& args) -> json {
        auto handler = Registry::instance().get_handler(method);
        if (!handler) return {{"ok", false}, {"error", "handler not found"}};
        return json::parse(handler("main", args.dump()));
    };

    CHECK(call("vcs.init", {{"repoPath", repo.generic_u8string()}}).value("ok", false), "init ok");

    // 1. Small inline diff
    write_text(repo / "small.txt", "alpha\nbeta\ngamma\n");
    json c1_res = call("vcs.commit", {{"repoPath", repo.generic_u8string()}, {"message", "c1"}});
    CHECK(c1_res.value("ok", false), "commit c1 ok");
    std::string c1 = c1_res.value("commitId", "");

    write_text(repo / "small.txt", "alpha\nBETA\ngamma\n");
    json small_diff = call("vcs.diff", {{"repoPath", repo.generic_u8string()}, {"fromRef", c1}, {"toRef", "WORKTREE"}});
    CHECK(small_diff.value("ok", false) == true, "small diff ok");
    CHECK(small_diff.contains("diff") && !small_diff.contains("shm"), "small diff returned inline");
    CHECK(small_diff["diff"].get<std::string>().find("+BETA") != std::string::npos, "small diff contains +BETA");

    // 2. Path traversal denied in diff filter
    json bad_filter = call("vcs.diff", {{"repoPath", repo.generic_u8string()}, {"fromRef", c1}, {"path", "../secret"}});
    CHECK(bad_filter.value("ok", true) == false, "diff rejects path traversal in filter");

    // 3. Large >2.5 MiB file edit -> unified diff >5 MiB -> MUST spill into SharedMemory (pipe stays < 1 KiB!)
    std::string big_v1;
    std::string big_v2;
    big_v1.reserve(3'000'000);
    big_v2.reserve(3'000'000);
    for (int i = 0; i < 60'000; ++i) {
        big_v1 += "old_payload_line_" + std::to_string(i) + "_0123456789abcdef\n";
        big_v2 += "new_payload_line_" + std::to_string(i) + "_fedcba9876543210\n";
    }
    write_text(repo / "big.log", big_v1);
    json c2_res = call("vcs.commit", {{"repoPath", repo.generic_u8string()}, {"message", "big v1"}});
    CHECK(c2_res.value("ok", false), "commit big v1 ok");
    std::string c2 = c2_res.value("commitId", "");

    write_text(repo / "big.log", big_v2);
    json big_diff_resp = call("vcs.diff", {
        {"repoPath", repo.generic_u8string()},
        {"fromRef", c2},
        {"toRef", "WORKTREE"},
        {"path", "big.log"}
    });
    CHECK(big_diff_resp.value("ok", false) == true, "5+ MiB diff succeeded over sandbox pipe");
    CHECK(big_diff_resp.contains("shm"), "large diff used SharedMemory descriptor instead of overflowing 64 KiB pipe");
    CHECK(big_diff_resp.dump().size() < 1024, "pipe control message stayed under 1 KiB");

    const std::string shm_name = big_diff_resp["shm"]["shmName"].get<std::string>();
    const uint64_t byte_length = big_diff_resp["shm"]["byteLength"].get<uint64_t>();
    CHECK(byte_length > 4ULL * 1024ULL * 1024ULL, "shared diff exceeds 4 MiB");

    // Read directly from named SharedMemory in parent process (zero-copy handoff).
    {
        graft::SharedMemory reader(shm_name, static_cast<uint32_t>(byte_length));
        CHECK(reader.open(), "parent opened plugin SharedMemory segment");
        std::string_view view(static_cast<const char*>(reader.data()), static_cast<size_t>(byte_length));
        CHECK(view.find("--- a/big.log") != std::string_view::npos, "SHM diff has header");
        CHECK(view.find("-old_payload_line_0_") != std::string_view::npos, "SHM diff has first old line");
        CHECK(view.find("+new_payload_line_59999_") != std::string_view::npos, "SHM diff has last new line");
    }

    // Release SHM mapping inside plugin host and verify activeCount == 0.
    json rel_res = call("vcs.shm.release", {{"shmName", shm_name}});
    CHECK(rel_res.value("ok", false) == true && rel_res.value("released", false) == true,
          "vcs.shm.release freed plugin-side segment");
    CHECK(rel_res.value("activeCount", -1) == 0, "plugin activeCount is 0 after release");
    return true;
}

int main(int argc, char* argv[]) {
    bool ok = true;
    ok &= test_diff_engine_basics_and_binary();
    ok &= test_shm_writer_roundtrip_and_leak_free();

    if (argc >= 3) {
        ok &= test_sandboxed_large_diff_over_shm(argv[1], argv[2]);
    } else {
        std::cout << "Skipping sandboxed SHM diff test (pass <graft-vcs.dll> <graft-plugin-host.exe>).\n";
    }

    std::cout << "graft-vcs diff+SHM tests: " << g_pass << "/" << g_run << " passed.\n";
    return ok ? 0 : 1;
}
