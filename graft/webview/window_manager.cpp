#include "webview/window_manager.h"
#include "core/helpers.h"
#include "core/logger.h"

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

void WindowManager::init(HWND hwnd) {
    hwnd_ = hwnd;
    state_ = {};

    setDpiAwareness();
    applyDarkMode();

    GRAFT_LOG_INFO("WindowManager initialized");
}

void WindowManager::setEventHandler(WindowEventHandler handler) {
    eventHandler_ = handler;
}

void WindowManager::dispatchEvent(WindowEvent event, const std::string& jsonData) {
    if (eventHandler_) {
        eventHandler_(event, jsonData);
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

bool WindowManager::isFullscreen() const {
    return state_.isFullscreen;
}

bool WindowManager::isMaximized() const {
    return hwnd_ ? (IsZoomed(hwnd_) != 0) : false;
}

bool WindowManager::isMinimized() const {
    return hwnd_ ? (IsIconic(hwnd_) != 0) : false;
}

bool WindowManager::isVisible() const {
    return hwnd_ ? (IsWindowVisible(hwnd_) != 0) : false;
}

// ===== Window Control =====

void WindowManager::setTitle(const std::string& title) {
    if (!hwnd_) return;
    std::wstring wtitle = helpers::utf8_to_wide(title);
    SetWindowTextW(hwnd_, wtitle.c_str());
}

std::string WindowManager::getTitle() const {
    if (!hwnd_) return "";
    int len = GetWindowTextLengthW(hwnd_);
    if (len == 0) return "";
    std::wstring wtitle(len + 1, 0);
    if (!GetWindowTextW(hwnd_, &wtitle[0], len + 1)) return "";
    wtitle.resize(len);
    return helpers::wide_to_utf8(wtitle);
}

void WindowManager::setSize(int width, int height) {
    if (!hwnd_ || width <= 0 || height <= 0) return;
    SetWindowPos(hwnd_, nullptr, 0, 0, width, height,
        SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void WindowManager::getSize(int& width, int& height) const {
    width = 0; height = 0;
    if (!hwnd_) return;

    if (IsIconic(hwnd_)) {
        WINDOWPLACEMENT wp = { sizeof(WINDOWPLACEMENT) };
        GetWindowPlacement(hwnd_, &wp);
        width = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
        height = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
    } else {
        RECT rect;
        GetWindowRect(hwnd_, &rect);
        width = rect.right - rect.left;
        height = rect.bottom - rect.top;
    }
}

void WindowManager::setMinSize(int minWidth, int minHeight) {
    minSize_.x = minWidth;
    minSize_.y = minHeight;
}

void WindowManager::setMaxSize(int maxWidth, int maxHeight) {
    maxSize_.x = maxWidth;
    maxSize_.y = maxHeight;
}

void WindowManager::setPosition(int x, int y) {
    if (!hwnd_) return;
    SetWindowPos(hwnd_, nullptr, x, y, 0, 0,
        SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void WindowManager::getPosition(int& x, int& y) const {
    x = 0; y = 0;
    if (!hwnd_) return;

    if (IsIconic(hwnd_)) {
        WINDOWPLACEMENT wp = { sizeof(WINDOWPLACEMENT) };
        GetWindowPlacement(hwnd_, &wp);
        x = wp.rcNormalPosition.left;
        y = wp.rcNormalPosition.top;
    } else {
        RECT rect;
        GetWindowRect(hwnd_, &rect);
        x = rect.left;
        y = rect.top;
    }
}

void WindowManager::center() {
    if (!hwnd_) return;

    int width, height;
    getSize(width, height);

    RECT screenRect;
    GetWindowRect(GetDesktopWindow(), &screenRect);

    int x = ((screenRect.right - screenRect.left) - width) / 2;
    int y = ((screenRect.bottom - screenRect.top) - height) / 2;

    setPosition(x, y);
}

void WindowManager::minimize() {
    if (!hwnd_ || isMinimized()) return;
    ShowWindow(hwnd_, SW_MINIMIZE);
}

void WindowManager::maximize() {
    if (!hwnd_ || isMaximized()) return;
    ShowWindow(hwnd_, SW_MAXIMIZE);
    SetForegroundWindow(hwnd_);
}

void WindowManager::unmaximize() {
    if (!hwnd_ || !isMaximized()) return;
    ShowWindow(hwnd_, SW_RESTORE);
    SetForegroundWindow(hwnd_);
}

void WindowManager::restore() {
    if (!hwnd_) return;
    ShowWindow(hwnd_, SW_RESTORE);
}

void WindowManager::show() {
    if (!hwnd_ || isVisible()) return;
    ShowWindow(hwnd_, SW_SHOW);
    SetWindowPos(hwnd_, HWND_TOP, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);

    if (!SetForegroundWindow(hwnd_)) {
        // Flash the taskbar if we can't take foreground
        FLASHWINFO fi = {};
        fi.cbSize = sizeof(FLASHWINFO);
        fi.hwnd = hwnd_;
        fi.dwFlags = FLASHW_TRAY | FLASHW_TIMERNOFG;
        fi.uCount = 0;
        fi.dwTimeout = 0;
        FlashWindowEx(&fi);
    }

    state_.isVisible = true;
    dispatchEvent(WindowEvent::Show);
}

void WindowManager::hide() {
    if (!hwnd_ || !isVisible()) return;
    ShowWindow(hwnd_, SW_HIDE);
    state_.isVisible = false;
    dispatchEvent(WindowEvent::Hide);
}

void WindowManager::focus() {
    if (!hwnd_) return;
    SetForegroundWindow(hwnd_);
}

void WindowManager::close() {
    if (!hwnd_) return;
    PostMessageW(hwnd_, WM_CLOSE, 0, 0);
}

// ===== Advanced Window Features =====

void WindowManager::setFullscreen(bool fullscreen) {
    if (!hwnd_) return;

    if (fullscreen && !state_.isFullscreen) {
        // Save current state for restoration
        state_.savedStyle = GetWindowLong(hwnd_, GWL_STYLE);
        state_.savedExStyle = GetWindowLong(hwnd_, GWL_EXSTYLE);
        GetWindowRect(hwnd_, &state_.savedRect);

        // Strip window chrome
        DWORD newStyle = state_.savedStyle & ~(WS_CAPTION | WS_THICKFRAME);
        DWORD newExStyle = state_.savedExStyle & ~(WS_EX_DLGMODALFRAME |
            WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);

        SetWindowLong(hwnd_, GWL_STYLE, newStyle);
        SetWindowLong(hwnd_, GWL_EXSTYLE, newExStyle);

        // Fill the monitor
        MONITORINFO mi = {};
        mi.cbSize = sizeof(mi);
        GetMonitorInfo(MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST), &mi);

        SetWindowPos(hwnd_, nullptr,
            mi.rcMonitor.left, mi.rcMonitor.top,
            mi.rcMonitor.right - mi.rcMonitor.left,
            mi.rcMonitor.bottom - mi.rcMonitor.top,
            SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

        state_.isFullscreen = true;
        dispatchEvent(WindowEvent::FullscreenEnter);

    } else if (!fullscreen && state_.isFullscreen) {
        // Restore
        SetWindowLong(hwnd_, GWL_STYLE, state_.savedStyle);
        SetWindowLong(hwnd_, GWL_EXSTYLE, state_.savedExStyle);

        SetWindowPos(hwnd_, nullptr,
            state_.savedRect.left, state_.savedRect.top,
            state_.savedRect.right - state_.savedRect.left,
            state_.savedRect.bottom - state_.savedRect.top,
            SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);

        state_.isFullscreen = false;
        dispatchEvent(WindowEvent::FullscreenExit);
    }
}

void WindowManager::setAlwaysOnTop(bool onTop) {
    if (!hwnd_) return;
    SetWindowPos(hwnd_, onTop ? HWND_TOPMOST : HWND_NOTOPMOST,
        0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    state_.isAlwaysOnTop = onTop;
}

void WindowManager::setBorderless(bool borderless) {
    if (!hwnd_) return;
    DWORD style = GetWindowLong(hwnd_, GWL_STYLE);
    if (borderless) {
        style &= ~(WS_CAPTION | WS_THICKFRAME);
    } else {
        style |= (WS_CAPTION | WS_THICKFRAME);
    }
    SetWindowLong(hwnd_, GWL_STYLE, style);
    SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    state_.isBorderless = borderless;
}

void WindowManager::setResizable(bool resizable) {
    if (!hwnd_) return;
    DWORD style = GetWindowLong(hwnd_, GWL_STYLE);
    if (!resizable) {
        style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
    } else {
        style |= (WS_THICKFRAME | WS_MAXIMIZEBOX);
    }
    SetWindowLong(hwnd_, GWL_STYLE, style);
    SetWindowPos(hwnd_, nullptr, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

void WindowManager::setIcon(const std::string& iconPath) {
    if (!hwnd_) return;

    std::wstring wpath = helpers::utf8_to_wide(iconPath);
    HICON icon = (HICON)LoadImageW(
        nullptr, wpath.c_str(), IMAGE_ICON,
        GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
        LR_LOADFROMFILE | LR_DEFAULTCOLOR);

    if (icon) {
        SendMessage(hwnd_, WM_SETICON, ICON_BIG, (LPARAM)icon);
        SendMessage(hwnd_, WM_SETICON, ICON_SMALL, (LPARAM)icon);
    } else {
        GRAFT_LOG_WARN("Failed to load icon: " + iconPath);
    }
}

void WindowManager::setOpacity(float opacity) {
    if (!hwnd_) return;
    // Clamp to valid range
    if (opacity < 0.0f) opacity = 0.0f;
    if (opacity > 1.0f) opacity = 1.0f;

    LONG exStyle = GetWindowLong(hwnd_, GWL_EXSTYLE);
    SetWindowLong(hwnd_, GWL_EXSTYLE, exStyle | WS_EX_LAYERED);
    SetLayeredWindowAttributes(hwnd_, 0, (BYTE)(255 * opacity), LWA_ALPHA);
}

void WindowManager::beginDrag() {
    if (!hwnd_) return;
    ReleaseCapture();
    SendMessage(hwnd_, WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0);
}

// ===== DPI =====

double WindowManager::getScaleFactor() const {
    return getDpi() / 96.0;
}

int WindowManager::getDpi() const {
    // Try modern API first (Windows 10 1607+)
    HMODULE user32 = GetModuleHandleA("User32.dll");
    if (user32) {
        typedef UINT (WINAPI *GetDpiForWindowFn)(HWND);
        auto fn = (GetDpiForWindowFn)GetProcAddress(user32, "GetDpiForWindow");
        if (fn && hwnd_) {
            return fn(hwnd_);
        }

        typedef UINT (WINAPI *GetDpiForSystemFn)();
        auto fn2 = (GetDpiForSystemFn)GetProcAddress(user32, "GetDpiForSystem");
        if (fn2) {
            return fn2();
        }
    }
    return 96; // Fallback
}

// ===== Win32 WndProc Integration =====

LRESULT WindowManager::handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, bool& handled) {
    handled = false;

    switch (msg) {
        case WM_SIZE: {
            switch (wParam) {
                case SIZE_MINIMIZED:
                    state_.isMinimized = true;
                    dispatchEvent(WindowEvent::Minimize);
                    break;
                case SIZE_RESTORED:
                    if (state_.isMinimized) {
                        state_.isMinimized = false;
                        dispatchEvent(WindowEvent::Restore);
                    }
                    break;
                case SIZE_MAXIMIZED:
                    state_.isMinimized = false;
                    state_.isMaximized = true;
                    dispatchEvent(WindowEvent::Maximize);
                    break;
            }

            // Always dispatch resize with new dimensions
            int w = LOWORD(lParam);
            int h = HIWORD(lParam);
            std::string json = "{\"width\":" + std::to_string(w) +
                               ",\"height\":" + std::to_string(h) + "}";
            dispatchEvent(WindowEvent::Resize, json);
            break;
        }

        case WM_MOVE: {
            int x = (int)(short)LOWORD(lParam);
            int y = (int)(short)HIWORD(lParam);
            std::string json = "{\"x\":" + std::to_string(x) +
                               ",\"y\":" + std::to_string(y) + "}";
            dispatchEvent(WindowEvent::Move, json);
            break;
        }

        case WM_ACTIVATE: {
            if (LOWORD(wParam) == WA_INACTIVE) {
                dispatchEvent(WindowEvent::Blur);
            } else {
                dispatchEvent(WindowEvent::Focus);
            }
            break;
        }

        case WM_CLOSE: {
            dispatchEvent(WindowEvent::Close);
            // Let the default handler destroy the window
            break;
        }

        case WM_GETMINMAXINFO: {
            auto mmi = (LPMINMAXINFO)lParam;
            if (maxSize_.x > 0 && maxSize_.y > 0) {
                mmi->ptMaxSize = maxSize_;
                mmi->ptMaxTrackSize = maxSize_;
            }
            if (minSize_.x > 0 && minSize_.y > 0) {
                mmi->ptMinTrackSize = minSize_;
            }
            handled = true;
            return 0;
        }

        case WM_DPICHANGED: {
            // Resize window for new DPI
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
    // Try Windows 10+ API
    HMODULE user32 = LoadLibraryA("User32.dll");
    if (user32) {
        typedef BOOL (WINAPI *SetPDAC)(DPI_AWARENESS_CONTEXT);
        auto fn = (SetPDAC)GetProcAddress(user32, "SetProcessDpiAwarenessContext");
        if (fn) {
            fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
            return;
        }
    }

    // Fallback to Windows 8.1 API
    HMODULE shcore = LoadLibraryA("Shcore.dll");
    if (shcore) {
        typedef HRESULT (WINAPI *SetPDA)(int);
        auto fn = (SetPDA)GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (fn) {
            fn(2); // PROCESS_PER_MONITOR_DPI_AWARE
        }
    }
}

void WindowManager::applyDarkMode() {
    if (!hwnd_) return;

    // Detect system dark mode preference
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

    // Apply dark mode to title bar
    BOOL darkMode = (useLightTheme == 0) ? TRUE : FALSE;
    DwmSetWindowAttribute(hwnd_, DWMWA_USE_IMMERSIVE_DARK_MODE,
        &darkMode, sizeof(darkMode));

    GRAFT_LOG_INFO(std::string("Dark mode: ") + (darkMode ? "enabled" : "disabled"));
}

} // namespace graft
