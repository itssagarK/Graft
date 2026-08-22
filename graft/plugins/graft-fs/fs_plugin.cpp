#include <graft/graft_plugin_cpp.h>
#include <fstream>
#include <sys/stat.h>
#include <direct.h>
#include <windows.h>
#include <vector>
#include <filesystem>
#include <io.h>

using json = nlohmann::json;

class FSPlugin : public graft::Plugin {
public:
    void on_init(graft::PluginContext& ctx) override {
        ctx_ = &ctx;
        ctx.log_info("graft-fs plugin initialized");
    }

    ::GraftValue on_call(const std::string& method, const json& args) override {
        if (method == "fs.readFile" || method == "readFile") {
            std::string path = args.value("path", "");
            if (path.empty()) return graft::PluginResult::error("Path is required");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            std::ifstream file(path, std::ios::binary);
            if (!file.is_open()) return graft::PluginResult::error("File not found: " + path);
            std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
            return graft::PluginResult::from_value({{"content", content}});
        }
        else if (method == "fs.writeFile" || method == "writeFile") {
            std::string path = args.value("path", "");
            std::string content = args.value("content", "");
            if (path.empty()) return graft::PluginResult::error("Path is required");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            std::ofstream file(path, std::ios::binary);
            if (!file.is_open()) return graft::PluginResult::error("Failed to open file for writing");
            file.write(content.c_str(), content.size());
            return graft::PluginResult::ok();
        }
        else if (method == "fs.exists" || method == "exists") {
            std::string path = args.value("path", "");
            if (path.empty()) return graft::PluginResult::error("Path is required");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            bool exists = std::filesystem::exists(path);
            return graft::PluginResult::from_value({{"exists", exists}});
        }
        else if (method == "fs.readDir" || method == "readDir") {
            std::string path = args.value("path", "");
            if (path.empty()) return graft::PluginResult::error("Path is required");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            std::vector<json> entries;
            try {
                for (const auto& entry : std::filesystem::directory_iterator(path)) {
                    json e;
                    e["name"] = entry.path().filename().string();
                    e["isDirectory"] = entry.is_directory();
                    e["size"] = entry.is_regular_file() ? std::filesystem::file_size(entry.path()) : 0;
                    entries.push_back(e);
                }
                return graft::PluginResult::from_value({{"entries", entries}});
            } catch (const std::exception& e) {
                return graft::PluginResult::error(e.what());
            }
        }
        else if (method == "fs.createDir" || method == "createDir") {
            std::string path = args.value("path", "");
            if (path.empty()) return graft::PluginResult::error("Path is required");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            if (std::filesystem::create_directories(path)) {
                return graft::PluginResult::ok();
            }
            return graft::PluginResult::error("Failed to create directory");
        }
        else if (method == "fs.deleteFile" || method == "deleteFile") {
            std::string path = args.value("path", "");
            if (path.empty()) return graft::PluginResult::error("Path is required");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            if (std::filesystem::remove(path)) {
                return graft::PluginResult::ok();
            }
            return graft::PluginResult::error("Failed to delete file");
        }
        else if (method == "fs.deleteDir" || method == "deleteDir") {
            std::string path = args.value("path", "");
            bool recursive = args.value("recursive", false);
            if (path.empty()) return graft::PluginResult::error("Path is required");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            if (recursive) {
                std::filesystem::remove_all(path);
            } else {
                std::filesystem::remove(path);
            }
            return graft::PluginResult::ok();
        }
        else if (method == "fs.copyFile" || method == "copyFile") {
            std::string src = args.contains("src") ? args["src"].get<std::string>() : args.value("from", "");
            std::string dest = args.contains("dest") ? args["dest"].get<std::string>() : args.value("to", "");
            if (src.empty() || dest.empty()) return graft::PluginResult::error("Source and destination are required");
            if (!is_safe_path(src) || !is_safe_path(dest)) return graft::PluginResult::error("Path traversal denied");

            std::filesystem::copy_file(src, dest, std::filesystem::copy_options::overwrite_existing);
            return graft::PluginResult::ok();
        }
        else if (method == "fs.getStats" || method == "getStats") {
            std::string path = args.value("path", "");
            if (path.empty()) return graft::PluginResult::error("Path is required");
            if (!is_safe_path(path)) return graft::PluginResult::error("Path traversal denied");

            try {
                auto status = std::filesystem::status(path);
                json stats;
                stats["size"] = std::filesystem::is_regular_file(status) ? std::filesystem::file_size(path) : 0;
                stats["isDirectory"] = std::filesystem::is_directory(status);
                stats["isSymbolicLink"] = std::filesystem::is_symlink(status);
                
                auto last_write = std::filesystem::last_write_time(path);
                auto sct = std::chrono::time_point_cast<std::chrono::seconds>(last_write - std::filesystem::file_time_type::clock::now() + std::chrono::system_clock::now());
                stats["lastModified"] = sct.time_since_epoch().count();

                return graft::PluginResult::from_value(stats);
            } catch (const std::exception& e) {
                return graft::PluginResult::error(e.what());
            }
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
            
            // On Windows, drive letters might be different case
            std::string s_root = app_root.string();
            std::string s_path = p.string();

            // ctx_->log_info("Checking safety: " + s_path + " against " + s_root);
            
            // Basic case-insensitive root check
            auto to_lower = [](std::string s) {
                std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c){ return std::tolower(c); });
                return s;
            };

            std::string low_root = to_lower(s_root);
            std::string low_path = to_lower(s_path);

            if (low_path.find(low_root) == 0) {
                return true;
            }
            
            ctx_->log_error("Security Denied: Path " + s_path + " is outside of app root " + s_root);
            return false;
        } catch (...) {
            return false;
        }
    }
};

GRAFT_PLUGIN(FSPlugin)
