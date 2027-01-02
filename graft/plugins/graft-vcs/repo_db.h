#ifndef GRAFT_VCS_REPO_DB_H
#define GRAFT_VCS_REPO_DB_H

#include "vcs_types.h"
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct sqlite3;

namespace graft {
namespace vcs {

/**
 * SQLite-backed metadata store (<repo_root>/.graft-vcs/repo.sqlite).
 * Stores branches, commits, tree entries, HEAD ref, and schema version in WAL mode.
 */
class RepoDb {
public:
    RepoDb() = default;
    ~RepoDb();

    RepoDb(const RepoDb&) = delete;
    RepoDb& operator=(const RepoDb&) = delete;

    bool open(const std::filesystem::path& db_path, std::string* err = nullptr);
    void close();
    bool is_open() const { return db_ != nullptr; }

    bool init_schema(const std::string& default_branch = "main", std::string* err = nullptr);

    // Trees
    bool put_tree(const std::string& tree_id,
                  const std::vector<TreeEntry>& entries,
                  std::string* err = nullptr);
    bool get_tree(const std::string& tree_id,
                  std::vector<TreeEntry>& out_entries,
                  std::string* err = nullptr) const;

    // Commits
    bool create_commit(const CommitMeta& commit,
                       bool update_branch_head = true,
                       std::string* err = nullptr);
    bool get_commit(const std::string& commit_id,
                    CommitMeta& out_commit,
                    std::string* err = nullptr) const;
    bool list_commits(const std::string& branch,
                      int limit,
                      int offset,
                      std::vector<CommitMeta>& out_commits,
                      std::string* err = nullptr) const;

    // Branches
    bool create_branch(const std::string& name,
                       const std::string& head_id,
                       int64_t updated_at_ms,
                       std::string* err = nullptr);
    bool delete_branch(const std::string& name, std::string* err = nullptr);
    bool get_branch(const std::string& name,
                    BranchInfo& out_branch,
                    std::string* err = nullptr) const;
    bool set_branch_head(const std::string& name,
                         const std::string& head_id,
                         int64_t updated_at_ms,
                         std::string* err = nullptr);
    bool list_branches(std::vector<BranchInfo>& out_branches,
                       std::string* err = nullptr) const;

    // Meta / HEAD
    bool set_meta(const std::string& key, const std::string& value, std::string* err = nullptr);
    bool get_meta(const std::string& key, std::string& out_value, std::string* err = nullptr) const;
    bool set_head_ref(const std::string& head_ref, std::string* err = nullptr);
    bool get_head_ref(std::string& out_head_ref, std::string* err = nullptr) const;

    // Deterministic ID generators
    static std::string compute_tree_id(std::vector<TreeEntry> entries);
    static std::string compute_commit_id(const std::string& tree_id,
                                         const std::string& parent_id,
                                         const std::string& message,
                                         int64_t created_at_ms);

private:
    bool exec_sql(const char* sql, std::string* err) const;

    sqlite3* db_ = nullptr;
};

} // namespace vcs
} // namespace graft

#endif // GRAFT_VCS_REPO_DB_H
