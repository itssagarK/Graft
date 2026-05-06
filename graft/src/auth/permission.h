#ifndef GRAFT_PERMISSION_H
#define GRAFT_PERMISSION_H

#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace graft {
namespace auth {

/**
 * Permission enforcement for API access.
 * Controls which native API methods the frontend is allowed to call.
 * Permissions are loaded from graft.config.json.
 */
class PermissionManager {
public:
    static PermissionManager& instance();

    /**
     * Load allowed methods from configuration.
     * @param allowed Map of namespace -> list of allowed methods
     */
    void load(const std::unordered_map<std::string, std::vector<std::string>>& allowed);

    /**
     * Load a flat list of allowed method patterns.
     * Supports wildcards like "fs.*", "window.*", "*"
     */
    void load_patterns(const std::vector<std::string>& patterns);

    /**
     * Check if a method is allowed.
     * @param method Full method name like "fs.readFile"
     * @return true if allowed
     */
    bool is_allowed(const std::string& method) const;

    /**
     * Explicitly allow a method.
     */
    void allow(const std::string& method);

    /**
     * Explicitly deny a method.
     */
    void deny(const std::string& method);

    /**
     * Allow all methods (disables permission checking).
     */
    void allow_all();

    /**
     * Check if permission checking is enabled.
     */
    bool is_enabled() const;

private:
    PermissionManager();
    PermissionManager(const PermissionManager&) = delete;
    PermissionManager& operator=(const PermissionManager&) = delete;

    bool matches_pattern(const std::string& method, const std::string& pattern) const;

    std::unordered_set<std::string> allowed_methods_;
    std::vector<std::string> allowed_patterns_;
    bool allow_all_ = true;  // Default: allow all (for dev mode)
    bool enabled_ = false;
};

} // namespace auth
} // namespace graft

#endif
