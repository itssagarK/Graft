#include "core/menu.h"
#include "core/helpers.h"
#include "webview/window_manager.h"
#include <windows.h>
#include <unordered_map>
#include <mutex>

namespace graft {
namespace menu {

static std::mutex g_mutex;
static UINT g_next_menu_id = 40000;
static std::unordered_map<UINT, std::string> g_id_map;
static std::unordered_map<std::string, MenuCallback> g_callbacks;

// Forward decl
HMENU create_hmenu(const std::vector<MenuItem>& items, bool is_popup);

HMENU create_hmenu(const std::vector<MenuItem>& items, bool is_popup) {
    HMENU hMenu = is_popup ? CreatePopupMenu() : CreateMenu();
    if (!hMenu) return nullptr;

    for (const auto& item : items) {
        if (item.is_separator) {
            AppendMenuW(hMenu, MF_SEPARATOR, 0, nullptr);
            continue;
        }

        UINT flags = MF_STRING;
        if (item.is_disabled) flags |= MF_GRAYED;
        if (item.is_checked) flags |= MF_CHECKED;

        if (!item.submenu.empty()) {
            flags |= MF_POPUP;
            HMENU hSubMenu = create_hmenu(item.submenu, true);
            std::wstring wtext = helpers::utf8_to_wide(item.text);
            AppendMenuW(hMenu, flags, (UINT_PTR)hSubMenu, wtext.c_str());
        } else {
            UINT cmd_id = 0;
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                cmd_id = g_next_menu_id++;
                g_id_map[cmd_id] = item.id;
            }

            std::string text = item.text;
            if (!item.accelerator.empty()) {
                text += "\t" + item.accelerator;
            }
            std::wstring wtext = helpers::utf8_to_wide(text);
            AppendMenuW(hMenu, flags, cmd_id, wtext.c_str());
        }
    }
    return hMenu;
}

bool set_window_menu(const std::string& window_id, const std::vector<MenuItem>& items, MenuCallback callback) {
    HWND hwnd = WindowManager::instance().getHandle(window_id);
    if (!hwnd) return false;

    HMENU hMenu = create_hmenu(items, false);
    if (!hMenu) return false;

    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_callbacks[window_id] = callback;
    }

    HMENU oldMenu = GetMenu(hwnd);
    if (oldMenu) DestroyMenu(oldMenu);

    SetMenu(hwnd, hMenu);
    DrawMenuBar(hwnd);
    return true;
}

bool show_context_menu(const std::string& window_id, const std::vector<MenuItem>& items, MenuCallback callback) {
    HWND hwnd = WindowManager::instance().getHandle(window_id);
    if (!hwnd) return false;

    HMENU hMenu = create_hmenu(items, true);
    if (!hMenu) return false;

    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_callbacks[window_id] = callback;
    }

    POINT pt;
    GetCursorPos(&pt);
    
    SetForegroundWindow(hwnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
    PostMessage(hwnd, WM_NULL, 0, 0); // Fixes a known bug with TrackPopupMenu
    DestroyMenu(hMenu);
    return true;
}

void handle_command(const std::string& window_id, int command_id) {
    std::lock_guard<std::mutex> lock(g_mutex);
    auto it_id = g_id_map.find(command_id);
    if (it_id != g_id_map.end()) {
        auto it_cb = g_callbacks.find(window_id);
        if (it_cb != g_callbacks.end() && it_cb->second) {
            it_cb->second(it_id->second);
        }
    }
}

} // namespace menu
} // namespace graft