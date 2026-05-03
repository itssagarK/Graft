#ifndef GRAFT_RESOURCES_H
#define GRAFT_RESOURCES_H

#include <string>
#include <vector>
#include <unordered_map>

namespace graft {

/**
 * Manages asset loading for the Graft framework.
 * In development mode, assets are read from the physical filesystem.
 * In production mode, assets are loaded from a bundled .graft resource file.
 */
class Resources {
public:
    static Resources& instance();

    /**
     * Initialize resource loading.
     * @param app_path The base application directory
     * @param bundle_path Optional path to a .graft resource bundle
     */
    void init(const std::string& app_path, const std::string& bundle_path = "");

    /**
     * Read a resource by its relative path.
     * Checks bundle first (if loaded), then falls back to filesystem.
     */
    std::string read(const std::string& relative_path) const;

    /**
     * Check if a resource exists.
     */
    bool exists(const std::string& relative_path) const;

    /**
     * Check if running from a bundle.
     */
    bool is_bundled() const;

    /**
     * Get the base application path.
     */
    const std::string& get_app_path() const;

private:
    Resources() = default;
    Resources(const Resources&) = delete;
    Resources& operator=(const Resources&) = delete;

    std::string read_from_disk(const std::string& full_path) const;
    std::string read_from_bundle(const std::string& relative_path) const;

    std::string app_path_;
    std::string bundle_path_;
    bool bundled_ = false;
    // In production, this would hold a map of bundled file offsets
    std::unordered_map<std::string, std::pair<size_t, size_t>> bundle_index_;
};

} // namespace graft

#endif
