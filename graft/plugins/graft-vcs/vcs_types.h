#ifndef GRAFT_VCS_TYPES_H
#define GRAFT_VCS_TYPES_H

#include <cstdint>
#include <string>

namespace graft {
namespace vcs {

constexpr uint64_t kMaxBlobSizeBytes = 64ULL * 1024ULL * 1024ULL; // 64 MiB safety cap
constexpr int      kSchemaVersion    = 1;

struct ObjectId {
    std::string sha256; // 64 lowercase hex characters

    bool empty() const { return sha256.empty(); }
    bool operator==(const ObjectId& other) const { return sha256 == other.sha256; }
    bool operator!=(const ObjectId& other) const { return sha256 != other.sha256; }
};

struct TreeEntry {
    std::string path;       // normalized relative POSIX path
    std::string blob_hash;  // ObjectId.sha256
    uint64_t    size_bytes = 0;
    uint32_t    mode       = 0100644; // 0100644 regular file, 0100755 executable
};

struct CommitMeta {
    std::string id;         // sha256(tree_id + "\n" + parent_id + "\n" + message + "\n" + created_at_ms)
    std::string tree_id;
    std::string parent_id;  // empty for root commit
    std::string branch;
    std::string author;
    std::string message;
    int64_t     created_at_ms = 0;
};

struct BranchInfo {
    std::string name;
    std::string head_id;    // empty when branch has no commits yet
    int64_t     updated_at_ms = 0;
};

} // namespace vcs
} // namespace graft

#endif // GRAFT_VCS_TYPES_H
