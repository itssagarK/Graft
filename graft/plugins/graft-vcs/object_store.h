#ifndef GRAFT_VCS_OBJECT_STORE_H
#define GRAFT_VCS_OBJECT_STORE_H

#include "vcs_types.h"
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace graft {
namespace vcs {

/**
 * Content-addressed blob storage under <repo_root>/.graft-vcs/objects/<ab>/<cdef...>.
 * Blobs are hashed with SHA-256 (Windows CNG), compressed with zlib (miniz),
 * and written atomically via temp-file + rename.
 */
class ObjectStore {
public:
    explicit ObjectStore(std::filesystem::path repo_root);

    bool init(std::string* err = nullptr);

    bool put_blob(const std::vector<uint8_t>& raw,
                  std::string& out_hash,
                  std::string* err = nullptr);

    bool put_blob(const uint8_t* data,
                  size_t size,
                  std::string& out_hash,
                  std::string* err = nullptr);

    bool put_file(const std::filesystem::path& file_path,
                  std::string& out_hash,
                  uint64_t* out_size = nullptr,
                  std::string* err = nullptr);

    bool get_blob(const std::string& hash,
                  std::vector<uint8_t>& out_raw,
                  std::string* err = nullptr) const;

    bool exists(const std::string& hash) const;

    std::filesystem::path object_path(const std::string& hash) const;
    const std::filesystem::path& objects_dir() const { return objects_dir_; }
    const std::filesystem::path& vcs_dir() const { return vcs_dir_; }

    static std::string compute_sha256(const uint8_t* data, size_t size);
    static std::string compute_sha256(const std::string& text);
    static bool is_valid_object_id(const std::string& hash);

private:
    std::filesystem::path repo_root_;
    std::filesystem::path vcs_dir_;
    std::filesystem::path objects_dir_;
};

} // namespace vcs
} // namespace graft

#endif // GRAFT_VCS_OBJECT_STORE_H
