#include "resources.h"
#include "logger.h"
#include "helpers.h"
#include <fstream>
#include <filesystem>
#include <algorithm>

namespace graft {

Resources& Resources::instance() {
    static Resources instance;
    return instance;
}

void Resources::init(const std::string& app_path, const std::string& bundle_path) {
    app_path_ = helpers::normalize_path(app_path);

    if (!bundle_path.empty()) {
        bundle_path_ = bundle_path;
        std::ifstream bundle(bundle_path_, std::ios::binary);
        if (bundle.is_open()) {
            bundled_ = true;
            GLOG_INFO("Resource bundle loaded: " + bundle_path_);
            bundle.close();
        } else {
            GLOG_WARN("Bundle file not found, using filesystem: " + bundle_path_);
        }
    }

    GLOG_INFO("Resources initialized. VFS count: " + std::to_string(embedded::g_embedded_files_count));
}

std::string Resources::read(const std::string& relative_path) const {
    std::string normalized = helpers::normalize_path(relative_path);

    if (normalized.find("..") != std::string::npos) {
        GLOG_ERROR("Path traversal attempt blocked: " + relative_path);
        return "";
    }

    // 1. SMART DISK LOOKUP (Order: Raw -> assets/ -> app/)
    std::vector<std::string> disk_tries = {
        normalized,
        "assets/" + normalized,
        "app/" + normalized,
        "assets/app/" + normalized
    };

    for (const auto& try_path : disk_tries) {
        std::string full_path = helpers::join_path(app_path_, try_path);
        if (helpers::is_path_within(full_path, app_path_)) {
            std::string disk_content = read_from_disk(full_path);
            if (!disk_content.empty()) {
                // GLOG_INFO("VFS Success (Disk): " + try_path);
                return disk_content;
            }
        }
    }

    // 2. Try RAW VFS lookup as fallback
    std::string vfs_content = read_from_vfs(relative_path);
    if (!vfs_content.empty()) return vfs_content;

    // 3. Try VFS with normalized path
    vfs_content = read_from_vfs(normalized);
    if (!vfs_content.empty()) return vfs_content;

    // 4. Try external bundle
    if (bundled_) {
        std::string content = read_from_bundle(normalized);
        if (!content.empty()) return content;
    }

    GLOG_WARN("Resource not found: " + normalized);
    return "";
}

bool Resources::exists(const std::string& relative_path) const {
    std::string normalized = helpers::normalize_path(relative_path);

    if (normalized.find("..") != std::string::npos) return false;

    // Check VFS
    for (size_t i = 0; i < embedded::g_embedded_files_count; ++i) {
        if (normalized == embedded::g_embedded_files[i].path) return true;
    }

    // Check Bundle
    if (bundled_) {
        auto it = bundle_index_.find(normalized);
        if (it != bundle_index_.end()) return true;
    }

    // Check Disk
    std::string full_path = helpers::join_path(app_path_, normalized);
    if (!helpers::is_path_within(full_path, app_path_)) return false;

    return std::filesystem::exists(full_path);
}

bool Resources::is_bundled() const {
    return bundled_ || (embedded::g_embedded_files_count > 0);
}

const std::string& Resources::get_app_path() const {
    return app_path_;
}

std::string Resources::read_from_disk(const std::string& full_path) const {
    std::ifstream file(full_path, std::ios::binary);
    if (!file.is_open()) return "";
    std::string content((std::istreambuf_iterator<char>(file)),
                        std::istreambuf_iterator<char>());
    return content;
}

std::string Resources::read_from_bundle(const std::string& relative_path) const {
    auto it = bundle_index_.find(relative_path);
    if (it == bundle_index_.end()) return "";

    std::ifstream bundle(bundle_path_, std::ios::binary);
    if (!bundle.is_open()) return "";

    bundle.seekg(static_cast<std::streamoff>(it->second.first));
    std::string content(it->second.second, '\0');
    bundle.read(&content[0], static_cast<std::streamsize>(it->second.second));
    return content;
}

std::string Resources::read_from_vfs(const std::string& relative_path) const {
    // 1. Try exact match
    for (size_t i = 0; i < embedded::g_embedded_files_count; ++i) {
        if (relative_path == embedded::g_embedded_files[i].path) {
            return std::string(reinterpret_cast<const char*>(embedded::g_embedded_files[i].data), embedded::g_embedded_files[i].size);
        }
    }

    // 2. Try prepending 'app/' if not present
    if (!helpers::starts_with(relative_path, "app/") && !helpers::starts_with(relative_path, "client/")) {
        std::string app_path = "app/" + relative_path;
        for (size_t i = 0; i < embedded::g_embedded_files_count; ++i) {
            if (app_path == embedded::g_embedded_files[i].path) {
                return std::string(reinterpret_cast<const char*>(embedded::g_embedded_files[i].data), embedded::g_embedded_files[i].size);
            }
        }
    }

    return "";
}

} // namespace graft
