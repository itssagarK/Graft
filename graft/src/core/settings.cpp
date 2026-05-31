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
        update_config_from_json(j);
        return true;
    } catch (const std::exception& e) {
        std::cerr << "Failed to parse config: " << e.what() << std::endl;
        return false;
    }
}

bool Settings::save() const {
    if (config_path_.empty()) return false;
    std::ofstream file(config_path_);
    if (!file.is_open()) return false;
    file << get_json().dump(4);
    return true;
}

void Settings::update_config_from_json(const nlohmann::json& j) {
    config_.applicationId = j.value("applicationId", config_.applicationId);
    config_.version = j.value("version", config_.version);
    config_.startUrl = j.value("startUrl", config_.startUrl);
    config_.httpPort = j.value("httpPort", config_.httpPort);
    config_.devMode = j.value("devMode", config_.devMode);

    // Window config
    if (j.contains("window")) {
        const auto& w = j["window"];
        config_.window.title = w.value("title", config_.window.title);
        config_.window.width = w.value("width", config_.window.width);
        config_.window.height = w.value("height", config_.window.height);
        config_.window.minWidth = w.value("minWidth", config_.window.minWidth);
        config_.window.minHeight = w.value("minHeight", config_.window.minHeight);
        config_.window.resizable = w.value("resizable", config_.window.resizable);
        config_.window.fullScreen = w.value("fullScreen", config_.window.fullScreen);
        config_.window.center = w.value("center", config_.window.center);
        config_.window.alwaysOnTop = w.value("alwaysOnTop", config_.window.alwaysOnTop);
        config_.window.persistState = w.value("persistState", config_.window.persistState);
        config_.window.borderless = w.value("borderless", config_.window.borderless);
        config_.window.vibrancy = w.value("vibrancy", config_.window.vibrancy);
        config_.window.vibrancyType = w.value("vibrancyType", config_.window.vibrancyType);
    }

    // Plugins config
    if (j.contains("plugins") && j["plugins"].is_array()) {
        config_.plugins.clear();
        for (const auto& p : j["plugins"]) {
            if (p.is_string()) {
                // Support simple string array ["fs", "os"]
                config_.plugins[p.get<std::string>()] = ""; 
            } else if (p.is_object()) {
                // Support object array [{"name": "fs", "path": "..."}]
                std::string name = p.value("name", "");
                std::string path = p.value("path", "");
                bool enabled = p.value("enabled", true);
                if (!name.empty() && enabled) {
                    config_.plugins[name] = path;
                }
            }
        }
    }

    // Permissions config
    if (j.contains("permissions") && j["permissions"].is_object()) {
        config_.permissions.clear();
        for (auto const& [key, val] : j["permissions"].items()) {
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
            config_.security.allowedOrigins.clear();
            for (const auto& o : s["allowedOrigins"]) {
                if (o.is_string()) {
                    config_.security.allowedOrigins.push_back(o.get<std::string>());
                }
            }
        }
        config_.security.csp = s.value("csp", config_.security.csp);
        config_.security.enableRemoteDebugging = s.value("enableRemoteDebugging", config_.security.enableRemoteDebugging);
    }
}

json Settings::get_json() const {
    json j;
    j["applicationId"] = config_.applicationId;
    j["version"] = config_.version;
    j["startUrl"] = config_.startUrl;
    j["httpPort"] = config_.httpPort;
    j["devMode"] = config_.devMode;

    j["window"] = {
        {"title", config_.window.title},
        {"width", config_.window.width},
        {"height", config_.window.height},
        {"minWidth", config_.window.minWidth},
        {"minHeight", config_.window.minHeight},
        {"resizable", config_.window.resizable},
        {"fullScreen", config_.window.fullScreen},
        {"center", config_.window.center},
        {"alwaysOnTop", config_.window.alwaysOnTop},
        {"persistState", config_.window.persistState},
        {"borderless", config_.window.borderless},
        {"vibrancy", config_.window.vibrancy},
        {"vibrancyType", config_.window.vibrancyType}
    };

    json plugins = json::array();
    for (auto const& [name, path] : config_.plugins) {
        plugins.push_back({{"name", name}, {"path", path}, {"enabled", true}});
    }
    j["plugins"] = plugins;

    json perms = json::object();
    for (auto const& [name, list] : config_.permissions) {
        perms[name] = list;
    }
    j["permissions"] = perms;

    j["security"] = {
        {"allowedOrigins", config_.security.allowedOrigins},
        {"csp", config_.security.csp},
        {"enableRemoteDebugging", config_.security.enableRemoteDebugging}
    };

    return j;
}

std::string Settings::get(const std::string& key) const {
    if (key == "applicationId") return config_.applicationId;
    if (key == "version") return config_.version;
    if (key == "startUrl") return config_.startUrl;
    if (key == "window.title") return config_.window.title;
    if (key == "httpPort") return std::to_string(config_.httpPort);
    return "";
}

bool Settings::set(const std::string& key, const std::string& value) {
    if (key == "window.title") {
        config_.window.title = value;
        return true;
    }
    // More keys can be added here as needed
    return false;
}

const AppConfig& Settings::get_app_config() const {
    return config_;
}

} // namespace graft
