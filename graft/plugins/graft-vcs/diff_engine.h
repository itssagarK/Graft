#ifndef GRAFT_VCS_DIFF_ENGINE_H
#define GRAFT_VCS_DIFF_ENGINE_H

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace graft {
namespace vcs {

struct DiffResult {
    std::string unified;
    size_t files_changed = 0;
    size_t hunks         = 0;
    size_t additions     = 0;
    size_t deletions     = 0;
};

/**
 * Generates standard unified diffs with binary guards and an O(n) fallback
 * for large files so multi-megabyte diffs stay fast and bounded in memory.
 */
class DiffEngine {
public:
    static bool is_binary(const std::vector<uint8_t>& bytes);

    static DiffResult unified_diff(const std::string& path,
                                   const std::string& old_text,
                                   const std::string& new_text,
                                   int context_lines = 3);

    static DiffResult diff_bytes(const std::string& path,
                                 const std::vector<uint8_t>& old_bytes,
                                 const std::vector<uint8_t>& new_bytes,
                                 int context_lines = 3);
};

} // namespace vcs
} // namespace graft

#endif // GRAFT_VCS_DIFF_ENGINE_H
