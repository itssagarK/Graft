#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>
#include <windows.h>
#include <shlobj.h>
#include <userenv.h>
#include <string>
#include <array>
#include <memory>

#pragma comment(lib, "userenv.lib")

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;

// Thread-safe result helper
static GraftValue make_result(const json& j) {
    thread_local std::string tl_buffer;
    tl_buffer = j.dump();
    return { tl_buffer.c_str() };
}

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
        return make_result("windows");
    }
    else if (m == "os.getArch" || m == "getArch") {
#ifdef _M_X64
        return make_result("x64");
#elif defined(_M_ARM64)
        return make_result("arm64");
#else
        return make_result("x86");
#endif
    }
    else if (m == "os.getEnv" || m == "getEnv") {
        std::string key = args.value("key", "");
        if (key.empty()) return make_result({{"error", "Key is required"}});
        char buffer[32767];
        DWORD res = GetEnvironmentVariableA(key.c_str(), buffer, 32767);
        if (res == 0) return make_result(nullptr);
        return make_result(std::string(buffer, res));
    }
    else if (m == "os.setEnv" || m == "setEnv") {
        std::string key = args.value("key", "");
        std::string value = args.value("value", "");
        if (key.empty()) return make_result({{"error", "Key is required"}});
        BOOL ok = SetEnvironmentVariableA(key.c_str(), value.c_str());
        if (ok) return make_result({{"ok", true}});
        return make_result({{"error", "Failed to set environment variable"}});
    }
    else if (m == "os.getHomeDir" || m == "getHomeDir") {
        wchar_t path[MAX_PATH] = {};
        if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_PROFILE, nullptr, 0, path))) {
            return make_result(wide_to_utf8(path));
        }
        // Fallback
        char* userprofile = nullptr;
        size_t len = 0;
        _dupenv_s(&userprofile, &len, "USERPROFILE");
        if (userprofile) {
            std::string result(userprofile);
            free(userprofile);
            return make_result(result);
        }
        return make_result({{"error", "Cannot determine home directory"}});
    }
    else if (m == "os.getTempDir" || m == "getTempDir") {
        wchar_t path[MAX_PATH] = {};
        DWORD len = GetTempPathW(MAX_PATH, path);
        if (len > 0) {
            return make_result(wide_to_utf8(std::wstring(path, len)));
        }
        return make_result({{"error", "Cannot determine temp directory"}});
    }
    else if (m == "os.execCommand" || m == "execCommand") {
        std::string cmd = args.value("cmd", "");
        if (cmd.empty()) return make_result({{"error", "Command is required"}});

        bool use_shell = args.value("shell", false);
        std::string full_command_line;

        if (args.contains("args") && args["args"].is_array()) {
            // Safe execution: build command line
            full_command_line = "\"" + cmd + "\"";
            for (const auto& arg : args["args"]) {
                std::string s_arg = arg.get<std::string>();
                // Escape quotes and wrap in quotes
                std::string escaped;
                for (char c : s_arg) {
                    if (c == '"') escaped += "\\\"";
                    else escaped += c;
                }
                full_command_line += " \"" + escaped + "\"";
            }
        } else if (use_shell) {
            // Explicit shell mode
            full_command_line = "cmd.exe /c \"" + cmd + "\"";
        } else {
            // No args and no shell flag: treat cmd as the executable
            full_command_line = "\"" + cmd + "\"";
        }

        SECURITY_ATTRIBUTES sa = { sizeof(sa), nullptr, TRUE };
        HANDLE hReadPipe = nullptr, hWritePipe = nullptr;
        if (!CreatePipe(&hReadPipe, &hWritePipe, &sa, 0)) {
            return make_result({{"error", "Failed to create pipe"}});
        }
        SetHandleInformation(hReadPipe, HANDLE_FLAG_INHERIT, 0);

        PROCESS_INFORMATION pi = {};
        STARTUPINFOA si = { sizeof(si) };
        si.hStdOutput = hWritePipe;
        si.hStdError = hWritePipe;
        si.dwFlags = STARTF_USESTDHANDLES;

        // Use dynamic buffer to avoid truncation
        std::vector<char> cmd_buf(full_command_line.begin(), full_command_line.end());
        cmd_buf.push_back('\0');

        BOOL created = CreateProcessA(
            nullptr, cmd_buf.data(), nullptr, nullptr, TRUE,
            CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);

        CloseHandle(hWritePipe);

        if (!created) {
            CloseHandle(hReadPipe);
            return make_result({{"error", "Failed to execute: " + std::to_string(GetLastError())}});
        }

        // Read output
        std::string output;
        char buffer[4096];
        DWORD bytes_read;
        while (ReadFile(hReadPipe, buffer, sizeof(buffer), &bytes_read, nullptr) && bytes_read > 0) {
            output.append(buffer, bytes_read);
        }

        // Wait for process to complete (prevent infinite hang)
        DWORD wait_res = WaitForSingleObject(pi.hProcess, 30000); 
        if (wait_res == WAIT_TIMEOUT) {
            TerminateProcess(pi.hProcess, 1);
            output += "\n[Graft Error: Command timed out after 30s]";
        }

        DWORD exit_code = 0;
        GetExitCodeProcess(pi.hProcess, &exit_code);

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        CloseHandle(hReadPipe);

        return make_result({
            {"output", output},
            {"exitCode", static_cast<int>(exit_code)}
        });
    }
    else if (m == "os.getHostname" || m == "getHostname") {
        char hostname[256] = {};
        DWORD size = sizeof(hostname);
        if (GetComputerNameA(hostname, &size)) {
            return make_result(std::string(hostname));
        }
        return make_result({{"error", "Failed to get hostname"}});
    }

    return make_result({{"error", "Unknown method: " + m}});
}

} // extern "C"
