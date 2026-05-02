#include "hot_reload.h"
#include "loader.h"
#include "../core/logger.h"
#include <windows.h>
#include <thread>
#include <map>
#include <queue>

namespace graft {
namespace plugins {

struct HotReload::Impl {
    std::string watch_dir;
    HANDLE directory_handle = nullptr;
    HANDLE stop_event = nullptr;
    std::thread watch_thread;
    ChangeCallback callback;
    std::map<std::string, FILETIME> last_times;
    std::mutex mutex;
};

static std::wstring to_wstring(const std::string& s) {
    return std::wstring(s.begin(), s.end());
}

HotReload::HotReload() : impl_(std::make_unique<Impl>()) {}

HotReload::~HotReload() {
    stop_watching();
}

HotReload& HotReload::instance() {
    static HotReload instance;
    return instance;
}

void HotReload::start_watching(const std::string& plugin_dir) {
    if (impl_->directory_handle) {
        GRAFT_LOG_WARN("Already watching: " + plugin_dir);
        return;
    }

    impl_->watch_dir = plugin_dir;
    impl_->stop_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);

    impl_->directory_handle = CreateFileW(
        to_wstring(plugin_dir).c_str(),
        FILE_LIST_DIRECTORY,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
        nullptr
    );

    if (impl_->directory_handle == INVALID_HANDLE_VALUE) {
        GRAFT_LOG_ERROR("Failed to watch directory: " + plugin_dir);
        return;
    }

    impl_->watch_thread = std::thread([this]() {
        const DWORD buffer_size = 65536;
        uint8_t buffer[buffer_size];
        OVERLAPPED overlap = {};
        overlap.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);

        while (true) {
            DWORD bytes_returned = 0;
            BOOL result = ReadDirectoryChangesW(
                impl_->directory_handle,
                buffer,
                buffer_size,
                FALSE,
                FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_FILE_NAME,
                &bytes_returned,
                &overlap,
                nullptr
            );

            if (!result) break;

            HANDLE events[2] = { impl_->stop_event, overlap.hEvent };
            DWORD wait = WaitForMultipleObjects(2, events, FALSE, INFINITE);

            if (wait == WAIT_OBJECT_0) {
                break;
            }

            if (wait == WAIT_OBJECT_0 + 1) {
                GetOverlappedResult(impl_->directory_handle, &overlap, &bytes_returned, FALSE);

                if (bytes_returned > 0) {
                    FILE_NOTIFY* notify = reinterpret_cast<FILE_NOTIFY*>(buffer);
                    while (notify) {
                        std::wstring name(notify->FileName, notify->FileName + notify->FileNameLength / 2);
                        std::string filename(name.begin(), name.end());

                        // Check if it's a .dll file
                        if (filename.size() > 4 &&
                            filename.compare(filename.size() - 4, 4, ".dll") == 0) {

                            std::string plugin_name = filename.substr(0, filename.size() - 4);

                            // Check if this is a new file
                            {
                                std::lock_guard<std::mutex> lock(impl_->mutex);
                                auto it = impl_->last_times.find(plugin_name);
                                if (it == impl_->last_times.end() ||
                                    notify->LastWriteTime.dwHighDateTime != it->second.dwHighDateTime ||
                                    notify->LastWriteTime.dwLowDateTime != it->second.dwLowDateTime) {

                                    impl_->last_times[plugin_name] = notify->LastWriteTime;

                                    GRAFT_LOG_INFO("Plugin changed: " + plugin_name);

                                    // Attempt reload
                                    auto loader = &PluginLoader::instance();
                                    if (loader->reload_plugin(plugin_name)) {
                                        GRAFT_LOG_INFO("Plugin reloaded: " + plugin_name);
                                    } else {
                                        GRAFT_LOG_ERROR("Plugin reload failed: " + plugin_name);
                                    }

                                    if (impl_->callback) {
                                        impl_->callback(plugin_name, "modified");
                                    }
                                }
                            }
                        }

                        if (notify->NextEntryOffset == 0) break;
                        notify = reinterpret_cast<FILE_NOTIFY*>(
                            reinterpret_cast<uint8_t*>(notify) + notify->NextEntryOffset);
                    }
                }
            }
        }

        CloseHandle(overlap.hEvent);
    });

    GRAFT_LOG_INFO("Started watching: " + plugin_dir);
}

void HotReload::stop_watching() {
    if (impl_->stop_event) {
        SetEvent(impl_->stop_event);
    }

    if (impl_->watch_thread.joinable()) {
        impl_->watch_thread.join();
    }

    if (impl_->directory_handle && impl_->directory_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(impl_->directory_handle);
        impl_->directory_handle = nullptr;
    }

    if (impl_->stop_event) {
        CloseHandle(impl_->stop_event);
        impl_->stop_event = nullptr;
    }

    GRAFT_LOG_INFO("Stopped watching");
}

void HotReload::set_callback(ChangeCallback cb) {
    impl_->callback = cb;
}

} // namespace plugins
} // namespace graft
