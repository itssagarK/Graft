#ifndef GRAFT_RESOURCES_H
#define GRAFT_RESOURCES_H

#include <string>
#include <vector>
#include <unordered_map>

namespace graft {

namespace embedded {
    struct EmbeddedFile {
        const char* path;
        const unsigned char* data;
        size_t size;
    };
    extern const EmbeddedFile g_embedded_files[];
    extern const size_t g_embedded_files_count;
}

/**
 * Manages asset loading for the Graft framework.
 * Supports loading from:
 * 1. Embedded C++ arrays (VFS) - High priority, fastest.
 * 2. External .graft bundle - Production fallback.
 * 3. Physical filesystem - Development/Local fallback.
 */
class Resources {
public:
    static Resources& instance();

    void init(const std::string& app_path, const std::string& bundle_path = "");

    std::string read(const std::string& relative_path) const;
    bool exists(const std::string& relative_path) const;
    bool is_bundled() const;
    const std::string& get_app_path() const;

private:
    Resources() = default;
    Resources(const Resources&) = delete;
    Resources& operator=(const Resources&) = delete;

    std::string read_from_disk(const std::string& full_path) const;
    std::string read_from_bundle(const std::string& relative_path) const;
    std::string read_from_vfs(const std::string& relative_path) const;

    std::string app_path_;
    std::string bundle_path_;
    bool bundled_ = false;
    std::unordered_map<std::string, std::pair<size_t, size_t>> bundle_index_;
};

} // namespace graft

#endif
