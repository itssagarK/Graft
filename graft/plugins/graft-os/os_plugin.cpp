#include <graft/graft_plugin_cpp.h>
#include <windows.h>
#include <shlobj.h>
#include <userenv.h>
#include <shellapi.h>
#include <wininet.h>
#include <vector>
#include <filesystem>

#pragma comment(lib, "userenv.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "wininet.lib")

using json = nlohmann::json;

class OSPlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx_ = &ctx;
        ctx.log_info("graft-os plugin initialized");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
        if (method == "os.getPlatform") return graft::PluginResult::from_value("windows");
        
        if (method == "os.getHomeDir") {
            wchar_t path[MAX_PATH] = {};
            SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, path);
            return graft::PluginResult::from_value(graft::Unicode::wide_to_utf8(path));
        }

        if (method == "os.getPaths") {
            json paths;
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

            paths["app"] = ctx_->get_app_path();

            return graft::PluginResult::from_value(paths);
        }

        if (method == "os.getSystemInfo") {
            json info;
            
            // Architecture
            SYSTEM_INFO si;
            GetNativeSystemInfo(&si);
            std::string arch = "unknown";
            if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) arch = "x64";
            else if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL) arch = "x86";
            else if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_ARM64) arch = "arm64";
            info["arch"] = arch;
            info["cpuCores"] = si.dwNumberOfProcessors;

            // RAM
            MEMORYSTATUSEX mem = { sizeof(mem) };
            if (GlobalMemoryStatusEx(&mem)) {
                info["memory"] = {
                    {"total", mem.ullTotalPhys},
                    {"available", mem.ullAvailPhys},
                    {"usedPercent", mem.dwMemoryLoad}
                };
            }

            // CPU Name from Registry
            HKEY hKey;
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
                char buf[256] = {};
                DWORD size = sizeof(buf);
                if (RegQueryValueExA(hKey, "ProcessorNameString", nullptr, nullptr, (LPBYTE)buf, &size) == ERROR_SUCCESS) {
                    info["cpuModel"] = std::string(buf);
                }
                RegCloseKey(hKey);
            }

            // OS Version
            info["osName"] = "Windows";
            if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
                char buf[256] = {};
                DWORD size = sizeof(buf);
                if (RegQueryValueExA(hKey, "ProductName", nullptr, nullptr, (LPBYTE)buf, &size) == ERROR_SUCCESS) {
                    info["osVersion"] = std::string(buf);
                }
                RegCloseKey(hKey);
            }

            return graft::PluginResult::from_value(info);
        }

        if (method == "os.isOnline") {
            DWORD flags;
            bool online = InternetGetConnectedState(&flags, 0);
            return graft::PluginResult::from_value({{"online", online}});
        }

        if (method == "os.registerShortcut") {
            int id = args.value("id", 0);
            int modifiers = args.value("modifiers", 0);
            int vk = args.value("vk", 0);
            if (RegisterHotKey(nullptr, id, modifiers, vk)) return graft::PluginResult::ok();
            return graft::PluginResult::error("Hotkey registration failed");
        }

        if (method == "os.showItemInFolder") {
            std::string path = args.value("path", "");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            std::wstring wpath = graft::Unicode::utf8_to_wide(path);
            PIDLIST_ABSOLUTE pidl = ILCreateFromPathW(wpath.c_str());
            if (pidl) {
                SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
                ILFree(pidl);
                return graft::PluginResult::ok();
            }
            return graft::PluginResult::error("Invalid path");
        }

        if (method == "os.openPath") {
            std::string path = args.value("path", "");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            ShellExecuteW(nullptr, L"open", graft::Unicode::utf8_to_wide(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            return graft::PluginResult::ok();
        }

        if (method == "os.showNotification") {
            std::string title = args.value("title", "Graft Notification");
            std::string message = args.value("message", "");
            if (message.empty()) return graft::PluginResult::error("Message required");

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
            return graft::PluginResult::ok();
        }

        if (method == "os.execCommand") {
            std::string cmd = args.value("cmd", "");
            bool use_shell = args.value("shell", false);
            int timeout = args.value("timeout", 30000); // Configurable timeout
            
            std::string full_cmd = use_shell ? "cmd.exe /c \"" + cmd + "\"" : "\"" + cmd + "\"";
            
            if (args.contains("args") && args["args"].is_array()) {
                for (const auto& arg : args["args"]) {
                    std::string s_arg = arg.get<std::string>();
                    std::string escaped;
                    for (char c : s_arg) { if (c == '"') escaped += "\\\""; else escaped += c; }
                    full_cmd += " \"" + escaped + "\"";
                }
            }

            std::vector<char> cmd_buf(full_cmd.begin(), full_cmd.end());
            cmd_buf.push_back('\0');

            SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
            HANDLE hRead, hWrite;
            CreatePipe(&hRead, &hWrite, &sa, 0);
            STARTUPINFOA si = { sizeof(si) };
            si.hStdOutput = hWrite; si.hStdError = hWrite; si.dwFlags = STARTF_USESTDHANDLES;
            PROCESS_INFORMATION pi = {};

            if (CreateProcessA(nullptr, cmd_buf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
                CloseHandle(hWrite);
                std::string output; char buffer[4096]; DWORD read;
                while (ReadFile(hRead, buffer, sizeof(buffer), &read, nullptr) && read > 0) output.append(buffer, read);
                WaitForSingleObject(pi.hProcess, timeout);
                DWORD code; GetExitCodeProcess(pi.hProcess, &code);
                CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(hRead);
                return graft::PluginResult::from_value({{"output", output}, {"exitCode", (int)code}});
            }
            CloseHandle(hRead); CloseHandle(hWrite);
            return graft::PluginResult::error("Exec failed");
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
