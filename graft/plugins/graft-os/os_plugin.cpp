#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>
#include <string>
#include <array>
#include <memory>
#include <vector>
#include <cstdlib>

#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <userenv.h>
#pragma comment(lib, "userenv.lib")
#else
#include <unistd.h>
#include <sys/utsname.h>
#include <pwd.h>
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
    }
}

void graft_plugin_shutdown() {}

GraftValue graft_plugin_call(const char* method, const char* json_args) {
    std::string m(method);
    json args;
    try { args = json::parse(json_args); }
    catch (...) { return make_result({{"error", "Invalid JSON"}}); }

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
#else
        return make_result("x86");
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

        std::string full_cmd = "cmd.exe /c " + cmd;
        char cmd_buf[32768];
        strncpy_s(cmd_buf, full_cmd.c_str(), sizeof(cmd_buf) - 1);

        BOOL created = CreateProcessA(nullptr, cmd_buf, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
        CloseHandle(hWritePipe);

        if (!created) {
            CloseHandle(hReadPipe);
            return make_result({{"error", "Failed to execute command"}});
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
    }

    return make_result({{"error", "Unknown method: " + m}});
}

} // extern "C"
