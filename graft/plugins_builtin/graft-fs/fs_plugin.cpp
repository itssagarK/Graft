#include "../../sdk/graft_plugin.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <sys/stat.h>
#include <direct.h>
#include <windows.h>
#include <string>
#include <vector>

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;

// Helper to return GraftValue
GraftValue make_result(const json& j) {
    static std::string last_result;
    last_result = j.dump();
    return { last_result.c_str() };
}

extern "C" {

void graft_plugin_init(GraftContext* ctx) {
    g_ctx = ctx;
    if (g_ctx) {
        g_ctx->log(GRAFT_LOG_INFO, "graft-fs plugin initialized");
    }
}

void graft_plugin_shutdown() {
    if (g_ctx) {
        g_ctx->log(GRAFT_LOG_INFO, "graft-fs plugin shutting down");
    }
}

GraftValue graft_plugin_call(const char* method, const char* json_args) {
    std::string m(method);
    json args;
    try {
        args = json::parse(json_args);
    } catch (...) {
        return make_result({{"error", "Invalid JSON arguments"}});
    }

    if (m == "fs.readFile" || m == "readFile") {
        std::string path = args.value("path", "");
        std::ifstream file(path, std::ios::binary);
        if (!file.is_open()) return make_result({{"error", "File not found"}});
        std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        return make_result({{"content", content}});
    }
    else if (m == "fs.writeFile" || m == "writeFile") {
        std::string path = args.value("path", "");
        std::string content = args.value("content", "");
        std::ofstream file(path, std::ios::binary);
        if (!file.is_open()) return make_result({{"error", "Failed to write"}});
        file << content;
        return make_result({{"ok", true}});
    }
    else if (m == "fs.exists" || m == "exists") {
        std::string path = args.value("path", "");
        struct stat buffer;
        bool exists = (stat(path.c_str(), &buffer) == 0);
        return make_result({{"exists", exists}});
    }
    else if (m == "fs.readDir" || m == "readDir") {
        std::string path = args.value("path", "");
        std::vector<json> entries;
        WIN32_FIND_DATAW find_data;
        HANDLE hFind = FindFirstFileW((std::wstring(path.begin(), path.end()) + L"\\*").c_str(), &find_data);
        if (hFind == INVALID_HANDLE_VALUE) return make_result({{"error", "Cannot read directory"}});
        do {
            std::wstring name(find_data.cFileName);
            if (name != L"." && name != L"..") {
                json entry;
                entry["name"] = std::string(name.begin(), name.end());
                entry["isDirectory"] = (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                entries.push_back(entry);
            }
        } while (FindNextFileW(hFind, &find_data));
        FindClose(hFind);
        return make_result({{"entries", entries}});
    }

    return make_result({{"error", "Unknown method: " + m}});
}

} // extern "C"

