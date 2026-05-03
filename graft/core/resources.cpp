#include "resources.h"
#include "logger.h"
#include "helpers.h"
#include <fstream>
#include <filesystem>

namespace graft {

Resources& Resources::instance() {
    static Resources instance;
    return instance;
}

void Resources::init(const std::string& app_path, const std::string& bundle_path) {
    app_path_ = helpers::normalize_path(app_path);

    if (!bundle_path.empty()) {
        bundle_path_ = bundle_path;
        // Check if bundle file exists
        std::ifstream bundle(bundle_path_, std::ios::binary);
        if (bundle.is_open()) {
            bundled_ = true;
            GRAFT_LOG_INFO("Resource bundle loaded: " + bundle_path_);
            // TODO: Parse bundle index (header with file offsets)
            // For now, fall through to disk reads
            bundle.close();
        } else {
            GRAFT_LOG_WARN("Bundle file not found, using filesystem: " + bundle_path_);
        }
    }

    GRAFT_LOG_INFO("Resources initialized from: " + app_path_);
}

std::string Resources::read(const std::string& relative_path) const {
    // Normalize and validate path
    std::string normalized = helpers::normalize_path(relative_path);

    // Security: prevent path traversal
    if (normalized.find("..") != std::string::npos) {
        GRAFT_LOG_ERROR("Path traversal attempt blocked: " + relative_path);
        return "";
    }

    // Try bundle first
    if (bundled_) {
        std::string content = read_from_bundle(normalized);
        if (!content.empty()) return content;
    }

    // Fall back to filesystem
    std::string full_path = helpers::join_path(app_path_, normalized);

    // Verify the resolved path is within app_path_
    if (!helpers::is_path_within(full_path, app_path_)) {
        GRAFT_LOG_ERROR("Path traversal attempt blocked: " + full_path);
        return "";
    }

    return read_from_disk(full_path);
}

bool Resources::exists(const std::string& relative_path) const {
    std::string normalized = helpers::normalize_path(relative_path);

    if (normalized.find("..") != std::string::npos) return false;

    if (bundled_) {
        auto it = bundle_index_.find(normalized);
        if (it != bundle_index_.end()) return true;
    }

    std::string full_path = helpers::join_path(app_path_, normalized);
    if (!helpers::is_path_within(full_path, app_path_)) return false;

    return std::filesystem::exists(full_path);
}

bool Resources::is_bundled() const {
    return bundled_;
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
    // TODO: Implement bundle extraction
    // For now, this is a placeholder for the production resource bundling system
    auto it = bundle_index_.find(relative_path);
    if (it == bundle_index_.end()) return "";

    std::ifstream bundle(bundle_path_, std::ios::binary);
    if (!bundle.is_open()) return "";

    bundle.seekg(static_cast<std::streamoff>(it->second.first));
    std::string content(it->second.second, '\0');
    bundle.read(&content[0], static_cast<std::streamsize>(it->second.second));
    return content;
}

} // namespace graft
