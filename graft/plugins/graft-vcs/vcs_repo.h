#ifndef GRAFT_VCS_REPO_H
#define GRAFT_VCS_REPO_H

#include "vcs_types.h"
#include "diff_engine.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

namespace graft {
namespace vcs {

using ProgressFn = std::function<void(size_t current, size_t total, const std::string& path)>;

/**
 * High-level repository operations built on ObjectStore + RepoDb.
 * Enforces strict sandbox containment for repo paths, relative file paths, and branch names.
 */
class VcsRepo {
public:
    static bool is_safe_repo_path(const std::filesystem::path& repo_path,
                                  const std::filesystem::path& sandbox_root,
                                  std::filesystem::path& out_canonical,
                                  std::string* err = nullptr);

    static bool is_safe_relative_path(const std::filesystem::path& repo_root,
                                      const std::string& rel_path,
                                      std::string& out_posix,
                                      std::filesystem::path& out_abs,
                                      std::string* err = nullptr);

    static bool is_valid_branch_name(const std::string& name);

    static bool init(const std::filesystem::path& repo_path,
                     const std::string& default_branch,
                     std::string& out_branch,
                     std::string* err = nullptr);

    static bool commit(const std::filesystem::path& repo_path,
                       const std::string& message,
                       const std::string& author,
                       const std::vector<std::string>& paths,
                       CommitMeta& out_commit,
                       int& out_files_changed,
                       const ProgressFn& progress = nullptr,
                       std::string* err = nullptr);

    static bool log(const std::filesystem::path& repo_path,
                    const std::string& branch,
                    int limit,
                    int offset,
                    std::vector<CommitMeta>& out_commits,
                    std::string* err = nullptr);

    static bool checkout(const std::filesystem::path& repo_path,
                         const std::string& target,
                         bool create_backup,
                         std::string& out_head,
                         int& out_restored_files,
                         std::string& out_backup_branch,
                         std::string* err = nullptr);

    static bool branch_list(const std::filesystem::path& repo_path,
                            std::vector<BranchInfo>& out_branches,
                            std::string& out_current,
                            std::string* err = nullptr);

    static bool branch_create(const std::filesystem::path& repo_path,
                              const std::string& name,
                              const std::string& from_ref,
                              std::string& out_head_id,
                              std::string* err = nullptr);

    static bool branch_delete(const std::filesystem::path& repo_path,
                              const std::string& name,
                              std::string* err = nullptr);

    static bool branch_switch(const std::filesystem::path& repo_path,
                              const std::string& name,
                              int& out_restored_files,
                              std::string* err = nullptr);

    static bool diff(const std::filesystem::path& repo_path,
                     const std::string& from_ref,
                     const std::string& to_ref,
                     const std::string& filter_path,
                     int context_lines,
                     DiffResult& out_diff,
                     std::string* err = nullptr);
};

} // namespace vcs
} // namespace graft

#endif // GRAFT_VCS_REPO_H
