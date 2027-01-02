#include <graft/graft_plugin_cpp.h>
#include "vcs_repo.h"
#include "shm_writer.h"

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

json shm_to_json(const graft::vcs::ShmDescriptor& desc) {
    return {
        {"shmName", desc.shm_name},
        {"byteLength", desc.byte_length},
        {"format", desc.format},
        {"seqId", desc.seq_id}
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
        // shm.release does not touch disk and accepts only shmName.
        if (method == "vcs.shm.release") {
            const std::string shm_name = args.value("shmName", "");
            if (shm_name.empty()) return err_response("shmName is required");
            bool released = shm_writer_.release(shm_name);
            return ok_response({
                {"shmName", shm_name},
                {"released", released},
                {"activeCount", shm_writer_.active_count()}
            });
        }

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
            json inline_resp = {{"ok", true}, {"commits", arr}};
            std::string dumped = inline_resp.dump();
            if (dumped.size() <= kMaxInlineResponseBytes) {
                return graft::PluginResult::from_json(dumped);
            }

            // Spill oversized commit logs into SharedMemory (format 1 = UTF-8 JSON).
            std::string arr_json = arr.dump();
            graft::vcs::ShmDescriptor desc;
            if (!shm_writer_.write_payload(arr_json.data(), arr_json.size(), graft::vcs::kShmFormatJsonTree, desc, &err)) {
                return err_response(err);
            }
            return ok_response({{"shm", shm_to_json(desc)}, {"count", commits.size()}});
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
            std::string from_ref = args.value("fromRef", "");
            std::string to_ref = args.value("toRef", "WORKTREE");
            std::string filter_path = args.value("path", "");
            int context_lines = args.value("contextLines", 3);

            graft::vcs::DiffResult diff_res;
            if (!VcsRepo::diff(repo_path, from_ref, to_ref, filter_path, context_lines, diff_res, &err)) {
                return err_response(err);
            }

            json meta = {
                {"filesChanged", diff_res.files_changed},
                {"hunks", diff_res.hunks},
                {"additions", diff_res.additions},
                {"deletions", diff_res.deletions}
            };

            if (diff_res.unified.size() < 30000) {
                meta["diff"] = diff_res.unified;
                return ok_response(meta);
            }

            // Stream large unified diff via zero-copy SharedMemory (format 2).
            graft::vcs::ShmDescriptor desc;
            if (!shm_writer_.write_payload(diff_res.unified.data(), diff_res.unified.size(), graft::vcs::kShmFormatUnifiedDiff, desc, &err)) {
                return err_response(err);
            }
            meta["shm"] = shm_to_json(desc);
            return ok_response(meta);
        }

        return err_response("Unknown vcs method: " + method);
    }

    void on_shutdown() override {
        shm_writer_.clear();
        if (ctx_) ctx_->log_info("graft-vcs plugin shutting down");
    }

private:
    graft::PluginContext* ctx_ = nullptr;
    std::string sandbox_root_;
    graft::vcs::ShmWriter shm_writer_;
};

GRAFT_PLUGIN(VcsPlugin)
