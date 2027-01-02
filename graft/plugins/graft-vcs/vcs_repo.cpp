#include "vcs_repo.h"
#include "object_store.h"
#include "repo_db.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <fstream>
#include <unordered_map>
#include <unordered_set>

#ifdef _WIN32
  #ifndef NOMINMAX
    #define NOMINMAX
  #endif
  #include <windows.h>
#endif

namespace fs = std::filesystem;

namespace graft {
namespace vcs {

namespace {

void set_error(std::string* err, const std::string& msg) {
    if (err) *err = msg;
}

int64_t now_ms() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()
    ).count();
}

std::string to_lower_ascii(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return s;
}

bool has_parent_traversal(const std::string& raw) {
    // Reject any ".." path component before canonicalizing.
    size_t start = 0;
    while (start <= raw.size()) {
        size_t sep = raw.find_first_of("/\\", start);
        std::string part = (sep == std::string::npos) ? raw.substr(start) : raw.substr(start, sep - start);
        if (part == "..") return true;
        if (sep == std::string::npos) break;
        start = sep + 1;
    }
    return false;
}

bool path_is_within(const fs::path& child, const fs::path& parent) {
    std::error_code ec;
    fs::path c = fs::weakly_canonical(child, ec);
    if (ec) return false;
    fs::path p = fs::weakly_canonical(parent, ec);
    if (ec) return false;

    std::string cs = c.generic_u8string();
    std::string ps = p.generic_u8string();
#ifdef _WIN32
    cs = to_lower_ascii(cs);
    ps = to_lower_ascii(ps);
#endif
    while (ps.size() > 1 && ps.back() == '/') ps.pop_back();
    if (cs == ps) return true;
    if (ps.empty()) return false;
    std::string prefix = (ps.back() == '/') ? ps : (ps + "/");
    return cs.size() > prefix.size() && cs.compare(0, prefix.size(), prefix) == 0;
}

bool is_internal_vcs_rel(const std::string& posix_rel) {
    return posix_rel == ".graft-vcs" || posix_rel.rfind(".graft-vcs/", 0) == 0
        || posix_rel == ".git"       || posix_rel.rfind(".git/", 0) == 0;
}

bool write_file_atomic(const fs::path& dest, const std::vector<uint8_t>& data, std::string* err) {
    std::error_code ec;
    if (dest.has_parent_path()) {
        fs::create_directories(dest.parent_path(), ec);
        if (ec) {
            set_error(err, "Failed to create parent directory: " + ec.message());
            return false;
        }
    }

    static std::atomic<uint64_t> counter{0};
    fs::path tmp = dest.parent_path() / (".graft_vcs_restore_" + std::to_string(counter.fetch_add(1)));

    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            set_error(err, "Failed to open temp restore file: " + tmp.u8string());
            return false;
        }
        if (!data.empty()) {
            out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        }
        out.flush();
        if (!out.good()) {
            set_error(err, "Failed writing temp restore file: " + tmp.u8string());
            out.close();
            fs::remove(tmp, ec);
            return false;
        }
    }

#ifdef _WIN32
    if (!MoveFileExW(tmp.c_str(), dest.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        set_error(err, "MoveFileExW restore failed with error " + std::to_string(GetLastError()));
        fs::remove(tmp, ec);
        return false;
    }
#else
    fs::rename(tmp, dest, ec);
    if (ec) {
        set_error(err, "rename restore failed: " + ec.message());
        fs::remove(tmp, ec);
        return false;
    }
#endif
    return true;
}

bool open_existing_repo(const fs::path& repo_path,
                        ObjectStore& store,
                        RepoDb& db,
                        std::string* err) {
    const fs::path db_path = repo_path / ".graft-vcs" / "repo.sqlite";
    std::error_code ec;
    if (!fs::is_regular_file(db_path, ec)) {
        set_error(err, "Not a graft-vcs repository (missing .graft-vcs/repo.sqlite)");
        return false;
    }
    if (!store.init(err)) return false;
    if (!db.open(db_path, err)) return false;
    return true;
}

// Resolves a branch name, exact commit ID, or unique hex prefix (>=7 chars) to a commit ID.
bool resolve_commit_ref(const RepoDb& db,
                        const std::string& ref,
                        std::string& out_commit_id,
                        std::string* err) {
    if (ref.empty()) {
        set_error(err, "Target reference is empty");
        return false;
    }

    BranchInfo branch;
    if (db.get_branch(ref, branch)) {
        out_commit_id = branch.head_id;
        return true;
    }

    CommitMeta commit;
    if (ObjectStore::is_valid_object_id(ref) && db.get_commit(ref, commit)) {
        out_commit_id = commit.id;
        return true;
    }

    if (ref.size() >= 7 && std::all_of(ref.begin(), ref.end(), [](unsigned char c) {
            return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
        })) {
        std::vector<CommitMeta> all;
        if (db.list_commits("", 10000, 0, all, err)) {
            std::string match;
            for (const auto& c : all) {
                if (c.id.rfind(ref, 0) == 0) {
                    if (!match.empty()) {
                        set_error(err, "Ambiguous commit prefix: " + ref);
                        return false;
                    }
                    match = c.id;
                }
            }
            if (!match.empty()) {
                out_commit_id = match;
                return true;
            }
        }
    }

    set_error(err, "Reference not found: " + ref);
    return false;
}

bool get_head_branch_and_commit(const RepoDb& db,
                                std::string& out_head_ref,
                                bool& out_is_branch,
                                std::string& out_head_commit,
                                std::string* err) {
    if (!db.get_head_ref(out_head_ref, err)) return false;

    BranchInfo branch;
    if (db.get_branch(out_head_ref, branch)) {
        out_is_branch = true;
        out_head_commit = branch.head_id;
        return true;
    }

    out_is_branch = false;
    out_head_commit = out_head_ref;
    return true;
}

bool collect_worktree_files(const fs::path& repo_root,
                            const std::vector<std::string>& requested_paths,
                            std::vector<std::pair<std::string, fs::path>>& out_files,
                            std::string* err) {
    out_files.clear();
    std::error_code ec;

    if (!requested_paths.empty()) {
        std::unordered_set<std::string> seen;
        for (const auto& raw : requested_paths) {
            std::string posix;
            fs::path abs;
            if (!VcsRepo::is_safe_relative_path(repo_root, raw, posix, abs, err)) {
                return false;
            }
            if (is_internal_vcs_rel(posix)) continue;
            if (!fs::is_regular_file(abs, ec)) {
                set_error(err, "Requested file does not exist or is not a regular file: " + posix);
                return false;
            }
            if (seen.insert(posix).second) {
                out_files.emplace_back(posix, abs);
            }
        }
    } else {
        fs::recursive_directory_iterator it(repo_root, fs::directory_options::skip_permission_denied, ec);
        if (ec) {
            set_error(err, "Failed to scan repository directory: " + ec.message());
            return false;
        }
        fs::recursive_directory_iterator end;
        for (; it != end; it.increment(ec)) {
            if (ec) {
                ec.clear();
                continue;
            }
            const fs::path& p = it->path();
            if (it->is_symlink(ec)) {
                it.disable_recursion_pending();
                continue;
            }
            fs::path rel = fs::relative(p, repo_root, ec);
            if (ec) {
                ec.clear();
                continue;
            }
            std::string posix = rel.generic_u8string();
            if (it->is_directory(ec)) {
                if (posix == ".graft-vcs" || posix == ".git") {
                    it.disable_recursion_pending();
                }
                continue;
            }
            if (it->is_regular_file(ec) && !is_internal_vcs_rel(posix)) {
                if (!path_is_within(p, repo_root)) {
                    set_error(err, "File escapes repository root: " + posix);
                    return false;
                }
                out_files.emplace_back(posix, p);
            }
        }
    }

    std::sort(out_files.begin(), out_files.end(),
              [](const auto& a, const auto& b) { return a.first < b.first; });
    return true;
}

int count_tree_diff(const std::vector<TreeEntry>& old_entries,
                    const std::vector<TreeEntry>& new_entries) {
    std::unordered_map<std::string, std::string> old_map;
    for (const auto& e : old_entries) old_map[e.path] = e.blob_hash;

    int changed = 0;
    std::unordered_set<std::string> new_paths;
    for (const auto& e : new_entries) {
        new_paths.insert(e.path);
        auto it = old_map.find(e.path);
        if (it == old_map.end() || it->second != e.blob_hash) {
            ++changed;
        }
    }
    for (const auto& [path, _] : old_map) {
        if (new_paths.find(path) == new_paths.end()) {
            ++changed;
        }
    }
    return changed;
}

bool restore_tree_to_worktree(const fs::path& repo_root,
                              ObjectStore& store,
                              const RepoDb& db,
                              const std::string& prev_commit_id,
                              const std::string& target_commit_id,
                              int& out_restored_files,
                              std::string* err) {
    out_restored_files = 0;

    std::vector<TreeEntry> target_entries;
    if (!target_commit_id.empty()) {
        CommitMeta target_commit;
        if (!db.get_commit(target_commit_id, target_commit, err)) return false;
        if (!db.get_tree(target_commit.tree_id, target_entries, err)) return false;
    }

    std::vector<TreeEntry> prev_entries;
    if (!prev_commit_id.empty()) {
        CommitMeta prev_commit;
        if (db.get_commit(prev_commit_id, prev_commit)) {
            db.get_tree(prev_commit.tree_id, prev_entries);
        }
    }

    // Validate all target paths and read all blobs BEFORE modifying worktree.
    std::vector<std::pair<fs::path, std::vector<uint8_t>>> staged;
    staged.reserve(target_entries.size());
    std::unordered_set<std::string> target_paths;

    for (const auto& entry : target_entries) {
        std::string posix;
        fs::path abs;
        if (!VcsRepo::is_safe_relative_path(repo_root, entry.path, posix, abs, err)) {
            return false;
        }
        if (is_internal_vcs_rel(posix)) {
            set_error(err, "Refusing to overwrite internal path: " + posix);
            return false;
        }
        std::vector<uint8_t> raw;
        if (!store.get_blob(entry.blob_hash, raw, err)) {
            return false;
        }
        target_paths.insert(posix);
        staged.emplace_back(std::move(abs), std::move(raw));
    }

    // Write target files atomically.
    for (const auto& [abs, raw] : staged) {
        if (!write_file_atomic(abs, raw, err)) return false;
        ++out_restored_files;
    }

    // Remove tracked files that existed in prev_commit but not in target_commit.
    for (const auto& entry : prev_entries) {
        if (target_paths.find(entry.path) != target_paths.end()) continue;
        std::string posix;
        fs::path abs;
        if (VcsRepo::is_safe_relative_path(repo_root, entry.path, posix, abs, nullptr) &&
            !is_internal_vcs_rel(posix)) {
            std::error_code ec;
            if (fs::is_regular_file(abs, ec)) {
                fs::remove(abs, ec);
            }
        }
    }

    return true;
}

} // namespace

bool VcsRepo::is_safe_repo_path(const fs::path& repo_path,
                                const fs::path& sandbox_root,
                                fs::path& out_canonical,
                                std::string* err) {
    const std::string raw = repo_path.u8string();
    if (raw.empty()) {
        set_error(err, "repoPath is required");
        return false;
    }
    if (has_parent_traversal(raw)) {
        set_error(err, "Path traversal ('..') is not allowed in repoPath");
        return false;
    }

    std::error_code ec;
    out_canonical = fs::weakly_canonical(repo_path, ec);
    if (ec) {
        set_error(err, "Failed to resolve repoPath: " + ec.message());
        return false;
    }

    if (!sandbox_root.empty() && !path_is_within(out_canonical, sandbox_root)) {
        set_error(err, "Access denied: repoPath is outside the allowed sandbox root");
        return false;
    }
    return true;
}

bool VcsRepo::is_safe_relative_path(const fs::path& repo_root,
                                    const std::string& rel_path,
                                    std::string& out_posix,
                                    fs::path& out_abs,
                                    std::string* err) {
    if (rel_path.empty()) {
        set_error(err, "Relative path cannot be empty");
        return false;
    }
    if (has_parent_traversal(rel_path)) {
        set_error(err, "Path traversal ('..') is not allowed: " + rel_path);
        return false;
    }

    fs::path p(rel_path);
    if (p.is_absolute() || p.has_root_name() || rel_path.find(':') != std::string::npos) {
        set_error(err, "Absolute paths are not allowed: " + rel_path);
        return false;
    }

    out_abs = repo_root / p;
    if (!path_is_within(out_abs, repo_root)) {
        set_error(err, "Path escapes repository root: " + rel_path);
        return false;
    }

    out_posix = p.generic_u8string();
    while (out_posix.rfind("./", 0) == 0) {
        out_posix = out_posix.substr(2);
    }
    return true;
}

bool VcsRepo::is_valid_branch_name(const std::string& name) {
    if (name.empty() || name.size() > 128) return false;
    if (name.front() == '/' || name.back() == '/' || name.front() == '.' || name.back() == '.') return false;
    if (name.find("..") != std::string::npos || name.find("//") != std::string::npos) return false;
    if (name == "WORKTREE" || name == "HEAD") return false;
    for (unsigned char c : name) {
        if (c <= 0x20 || c == 0x7F || c == '\\' || c == ':' || c == '*' || c == '?' || c == '[' || c == '~' || c == '^') {
            return false;
        }
    }
    return true;
}

bool VcsRepo::init(const fs::path& repo_path,
                   const std::string& default_branch,
                   std::string& out_branch,
                   std::string* err) {
    std::string branch = default_branch.empty() ? "main" : default_branch;
    if (!is_valid_branch_name(branch)) {
        set_error(err, "Invalid branch name: " + branch);
        return false;
    }

    std::error_code ec;
    fs::create_directories(repo_path, ec);
    if (ec) {
        set_error(err, "Failed to create repository directory: " + ec.message());
        return false;
    }

    ObjectStore store(repo_path);
    if (!store.init(err)) return false;

    RepoDb db;
    if (!db.open(repo_path / ".graft-vcs" / "repo.sqlite", err)) return false;
    if (!db.init_schema(branch, err)) return false;

    out_branch = branch;
    return true;
}

bool VcsRepo::commit(const fs::path& repo_path,
                     const std::string& message,
                     const std::string& author,
                     const std::vector<std::string>& paths,
                     CommitMeta& out_commit,
                     int& out_files_changed,
                     const ProgressFn& progress,
                     std::string* err) {
    if (message.empty()) {
        set_error(err, "Commit message is required");
        return false;
    }

    ObjectStore store(repo_path);
    RepoDb db;
    if (!open_existing_repo(repo_path, store, db, err)) return false;

    std::string head_ref;
    bool is_branch = false;
    std::string parent_id;
    if (!get_head_branch_and_commit(db, head_ref, is_branch, parent_id, err)) return false;

    std::vector<std::pair<std::string, fs::path>> files;
    if (!collect_worktree_files(repo_path, paths, files, err)) return false;

    std::vector<TreeEntry> entries;
    entries.reserve(files.size());
    for (size_t i = 0; i < files.size(); ++i) {
        const auto& [posix, abs] = files[i];
        std::string hash;
        uint64_t size_bytes = 0;
        if (!store.put_file(abs, hash, &size_bytes, err)) {
            return false;
        }
        entries.push_back(TreeEntry{posix, hash, size_bytes, 0100644});
        if (progress) {
            progress(i + 1, files.size(), posix);
        }
    }

    std::vector<TreeEntry> parent_entries;
    if (!parent_id.empty()) {
        CommitMeta parent_commit;
        if (db.get_commit(parent_id, parent_commit)) {
            db.get_tree(parent_commit.tree_id, parent_entries);
        }
    }
    out_files_changed = count_tree_diff(parent_entries, entries);

    const std::string tree_id = RepoDb::compute_tree_id(entries);
    if (!db.put_tree(tree_id, entries, err)) return false;

    const int64_t ts = now_ms();
    const std::string branch_name = is_branch ? head_ref : "detached";
    CommitMeta commit_meta;
    commit_meta.tree_id = tree_id;
    commit_meta.parent_id = parent_id;
    commit_meta.branch = branch_name;
    commit_meta.author = author.empty() ? "graft-user" : author;
    commit_meta.message = message;
    commit_meta.created_at_ms = ts;
    commit_meta.id = RepoDb::compute_commit_id(tree_id, parent_id, message, ts);

    if (!db.create_commit(commit_meta, is_branch, err)) return false;
    if (!is_branch) {
        if (!db.set_head_ref(commit_meta.id, err)) return false;
    }

    out_commit = std::move(commit_meta);
    return true;
}

bool VcsRepo::log(const fs::path& repo_path,
                  const std::string& branch,
                  int limit,
                  int offset,
                  std::vector<CommitMeta>& out_commits,
                  std::string* err) {
    ObjectStore store(repo_path);
    RepoDb db;
    if (!open_existing_repo(repo_path, store, db, err)) return false;

    return db.list_commits(branch, limit, offset, out_commits, err);
}

bool VcsRepo::checkout(const fs::path& repo_path,
                       const std::string& target,
                       bool create_backup,
                       std::string& out_head,
                       int& out_restored_files,
                       std::string& out_backup_branch,
                       std::string* err) {
    out_restored_files = 0;
    out_backup_branch.clear();

    ObjectStore store(repo_path);
    RepoDb db;
    if (!open_existing_repo(repo_path, store, db, err)) return false;

    std::string head_ref;
    bool head_is_branch = false;
    std::string prev_commit_id;
    if (!get_head_branch_and_commit(db, head_ref, head_is_branch, prev_commit_id, err)) return false;

    std::string target_commit_id;
    if (!resolve_commit_ref(db, target, target_commit_id, err)) return false;

    // Determine whether target is a named branch or a raw commit id.
    BranchInfo target_branch_info;
    const bool target_is_branch = db.get_branch(target, target_branch_info);

    if (create_backup) {
        std::vector<std::pair<std::string, fs::path>> current_files;
        if (collect_worktree_files(repo_path, {}, current_files, nullptr) && !current_files.empty()) {
            std::string short_id = target_commit_id.empty() ? "empty" : target_commit_id.substr(0, 7);
            std::string backup_name = "backup/pre-rollback-" + short_id + "-" + std::to_string(now_ms());

            std::vector<TreeEntry> backup_entries;
            backup_entries.reserve(current_files.size());
            bool backup_ok = true;
            for (const auto& [posix, abs] : current_files) {
                std::string hash;
                uint64_t size_bytes = 0;
                if (!store.put_file(abs, hash, &size_bytes, err)) {
                    backup_ok = false;
                    break;
                }
                backup_entries.push_back(TreeEntry{posix, hash, size_bytes, 0100644});
            }
            if (!backup_ok) return false;

            const std::string backup_tree_id = RepoDb::compute_tree_id(backup_entries);
            if (!db.put_tree(backup_tree_id, backup_entries, err)) return false;

            const int64_t ts = now_ms();
            CommitMeta backup_commit;
            backup_commit.tree_id = backup_tree_id;
            backup_commit.parent_id = prev_commit_id;
            backup_commit.branch = backup_name;
            backup_commit.author = "graft-vcs";
            backup_commit.message = "Automatic backup before checkout to " + target;
            backup_commit.created_at_ms = ts;
            backup_commit.id = RepoDb::compute_commit_id(backup_tree_id, prev_commit_id, backup_commit.message, ts);

            if (!db.create_commit(backup_commit, true, err)) return false;
            out_backup_branch = backup_name;
        }
    }

    if (!restore_tree_to_worktree(repo_path, store, db, prev_commit_id, target_commit_id, out_restored_files, err)) {
        return false;
    }

    out_head = target_is_branch ? target : target_commit_id;
    return db.set_head_ref(out_head, err);
}

bool VcsRepo::branch_list(const fs::path& repo_path,
                          std::vector<BranchInfo>& out_branches,
                          std::string& out_current,
                          std::string* err) {
    ObjectStore store(repo_path);
    RepoDb db;
    if (!open_existing_repo(repo_path, store, db, err)) return false;

    if (!db.get_head_ref(out_current, err)) return false;
    return db.list_branches(out_branches, err);
}

bool VcsRepo::branch_create(const fs::path& repo_path,
                            const std::string& name,
                            const std::string& from_ref,
                            std::string& out_head_id,
                            std::string* err) {
    if (!is_valid_branch_name(name)) {
        set_error(err, "Invalid branch name: " + name);
        return false;
    }

    ObjectStore store(repo_path);
    RepoDb db;
    if (!open_existing_repo(repo_path, store, db, err)) return false;

    if (!from_ref.empty()) {
        if (!resolve_commit_ref(db, from_ref, out_head_id, err)) return false;
    } else {
        std::string head_ref;
        bool is_branch = false;
        if (!get_head_branch_and_commit(db, head_ref, is_branch, out_head_id, err)) return false;
    }

    return db.create_branch(name, out_head_id, now_ms(), err);
}

bool VcsRepo::branch_delete(const fs::path& repo_path,
                            const std::string& name,
                            std::string* err) {
    ObjectStore store(repo_path);
    RepoDb db;
    if (!open_existing_repo(repo_path, store, db, err)) return false;

    std::string head_ref;
    if (!db.get_head_ref(head_ref, err)) return false;
    if (head_ref == name) {
        set_error(err, "Cannot delete currently checked-out branch: " + name);
        return false;
    }

    return db.delete_branch(name, err);
}

bool VcsRepo::branch_switch(const fs::path& repo_path,
                            const std::string& name,
                            int& out_restored_files,
                            std::string* err) {
    ObjectStore store(repo_path);
    RepoDb db;
    if (!open_existing_repo(repo_path, store, db, err)) return false;

    BranchInfo target_branch;
    if (!db.get_branch(name, target_branch, err)) return false;

    std::string head_ref;
    bool is_branch = false;
    std::string prev_commit_id;
    if (!get_head_branch_and_commit(db, head_ref, is_branch, prev_commit_id, err)) return false;

    if (!restore_tree_to_worktree(repo_path, store, db, prev_commit_id, target_branch.head_id, out_restored_files, err)) {
        return false;
    }
    return db.set_head_ref(name, err);
}

bool VcsRepo::diff(const fs::path& repo_path,
                   const std::string& from_ref,
                   const std::string& to_ref,
                   const std::string& filter_path,
                   int context_lines,
                   DiffResult& out_diff,
                   std::string* err) {
    out_diff = DiffResult{};

    std::string safe_filter;
    if (!filter_path.empty()) {
        fs::path abs;
        if (!is_safe_relative_path(repo_path, filter_path, safe_filter, abs, err)) {
            return false;
        }
    }

    ObjectStore store(repo_path);
    RepoDb db;
    if (!open_existing_repo(repo_path, store, db, err)) return false;

    std::string from_commit_id;
    if (!resolve_commit_ref(db, from_ref, from_commit_id, err)) return false;

    // Load "from" tree blobs.
    std::unordered_map<std::string, std::string> from_map;
    if (!from_commit_id.empty()) {
        CommitMeta from_commit;
        if (!db.get_commit(from_commit_id, from_commit, err)) return false;
        std::vector<TreeEntry> from_entries;
        if (!db.get_tree(from_commit.tree_id, from_entries, err)) return false;
        for (const auto& e : from_entries) {
            if (safe_filter.empty() || e.path == safe_filter) {
                from_map[e.path] = e.blob_hash;
            }
        }
    }

    const bool compare_worktree = to_ref.empty() || to_ref == "WORKTREE";
    std::unordered_map<std::string, fs::path> worktree_map;
    std::unordered_map<std::string, std::string> to_map;

    if (compare_worktree) {
        std::vector<std::pair<std::string, fs::path>> files;
        std::vector<std::string> requested;
        if (!safe_filter.empty()) {
            std::error_code ec;
            if (fs::is_regular_file(repo_path / safe_filter, ec)) {
                requested.push_back(safe_filter);
            }
        }
        if (safe_filter.empty() || !requested.empty()) {
            if (!collect_worktree_files(repo_path, requested, files, err)) return false;
            for (const auto& [posix, abs] : files) {
                worktree_map[posix] = abs;
            }
        }
    } else {
        std::string to_commit_id;
        if (!resolve_commit_ref(db, to_ref, to_commit_id, err)) return false;
        if (!to_commit_id.empty()) {
            CommitMeta to_commit;
            if (!db.get_commit(to_commit_id, to_commit, err)) return false;
            std::vector<TreeEntry> to_entries;
            if (!db.get_tree(to_commit.tree_id, to_entries, err)) return false;
            for (const auto& e : to_entries) {
                if (safe_filter.empty() || e.path == safe_filter) {
                    to_map[e.path] = e.blob_hash;
                }
            }
        }
    }

    std::unordered_set<std::string> path_set;
    for (const auto& [p, _] : from_map) path_set.insert(p);
    if (compare_worktree) {
        for (const auto& [p, _] : worktree_map) path_set.insert(p);
    } else {
        for (const auto& [p, _] : to_map) path_set.insert(p);
    }

    std::vector<std::string> sorted_paths(path_set.begin(), path_set.end());
    std::sort(sorted_paths.begin(), sorted_paths.end());

    std::string combined;
    for (const auto& path : sorted_paths) {
        std::vector<uint8_t> old_bytes;
        std::vector<uint8_t> new_bytes;

        auto from_it = from_map.find(path);
        if (compare_worktree) {
            auto wt_it = worktree_map.find(path);
            if (wt_it != worktree_map.end()) {
                std::error_code ec;
                uint64_t fsize = fs::file_size(wt_it->second, ec);
                if (ec || fsize > kMaxBlobSizeBytes) {
                    set_error(err, "Cannot diff file (size limit or stat error): " + path);
                    return false;
                }
                new_bytes.resize(static_cast<size_t>(fsize));
                if (fsize > 0) {
                    std::ifstream in(wt_it->second, std::ios::binary);
                    if (!in.is_open()) {
                        set_error(err, "Failed to open worktree file: " + path);
                        return false;
                    }
                    in.read(reinterpret_cast<char*>(new_bytes.data()), static_cast<std::streamsize>(fsize));
                }
            }
            if (from_it != from_map.end()) {
                if (!store.get_blob(from_it->second, old_bytes, err)) return false;
            }
        } else {
            auto to_it = to_map.find(path);
            // Skip identical blobs without decompressing either side!
            if (from_it != from_map.end() && to_it != to_map.end() && from_it->second == to_it->second) {
                continue;
            }
            if (from_it != from_map.end()) {
                if (!store.get_blob(from_it->second, old_bytes, err)) return false;
            }
            if (to_it != to_map.end()) {
                if (!store.get_blob(to_it->second, new_bytes, err)) return false;
            }
        }

        DiffResult file_diff = DiffEngine::diff_bytes(path, old_bytes, new_bytes, context_lines);
        if (file_diff.files_changed > 0) {
            out_diff.files_changed += file_diff.files_changed;
            out_diff.hunks += file_diff.hunks;
            out_diff.additions += file_diff.additions;
            out_diff.deletions += file_diff.deletions;
            combined += file_diff.unified;
        }
    }

    out_diff.unified = std::move(combined);
    return true;
}

} // namespace vcs
} // namespace graft
