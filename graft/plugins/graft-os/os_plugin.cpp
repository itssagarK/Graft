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
#include <string>
#include <array>
#include <memory>
#include <vector>

#pragma comment(lib, "userenv.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "wininet.lib")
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

    if (m == "os.getPaths") {
        wchar_t appdata[MAX_PATH] = {};
        SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, appdata);
        
        wchar_t desktop[MAX_PATH] = {};
        SHGetFolderPathW(nullptr, CSIDL_DESKTOP, nullptr, 0, desktop);

        wchar_t documents[MAX_PATH] = {};
        SHGetFolderPathW(nullptr, CSIDL_MYDOCUMENTS, nullptr, 0, documents);

        wchar_t temp[MAX_PATH] = {};
        GetTempPathW(MAX_PATH, temp);

        json j = {
            {"appData", wide_to_utf8(appdata)},
            {"desktop", wide_to_utf8(desktop)},
            {"documents", wide_to_utf8(documents)},
            {"temp", wide_to_utf8(temp)},
            {"app", g_ctx ? wide_to_utf8(utf8_to_wide(g_ctx->get_app_path())) : ""}
        };
        return make_result(j);
    }

    if (m == "os.registerShortcut") {
        int id = args.value("id", 0);
        int modifiers = args.value("modifiers", 0);
        int vk = args.value("vk", 0);
        if (RegisterHotKey(nullptr, id, modifiers, vk)) return make_result({{"ok", true}});
        return make_result({{"error", "Hotkey registration failed"}});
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
            // ... (existing getSystemInfo implementation)
        }

    if (m == "os.enableAutoStart") {
        wchar_t exe_path[MAX_PATH];
        GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
        
        HKEY hKey;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            std::wstring appName = L"GraftApp"; // Default name, should probably be dynamic
            if (g_ctx && g_ctx->get_config) {
                const char* cfgName = g_ctx->get_config("applicationId");
                if (cfgName) appName = utf8_to_wide(cfgName);
            }
            
            RegSetValueExW(hKey, appName.c_str(), 0, REG_SZ, (BYTE*)exe_path, (DWORD)(wcslen(exe_path) + 1) * sizeof(wchar_t));
            RegCloseKey(hKey);
            return make_result({{"ok", true}});
        }
        return make_result({{"error", "Failed to open registry key"}});
    }

    if (m == "os.disableAutoStart") {
        HKEY hKey;
        if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Run", 0, KEY_SET_VALUE, &hKey) == ERROR_SUCCESS) {
            std::wstring appName = L"GraftApp";
            if (g_ctx && g_ctx->get_config) {
                const char* cfgName = g_ctx->get_config("applicationId");
                if (cfgName) appName = utf8_to_wide(cfgName);
            }
            RegDeleteValueW(hKey, appName.c_str());
            RegCloseKey(hKey);
            return make_result({{"ok", true}});
        }
        return make_result({{"error", "Failed to open registry key"}});
    }

    if (m == "os.registerProtocol") {
        std::string scheme = args.value("scheme", "");
        if (scheme.empty()) return make_result({{"error", "Scheme required"}});

        wchar_t exe_path[MAX_PATH];
        GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
        std::wstring wcommand = L"\"" + std::wstring(exe_path) + L"\" \"%1\"";

        HKEY hKey;
        std::wstring subkey = L"Software\\Classes\\" + utf8_to_wide(scheme);
        if (RegCreateKeyExW(HKEY_CURRENT_USER, subkey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
            std::wstring desc = L"URL:" + utf8_to_wide(scheme) + L" Protocol";
            RegSetValueExW(hKey, nullptr, 0, REG_SZ, (BYTE*)desc.c_str(), (DWORD)(desc.length() + 1) * sizeof(wchar_t));
            RegSetValueExW(hKey, L"URL Protocol", 0, REG_SZ, (BYTE*)L"", sizeof(wchar_t));

            HKEY hCmdKey;
            std::wstring cmdSubkey = subkey + L"\\shell\\open\\command";
            if (RegCreateKeyExW(HKEY_CURRENT_USER, cmdSubkey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_ALL_ACCESS, nullptr, &hCmdKey, nullptr) == ERROR_SUCCESS) {
                RegSetValueExW(hCmdKey, nullptr, 0, REG_SZ, (BYTE*)wcommand.c_str(), (DWORD)(wcommand.length() + 1) * sizeof(wchar_t));
                RegCloseKey(hCmdKey);
            }
            RegCloseKey(hKey);
            return make_result({{"ok", true}});
        }
        return make_result({{"error", "Failed to create registry key"}});
    }

    if (m == "os.showNotification") {
        std::string title = args.value("title", "Graft Notification");
        std::string message = args.value("message", "");
        if (message.empty()) return make_result({{"error", "Message required"}});

        NOTIFYICONDATAW nid = { sizeof(nid) };
        nid.uFlags = NIF_INFO;
        nid.hWnd = nullptr; // Note: For a proper toast we'd need a window handle, but NULL works for basic tray balloons
        nid.uID = 1001;
        nid.dwInfoFlags = NIIF_INFO;
        wcsncpy_s(nid.szInfoTitle, utf8_to_wide(title).c_str(), _countof(nid.szInfoTitle));
        wcsncpy_s(nid.szInfo, utf8_to_wide(message).c_str(), _countof(nid.szInfo));

        // Note: Real production notifications use the Windows Action Center (ToastGeneric)
        // This is the lightweight V1 implementation.
        Shell_NotifyIconW(NIM_ADD, &nid);
        Shell_NotifyIconW(NIM_MODIFY, &nid);
        return make_result({{"ok", true}});
    }
        if (method == "os.getPowerStatus") {
            json status;
#ifdef _WIN32
            SYSTEM_POWER_STATUS sps;
            if (GetSystemPowerStatus(&sps)) {
                status["onBattery"] = (sps.ACLineStatus == 0);
                status["batteryLevel"] = (int)sps.BatteryLifePercent;
                status["isCharging"] = (sps.BatteryFlag & 8) != 0;
                status["lowPowerMode"] = (sps.SystemStatusFlag == 1);
            }
#elif defined(__APPLE__)
            // macOS implementation using IOKit would go here
            status["onBattery"] = false; // Placeholder
#else
            // Linux implementation reading from /sys/class/power_supply
            status["onBattery"] = std::filesystem::exists("/sys/class/power_supply/AC");
#endif
            return graft::PluginResult::from_value(status);
        }

        if (method == "os.registerDeepLink") {
            std::string protocol = args.value("protocol", "");
            if (protocol.empty()) return graft::PluginResult::error("Protocol is required");
            
            std::string app_path = ctx_->get_app_path();
            std::string app_exe = app_path + "/graft.exe";

#ifdef _WIN32
            HKEY hKey;
            std::string key_path = "Software\\Classes\\" + protocol;
            if (RegCreateKeyExA(HKEY_CURRENT_USER, key_path.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
                std::string desc = "URL:" + protocol + " Protocol";
                RegSetValueExA(hKey, nullptr, 0, REG_SZ, (LPBYTE)desc.c_str(), (DWORD)desc.size() + 1);
                std::string url_proto = "";
                RegSetValueExA(hKey, "URL Protocol", 0, REG_SZ, (LPBYTE)url_proto.c_str(), 1);
                
                HKEY hCmdKey;
                std::string cmd_path = "shell\\open\\command";
                if (RegCreateKeyExA(hKey, cmd_path.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hCmdKey, nullptr) == ERROR_SUCCESS) {
                    std::string cmd = "\"" + app_exe + "\" --url \"%1\"";
                    RegSetValueExA(hCmdKey, nullptr, 0, REG_SZ, (LPBYTE)cmd.c_str(), (DWORD)cmd.size() + 1);
                    RegCloseKey(hCmdKey);
                }
                RegCloseKey(hKey);
                return graft::PluginResult::ok();
            }
#elif defined(__APPLE__)
            // macOS deep linking requires Info.plist modification or LSSetDefaultHandlerForURLScheme
            return graft::PluginResult::error("Deep linking registration on macOS requires app bundling");
#else
            // Linux implementation via xdg-settings or .desktop file mime types
            std::string home = getenv("HOME");
            std::string desktop_file = home + "/.local/share/applications/graft-" + protocol + ".desktop";
            std::ofstream f(desktop_file);
            f << "[Desktop Entry]\nType=Application\nName=Graft Deep Link\nExec=" << app_exe << " --url %u\nMimeType=x-scheme-handler/" << protocol << ";\n";
            std::string cmd = "xdg-mime default graft-" + protocol + ".desktop x-scheme-handler/" + protocol;
            system(cmd.c_str());
            return graft::PluginResult::ok();
#endif
            return graft::PluginResult::error("Failed to register deep link");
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

    if (m == "os.getSystemInfo") {
        SYSTEM_INFO sysInfo;
        GetSystemInfo(&sysInfo);

        MEMORYSTATUSEX memInfo;
        memInfo.dwLength = sizeof(MEMORYSTATUSEX);
        GlobalMemoryStatusEx(&memInfo);

        std::string arch = "unknown";
        if (sysInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) arch = "x64";
        else if (sysInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM) arch = "arm";
        else if (sysInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64) arch = "arm64";
        else if (sysInfo.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL) arch = "x86";

        json j = {
            {"architecture", arch},
            {"coreCount", sysInfo.dwNumberOfProcessors},
            {"totalMemory", memInfo.ullTotalPhys},
            {"freeMemory", memInfo.ullAvailPhys}
        };
        return make_result(j);
    }

    if (m == "os.getNetworkState") {
        DWORD flags;
        bool isOnline = InternetGetConnectedState(&flags, 0);
        std::string type = "unknown";
        if (isOnline) {
            if (flags & INTERNET_CONNECTION_MODEM) type = "cellular";
            else if (flags & INTERNET_CONNECTION_LAN) type = "lan";
            else if (flags & INTERNET_CONNECTION_PROXY) type = "proxy";
        }
        json j = {
            {"isOnline", isOnline},
            {"type", type}
        };
        return make_result(j);
    }

    if (m == "os.getPowerState") {
        SYSTEM_POWER_STATUS powerStatus;
        if (GetSystemPowerStatus(&powerStatus)) {
            json j = {
                {"isCharging", powerStatus.ACLineStatus == 1},
                {"batteryPercent", powerStatus.BatteryLifePercent == 255 ? -1 : powerStatus.BatteryLifePercent},
                {"powerSaver", powerStatus.SystemStatusFlag == 1}
            };
            return make_result(j);
        }
        return make_result({{"error", "Failed to get power status"}});
    }

    return make_result({{"error", "Unknown method"}});
}
GRAFT_PLUGIN(OSPlugin)

