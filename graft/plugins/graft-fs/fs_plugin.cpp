#include <graft/graft_plugin.h>
#include <nlohmann/json.hpp>
#include <fstream>
#include <sys/stat.h>
#include <direct.h>
#include <windows.h>
#include <string>
#include <vector>
#include <filesystem>
#include <io.h>

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;

// Thread-safe result helper: uses thread_local to prevent data races
static GraftValue make_result(const json& j) {
    thread_local std::string tl_buffer;
    tl_buffer = j.dump();
    return { tl_buffer.c_str() };
}

static std::wstring utf8_to_wide(const std::string& utf8) {
    if (utf8.empty()) return L"";
    int size = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
        static_cast<int>(utf8.size()), nullptr, 0);
    if (size <= 0) return L"";
    std::wstring result(size, 0);
    MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
        static_cast<int>(utf8.size()), &result[0], size);
    return result;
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

// Security: validate path doesn't escape the app directory
static bool is_safe_path(const std::string& path) {
    if (!g_ctx || !g_ctx->get_app_path) return false;
    
    try {
        std::filesystem::path app_root = std::filesystem::weakly_canonical(g_ctx->get_app_path());
        std::filesystem::path p = std::filesystem::weakly_canonical(path);
        
        std::string s_root = app_root.string();
        std::string s_path = p.string();
        
        // Ensure s_path starts with s_root
        if (s_path.size() < s_root.size()) return false;
        if (s_path.substr(0, s_root.size()) != s_root) return false;
        
        return true;
    } catch (...) {
        return false;
    }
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
        if (path.empty()) return make_result({{"error", "Path is required"}});
        if (!is_safe_path(path)) return make_result({{"error", "Path traversal denied"}});

        std::ifstream file(path, std::ios::binary);
        if (!file.is_open()) return make_result({{"error", "File not found: " + path}});
        std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        return make_result({{"content", content}});
    }
    else if (m == "fs.writeFile" || m == "writeFile") {
        std::string path = args.value("path", "");
        std::string content = args.value("content", "");
        if (path.empty()) return make_result({{"error", "Path is required"}});
        if (!is_safe_path(path)) return make_result({{"error", "Path traversal denied"}});

        std::ofstream file(path, std::ios::binary);
        if (!file.is_open()) return make_result({{"error", "Failed to open for writing: " + path}});
        file << content;
        return make_result({{"ok", true}});
    }
    else if (m == "fs.exists" || m == "exists") {
        std::string path = args.value("path", "");
        if (path.empty()) return make_result({{"error", "Path is required"}});
        bool exists = std::filesystem::exists(path);
        return make_result({{"exists", exists}});
    }
    else if (m == "fs.readDir" || m == "readDir") {
        std::string path = args.value("path", "");
        if (path.empty()) return make_result({{"error", "Path is required"}});
        if (!is_safe_path(path)) return make_result({{"error", "Path traversal denied"}});

        std::vector<json> entries;
        WIN32_FIND_DATAW find_data;
        std::wstring wpath = utf8_to_wide(path);
        HANDLE hFind = FindFirstFileW((wpath + L"\\*").c_str(), &find_data);
        if (hFind == INVALID_HANDLE_VALUE) return make_result({{"error", "Cannot read directory"}});
        do {
            std::wstring name(find_data.cFileName);
            if (name != L"." && name != L"..") {
                json entry;
                entry["name"] = wide_to_utf8(name);
                entry["isDirectory"] = (find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                // Add file size for files
                if (!(find_data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
                    uint64_t size = (static_cast<uint64_t>(find_data.nFileSizeHigh) << 32) | find_data.nFileSizeLow;
                    entry["size"] = size;
                }
                entries.push_back(entry);
            }
        } while (FindNextFileW(hFind, &find_data));
        FindClose(hFind);
        return make_result({{"entries", entries}});
    }
    else if (m == "fs.createDir" || m == "createDir") {
        std::string path = args.value("path", "");
        if (path.empty()) return make_result({{"error", "Path is required"}});
        if (!is_safe_path(path)) return make_result({{"error", "Path traversal denied"}});

        try {
            std::filesystem::create_directories(path);
            return make_result({{"ok", true}});
        } catch (const std::exception& e) {
            return make_result({{"error", std::string("Failed to create directory: ") + e.what()}});
        }
    }
    else if (m == "fs.deleteFile" || m == "deleteFile") {
        std::string path = args.value("path", "");
        if (path.empty()) return make_result({{"error", "Path is required"}});
        if (!is_safe_path(path)) return make_result({{"error", "Path traversal denied"}});

        try {
            if (std::filesystem::remove(path)) {
                return make_result({{"ok", true}});
            }
            return make_result({{"error", "File not found"}});
        } catch (const std::exception& e) {
            return make_result({{"error", std::string("Delete failed: ") + e.what()}});
        }
    }
    else if (m == "fs.deleteDir" || m == "deleteDir") {
        std::string path = args.value("path", "");
        if (path.empty()) return make_result({{"error", "Path is required"}});
        if (!is_safe_path(path)) return make_result({{"error", "Path traversal denied"}});

        try {
            auto count = std::filesystem::remove_all(path);
            return make_result({{"ok", true}, {"removed", static_cast<int>(count)}});
        } catch (const std::exception& e) {
            return make_result({{"error", std::string("Delete failed: ") + e.what()}});
        }
    }
    else if (m == "fs.copyFile" || m == "copyFile") {
        std::string src = args.value("src", "");
        std::string dest = args.value("dest", "");
        if (src.empty() || dest.empty()) return make_result({{"error", "src and dest are required"}});
        if (!is_safe_path(src) || !is_safe_path(dest)) return make_result({{"error", "Path traversal denied"}});

        try {
            std::filesystem::copy_file(src, dest, std::filesystem::copy_options::overwrite_existing);
            return make_result({{"ok", true}});
        } catch (const std::exception& e) {
            return make_result({{"error", std::string("Copy failed: ") + e.what()}});
        }
    }
    else if (m == "fs.getStats" || m == "getStats") {
        std::string path = args.value("path", "");
        if (path.empty()) return make_result({{"error", "Path is required"}});

        try {
            auto status = std::filesystem::status(path);
            auto fsize = std::filesystem::file_size(path);
            auto ftime = std::filesystem::last_write_time(path);

            json stats;
            stats["size"] = fsize;
            stats["isFile"] = std::filesystem::is_regular_file(status);
            stats["isDirectory"] = std::filesystem::is_directory(status);
            stats["isSymlink"] = std::filesystem::is_symlink(status);

            return make_result(stats);
        } catch (const std::exception& e) {
            return make_result({{"error", std::string("Stats failed: ") + e.what()}});
        }
    }

    return make_result({{"error", "Unknown method: " + m}});
}

} // extern "C"
