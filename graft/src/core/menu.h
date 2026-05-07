#ifndef GRAFT_MENU_H
#define GRAFT_MENU_H

#include <string>
#include <vector>
#include <functional>

namespace graft {
namespace menu {

using MenuCallback = std::function<void(const std::string& menu_id)>;

struct MenuItem {
    std::string id;
    std::string text;
    std::string accelerator;
    bool is_separator = false;
    bool is_disabled = false;
    bool is_checked = false;
    std::vector<MenuItem> submenu;
};

/**
 * @brief Sets the top-level application menu for a specific window.
 * @param window_id The ID of the window to attach the menu to.
 * @param items The menu hierarchy.
 * @param callback The function to call when an item is clicked.
 * @return True if successful.
 */
bool set_window_menu(const std::string& window_id, const std::vector<MenuItem>& items, MenuCallback callback);

/**
 * @brief Shows a context (popup) menu at the current cursor position.
 * @param window_id The ID of the window the menu belongs to.
 * @param items The menu items.
 * @param callback The function to call when an item is clicked.
 * @return True if successful.
 */
bool show_context_menu(const std::string& window_id, const std::vector<MenuItem>& items, MenuCallback callback);

// Internal: Called by WindowManager when WM_COMMAND is received
void handle_command(const std::string& window_id, int command_id);

} // namespace menu
} // namespace graft

#endif // GRAFT_MENU_H