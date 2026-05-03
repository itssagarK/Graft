#ifndef GRAFT_SANDBOX_H
#define GRAFT_SANDBOX_H

#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>

namespace graft {
namespace plugins {

/**
 * Plugin permission levels.
 */
enum class Permission {
    READ,
    WRITE,
    EXECUTE,
    NETWORK,
    ALL  // Wildcard — grants everything
};

/**
 * Sandbox enforces per-plugin permission checking.
 * Permissions are loaded from graft.config.json under the "permissions" key.
 */
class Sandbox {
public:
    static Sandbox& instance();

    /**
     * Load permissions from config.
     * @param permissions Map of plugin_name -> list of permission strings
     */
    void load_permissions(
        const std::unordered_map<std::string, std::vector<std::string>>& permissions);

    /**
     * Check if a plugin has a specific permission.
     */
    bool has_permission(const std::string& plugin_name, Permission perm) const;

    /**
     * Check if a plugin is allowed to call a specific method.
     * Methods like "fs.writeFile" require WRITE permission for the "fs" plugin.
     */
    bool is_method_allowed(const std::string& plugin_name,
                           const std::string& method) const;

    /**
     * Check if a path is within the sandbox for a plugin.
     */
    bool is_path_allowed(const std::string& plugin_name,
                         const std::string& path,
                         const std::string& app_root) const;

    /**
     * Grant a permission to a plugin (for dynamic registration).
     */
    void grant(const std::string& plugin_name, Permission perm);

    /**
     * Revoke a permission from a plugin.
     */
    void revoke(const std::string& plugin_name, Permission perm);

    /**
     * Get all permissions for a plugin.
     */
    std::vector<Permission> get_permissions(const std::string& plugin_name) const;

private:
    Sandbox() = default;
    Sandbox(const Sandbox&) = delete;
    Sandbox& operator=(const Sandbox&) = delete;

    Permission string_to_permission(const std::string& str) const;
    Permission method_to_permission(const std::string& method) const;

    std::unordered_map<std::string, std::unordered_set<Permission>> permissions_;
};

} // namespace plugins
} // namespace graft

// Hash specialization for Permission enum
namespace std {
    template<> struct hash<graft::plugins::Permission> {
        size_t operator()(graft::plugins::Permission p) const {
            return hash<int>()(static_cast<int>(p));
        }
    };
}

#endif
