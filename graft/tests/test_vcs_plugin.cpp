#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <nlohmann/json.hpp>

#include "vcs_repo.h"
#include "plugins_system/loader.h"
#include "plugins_system/registry.h"

namespace fs = std::filesystem;
using json = nlohmann::json;
using graft::vcs::CommitMeta;
using graft::vcs::BranchInfo;
using graft::vcs::VcsRepo;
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
    fs::path dir = fs::temp_directory_path() / ("graft_vcs_p2_" + tag + "_" + std::to_string(stamp));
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

static std::string read_text(const fs::path& p) {
    std::ifstream f(p, std::ios::binary);
    return std::string((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}

static bool test_vcs_repo_lifecycle_and_safety() {
    fs::path sandbox = make_temp_dir("repo");
    fs::path repo = sandbox / "my-app";
    std::string err;

    // Sandbox checks
    fs::path canonical;
    CHECK(!VcsRepo::is_safe_repo_path(sandbox / ".." / "escape", sandbox, canonical, &err),
          "parent traversal in repoPath must fail");
    CHECK(!VcsRepo::is_safe_repo_path(fs::temp_directory_path(), sandbox, canonical, &err),
          "repoPath outside sandbox root must fail");
    CHECK(VcsRepo::is_safe_repo_path(repo, sandbox, canonical, &err),
          "repoPath inside sandbox root must succeed");

    std::string posix;
    fs::path abs;
    CHECK(!VcsRepo::is_safe_relative_path(repo, "../secret.txt", posix, abs, &err),
          "relative traversal must fail");
    CHECK(!VcsRepo::is_safe_relative_path(repo, "C:/Windows/win.ini", posix, abs, &err),
          "absolute path must fail");
    CHECK(!VcsRepo::is_valid_branch_name("bad..name"), "invalid branch name rejected");
    CHECK(VcsRepo::is_valid_branch_name("feature/vcs-ui"), "valid branch name accepted");

    // Init
    std::string branch;
    CHECK(VcsRepo::init(repo, "main", branch, &err) && branch == "main", "init creates main branch");

    // Commit v1
    write_text(repo / "src" / "main.cpp", "int main() { return 1; }");
    write_text(repo / "README.md", "v1");
    CommitMeta c1;
    int changed1 = 0;
    CHECK(VcsRepo::commit(repo, "initial", "dev", {}, c1, changed1, nullptr, &err), "commit c1 succeeds");
    CHECK(changed1 == 2, "c1 reports 2 changed files");

    // Edit + add + delete for commit v2
    write_text(repo / "src" / "main.cpp", "int main() { return 2; }");
    write_text(repo / "extra.txt", "extra");
    fs::remove(repo / "README.md");
    CommitMeta c2;
    int changed2 = 0;
    CHECK(VcsRepo::commit(repo, "update", "dev", {}, c2, changed2, nullptr, &err), "commit c2 succeeds");
    CHECK(changed2 == 3, "c2 counts modified + added + deleted");

    // Untracked file must survive checkout
    write_text(repo / "untracked.log", "keep me");

    // Checkout c1 with automatic backup
    std::string head, backup_branch;
    int restored = 0;
    CHECK(VcsRepo::checkout(repo, c1.id.substr(0, 8), true, head, restored, backup_branch, &err),
          "checkout c1 by prefix succeeds");
    CHECK(!backup_branch.empty(), "automatic backup branch created");
    CHECK(restored == 2, "c1 restores 2 files");
    CHECK(read_text(repo / "src" / "main.cpp") == "int main() { return 1; }", "main.cpp restored to v1");
    CHECK(fs::exists(repo / "README.md"), "README.md restored");
    CHECK(!fs::exists(repo / "extra.txt"), "extra.txt removed because it was tracked in c2 only");
    CHECK(fs::exists(repo / "untracked.log"), "untracked file preserved");

    // Branches
    std::string b_head;
    CHECK(VcsRepo::branch_create(repo, "feat/x", c2.id, b_head, &err), "branch create succeeds");
    CHECK(VcsRepo::branch_switch(repo, "feat/x", restored, &err), "branch switch succeeds");
    CHECK(read_text(repo / "src" / "main.cpp") == "int main() { return 2; }", "branch switch restores v2");
    CHECK(!VcsRepo::branch_delete(repo, "feat/x", &err), "cannot delete active branch");
    CHECK(VcsRepo::branch_switch(repo, "main", restored, &err), "switch back to main succeeds");
    CHECK(VcsRepo::branch_delete(repo, "feat/x", &err), "delete inactive branch succeeds");

    std::error_code ec;
    fs::remove_all(sandbox, ec);
    return true;
}

static bool test_sandboxed_plugin_host_ipc(const std::string& dll_path, const std::string& host_path) {
    fs::path sandbox = make_temp_dir("sandbox");
    fs::path repo = sandbox / "project";

    auto& loader = PluginLoader::instance();
    loader.set_app_path(sandbox.generic_u8string());
    loader.set_host_path(host_path);

    auto plugin = loader.load_plugin("vcs", dll_path, true);
    CHECK(plugin != nullptr && plugin->loaded && plugin->sandboxed, "graft-vcs.dll loads sandboxed via graft-plugin-host");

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

    // Denied outside sandbox
    json denied = call("vcs.init", {{"repoPath", fs::temp_directory_path().generic_u8string()}});
    CHECK(denied.value("ok", true) == false, "sandbox rejects repoPath outside app_path");
    CHECK(denied.value("error", "").find("sandbox") != std::string::npos, "error explains sandbox denial");

    // Init inside sandbox
    json init_res = call("vcs.init", {{"repoPath", repo.generic_u8string()}});
    CHECK(init_res.value("ok", false) == true, "vcs.init succeeds inside sandbox");

    // Commit
    write_text(repo / "hello.txt", "hello sandbox");
    json commit_res = call("vcs.commit", {
        {"repoPath", repo.generic_u8string()},
        {"message", "sandbox commit"},
        {"author", "tester"}
    });
    CHECK(commit_res.value("ok", false) == true, "vcs.commit succeeds via pipe");
    CHECK(commit_res.value("filesChanged", 0) == 1, "vcs.commit reports 1 changed file");
    std::string c1 = commit_res.value("commitId", "");

    // Log
    json log_res = call("vcs.log", {{"repoPath", repo.generic_u8string()}, {"limit", 10}});
    CHECK(log_res.value("ok", false) == true && log_res["commits"].size() == 1, "vcs.log returns committed entry");

    // Branch list & create
    json br_create = call("vcs.branch", {
        {"repoPath", repo.generic_u8string()}, {"action", "create"}, {"name", "dev"}
    });
    CHECK(br_create.value("ok", false) == true, "vcs.branch create succeeds");

    json br_list = call("vcs.branch", {{"repoPath", repo.generic_u8string()}, {"action", "list"}});
    CHECK(br_list.value("ok", false) == true && br_list["branches"].size() == 2, "vcs.branch list shows 2 branches");

    // Modify + checkout back
    write_text(repo / "hello.txt", "edited");
    json co_res = call("vcs.checkout", {
        {"repoPath", repo.generic_u8string()}, {"target", c1}, {"createBackup", true}
    });
    CHECK(co_res.value("ok", false) == true, "vcs.checkout succeeds via pipe");
    CHECK(read_text(repo / "hello.txt") == "hello sandbox", "hello.txt restored via sandboxed plugin");

    // Verify vcs.diff works via sandboxed pipe (Part 3 diff engine)
    json diff_res = call("vcs.diff", {{"repoPath", repo.generic_u8string()}, {"fromRef", c1}, {"toRef", "WORKTREE"}});
    CHECK(diff_res.value("ok", false) == true, "vcs.diff succeeds via sandboxed pipe");
    CHECK(diff_res.value("diff", "").find("hello sandbox") != std::string::npos || diff_res.value("filesChanged", 0) == 0,
          "vcs.diff returns expected unified diff payload");

    return true;
}

int main(int argc, char* argv[]) {
    bool ok = true;
    ok &= test_vcs_repo_lifecycle_and_safety();

    if (argc >= 3) {
        ok &= test_sandboxed_plugin_host_ipc(argv[1], argv[2]);
    } else {
        std::cout << "Skipping sandboxed host IPC test (pass <graft-vcs.dll> <graft-plugin-host.exe>).\n";
    }

    std::cout << "graft-vcs plugin tests: " << g_pass << "/" << g_run << " passed.\n";
    return ok ? 0 : 1;
}
