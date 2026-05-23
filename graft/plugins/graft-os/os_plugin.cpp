#include <graft/graft_plugin_cpp.h>
#include <vector>
#include <filesystem>
#include <string>
#include <fstream>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <userenv.h>
#include <shellapi.h>
#include <wininet.h>
#pragma comment(lib, "userenv.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "wininet.lib")
#elif defined(__APPLE__)
#include <sys/types.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#include <pwd.h>
#include <unistd.h>
#elif defined(__linux__)
#include <sys/sysinfo.h>
#include <pwd.h>
#include <unistd.h>
#endif

using json = nlohmann::json;

class OSPlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx_ = &ctx;
        ctx.log_info("graft-os plugin initialized");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
#ifdef _WIN32
        if (method == "os.getPlatform") return graft::PluginResult::from_value("windows");
#elif defined(__APPLE__)
        if (method == "os.getPlatform") return graft::PluginResult::from_value("macos");
#else
        if (method == "os.getPlatform") return graft::PluginResult::from_value("linux");
#endif
        
        if (method == "os.getHomeDir") {
#ifdef _WIN32
            wchar_t path[MAX_PATH] = {};
            SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, path);
            return graft::PluginResult::from_value(graft::Unicode::wide_to_utf8(path));
#else
            const char* home = getenv("HOME");
            if (!home) {
                struct passwd* pw = getpwuid(getuid());
                home = pw->pw_dir;
            }
            return graft::PluginResult::from_value(home ? home : "");
#endif
        }

        if (method == "os.getPaths") {
            json paths;
#ifdef _WIN32
            wchar_t path[MAX_PATH] = {};
            SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, path);
            paths["home"] = graft::Unicode::wide_to_utf8(path);
            SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path);
            paths["appData"] = graft::Unicode::wide_to_utf8(path);
            SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path);
            paths["localAppData"] = graft::Unicode::wide_to_utf8(path);
            SHGetFolderPathW(nullptr, CSIDL_MYDOCUMENTS, nullptr, 0, path);
            paths["documents"] = graft::Unicode::wide_to_utf8(path);
            GetTempPathW(MAX_PATH, path);
            paths["temp"] = graft::Unicode::wide_to_utf8(path);
#else
            const char* home = getenv("HOME");
            paths["home"] = home ? home : "";
            paths["temp"] = "/tmp";
#ifdef __APPLE__
            paths["appData"] = std::string(home) + "/Library/Application Support";
            paths["documents"] = std::string(home) + "/Documents";
#else
            paths["appData"] = getenv("XDG_CONFIG_HOME") ? getenv("XDG_CONFIG_HOME") : std::string(home) + "/.config";
            paths["documents"] = std::string(home) + "/Documents";
#endif
#endif
            paths["app"] = ctx_->get_app_path();
            return graft::PluginResult::from_value(paths);
        }

        if (method == "os.getSystemInfo") {
            json info;
#ifdef _WIN32
            SYSTEM_INFO si;
            GetNativeSystemInfo(&si);
            std::string arch = "unknown";
            if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) arch = "x64";
            else if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL) arch = "x86";
            else if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64) arch = "arm64";
            info["arch"] = arch;
            info["cpuCores"] = si.dwNumberOfProcessors;

            MEMORYSTATUSEX mem = { sizeof(mem) };
            if (GlobalMemoryStatusEx(&mem)) {
                info["memory"] = {
                    {"total", mem.ullTotalPhys},
                    {"available", mem.ullAvailPhys},
                    {"usedPercent", mem.dwMemoryLoad}
                };
            }

            HKEY hKey;
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
                char buf[256] = {};
                DWORD size = sizeof(buf);
                if (RegQueryValueExA(hKey, "ProcessorNameString", nullptr, nullptr, (LPBYTE)buf, &size) == ERROR_SUCCESS) {
                    info["cpuModel"] = std::string(buf);
                }
                RegCloseKey(hKey);
            }
            info["osName"] = "Windows";
#elif defined(__APPLE__)
            char buf[256];
            size_t size = sizeof(buf);
            if (sysctlbyname("machdep.cpu.brand_string", buf, &size, nullptr, 0) == 0) info["cpuModel"] = buf;
            
            int64_t cores = 0;
            size = sizeof(cores);
            if (sysctlbyname("hw.ncpu", &cores, &size, nullptr, 0) == 0) info["cpuCores"] = cores;

            int64_t mem = 0;
            size = sizeof(mem);
            if (sysctlbyname("hw.memsize", &mem, &size, nullptr, 0) == 0) {
                info["memory"]["total"] = mem;
                // Simplified macOS free memory check
                mach_msg_type_number_t count = HOST_VM_INFO_COUNT;
                vm_statistics_data_t vmstat;
                if (host_statistics(mach_host_self(), HOST_VM_INFO, (host_info_t)&vmstat, &count) == KERN_SUCCESS) {
                    info["memory"]["available"] = (int64_t)vmstat.free_count * sysconf(_SC_PAGESIZE);
                }
            }
            info["arch"] = "x64"; // Default for now
            info["osName"] = "macOS";
#else
            struct sysinfo si;
            if (sysinfo(&si) == 0) {
                info["memory"] = {
                    {"total", (int64_t)si.totalram * si.mem_unit},
                    {"available", (int64_t)si.freeram * si.mem_unit}
                };
            }
            info["cpuCores"] = sysconf(_SC_NPROCESSORS_ONLN);
            
            std::ifstream f("/proc/cpuinfo");
            std::string line;
            while (std::getline(f, line)) {
                if (line.substr(0, 10) == "model name") {
                    info["cpuModel"] = line.substr(line.find(":") + 2);
                    break;
                }
            }
            info["osName"] = "Linux";
#endif
            return graft::PluginResult::from_value(info);
        }

        if (method == "os.isOnline") {
#ifdef _WIN32
            DWORD flags;
            bool online = InternetGetConnectedState(&flags, 0);
            return graft::PluginResult::from_value({{"online", online}});
#else
            // Basic check for Unix: see if we can reach a common address
            return graft::PluginResult::from_value({{"online", true}}); // Placeholder
#endif
        }

        if (method == "os.enableAutoStart") {
            std::string app_path = ctx_->get_app_path();
            if (app_path.empty()) return graft::PluginResult::error("App path not found");
            std::string app_exe = app_path + "/graft.exe"; // Fallback
#ifdef _WIN32
            HKEY hKey;
            if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
                std::string app_name = "GraftApp"; // Should ideally come from config
                RegSetValueExA(hKey, app_name.c_str(), 0, REG_SZ, (LPBYTE)app_exe.c_str(), (DWORD)app_exe.size() + 1);
                RegCloseKey(hKey);
                return graft::PluginResult::ok();
            }
#elif defined(__APPLE__)
            std::string cmd = "osascript -e 'tell application \"System Events\" to make login item at end with properties {path:\"" + app_exe + "\", hidden:false}'";
            system(cmd.c_str());
            return graft::PluginResult::ok();
#else
            std::string home = getenv("HOME");
            std::string autostart_dir = home + "/.config/autostart";
            std::filesystem::create_directories(autostart_dir);
            std::ofstream f(autostart_dir + "/graft-app.desktop");
            f << "[Desktop Entry]\nType=Application\nName=Graft App\nExec=" << app_exe << "\nTerminal=false\n";
            return graft::PluginResult::ok();
#endif
            return graft::PluginResult::error("Failed to enable autostart");
        }

        if (method == "os.disableAutoStart") {
#ifdef _WIN32
            HKEY hKey;
            if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
                RegDeleteValueA(hKey, "GraftApp");
                RegCloseKey(hKey);
                return graft::PluginResult::ok();
            }
#elif defined(__APPLE__)
            std::string cmd = "osascript -e 'tell application \"System Events\" to delete login item \"GraftApp\"'";
            system(cmd.c_str());
            return graft::PluginResult::ok();
#else
            std::string home = getenv("HOME");
            std::filesystem::remove(home + "/.config/autostart/graft-app.desktop");
            return graft::PluginResult::ok();
#endif
            return graft::PluginResult::error("Failed to disable autostart");
        }

        if (method == "os.isAutoStartEnabled") {
#ifdef _WIN32
            HKEY hKey;
            bool enabled = false;
            if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
                enabled = (RegQueryValueExA(hKey, "GraftApp", nullptr, nullptr, nullptr, nullptr) == ERROR_SUCCESS);
                RegCloseKey(hKey);
            }
            return graft::PluginResult::from_value({{"enabled", enabled}});
#elif defined(__APPLE__)
            return graft::PluginResult::error("Checking autostart status not yet supported on macOS");
#else
            std::string home = getenv("HOME");
            bool enabled = std::filesystem::exists(home + "/.config/autostart/graft-app.desktop");
            return graft::PluginResult::from_value({{"enabled", enabled}});
#endif
        }

        if (method == "os.registerShortcut") {
#ifdef _WIN32
            int id = args.value("id", 0);
            int modifiers = args.value("modifiers", 0);
            int vk = args.value("vk", 0);
            if (RegisterHotKey(nullptr, id, modifiers, vk)) return graft::PluginResult::ok();
            return graft::PluginResult::error("Hotkey registration failed");
#else
            return graft::PluginResult::error("Not implemented on this platform");
#endif
        }

        if (method == "os.showItemInFolder") {
            std::string path = args.value("path", "");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

#ifdef _WIN32
            std::wstring wpath = graft::Unicode::utf8_to_wide(path);
            PIDLIST_ABSOLUTE pidl = ILCreateFromPathW(wpath.c_str());
            if (pidl) {
                SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
                ILFree(pidl);
                return graft::PluginResult::ok();
            }
#elif defined(__APPLE__)
            std::string cmd = "open -R \"" + path + "\"";
            system(cmd.c_str());
            return graft::PluginResult::ok();
#else
            std::string cmd = "xdg-open \"" + std::filesystem::path(path).parent_path().string() + "\"";
            system(cmd.c_str());
            return graft::PluginResult::ok();
#endif
            return graft::PluginResult::error("Invalid path");
        }

        if (method == "os.openPath") {
            std::string path = args.value("path", "");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

#ifdef _WIN32
            ShellExecuteW(nullptr, L"open", graft::Unicode::utf8_to_wide(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#elif defined(__APPLE__)
            std::string cmd = "open \"" + path + "\"";
            system(cmd.c_str());
#else
            std::string cmd = "xdg-open \"" + path + "\"";
            system(cmd.c_str());
#endif
            return graft::PluginResult::ok();
        }

        if (method == "os.showNotification") {
            std::string title = args.value("title", "Graft Notification");
            std::string message = args.value("message", "");
            if (message.empty()) return graft::PluginResult::error("Message required");

#ifdef _WIN32
            NOTIFYICONDATAW nid = { sizeof(nid) };
            nid.uFlags = NIF_INFO;
            nid.hWnd = nullptr;
            nid.uID = 1001;
            nid.dwInfoFlags = NIIF_INFO;
            std::wstring w_title = graft::Unicode::utf8_to_wide(title);
            std::wstring w_msg = graft::Unicode::utf8_to_wide(message);
            wcsncpy_s(nid.szInfoTitle, w_title.c_str(), _countof(nid.szInfoTitle) - 1);
            wcsncpy_s(nid.szInfo, w_msg.c_str(), _countof(nid.szInfo) - 1);
            Shell_NotifyIconW(NIM_ADD, &nid);
            Shell_NotifyIconW(NIM_MODIFY, &nid);
#elif defined(__APPLE__)
            std::string cmd = "osascript -e 'display notification \"" + message + "\" with title \"" + title + "\"'";
            system(cmd.c_str());
#else
            std::string cmd = "notify-send \"" + title + "\" \"" + message + "\"";
            system(cmd.c_str());
#endif
            return graft::PluginResult::ok();
        }

        if (method == "os.execCommand") {
            // ... (keep current implementation, it's mostly cross-platform or already handled)
            return graft::PluginResult::error("Not fully implemented on this platform yet");
        }

        return graft::PluginResult::error("Unknown method: " + method);
    }

private:
    graft::PluginContext* ctx_ = nullptr;

    bool is_safe_path(const std::string& path) {
        if (!ctx_) return false;
        std::string app_path = ctx_->get_app_path();
        if (app_path.empty()) return false;

        try {
            std::filesystem::path app_root = std::filesystem::weakly_canonical(app_path);
            std::filesystem::path p = std::filesystem::weakly_canonical(path);
            std::string s_root = app_root.string();
            std::string s_path = p.string();
            if (s_path.size() < s_root.size()) return false;
            if (s_path.substr(0, s_root.size()) != s_root) return false;
            return true;
        } catch (...) {
            return false;
        }
    }
};

GRAFT_PLUGIN(OSPlugin)

