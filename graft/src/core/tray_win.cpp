#include "core/tray.h"
#include "core/helpers.h"
#include "core/logger.h"
#include <windows.h>
#include <shellapi.h>
#include <unordered_map>
#include <mutex>

#pragma comment(lib, "shell32.lib")

namespace graft {
namespace tray {

#define WM_TRAYICON (WM_USER + 1)
#define TRAY_ICON_ID 1

static std::mutex g_mutex;
static HWND g_tray_hwnd = nullptr;
static HICON g_tray_icon = nullptr;
static NOTIFYICONDATAW g_nid = {};
static TrayCallback g_callback;
static HMENU g_hmenu = nullptr;

static UINT g_next_tray_cmd_id = 50000;
static std::unordered_map<UINT, std::string> g_id_map;

static HMENU create_tray_hmenu(const std::vector<MenuItem>& items) {
    HMENU hMenu = CreatePopupMenu();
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
            HMENU hSubMenu = create_tray_hmenu(item.submenu);
            std::wstring wtext = helpers::utf8_to_wide(item.text);
            AppendMenuW(hMenu, flags, (UINT_PTR)hSubMenu, wtext.c_str());
        } else {
            UINT cmd_id = 0;
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                cmd_id = g_next_tray_cmd_id++;
                g_id_map[cmd_id] = item.id;
            }

            std::wstring wtext = helpers::utf8_to_wide(item.text);
            AppendMenuW(hMenu, flags, cmd_id, wtext.c_str());
        }
    }
    return hMenu;
}

static LRESULT CALLBACK TrayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_TRAYICON: {
            if (LOWORD(lParam) == WM_RBUTTONUP || LOWORD(lParam) == WM_LBUTTONUP) {
                if (g_hmenu) {
                    POINT pt;
                    GetCursorPos(&pt);
                    SetForegroundWindow(hwnd);
                    TrackPopupMenu(g_hmenu, TPM_BOTTOMALIGN | TPM_RIGHTBUTTON, pt.x, pt.y, 0, hwnd, nullptr);
                    PostMessage(hwnd, WM_NULL, 0, 0);
                }
            }
            break;
        }
        case WM_COMMAND: {
            UINT cmd_id = LOWORD(wParam);
            std::string id;
            TrayCallback cb;
            {
                std::lock_guard<std::mutex> lock(g_mutex);
                auto it = g_id_map.find(cmd_id);
                if (it != g_id_map.end()) {
                    id = it->second;
                }
                cb = g_callback;
            }
            if (!id.empty() && cb) {
                cb(id);
            }
            break;
        }
        case WM_DESTROY: {
            if (g_tray_icon) {
                DestroyIcon(g_tray_icon);
                g_tray_icon = nullptr;
            }
            if (g_hmenu) {
                DestroyMenu(g_hmenu);
                g_hmenu = nullptr;
            }
            break;
        }
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

bool init(const std::string& icon_path, const std::string& tooltip) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_tray_hwnd) return true; // Already initialized

    WNDCLASSEXW wc = {};
    wc.cbSize = sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = TrayWndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"GraftTrayWindow";
    RegisterClassExW(&wc);

    g_tray_hwnd = CreateWindowExW(0, L"GraftTrayWindow", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, wc.hInstance, nullptr);
    if (!g_tray_hwnd) {
        GLOG_ERROR("Failed to create tray hidden window.");
        return false;
    }

    std::wstring wicon_path = helpers::utf8_to_wide(icon_path);
    g_tray_icon = (HICON)LoadImageW(nullptr, wicon_path.c_str(), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_LOADFROMFILE);
    
    if (!g_tray_icon) {
        // Fallback to default app icon
        g_tray_icon = LoadIconW(nullptr, (LPCWSTR)IDI_APPLICATION);
    }

    g_nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_nid.hWnd = g_tray_hwnd;
    g_nid.uID = TRAY_ICON_ID;
    g_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_nid.uCallbackMessage = WM_TRAYICON;
    g_nid.hIcon = g_tray_icon;
    
    std::wstring wtooltip = helpers::utf8_to_wide(tooltip);
    wcsncpy_s(g_nid.szTip, wtooltip.c_str(), 127);

    if (!Shell_NotifyIconW(NIM_ADD, &g_nid)) {
        GLOG_ERROR("Failed to add tray icon.");
        return false;
    }

    return true;
}

void set_menu(const std::vector<MenuItem>& items, TrayCallback callback) {
    std::lock_guard<std::mutex> lock(g_mutex);
    
    if (g_hmenu) {
        DestroyMenu(g_hmenu);
        g_hmenu = nullptr;
    }
    
    g_id_map.clear();
    g_callback = callback;
    g_hmenu = create_tray_hmenu(items);
}

void cleanup() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_tray_hwnd) {
        Shell_NotifyIconW(NIM_DELETE, &g_nid);
        DestroyWindow(g_tray_hwnd);
        g_tray_hwnd = nullptr;
    }
}

} // namespace tray
} // namespace graft