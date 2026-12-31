#include "hot_reload.h"
#include "loader.h"
#include "../core/logger.h"
#include "../core/helpers.h"
#include <windows.h>
#include <thread>
#include <map>
#include <queue>

namespace graft {
namespace plugins {

struct HotReload::Impl {
    std::string watch_dir;
    HANDLE directory_handle = INVALID_HANDLE_VALUE;
    HANDLE stop_event = nullptr;
    std::thread watch_thread;
    ChangeCallback callback;
    std::map<std::string, FILETIME> last_times;
    std::mutex mutex;
};

HotReload::HotReload() : impl_(std::make_unique<Impl>()) {}

HotReload::~HotReload() {
    stop_watching();
}

HotReload& HotReload::instance() {
    static HotReload instance;
    return instance;
}

void HotReload::start_watching(const std::string& plugin_dir) {
    if (impl_->directory_handle != INVALID_HANDLE_VALUE) {
        GLOG_WARN("Already watching: " + plugin_dir);
        return;
    }

    impl_->watch_dir = plugin_dir;
    impl_->stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    std::wstring wdir = helpers::utf8_to_wide(plugin_dir);
    impl_->directory_handle = CreateFileW(
        wdir.c_str(),
        FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
        nullptr
    );

    if (impl_->directory_handle == INVALID_HANDLE_VALUE) {
        GLOG_ERROR("Failed to watch directory: " + plugin_dir);
        return;
    }

    impl_->watch_thread = std::thread([this]() {
        const DWORD buffer_size = 65536;
        std::vector<uint8_t> buffer(buffer_size);
        OVERLAPPED overlap = {};
        overlap.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

        while (true) {
            DWORD bytes_returned = 0;
            BOOL result = ReadDirectoryChangesW(
                impl_->directory_handle,
                buffer.data(),
                buffer_size,
                FALSE,
                FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME,
                &bytes_returned,
                &overlap,
                nullptr
            );

            if (!result) {
                GLOG_ERROR("ReadDirectoryChangesW failed: " + std::to_string(GetLastError()));
                break;
            }

            HANDLE events[2] = { impl_->stop_event, overlap.hEvent };
            DWORD wait = WaitForMultipleObjects(2, events, FALSE, INFINITE);

            if (wait == WAIT_OBJECT_0) {
                break; // Stop requested
            }

            if (wait == WAIT_OBJECT_0 + 1) {
                GetOverlappedResult(impl_->directory_handle, &overlap, &bytes_returned, FALSE);

                if (bytes_returned > 0) {
                    // Use the correct Win32 struct: FILE_NOTIFY_INFORMATION
                    FILE_NOTIFY_INFORMATION* notify =
                        reinterpret_cast<FILE_NOTIFY_INFORMATION*>(buffer.data());

                    while (notify) {
                        // FileName is a WCHAR array, FileNameLength is in bytes
                        std::wstring wname(notify->FileName,
                            notify->FileNameLength / sizeof(WCHAR));
                        std::string filename = helpers::wide_to_utf8(wname);

                        // Check if it's a .dll file
                        if (helpers::ends_with(helpers::to_lower(filename), ".dll")) {
                            // Debounce: check modification, creation, or atomic rename completion
                            if (notify->Action == FILE_ACTION_MODIFIED ||
                                notify->Action == FILE_ACTION_ADDED ||
                                notify->Action == FILE_ACTION_RENAMED_NEW_NAME) {
                                
                                std::lock_guard<std::mutex> lock(impl_->mutex);

                                auto& loader = PluginLoader::instance();
                                // Resolve registered plugin name from DLL filename (e.g. graft-fs.dll -> fs)
                                std::string plugin_name = loader.find_plugin_by_path(filename);
                                if (plugin_name.empty()) {
                                    plugin_name = filename.substr(0, filename.size() - 4);
                                }

                                GLOG_INFO("Plugin file changed: " + filename + " (plugin: " + plugin_name + ")");

                                // Small delay to allow file write to complete
                                std::this_thread::sleep_for(std::chrono::milliseconds(200));

                                // Attempt reload if currently loaded
                                if (loader.reload_plugin(plugin_name)) {
                                    GLOG_INFO("Plugin hot-reloaded: " + plugin_name);
                                } else {
                                    GLOG_WARN("Plugin hot-reload skipped or failed: " + plugin_name);
                                }

                                if (impl_->callback) {
                                    std::string action =
                                        (notify->Action == FILE_ACTION_ADDED || notify->Action == FILE_ACTION_RENAMED_NEW_NAME)
                                            ? "added"
                                            : "modified";
                                    impl_->callback(plugin_name, action);
                                }
                            }
                        }

                        // Move to next entry
                        if (notify->NextEntryOffset == 0) break;
                        notify = reinterpret_cast<FILE_NOTIFY_INFORMATION*>(
                            reinterpret_cast<uint8_t*>(notify) + notify->NextEntryOffset);
                    }
                }

                // Reset the event for the next iteration
                ResetEvent(overlap.hEvent);
            }
        }

        CloseHandle(overlap.hEvent);
    });

    GLOG_INFO("Started watching for plugin changes: " + plugin_dir);
}

void HotReload::stop_watching() {
    if (impl_->stop_event) {
        SetEvent(impl_->stop_event);
    }

    if (impl_->watch_thread.joinable()) {
        impl_->watch_thread.join();
    }

    if (impl_->directory_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(impl_->directory_handle);
        impl_->directory_handle = INVALID_HANDLE_VALUE;
    }

    if (impl_->stop_event) {
        CloseHandle(impl_->stop_event);
        impl_->stop_event = nullptr;
    }

    GLOG_INFO("Stopped watching for plugin changes");
}

void HotReload::set_callback(ChangeCallback cb) {
    impl_->callback = cb;
}

} // namespace plugins
} // namespace graft
