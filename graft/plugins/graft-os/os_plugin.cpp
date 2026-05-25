#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>
#include <string>
#include <array>
#include <memory>
#include <vector>
#include <cstdlib>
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
#pragma comment(lib, "userenv.lib")
#else
#include <unistd.h>
#include <sys/utsname.h>
#include <pwd.h>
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

static GraftContext* g_ctx = nullptr;

// Thread-safe result helper
static GraftValue make_result(const json& j) {
    thread_local std::string tl_buffer;
    tl_buffer = j.dump();
    return { tl_buffer.c_str() };
}

#ifdef _WIN32
static std::string wide_to_utf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
        static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (size <= 0) return "";
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
        static_cast<int>(wide.size()), &result[0], size, nullptr, nullptr);
    return result;
}
#endif

extern "C" {

void graft_plugin_init(GraftContext* ctx) {
    g_ctx = ctx;
    if (g_ctx) {
        g_ctx->log(GRAFT_LOG_INFO, "graft-os plugin initialized");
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

    if (m == "os.getPlatform" || m == "getPlatform") {
#ifdef _WIN32
        return make_result("windows");
#elif __APPLE__
        return make_result("macos");
#else
        return make_result("linux");
#endif
    }
    else if (m == "os.getArch" || m == "getArch") {
#if defined(_M_X64) || defined(__x86_64__)
        return make_result("x64");
#elif defined(_M_ARM64) || defined(__aarch64__)
        return make_result("arm64");
        if (method == "os.getSystemInfo") {
            // ... (existing getSystemInfo implementation)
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
    }
    else if (m == "os.getEnv" || m == "getEnv") {
        std::string key = args.value("key", "");
        if (key.empty()) return make_result({{"error", "Key is required"}});
        
        const char* val = std::getenv(key.c_str());
        if (val == nullptr) return make_result(nullptr);
        return make_result(std::string(val));
    }
    else if (m == "os.setEnv" || m == "setEnv") {
        std::string key = args.value("key", "");
        std::string value = args.value("value", "");
        if (key.empty()) return make_result({{"error", "Key is required"}});
        
#ifdef _WIN32
        BOOL ok = SetEnvironmentVariableA(key.c_str(), value.c_str());
        if (ok) return make_result({{"ok", true}});
#else
        if (setenv(key.c_str(), value.c_str(), 1) == 0) return make_result({{"ok", true}});
#endif
        return make_result({{"error", "Failed to set environment variable"}});
    }
    else if (m == "os.getHomeDir" || m == "getHomeDir") {
#ifdef _WIN32
        wchar_t path[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, path))) {
            return make_result(wide_to_utf8(path));
        }
        // Fallback
        const char* userprofile = std::getenv("USERPROFILE");
        if (userprofile) return make_result(std::string(userprofile));
#else
        const char* home = std::getenv("HOME");
        if (home) return make_result(std::string(home));
        
        struct passwd* pw = getpwuid(getuid());
        if (pw && pw->pw_dir) return make_result(std::string(pw->pw_dir));
#endif
        return make_result({{"error", "Cannot determine home directory"}});
    }
    else if (m == "os.getTempDir" || m == "getTempDir") {
#ifdef _WIN32
        wchar_t path[MAX_PATH] = {};
        DWORD len = GetTempPathW(MAX_PATH, path);
        if (len > 0) return make_result(wide_to_utf8(std::wstring(path, len)));
#else
        const char* tmp = std::getenv("TMPDIR");
        if (tmp) return make_result(std::string(tmp));
        return make_result("/tmp");
#endif
        return make_result({{"error", "Cannot determine temp directory"}});
    }
    else if (m == "os.execCommand" || m == "execCommand") {
        std::string cmd = args.value("cmd", "");
        if (cmd.empty()) return make_result({{"error", "Command is required"}});

#ifdef _WIN32
        // Windows implementation (existing)
        SECURITY_ATTRIBUTES sa = {sizeof(sa), nullptr, TRUE};
        HANDLE hReadPipe = nullptr, hWritePipe = nullptr;
        if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) return make_result({{"error", "Failed to create pipe"}});
        SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0);

        PROCESS_INFORMATION pi = {};
        STARTUPINFOA si = {sizeof(si)};
        si.hStdOutput = hWritePipe;
        si.hStdError = hWritePipe;
        si.dwFlags = STARTF_USESTDHANDLES;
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

        BOOL created = CreateProcessA(nullptr, cmd_buf, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
        CloseHandle(hWritePipe);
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

        std::string output;
        char buffer[4096];
        DWORD bytes_read;
        while (ReadFile(hReadPipe, buffer, sizeof(buffer), &bytes_read, nullptr) && bytes_read > 0) output.append(buffer, bytes_read);

        WaitForSingleObject(pi.hProcess, 30000);
        DWORD exit_code = 0;
        GetExitCodeProcess(pi.hProcess, &exit_code);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        CloseHandle(hReadPipe);

        return make_result({{"output", output}, {"exitCode", static_cast<int>(exit_code)}});
#else
        // POSIX implementation using popen
        FILE* pipe = popen(cmd.c_str(), "r");
        if (!pipe) return make_result({{"error", "Failed to execute command"}});
        
        char buffer[4096];
        std::string output;
        while (fgets(buffer, sizeof(buffer), pipe) != nullptr) output += buffer;
        
        int status = pclose(pipe);
        return make_result({{"output", output}, {"exitCode", status}});
#endif
    }
    else if (m == "os.getHostname" || m == "getHostname") {
#ifdef _WIN32
        char hostname[256] = {};
        DWORD size = sizeof(hostname);
        if (GetComputerNameA(hostname, &size)) return make_result(std::string(hostname));
#else
        char hostname[256] = {};
        if (gethostname(hostname, sizeof(hostname)) == 0) return make_result(std::string(hostname));
#endif
        return make_result({{"error", "Failed to get hostname"}});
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

