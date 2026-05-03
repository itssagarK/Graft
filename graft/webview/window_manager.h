#ifndef GRAFT_WINDOW_MANAGER_H
#define GRAFT_WINDOW_MANAGER_H

#include <string>
#include <functional>
#include <windows.h>

namespace graft {

// Window event types — mirrors Neutralinojs event system
enum class WindowEvent {
    Close = 0,
    Focus,
    Blur,
    FullscreenEnter,
    FullscreenExit,
    Minimize,
    Restore,
    Show,
    Hide,
    Maximize,
    Resize,
    Move
};

struct WindowState {
    bool isFullscreen = false;
    bool isMaximized = false;
    bool isMinimized = false;
    bool isVisible = true;
    bool isBorderless = false;
    bool isAlwaysOnTop = false;

    // Saved state for fullscreen restore
    DWORD savedStyle = 0;
    DWORD savedExStyle = 0;
    RECT savedRect = {};
};

using WindowEventHandler = std::function<void(WindowEvent, const std::string& jsonData)>;

/**
 * @brief Comprehensive window management for the Graft native window.
 *
 * Inspired by Neutralinojs's window API but built for Graft's architecture.
 * Handles DPI awareness, fullscreen state tracking, dark mode title bar,
 * window events, borderless mode, and always-on-top.
 */
class WindowManager {
public:
    static WindowManager& instance();

    /// Initialize with the main window handle
    void init(HWND hwnd);

    /// Set the event handler (called from main.cpp)
    void setEventHandler(WindowEventHandler handler);

    /// Dispatch a window event to the handler
    void dispatchEvent(WindowEvent event, const std::string& jsonData = "{}");

    // --- Window State Queries ---
    bool isFullscreen() const;
    bool isMaximized() const;
    bool isMinimized() const;
    bool isVisible() const;

    // --- Window Control ---
    void setTitle(const std::string& title);
    std::string getTitle() const;
    void setSize(int width, int height);
    void getSize(int& width, int& height) const;
    void setMinSize(int minWidth, int minHeight);
    void setMaxSize(int maxWidth, int maxHeight);
    void setPosition(int x, int y);
    void getPosition(int& x, int& y) const;
    void center();
    void minimize();
    void maximize();
    void unmaximize();
    void restore();
    void show();
    void hide();
    void focus();
    void close();

    // --- Advanced Window Features ---
    void setFullscreen(bool fullscreen);
    void setAlwaysOnTop(bool onTop);
    void setBorderless(bool borderless);
    void setResizable(bool resizable);
    void setIcon(const std::string& iconPath);
    void setOpacity(float opacity);  // 0.0 - 1.0
    void beginDrag();

    // --- DPI ---
    double getScaleFactor() const;
    int getDpi() const;

    // --- Win32 WndProc integration ---
    LRESULT handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, bool& handled);

    HWND getHandle() const { return hwnd_; }

private:
    WindowManager() = default;
    WindowManager(const WindowManager&) = delete;
    WindowManager& operator=(const WindowManager&) = delete;

    void setDpiAwareness();
    void applyDarkMode();
    std::string eventToName(WindowEvent event) const;

    HWND hwnd_ = nullptr;
    WindowState state_;
    WindowEventHandler eventHandler_;

    // Min/max size constraints
    POINT minSize_ = {0, 0};
    POINT maxSize_ = {0, 0};
};

} // namespace graft

#endif // GRAFT_WINDOW_MANAGER_H
