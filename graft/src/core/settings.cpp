#include "settings.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <iostream>

using json = nlohmann::json;

namespace graft {

Settings::Settings() {}

bool Settings::load(const std::string& config_path) {
    config_path_ = config_path;

    std::ifstream file(config_path);
    if (!file.is_open()) {
        std::cerr << "Failed to open config: " << config_path << std::endl;
        return false;
    }

    try {
        json j;
        file >> j;

        config_.applicationId = j.value("applicationId", "com.graft.app");
        config_.version = j.value("version", "1.0.0");
        config_.startUrl = j.value("startUrl", "app/index.html");
        config_.httpPort = j.value("httpPort", 0);
        config_.devMode = j.value("devMode", false);

        // Window config
        if (j.contains("window")) {
            const auto& w = j["window"];
            config_.window.title = w.value("title", "Graft App");
            config_.window.width = w.value("width", 1200);
            config_.window.height = w.value("height", 800);
            config_.window.minWidth = w.value("minWidth", 400);
            config_.window.minHeight = w.value("minHeight", 300);
            config_.window.resizable = w.value("resizable", true);
            config_.window.fullScreen = w.value("fullScreen", false);
            config_.window.center = w.value("center", true);
            config_.window.alwaysOnTop = w.value("alwaysOnTop", false);
            config_.window.persistState = w.value("persistState", false);
            config_.window.borderless = w.value("borderless", false);
            config_.window.vibrancy = w.value("vibrancy", false);
            config_.window.vibrancyType = w.value("vibrancyType", "mica");
        }

        // Plugins config
        if (j.contains("plugins") && j["plugins"].is_array()) {
            for (const auto& p : j["plugins"]) {
                std::string name = p.value("name", "");
                std::string path = p.value("path", "");
                bool enabled = p.value("enabled", true);
                if (!name.empty() && !path.empty() && enabled) {
                    config_.plugins[name] = path;
                }
            }
        }

        // Permissions config
        if (j.contains("permissions") && j["permissions"].is_object()) {
            for (auto& [key, val] : j["permissions"].items()) {
                if (val.is_array()) {
                    std::vector<std::string> perms;
                    for (const auto& p : val) {
                        if (p.is_string()) {
                            perms.push_back(p.get<std::string>());
                        }
                    }
                    config_.permissions[key] = perms;
                }
            }
        }

        // Security config
        if (j.contains("security")) {
            const auto& s = j["security"];
            if (s.contains("allowedOrigins") && s["allowedOrigins"].is_array()) {
                for (const auto& o : s["allowedOrigins"]) {
                    if (o.is_string()) {
                        config_.security.allowedOrigins.push_back(o.get<std::string>());
                    }
                }
            }
            config_.security.csp = s.value("csp", "");
            config_.security.enableRemoteDebugging = s.value("enableRemoteDebugging", false);
        }

        return true;
    } catch (const std::exception& e) {
        std::cerr << "Failed to parse config: " << e.what() << std::endl;
        return false;
    }
}

std::string Settings::get(const std::string& key) const {
    if (key == "applicationId") return config_.applicationId;
    if (key == "version") return config_.version;
    if (key == "startUrl") return config_.startUrl;
    if (key == "window.title") return config_.window.title;
    if (key == "httpPort") return std::to_string(config_.httpPort);
    return "";
}

const AppConfig& Settings::get_app_config() const {
    return config_;
}

} // namespace graft
