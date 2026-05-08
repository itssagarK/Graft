#ifndef GRAFT_UPDATER_H
#define GRAFT_UPDATER_H

#include <string>
#include <functional>
#include <vector>

namespace graft {
namespace updater {

/**
 * @brief Represents an update manifest.
 */
struct UpdateManifest {
    std::string version;
    std::string url;
    std::string notes;
    size_t size = 0;
    std::string hash;
};

/**
 * @brief Callback for download progress.
 */
using DownloadProgressCallback = std::function<void(size_t downloaded, size_t total)>;

/**
 * @brief Checks for updates by fetching a JSON manifest from a URL.
 * @param url The manifest URL.
 * @return The update manifest, or an empty object if no update/error.
 */
UpdateManifest check_for_update(const std::string& url);

/**
 * @brief Downloads a file from a URL to a local destination.
 * @param url The file URL.
 * @param dest_path Local destination path.
 * @param progress Optional progress callback.
 * @return True if successful.
 */
bool download_file(const std::string& url, const std::string& dest_path, DownloadProgressCallback progress = nullptr);

/**
 * @brief Launches the sidecar updater and exits the current process.
 * @param sidecar_path Path to graft-updater.exe.
 * @param temp_file Path to the downloaded new executable.
 * @param target_file Path to the current executable to be replaced.
 */
void apply_and_restart(const std::string& sidecar_path, const std::string& temp_file, const std::string& target_file);

} // namespace updater
} // namespace graft

#endif // GRAFT_UPDATER_H
