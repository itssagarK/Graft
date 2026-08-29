#include "webview/window_manager.h"
#include "core/helpers.h"
#include "core/logger.h"
#include "core/menu.h"
#include <nlohmann/json.hpp>
#include <mutex>

using json = nlohmann::json;

#ifdef _WIN32
#include <dwmapi.h>
#include <shellscalingapi.h>
#include <uxtheme.h>
#include <windowsx.h>
#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "uxtheme.lib")
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#endif

namespace graft {

static std::mutex g_win_mutex;

WindowManager& WindowManager::instance() {
    static WindowManager inst;
    return inst;
}

void WindowManager::registerWindow(const std::string& id, NativeHandle handle) {
    std::lock_guard<std::mutex> lock(g_win_mutex);
    windows_[id] = handle;
    handleToId_[handle] = id;
    states_[id] = {};

#ifdef _WIN32
    setDpiAwareness();
    applyDarkMode(handle);
#endif

    GLOG_INFO("WindowManager: Registered window " + id);
}

void WindowManager::unregisterWindow(const std::string& id) {
    auto it = windows_.find(id);
    if (it != windows_.end()) {
        handleToId_.erase(it->second);
        windows_.erase(it);
        states_.erase(id);
        minSizes_.erase(id);
        maxSizes_.erase(id);
        GLOG_INFO("WindowManager: Unregistered window " + id);
    }
}

NativeHandle WindowManager::getHandle(const std::string& id) const {
    auto it = windows_.find(id);
    return (it != windows_.end()) ? it->second : nullptr;
}

std::string WindowManager::getWindowId(NativeHandle handle) const {
    auto it = handleToId_.find(handle);
    return (it != handleToId_.end()) ? it->second : "";
}

void WindowManager::setEventHandler(const std::string& id, WindowEventHandler handler) {
    eventHandlers_[id] = handler;
}

void WindowManager::dispatchEvent(const std::string& id, WindowEvent event, const std::string& jsonData) {
    WindowEventHandler handler;
    {
        std::lock_guard<std::mutex> lock(g_win_mutex);
        auto it = eventHandlers_.find(id);
        if (it != eventHandlers_.end()) {
            handler = it->second;
        }
    }
    if (handler) handler(event, jsonData);
}

void WindowManager::broadcastEvent(WindowEvent event, const std::string& jsonData) {
    std::vector<WindowEventHandler> handlers;
    {
        std::lock_guard<std::mutex> lock(g_win_mutex);
        for (const auto& [id, handler] : eventHandlers_) {
            if (handler) handlers.push_back(handler);
        }
    }
    for (const auto& handler : handlers) {
        handler(event, jsonData);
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
        case WindowEvent::AppearanceChange: return "appearanceChange";
        default:                            return "unknown";
    }
}

// ===== State Queries =====

bool WindowManager::isFullscreen(const std::string& id) const {
    auto it = states_.find(id);
    return (it != states_.end()) ? it->second.isFullscreen : false;
}

bool WindowManager::isMaximized(const std::string& id) const {
#ifdef _WIN32
    HWND hwnd = (HWND)getHandle(id);
    return hwnd ? (IsZoomed(hwnd) != 0) : false;
#else
    return false; // TODO: Implement for Unix
#endif
}

bool WindowManager::isMinimized(const std::string& id) const {
#ifdef _WIN32
    HWND hwnd = (HWND)getHandle(id);
    return hwnd ? (IsIconic(hwnd) != 0) : false;
#else
    return false; // TODO: Implement for Unix
#endif
}

bool WindowManager::isVisible(const std::string& id) const {
#ifdef _WIN32
    HWND hwnd = (HWND)getHandle(id);
    return hwnd ? (IsWindowVisible(hwnd) != 0) : false;
#else
    return true; // TODO: Implement for Unix
#endif
}

// ===== Window Control =====

void WindowManager::setTitle(const std::string& id, const std::string& title) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    SetWindowTextW((HWND)handle, helpers::utf8_to_wide(title).c_str());
#else
    // TODO: Implement for GTK/Cocoa
#endif
}

std::string WindowManager::getTitle(const std::string& id) const {
    NativeHandle handle = getHandle(id);
    if (!handle) return "";
#ifdef _WIN32
    int len = GetWindowTextLengthW((HWND)handle);
    if (len == 0) return "";
    std::wstring wtitle(len + 1, 0);
    if (!GetWindowTextW((HWND)handle, &wtitle[0], len + 1)) return "";
    wtitle.resize(len);
    return helpers::wide_to_utf8(wtitle);
#else
    return "";
#endif
}

void WindowManager::setSize(const std::string& id, int width, int height) {
    NativeHandle handle = getHandle(id);
    if (!handle || width <= 0 || height <= 0) return;
#ifdef _WIN32
    SetWindowPos((HWND)handle, nullptr, 0, 0, width, height,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#else
    // TODO: Implement for Unix
#endif
}

void WindowManager::getSize(const std::string& id, int& width, int& height) const {
    width = 0; height = 0;
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    HWND hwnd = (HWND)handle;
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
#endif
}

void WindowManager::setMinSize(const std::string& id, int minWidth, int minHeight) {
    minSizes_[id] = { minWidth, minHeight };
}

void WindowManager::setMaxSize(const std::string& id, int maxWidth, int maxHeight) {
    maxSizes_[id] = { maxWidth, maxHeight };
}

void WindowManager::setPosition(const std::string& id, int x, int y) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    SetWindowPos((HWND)handle, nullptr, x, y, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
#endif
}

void WindowManager::getPosition(const std::string& id, int& x, int& y) const {
    x = 0; y = 0;
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    HWND hwnd = (HWND)handle;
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
#endif
}

void WindowManager::center(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
    int width, height;
    getSize(id, width, height);
#ifdef _WIN32
    RECT screenRect;
    GetWindowRect(GetDesktopWindow(), &screenRect);
    int x = ((screenRect.right - screenRect.left) - width) / 2;
    int y = ((screenRect.bottom - screenRect.top) - height) / 2;
    setPosition(id, x, y);
#endif
}

void WindowManager::minimize(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle || isMinimized(id)) return;
#ifdef _WIN32
    ShowWindow((HWND)handle, SW_MINIMIZE);
#endif
}

void WindowManager::maximize(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle || isMaximized(id)) return;
#ifdef _WIN32
    ShowWindow((HWND)handle, SW_MAXIMIZE);
    SetForegroundWindow((HWND)handle);
#endif
}

void WindowManager::unmaximize(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle || !isMaximized(id)) return;
#ifdef _WIN32
    ShowWindow((HWND)handle, SW_RESTORE);
    SetForegroundWindow((HWND)handle);
#endif
}

void WindowManager::restore(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    ShowWindow((HWND)handle, SW_RESTORE);
#endif
}

void WindowManager::show(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle || isVisible(id)) return;
#ifdef _WIN32
    HWND hwnd = (HWND)handle;
    ShowWindow(hwnd, SW_SHOW);
    SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    if (!SetForegroundWindow(hwnd)) {
        FLASHWINFO fi = { sizeof(FLASHWINFO), hwnd, FLASHW_TRAY | FLASHW_TIMERNOFG, 0, 0 };
        FlashWindowEx(&fi);
    }
#endif
    states_[id].isVisible = true;
    dispatchEvent(id, WindowEvent::Show);
}

void WindowManager::hide(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle || !isVisible(id)) return;
#ifdef _WIN32
    ShowWindow((HWND)handle, SW_HIDE);
#endif
    states_[id].isVisible = false;
    dispatchEvent(id, WindowEvent::Hide);
}

void WindowManager::focus(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    SetForegroundWindow((HWND)handle);
#endif
}

void WindowManager::close(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    PostMessageW((HWND)handle, WM_CLOSE, 0, 0);
#endif
}

// ===== Advanced Window Features =====

void WindowManager::setFullscreen(const std::string& id, bool fullscreen) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
    auto& state = states_[id];
#ifdef _WIN32
    HWND hwnd = (HWND)handle;
    if (fullscreen && !state.isFullscreen) {
        state.savedStyle = GetWindowLong(hwnd, GWL_STYLE);
        state.savedExStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
        GetWindowRect(hwnd, &state.savedRect);
        SetWindowLong(hwnd, GWL_STYLE, state.savedStyle & ~(WS_CAPTION | WS_THICKFRAME));
        SetWindowLong(hwnd, GWL_EXSTYLE, state.savedExStyle & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE));
        MONITORINFO mi = { sizeof(mi) };
        GetMonitorInfo(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi);
        SetWindowPos(hwnd, nullptr, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        state.isFullscreen = true;
        dispatchEvent(id, WindowEvent::FullscreenEnter);
    } else if (!fullscreen && state.isFullscreen) {
        SetWindowLong(hwnd, GWL_STYLE, state.savedStyle);
        SetWindowLong(hwnd, GWL_EXSTYLE, state.savedExStyle);
        SetWindowPos(hwnd, nullptr, state.savedRect.left, state.savedRect.top, state.savedRect.right - state.savedRect.left, state.savedRect.bottom - state.savedRect.top, SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
        state.isFullscreen = false;
        dispatchEvent(id, WindowEvent::FullscreenExit);
    }
#endif
}

void WindowManager::setAlwaysOnTop(const std::string& id, bool onTop) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    SetWindowPos((HWND)handle, onTop ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
#endif
    states_[id].isAlwaysOnTop = onTop;
}

void WindowManager::setBorderless(const std::string& id, bool borderless) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    HWND hwnd = (HWND)handle;
    DWORD style = GetWindowLong(hwnd, GWL_STYLE);
    if (borderless) style &= ~(WS_CAPTION | WS_THICKFRAME);
    else style |= (WS_CAPTION | WS_THICKFRAME);
    SetWindowLong(hwnd, GWL_STYLE, style);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#endif
    states_[id].isBorderless = borderless;
}

void WindowManager::setResizable(const std::string& id, bool resizable) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    HWND hwnd = (HWND)handle;
    DWORD style = GetWindowLong(hwnd, GWL_STYLE);
    if (!resizable) style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    else style |= (WS_THICKFRAME | WS_MAXIMIZEBOX);
    SetWindowLong(hwnd, GWL_STYLE, style);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
#endif
}

void WindowManager::setIcon(const std::string& id, const std::string& iconPath) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    std::wstring wpath = helpers::utf8_to_wide(iconPath);
    HICON icon = (HICON)LoadImageW(nullptr, wpath.c_str(), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_LOADFROMFILE | LR_DEFAULTCOLOR);
    if (icon) {
        SendMessage((HWND)handle, WM_SETICON, ICON_BIG, (LPARAM)icon);
        SendMessage((HWND)handle, WM_SETICON, ICON_SMALL, (LPARAM)icon);
    }
#endif
}

void WindowManager::setOpacity(const std::string& id, float opacity) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    HWND hwnd = (HWND)handle;
    if (opacity < 0.0f) opacity = 0.0f;
    if (opacity > 1.0f) opacity = 1.0f;
    SetWindowLong(hwnd, GWL_EXSTYLE, GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED);
    SetLayeredWindowAttributes(hwnd, 0, (BYTE)(255 * opacity), LWA_ALPHA);
#endif
}

void WindowManager::setVibrancy(const std::string& id, bool enabled, const std::string& type) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;

#ifdef _WIN32
    HWND hwnd = (HWND)handle;
    // DWMWA_SYSTEMBACKDROP_TYPE (Windows 11 22H2+)
    // 0: None, 1: Auto, 2: Mica, 3: Acrylic, 4: Tabbed
    DWORD backdropType = 0;
    if (enabled) {
        if (type == "mica") backdropType = 2;
        else if (type == "acrylic") backdropType = 3;
        else backdropType = 1; // Auto
    }

    DwmSetWindowAttribute(hwnd, 38 /* DWMWA_SYSTEMBACKDROP_TYPE */, &backdropType, sizeof(backdropType));
    
    // Ensure the window background is transparent
    if (enabled) {
        SetWindowLong(hwnd, GWL_EXSTYLE, GetWindowLong(hwnd, GWL_EXSTYLE) | WS_EX_LAYERED);
        SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 0, LWA_COLORKEY);
    }
#endif
}

void WindowManager::setDragRegions(const std::string& id, const std::vector<RECT>& regions) {
    std::lock_guard<std::mutex> lock(g_win_mutex);
    dragRegions_[id] = regions;
}

void WindowManager::beginDrag(const std::string& id) {
    NativeHandle handle = getHandle(id);
    if (!handle) return;
#ifdef _WIN32
    ReleaseCapture();
    SendMessage((HWND)handle, WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0);
#endif
}

// ===== DPI =====

double WindowManager::getScaleFactor(const std::string& id) const {
    return getDpi(id) / 96.0;
}

int WindowManager::getDpi(const std::string& id) const {
    NativeHandle handle = getHandle(id);
#ifdef _WIN32
    HWND hwnd = (HWND)handle;
    HMODULE user32 = GetModuleHandleA("User32.dll");
    if (user32) {
        typedef UINT (WINAPI *GetDpiForWindowFn)(HWND);
        auto fn = (GetDpiForWindowFn)GetProcAddress(user32, "GetDpiForWindow");
        if (fn && hwnd) return fn(hwnd);
        typedef UINT (WINAPI *GetDpiForSystemFn)();
        auto fn2 = (GetDpiForSystemFn)GetProcAddress(user32, "GetDpiForSystem");
        if (fn2) return fn2();
    }
#endif
    return 96;
}

#ifdef _WIN32
// ===== Win32 WndProc Integration =====
LRESULT WindowManager::handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) {
    handled = false;
    std::string id = getWindowId((NativeHandle)hwnd);
    if (id.empty()) return 0;
    auto& state = states_[id];

    switch (msg) {
        case WM_NCHITTEST: {
            LRESULT hit = DefWindowProcW(hwnd, msg, wParam, lParam);
            if (hit == HTCLIENT) {
                POINT pt = { GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
                ScreenToClient(hwnd, &pt);

                std::lock_guard<std::mutex> lock(g_win_mutex);
                if (dragRegions_.count(id)) {
                    for (const auto& rect : dragRegions_[id]) {
                        if (PtInRect(&rect, pt)) {
                            handled = true;
                            return HTCAPTION;
                        }
                    }
                }
            }
            return hit;
        }
        case WM_SIZE: {
            if (wParam == SIZE_MINIMIZED) { state.isMinimized = true; dispatchEvent(id, WindowEvent::Minimize); }
            else if (wParam == SIZE_RESTORED && state.isMinimized) { state.isMinimized = false; dispatchEvent(id, WindowEvent::Restore); }
            else if (wParam == SIZE_MAXIMIZED) { state.isMinimized = false; state.isMaximized = true; dispatchEvent(id, WindowEvent::Maximize); }
            dispatchEvent(id, WindowEvent::Resize, "{\"width\":" + std::to_string(LOWORD(lParam)) + ",\"height\":" + std::to_string(HIWORD(lParam)) + "}");
            break;
        }
        case WM_MOVE: dispatchEvent(id, WindowEvent::Move, "{\"x\":" + std::to_string((int)(short)LOWORD(lParam)) + ",\"y\":" + std::to_string((int)(short)HIWORD(lParam)) + "}"); break;
        case WM_ACTIVATE: if (LOWORD(wParam) == WA_INACTIVE) dispatchEvent(id, WindowEvent::Blur); else dispatchEvent(id, WindowEvent::Focus); break;
        case WM_CLOSE: dispatchEvent(id, WindowEvent::Close); break;
        case WM_COMMAND: if (HIWORD(wParam) == 0) { graft::menu::handle_command(id, LOWORD(wParam)); handled = true; return 0; } break;
        case WM_GETMINMAXINFO: {
            auto mmi = (LPMINMAXINFO)lParam;
            if (maxSizes_.count(id)) { mmi->ptMaxSize = {(LONG)maxSizes_[id].x, (LONG)maxSizes_[id].y}; mmi->ptMaxTrackSize = {(LONG)maxSizes_[id].x, (LONG)maxSizes_[id].y}; }
            if (minSizes_.count(id)) { mmi->ptMinTrackSize = {(LONG)minSizes_[id].x, (LONG)minSizes_[id].y}; }
            handled = true; return 0;
        }
        case WM_DPICHANGED: {
            RECT* suggested = (RECT*)lParam;
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left, suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
            handled = true; return 0;
        }
        case WM_SETTINGCHANGE: {
            if (lParam && wcscmp((LPCWSTR)lParam, L"ImmersiveColorSet") == 0) {
                applyDarkMode(hwnd);
                auto appearance = helpers::get_system_appearance();
                nlohmann::json j = {
                    {"isDarkMode", appearance.isDarkMode},
                    {"accentColor", appearance.accentColor}
                };
                broadcastEvent(WindowEvent::AppearanceChange, j.dump());
                handled = true; return 0;
            }
            break;
        }
    }
    return 0;
}

void WindowManager::setDpiAwareness() {
    static bool initialized = false; if (initialized) return; initialized = true;
    HMODULE user32 = LoadLibraryA("User32.dll");
    if (user32) {
        typedef BOOL (WINAPI *SetPDAC)(DPI_AWARENESS_CONTEXT);
        auto fn = (SetPDAC)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (fn) { fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); return; }
    }
}

void WindowManager::applyDarkMode(NativeHandle handle) {
    if (!handle) return;
    HWND hwnd = (HWND)handle;
    HKEY hKey; DWORD useLightTheme = 1, size = sizeof(useLightTheme);
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        RegQueryValueExW(hKey, L"AppsUseLightTheme", nullptr, nullptr, (LPBYTE)&useLightTheme, &size);
        RegCloseKey(hKey);
    }
    BOOL darkMode = (useLightTheme == 0);
    DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &darkMode, sizeof(darkMode));
}
#endif

} // namespace graft
