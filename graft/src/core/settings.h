#ifndef GRAFT_SETTINGS_H
#define GRAFT_SETTINGS_H

#include <string>
#include <unordered_map>
#include <vector>
#include <nlohmann/json.hpp>

namespace graft {

struct WindowConfig {
    std::string title = "Graft App";
    int width = 1200;
    int height = 800;
    int minWidth = 400;
    int minHeight = 300;
    bool resizable = true;
    bool fullScreen = false;
    bool center = true;
    bool alwaysOnTop = false;
    bool persistState = false;
    bool borderless = false;
    bool vibrancy = false;
    std::string vibrancyType = "mica"; // mica, acrylic, or auto
};

struct SecurityConfig {
    std::vector<std::string> allowedOrigins;
    std::string csp;
    bool enableRemoteDebugging = false;
};

struct AppConfig {
    std::string applicationId = "com.graft.app";
    std::string version = "1.0.0";
    WindowConfig window;
    std::unordered_map<std::string, std::string> plugins;
    std::unordered_map<std::string, std::vector<std::string>> permissions;
    SecurityConfig security;
    std::string startUrl = "app/index.html";
    int httpPort = 0;  // 0 = auto-find free port
    bool devMode = false;
};

class Settings {
public:
    Settings();

    bool load(const std::string& config_path);
    bool save() const;
    std::string get(const std::string& key) const;
    bool set(const std::string& key, const std::string& value);
    nlohmann::json get_json() const;
    const AppConfig& get_app_config() const;

private:
    void update_config_from_json(const nlohmann::json& j);
    AppConfig config_;
    std::string config_path_;
};

} // namespace graft

#endif
