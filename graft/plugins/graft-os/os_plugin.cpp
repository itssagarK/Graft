#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>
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

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;

// Helper: UTF-8 to Wide
static std::wstring utf8_to_wide(const std::string& str) {
    if (str.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, nullptr, 0);
    std::wstring result(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, str.c_str(), -1, &result[0], size);
    return result;
}

// Helper: Wide to UTF-8
static std::string wide_to_utf8(const std::wstring& wide) {
    if (wide.empty()) return "";
    int size = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string result(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, &result[0], size, nullptr, nullptr);
    return result;
}

// Thread-safe result helper
static GraftValue make_result(const json& j) {
    thread_local std::string tl_buffer;
    tl_buffer = j.dump();
    return { tl_buffer.c_str() };
}

extern "C" {

void graft_plugin_init(GraftContext* ctx) {
    g_ctx = ctx;
}

void graft_plugin_shutdown() {}

GraftValue graft_plugin_call(const char* method, const char* json_args) {
    std::string m(method);
    json args;
    try { args = json::parse(json_args); }
    catch (...) { return make_result({{"error", "Invalid JSON"}}); }

    if (m == "os.getPlatform") return make_result("windows");
    
    if (m == "os.getHomeDir") {
        wchar_t path[MAX_PATH] = {};
        SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, path);
        return make_result(wide_to_utf8(path));
    }

    if (m == "os.registerShortcut") {
        int id = args.value("id", 0);
        int modifiers = args.value("modifiers", 0);
        int vk = args.value("vk", 0);
        if (RegisterHotKey(nullptr, id, modifiers, vk)) return make_result({{"ok", true}});
        return make_result({{"error", "Hotkey registration failed"}});
    }

    if (m == "os.showItemInFolder") {
        std::string path = args.value("path", "");
        std::wstring wpath = utf8_to_wide(path);
        PIDLIST_ABSOLUTE pidl = ILCreateFromPathW(wpath.c_str());
        if (pidl) {
            SHOpenFolderAndSelectItems(pidl, 0, nullptr, 0);
            ILFree(pidl);
            return make_result({{"ok", true}});
        }
        return make_result({{"error", "Invalid path"}});
    }

    if (m == "os.openPath") {
        std::string path = args.value("path", "");
        ShellExecuteW(nullptr, L"open", utf8_to_wide(path).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        return make_result({{"ok", true}});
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

    if (m == "os.execCommand") {
        std::string cmd = args.value("cmd", "");
        bool use_shell = args.value("shell", false);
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
            WaitForSingleObject(pi.hProcess, 30000);
            DWORD code; GetExitCodeProcess(pi.hProcess, &code);
            CloseHandle(pi.hProcess); CloseHandle(pi.hThread); CloseHandle(hRead);
            return make_result({{"output", output}, {"exitCode", (int)code}});
        }
        CloseHandle(hRead); CloseHandle(hWrite);
        return make_result({{"error", "Exec failed"}});
    }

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

} // extern "C"
