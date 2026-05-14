#include "webview/window_manager.h"
#include "core/helpers.h"
#include "core/logger.h"
#include "core/menu.h"

#include <dwmapi.h>
#include <shellscalingapi.h>
#include <uxtheme.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")

// Dark mode attribute (Windows 10 1809+)
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif

namespace graft {

WindowManager& WindowManager::instance() {
    static WindowManager inst;
    return inst;
}

void WindowManager::registerWindow(const std::string& id, HWND hwnd) {
    windows_[id] = hwnd;
    hwndToId_[hwnd] = id;
    states_[id] = {};

    setDpiAwareness();
    applyDarkMode(hwnd);

    GLOG_INFO("WindowManager: Registered window " + id);
}

void WindowManager::unregisterWindow(const std::string& id) {
    auto it = windows_.find(id);
    if (it != windows_.end()) {
        hwndToId_.erase(it->second);
        windows_.erase(it);
        states_.erase(id);
        minSizes_.erase(id);
        maxSizes_.erase(id);
        GLOG_INFO("WindowManager: Unregistered window " + id);
    }
}

HWND WindowManager::getHandle(const std::string& id) const {
    auto it = windows_.find(id);
    return (it != windows_.end()) ? it->second : nullptr;
}

std::string WindowManager::getWindowId(HWND hwnd) const {
    auto it = hwndToId_.find(hwnd);
    return (it != hwndToId_.end()) ? it->second : "";
}

void WindowManager::setEventHandler(const std::string& id, WindowEventHandler handler) {
    eventHandlers_[id] = handler;
}

void WindowManager::dispatchEvent(const std::string& id, WindowEvent event, const std::string& jsonData) {
    auto it = eventHandlers_.find(id);
    if (it != eventHandlers_.end() && it->second) {
        it->second(event, jsonData);
    }
}

void WindowManager::broadcastEvent(WindowEvent event, const std::string& jsonData) {
    for (const auto& [id, handler] : eventHandlers_) {
        if (handler) {
            handler(event, jsonData);
        }
    }
}

std::string WindowManager::eventToName(WindowEvent event) const {
    switch (event) {
        case WindowEvent::Close:            return "windowClose";
        case WindowEvent::Focus:            return "windowFocus";
        case WindowEvent::Blur:             return "windowBlur";
        case WindowEvent::FullscreenEnter:  return "windowFullscreenEnter";
        case WindowEvent::FullscreenExit:   return "windowFullscreenExit";
        case WindowEvent::Minimize:         return "windowMinimize";
        case WindowEvent::Restore:          return "windowRestore";
        case WindowEvent::Show:             return "windowShow";
        case WindowEvent::Hide:             return "windowHide";
        case WindowEvent::Maximize:         return "windowMaximize";
        case WindowEvent::Resize:           return "windowResize";
        case WindowEvent::Move:             return "windowMove";
        default:                            return "unknown";
    }
}

// ===== State Queries =====

bool WindowManager::isFullscreen(const std::string& id) const {
    auto it = states_.find(id);
    return (it != states_.end()) ? it->second.isFullscreen : false;
}

bool WindowManager::isMaximized(const std::string& id) const {
    HWND hwnd = getHandle(id);
    return hwnd ? (IsZoomed(hwnd) != 0) : false;
}

bool WindowManager::isMinimized(const std::string& id) const {
    HWND hwnd = getHandle(id);
    return hwnd ? (IsIconic(hwnd) != 0) : false;
}

bool WindowManager::isVisible(const std::string& id) const {
    HWND hwnd = getHandle(id);
    return hwnd ? (IsWindowVisible(hwnd) != 0) : false;
}

// ===== Window Control =====

void WindowManager::setTitle(const std::string& id, const std::string& title) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    std::wstring wtitle = helpers::utf8_to_wide(title);
    SetWindowTextW(hwnd, wtitle.c_str());
}

std::string WindowManager::getTitle(const std::string& id) const {
    HWND hwnd = getHandle(id);
    if (!hwnd) return "";
    int len = GetWindowTextLengthW(hwnd);
    if (len == 0) return "";
    std::wstring wtitle(len + 1, 0);
    if (!GetWindowTextW(hwnd, &wtitle[0], len + 1)) return "";
    wtitle.resize(len);
    return helpers::wide_to_utf8(wtitle);
}

void WindowManager::setSize(const std::string& id, int width, int height) {
    HWND hwnd = getHandle(id);
    if (!hwnd || width <= 0 || height <= 0) return;
    SetWindowPos(hwnd, nullptr, 0, 0, width, height,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void WindowManager::getSize(const std::string& id, int& width, int& height) const {
    width = 0; height = 0;
    HWND hwnd = getHandle(id);
    if (!hwnd) return;

    if (IsIconic(hwnd)) {
        WINDOWPLACEMENT wp = { sizeof(WINDOWPLACEMENT) };
        GetWindowPlacement(hwnd, &wp);
        width = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
        height = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
    } else {
        RECT rect;
        GetWindowRect(hwnd, &rect);
        width = rect.right - rect.left;
        height = rect.bottom - rect.top;
    }
}

void WindowManager::setMinSize(const std::string& id, int minWidth, int minHeight) {
    minSizes_[id] = { minWidth, minHeight };
}

void WindowManager::setMaxSize(const std::string& id, int maxWidth, int maxHeight) {
    maxSizes_[id] = { maxWidth, maxHeight };
}

void WindowManager::setPosition(const std::string& id, int x, int y) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    SetWindowPos(hwnd, nullptr, x, y, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void WindowManager::getPosition(const std::string& id, int& x, int& y) const {
    x = 0; y = 0;
    HWND hwnd = getHandle(id);
    if (!hwnd) return;

    if (IsIconic(hwnd)) {
        WINDOWPLACEMENT wp = { sizeof(WINDOWPLACEMENT) };
        GetWindowPlacement(hwnd, &wp);
        x = wp.rcNormalPosition.left;
        y = wp.rcNormalPosition.top;
    } else {
        RECT rect;
        GetWindowRect(hwnd, &rect);
        x = rect.left;
        y = rect.top;
    }
}

void WindowManager::center(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;

    int width, height;
    getSize(id, width, height);

    RECT screenRect;
    GetWindowRect(GetDesktopWindow(), &screenRect);

    int x = ((screenRect.right - screenRect.left) - width) / 2;
    int y = ((screenRect.bottom - screenRect.top) - height) / 2;

    setPosition(id, x, y);
}

void WindowManager::minimize(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd || isMinimized(id)) return;
    ShowWindow(hwnd, SW_MINIMIZE);
}

void WindowManager::maximize(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd || isMaximized(id)) return;
    ShowWindow(hwnd, SW_MAXIMIZE);
    SetForegroundWindow(hwnd);
}

void WindowManager::unmaximize(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd || !isMaximized(id)) return;
    ShowWindow(hwnd, SW_RESTORE);
    SetForegroundWindow(hwnd);
}

void WindowManager::restore(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    ShowWindow(hwnd, SW_RESTORE);
}

void WindowManager::show(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd || isVisible(id)) return;
    ShowWindow(hwnd, SW_SHOW);
    SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);

    if (!SetForegroundWindow(hwnd)) {
        FLASHWINFO fi = {};
        fi.cbSize = sizeof(FLASHWINFO);
        fi.hwnd = hwnd;
        fi.dwFlags = FLASHW_TRAY | FLASHW_TIMERNOFG;
        fi.uCount = 0;
        fi.dwTimeout = 0;
        FlashWindowEx(&fi);
    }

    states_[id].isVisible = true;
    dispatchEvent(id, WindowEvent::Show);
}

void WindowManager::hide(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd || !isVisible(id)) return;
    ShowWindow(hwnd, SW_HIDE);
    states_[id].isVisible = false;
    dispatchEvent(id, WindowEvent::Hide);
}

void WindowManager::focus(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    SetForegroundWindow(hwnd);
}

void WindowManager::close(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    PostMessageW(hwnd, WM_CLOSE, 0, 0);
}

// ===== Advanced Window Features =====

void WindowManager::setFullscreen(const std::string& id, bool fullscreen) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;

    auto& state = states_[id];

    if (fullscreen && !state.isFullscreen) {
        state.savedStyle = GetWindowLong(hwnd, GWL_STYLE);
        state.savedExStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
        GetWindowRect(hwnd, &state.savedRect);

        DWORD newStyle = state.savedStyle & ~(WS_CAPTION | WS_THICKFRAME);
        DWORD newExStyle = state.savedExStyle & ~(WS_EX_DLGMODALFRAME |
            WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);

        SetWindowLong(hwnd, GWL_STYLE, newStyle);
        SetWindowLong(hwnd, GWL_EXSTYLE, newExStyle);

        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);

        SetWindowPos(hwnd, nullptr,
            mi.rcMonitor.left, mi.rcMonitor.top,
            mi.rcMonitor.right - mi.rcMonitor.left,
            mi.rcMonitor.bottom - mi.rcMonitor.top,
            SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

        state.isFullscreen = true;
        dispatchEvent(id, WindowEvent::FullscreenEnter);

    } else if (!fullscreen && state.isFullscreen) {
        SetWindowLong(hwnd, GWL_STYLE, state.savedStyle);
        SetWindowLong(hwnd, GWL_EXSTYLE, state.savedExStyle);

        SetWindowPos(hwnd, nullptr,
            state.savedRect.left, state.savedRect.top,
            state.savedRect.right - state.savedRect.left,
            state.savedRect.bottom - state.savedRect.top,
            SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

        state.isFullscreen = false;
        dispatchEvent(id, WindowEvent::FullscreenExit);
    }
}

void WindowManager::setAlwaysOnTop(const std::string& id, bool onTop) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    SetWindowPos(hwnd, onTop ? HWND_TOPMOST : HWND_NOTOPMOST,
        0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    states_[id].isAlwaysOnTop = onTop;
}

void WindowManager::setBorderless(const std::string& id, bool borderless) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    DWORD style = GetWindowLong(hwnd, GWL_STYLE);
    if (borderless) {
        style &= ~(WS_CAPTION | WS_THICKFRAME);
    } else {
        style |= (WS_CAPTION | WS_THICKFRAME);
    }
    SetWindowLong(hwnd, GWL_STYLE, style);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    states_[id].isBorderless = borderless;
}

void WindowManager::setResizable(const std::string& id, bool resizable) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    DWORD style = GetWindowLong(hwnd, GWL_STYLE);
    if (!resizable) {
        style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    } else {
        style |= (WS_THICKFRAME | WS_MAXIMIZEBOX);
    }
    SetWindowLong(hwnd, GWL_STYLE, style);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void WindowManager::setIcon(const std::string& id, const std::string& iconPath) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;

    std::wstring wpath = helpers::utf8_to_wide(iconPath);
    HICON icon = (HICON)LoadImageW(
        nullptr, wpath.c_str(), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
        LR_LOADFROMFILE | LR_DEFAULTCOLOR);

    if (icon) {
        SendMessage(hwnd, WM_SETICON, ICON_BIG, (LPARAM)icon);
        SendMessage(hwnd, WM_SETICON, ICON_SMALL, (LPARAM)icon);
    } else {
        GLOG_WARN("Failed to load icon: " + iconPath);
    }
}

void WindowManager::setOpacity(const std::string& id, float opacity) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    if (opacity < 0.0f) opacity = 0.0f;
    if (opacity > 1.0f) opacity = 1.0f;

    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    SetWindowLong(hwnd, GWL_EXSTYLE, exStyle | WS_EX_LAYERED);
    SetLayeredWindowAttributes(hwnd, 0, (BYTE)(255 * opacity), LWA_ALPHA);
}

void WindowManager::beginDrag(const std::string& id) {
    HWND hwnd = getHandle(id);
    if (!hwnd) return;
    ReleaseCapture();
    SendMessage(hwnd, WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0);
}

// ===== DPI =====

double WindowManager::getScaleFactor(const std::string& id) const {
    return getDpi(id) / 96.0;
}

int WindowManager::getDpi(const std::string& id) const {
    HWND hwnd = getHandle(id);
    HMODULE user32 = GetModuleHandleA("User32.dll");
    if (user32) {
        typedef UINT (WINAPI *GetDpiForWindowFn)(HWND);
        auto fn = (GetDpiForWindowFn)GetProcAddress(user32, "GetDpiForWindow");
        if (fn && hwnd) {
            return fn(hwnd);
        }

        typedef UINT (WINAPI *GetDpiForSystemFn)();
        auto fn2 = (GetDpiForSystemFn)GetProcAddress(user32, "GetDpiForSystem");
        if (fn2) {
            return fn2();
        }
    }
    return 96;
}

// ===== Win32 WndProc Integration =====

LRESULT WindowManager::handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) {
    handled = false;
    std::string id = getWindowId(hwnd);
    if (id.empty()) return 0;

    auto& state = states_[id];

    switch (msg) {
        case WM_SIZE: {
            switch (wParam) {
                case SIZE_MINIMIZED:
                    state.isMinimized = true;
                    dispatchEvent(id, WindowEvent::Minimize);
                    break;
                case SIZE_RESTORED:
                    if (state.isMinimized) {
                        state.isMinimized = false;
                        dispatchEvent(id, WindowEvent::Restore);
                    }
                    break;
                case SIZE_MAXIMIZED:
                    state.isMinimized = false;
                    state.isMaximized = true;
                    dispatchEvent(id, WindowEvent::Maximize);
                    break;
            }

            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            std::string json = "{\"width\":" + std::to_string(w) +
                               ",\"height\":" + std::to_string(h) + "}";
            dispatchEvent(id, WindowEvent::Resize, json);
            break;
        }

        case WM_MOVE: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            std::string json = "{\"x\":" + std::to_string(x) +
                               ",\"y\":" + std::to_string(y) + "}";
            dispatchEvent(id, WindowEvent::Move, json);
            break;
        }

        case WM_ACTIVATE: {
            if (LOWORD(wParam) == WA_INACTIVE) {
                dispatchEvent(id, WindowEvent::Blur);
            } else {
                dispatchEvent(id, WindowEvent::Focus);
            }
            break;
        }

        case WM_CLOSE: {
            dispatchEvent(id, WindowEvent::Close);
            break;
        }

        case WM_COMMAND: {
            if (HIWORD(wParam) == 0) { // Menu command
                UINT cmd_id = LOWORD(wParam);
                graft::menu::handle_command(id, cmd_id);
                handled = true;
                return 0;
            }
            break;
        }

        case WM_GETMINMAXINFO: {
            auto mmi = (LPMINMAXINFO)lParam;
            if (maxSizes_.count(id)) {
                mmi->ptMaxSize = maxSizes_[id];
                mmi->ptMaxTrackSize = maxSizes_[id];
            }
            if (minSizes_.count(id)) {
                mmi->ptMinTrackSize = minSizes_[id];
            }
            handled = true;
            return 0;
        }

        case WM_DPICHANGED: {
            RECT* suggested = (RECT*)lParam;
            SetWindowPos(hwnd, nullptr,
                suggested->left, suggested->top,
                suggested->right - suggested->left,
                suggested->bottom - suggested->top,
                SWP_NOZORDER | SWP_NOACTIVATE);
            handled = true;
            return 0;
        }
    }

    return 0;
}

// ===== Private Helpers =====

void WindowManager::setDpiAwareness() {
    static bool initialized = false;
    if (initialized) return;
    initialized = true;

    HMODULE user32 = LoadLibraryA("User32.dll");
    if (user32) {
        typedef BOOL (WINAPI *SetPDAC)(DPI_AWARENESS_CONTEXT);
        auto fn = (SetPDAC)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (fn) {
            fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
            return;
        }
    }

    HMODULE shcore = LoadLibraryA("Shcore.dll");
    if (shcore) {
        typedef HRESULT (WINAPI *SetPDA)(int);
        auto fn = (SetPDA)GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (fn) {
            fn(2);
        }
    }
}

void WindowManager::applyDarkMode(HWND hwnd) {
    if (!hwnd) return;

    HKEY hKey;
    DWORD useLightTheme = 1;
    DWORD size = sizeof(useLightTheme);

    if (RegOpenKeyExW(HKEY_CURRENT_USER,
            L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
            0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, nullptr,
            (LPBYTE)&useLightTheme, &size);
        RegCloseKey(hKey);
    }

    BOOL darkMode = (useLightTheme == 0) ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE,
        &darkMode, sizeof(darkMode));
}

} // namespace graft
