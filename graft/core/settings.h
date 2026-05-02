#ifndef GRAFT_SETTINGS_H
#define GRAFT_SETTINGS_H

#include <string>
#include <unordered_map>

namespace graft {

struct WindowConfig {
    std::string title;
    int width = 1200;
    int height = 800;
    int minWidth = 400;
    int minHeight = 300;
    bool resizable = true;
    bool fullScreen = false;
};

struct AppConfig {
    std::string applicationId;
    std::string version;
    WindowConfig window;
    std::unordered_map<std::string, std::string> plugins;
    std::string startUrl;
};

class Settings {
public:
    Settings();

    bool load(const std::string& config_path);
    std::string get(const std::string& key) const;
    const AppConfig& get_app_config() const;

private:
    AppConfig config_;
    std::string config_path_;
};

} // namespace graft
