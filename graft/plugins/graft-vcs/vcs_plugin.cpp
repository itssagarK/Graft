#include <graft/graft_plugin_cpp.h>
#include "vcs_repo.h"

#include <filesystem>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using json = nlohmann::json;
using graft::vcs::BranchInfo;
using graft::vcs::CommitMeta;
using graft::vcs::VcsRepo;

namespace {

// Keep inline JSON responses well under graft-plugin-host's 64 KiB pipe buffer.
// Large diffs/trees will stream via SharedMemory in Part 3.
constexpr size_t kMaxInlineResponseBytes = 32768;

GraftValue ok_response(const json& payload) {
    json out = payload;
    out["ok"] = true;
    std::string dumped = out.dump();
    if (dumped.size() > kMaxInlineResponseBytes) {
        return graft::PluginResult::from_value({
            {"ok", false},
            {"error", "Response exceeds inline IPC limit (32 KiB); reduce limit or await Part 3 SharedMemory IPC"}
        });
    }
    return graft::PluginResult::from_json(dumped);
}

GraftValue err_response(const std::string& message) {
    return graft::PluginResult::from_value({
        {"ok", false},
        {"error", message}
    });
}

json commit_to_json(const CommitMeta& c) {
    return {
        {"id", c.id},
        {"treeId", c.tree_id},
        {"parentId", c.parent_id},
        {"branch", c.branch},
        {"author", c.author},
        {"message", c.message},
        {"createdAtMs", c.created_at_ms}
    };
}

json branch_to_json(const BranchInfo& b) {
    return {
        {"name", b.name},
        {"headId", b.head_id},
        {"updatedAtMs", b.updated_at_ms}
    };
}

} // namespace

class VcsPlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx_ = &ctx;
        sandbox_root_ = ctx.get_app_path();
        ctx.log_info("graft-vcs plugin initialized (sandbox root: " + sandbox_root_ + ")");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
        const std::string raw_repo = args.value("repoPath", "");
        fs::path repo_path;
        std::string err;

        fs::path sandbox = sandbox_root_.empty() ? fs::path{} : fs::path(sandbox_root_);
        if (!VcsRepo::is_safe_repo_path(fs::path(raw_repo), sandbox, repo_path, &err)) {
            return err_response(err);
        }

        if (method == "vcs.init") {
            std::string default_branch = args.value("defaultBranch", "main");
            std::string active_branch;
            if (!VcsRepo::init(repo_path, default_branch, active_branch, &err)) {
                return err_response(err);
            }
            return ok_response({
                {"repoPath", repo_path.generic_u8string()},
                {"branch", active_branch}
            });
        }

        if (method == "vcs.commit") {
            std::string message = args.value("message", "");
            std::string author = args.value("author", "graft-user");
            std::vector<std::string> paths;
            if (args.contains("paths") && args["paths"].is_array()) {
                for (const auto& item : args["paths"]) {
                    if (item.is_string()) paths.push_back(item.get<std::string>());
                }
            }

            auto progress = [this](size_t cur, size_t total, const std::string& rel) {
                if (ctx_) {
                    json evt = {{"current", cur}, {"total", total}, {"path", rel}};
                    ctx_->emit("vcs:progress", evt.dump());
                }
            };

            CommitMeta commit;
            int files_changed = 0;
            if (!VcsRepo::commit(repo_path, message, author, paths, commit, files_changed, progress, &err)) {
                return err_response(err);
            }
            return ok_response({
                {"commitId", commit.id},
                {"treeId", commit.tree_id},
                {"branch", commit.branch},
                {"filesChanged", files_changed}
            });
        }

        if (method == "vcs.log") {
            std::string branch = args.value("branch", "");
            int limit = args.value("limit", 50);
            int offset = args.value("offset", 0);
            if (limit <= 0) limit = 50;
            if (limit > 100) limit = 100; // keep inline IPC safely below 32 KiB

            std::vector<CommitMeta> commits;
            if (!VcsRepo::log(repo_path, branch, limit, offset, commits, &err)) {
                return err_response(err);
            }

            json arr = json::array();
            for (const auto& c : commits) arr.push_back(commit_to_json(c));
            return ok_response({{"commits", arr}});
        }

        if (method == "vcs.checkout") {
            std::string target = args.value("target", "");
            bool create_backup = args.value("createBackup", true);
            std::string head;
            int restored_files = 0;
            std::string backup_branch;
            if (!VcsRepo::checkout(repo_path, target, create_backup, head, restored_files, backup_branch, &err)) {
                return err_response(err);
            }
            json resp = {
                {"head", head},
                {"restoredFiles", restored_files}
            };
            if (!backup_branch.empty()) {
                resp["backupBranch"] = backup_branch;
            }
            return ok_response(resp);
        }

        if (method == "vcs.branch") {
            std::string action = args.value("action", "list");
            if (action == "list") {
                std::vector<BranchInfo> branches;
                std::string current;
                if (!VcsRepo::branch_list(repo_path, branches, current, &err)) {
                    return err_response(err);
                }
                json arr = json::array();
                for (const auto& b : branches) arr.push_back(branch_to_json(b));
                return ok_response({{"current", current}, {"branches", arr}});
            }
            if (action == "create") {
                std::string name = args.value("name", "");
                std::string from = args.value("from", "");
                std::string head_id;
                if (!VcsRepo::branch_create(repo_path, name, from, head_id, &err)) {
                    return err_response(err);
                }
                return ok_response({{"name", name}, {"headId", head_id}});
            }
            if (action == "delete") {
                std::string name = args.value("name", "");
                if (!VcsRepo::branch_delete(repo_path, name, &err)) {
                    return err_response(err);
                }
                return ok_response({{"deleted", name}});
            }
            if (action == "switch") {
                std::string name = args.value("name", "");
                int restored = 0;
                if (!VcsRepo::branch_switch(repo_path, name, restored, &err)) {
                    return err_response(err);
                }
                return ok_response({{"current", name}, {"restoredFiles", restored}});
            }
            return err_response("Unknown branch action: " + action);
        }

        if (method == "vcs.diff") {
            return err_response("Diff engine is scheduled for Part 3 (Zero-Copy SharedMemory IPC)");
        }

        return err_response("Unknown vcs method: " + method);
    }

    void on_shutdown() override {
        if (ctx_) ctx_->log_info("graft-vcs plugin shutting down");
    }

private:
    graft::PluginContext* ctx_ = nullptr;
    std::string sandbox_root_;
};

GRAFT_PLUGIN(VcsPlugin)
