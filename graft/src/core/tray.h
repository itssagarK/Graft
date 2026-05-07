#ifndef GRAFT_TRAY_H
#define GRAFT_TRAY_H

#include <string>
#include <vector>
#include <functional>

namespace graft {
namespace tray {

using TrayCallback = std::function<void(const std::string& menu_id)>;

struct MenuItem {
    std::string id;
    std::string text;
    bool is_separator = false;
    bool is_disabled = false;
    bool is_checked = false;
    std::vector<MenuItem> submenu;
};

/**
 * @brief Initialize the system tray icon.
 * @param icon_path Path to the .ico or .png file.
 * @param tooltip The tooltip to display on hover.
 * @return True if successful.
 */
bool init(const std::string& icon_path, const std::string& tooltip);

/**
 * @brief Set the context menu for the system tray icon.
 * @param items The menu items.
 * @param callback The function to call when an item is clicked.
 */
void set_menu(const std::vector<MenuItem>& items, TrayCallback callback);

/**
 * @brief Clean up and remove the tray icon.
 */
void cleanup();

} // namespace tray
} // namespace graft

#endif // GRAFT_TRAY_H