#include "permission.h"
#include "../core/logger.h"
#include "../core/helpers.h"

namespace graft {
namespace auth {

PermissionManager& PermissionManager::instance() {
    static PermissionManager instance;
    return instance;
}

PermissionManager::PermissionManager() : allow_all_(true), enabled_(false) {}

void PermissionManager::load(
    const std::unordered_map<std::string, std::vector<std::string>>& allowed) {

    allowed_methods_.clear();
    allowed_patterns_.clear();
    enabled_ = true;
    allow_all_ = false;

    for (const auto& [ns, methods] : allowed) {
        for (const auto& method : methods) {
            if (method == "*") {
                allowed_patterns_.push_back(ns + ".*");
            } else {
                allowed_methods_.insert(ns + "." + method);
            }
        }
    }

    GRAFT_LOG_INFO("Permission manager loaded with " +
                   std::to_string(allowed_methods_.size()) + " explicit methods and " +
                   std::to_string(allowed_patterns_.size()) + " patterns");
}

void PermissionManager::load_patterns(const std::vector<std::string>& patterns) {
    allowed_patterns_.clear();
    enabled_ = true;
    allow_all_ = false;

    for (const auto& pattern : patterns) {
        if (pattern == "*") {
            allow_all_ = true;
            return;
        }
        allowed_patterns_.push_back(pattern);
    }
}

bool PermissionManager::is_allowed(const std::string& method) const {
    if (!enabled_ || allow_all_) return true;

    // Check exact match
    if (allowed_methods_.count(method) > 0) return true;

    // Check patterns
    for (const auto& pattern : allowed_patterns_) {
        if (matches_pattern(method, pattern)) return true;
    }

    GRAFT_LOG_WARN("Permission denied for method: " + method);
    return false;
}

void PermissionManager::allow(const std::string& method) {
    allowed_methods_.insert(method);
}

void PermissionManager::deny(const std::string& method) {
    allowed_methods_.erase(method);
}

void PermissionManager::allow_all() {
    allow_all_ = true;
}

bool PermissionManager::is_enabled() const {
    return enabled_;
}

bool PermissionManager::matches_pattern(const std::string& method,
                                         const std::string& pattern) const {
    // Handle "namespace.*" patterns
    if (helpers::ends_with(pattern, ".*")) {
        std::string ns = pattern.substr(0, pattern.size() - 2);
        return helpers::starts_with(method, ns + ".");
    }

    // Handle exact match
    return method == pattern;
}

} // namespace auth
} // namespace graft
