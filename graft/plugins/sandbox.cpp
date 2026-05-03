#include "sandbox.h"
#include "../core/helpers.h"
#include "../core/logger.h"

namespace graft {
namespace plugins {

Sandbox& Sandbox::instance() {
    static Sandbox instance;
    return instance;
}

void Sandbox::load_permissions(
    const std::unordered_map<std::string, std::vector<std::string>>& permissions) {

    permissions_.clear();

    for (const auto& [plugin_name, perms] : permissions) {
        std::unordered_set<Permission> perm_set;
        for (const auto& p : perms) {
            Permission perm = string_to_permission(p);
            perm_set.insert(perm);
        }
        permissions_[plugin_name] = perm_set;
        GRAFT_LOG_INFO("Permissions loaded for plugin: " + plugin_name +
                       " (" + std::to_string(perms.size()) + " permissions)");
    }
}

bool Sandbox::has_permission(const std::string& plugin_name, Permission perm) const {
    auto it = permissions_.find(plugin_name);
    if (it == permissions_.end()) {
        // No permissions defined = deny by default
        return false;
    }

    const auto& perms = it->second;

    // Wildcard grants everything
    if (perms.count(Permission::ALL) > 0) return true;

    return perms.count(perm) > 0;
}

bool Sandbox::is_method_allowed(const std::string& plugin_name,
                                const std::string& method) const {
    Permission required = method_to_permission(method);
    return has_permission(plugin_name, required);
}

bool Sandbox::is_path_allowed(const std::string& plugin_name,
                              const std::string& path,
                              const std::string& app_root) const {
    // Check if the resolved path stays within the app root
    return helpers::is_path_within(path, app_root);
}

void Sandbox::grant(const std::string& plugin_name, Permission perm) {
    permissions_[plugin_name].insert(perm);
}

void Sandbox::revoke(const std::string& plugin_name, Permission perm) {
    auto it = permissions_.find(plugin_name);
    if (it != permissions_.end()) {
        it->second.erase(perm);
    }
}

std::vector<Permission> Sandbox::get_permissions(const std::string& plugin_name) const {
    auto it = permissions_.find(plugin_name);
    if (it == permissions_.end()) return {};
    return std::vector<Permission>(it->second.begin(), it->second.end());
}

Permission Sandbox::string_to_permission(const std::string& str) const {
    std::string lower = helpers::to_lower(str);
    if (lower == "read") return Permission::READ;
    if (lower == "write") return Permission::WRITE;
    if (lower == "execute") return Permission::EXECUTE;
    if (lower == "network") return Permission::NETWORK;
    if (lower == "*") return Permission::ALL;
    return Permission::READ; // Default to read-only
}

Permission Sandbox::method_to_permission(const std::string& method) const {
    // Map method names to required permissions
    std::string lower = helpers::to_lower(method);

    // Write operations
    if (lower.find("write") != std::string::npos ||
        lower.find("create") != std::string::npos ||
        lower.find("delete") != std::string::npos ||
        lower.find("remove") != std::string::npos ||
        lower.find("copy") != std::string::npos ||
        lower.find("move") != std::string::npos ||
        lower.find("set") != std::string::npos) {
        return Permission::WRITE;
    }

    // Execute operations
    if (lower.find("exec") != std::string::npos ||
        lower.find("spawn") != std::string::npos ||
        lower.find("run") != std::string::npos) {
        return Permission::EXECUTE;
    }

    // Network operations
    if (lower.find("fetch") != std::string::npos ||
        lower.find("request") != std::string::npos ||
        lower.find("download") != std::string::npos) {
        return Permission::NETWORK;
    }

    // Default: read
    return Permission::READ;
}

} // namespace plugins
} // namespace graft
