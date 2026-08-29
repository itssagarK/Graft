#ifndef GRAFT_WINDOW_MANAGER_H
#define GRAFT_WINDOW_MANAGER_H

#include <string>
#include <functional>
#include <unordered_map>
#include <windows.h>

namespace graft {

#ifdef _WIN32
  typedef HWND NativeHandle;
#else
  typedef void* NativeHandle;
#endif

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
    Move,
    TrayClick,
    MenuClick,
    Broadcast,
    AppearanceChange,
    Shortcut
};

struct WindowState {
    bool isFullscreen = false;
    bool isMaximized = false;
    bool isMinimized = false;
    bool isVisible = true;
    bool isBorderless = false;
    bool isAlwaysOnTop = false;

#ifdef _WIN32
    // Saved state for fullscreen restore
    DWORD savedStyle = 0;
    DWORD savedExStyle = 0;
    RECT savedRect = {};
#endif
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

    /// Register a window and its handle
    void registerWindow(const std::string& id, NativeHandle handle);

    /// Unregister a window
    void unregisterWindow(const std::string& id);

    /// Get handle by WindowID
    NativeHandle getHandle(const std::string& id) const;

    /// Get WindowID by handle
    std::string getWindowId(NativeHandle handle) const;

    /// Set the event handler for a specific window
    void setEventHandler(const std::string& id, WindowEventHandler handler);

    /// Dispatch a window event to the handler
    void dispatchEvent(const std::string& id, WindowEvent event, const std::string& jsonData = "{}");

    /// Broadcast an event to all windows
    void broadcastEvent(WindowEvent event, const std::string& jsonData = "{}");

    // --- Window State Queries ---
    bool isFullscreen(const std::string& id) const;
    bool isMaximized(const std::string& id) const;
    bool isMinimized(const std::string& id) const;
    bool isVisible(const std::string& id) const;

    // --- Window Control ---
    void setTitle(const std::string& id, const std::string& title);
    std::string getTitle(const std::string& id) const;
    void setSize(const std::string& id, int width, int height);
    void getSize(const std::string& id, int& width, int& height) const;
    void setMinSize(const std::string& id, int minWidth, int minHeight);
    void setMaxSize(const std::string& id, int maxWidth, int maxHeight);
    void setPosition(const std::string& id, int x, int y);
    void getPosition(const std::string& id, int& x, int& y) const;
    void center(const std::string& id);
    void setPositionPreset(const std::string& id, const std::string& preset);
    void minimize(const std::string& id);
    void maximize(const std::string& id);
    void unmaximize(const std::string& id);
    void restore(const std::string& id);
    void show(const std::string& id);
    void hide(const std::string& id);
    void focus(const std::string& id);
    void close(const std::string& id);

    // --- Advanced Window Features ---
    void setFullscreen(const std::string& id, bool fullscreen);
    void setAlwaysOnTop(const std::string& id, bool onTop);
    void setBorderless(const std::string& id, bool borderless);
    void setResizable(const std::string& id, bool resizable);
    void setIcon(const std::string& id, const std::string& iconPath);
    void setOpacity(const std::string& id, float opacity);  // 0.0 - 1.0
    void setVibrancy(const std::string& id, bool enabled, const std::string& type = "auto");
    void setDragRegions(const std::string& id, const std::vector<RECT>& regions);
    void beginDrag(const std::string& id);

    // --- DPI ---
    double getScaleFactor(const std::string& id) const;
    int getDpi(const std::string& id) const;

    // --- Screen & Displays ---
    std::string getAllDisplays() const;
    std::string getPrimaryDisplay() const;
    std::string getCursorPosition() const;

    // --- Global Shortcuts ---
    bool registerShortcut(const std::string& accelerator, int id = 0);
    bool unregisterShortcut(const std::string& accelerator);
    void unregisterAllShortcuts();
    bool isShortcutRegistered(const std::string& accelerator) const;

#ifdef _WIN32
    // --- Win32 WndProc integration ---
    LRESULT handleMessage(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam, bool& handled);
#endif

private:
    WindowManager() = default;
    WindowManager(const WindowManager&) = delete;
    WindowManager& operator=(const WindowManager&) = delete;

    void setDpiAwareness();
    void applyDarkMode(NativeHandle handle);
    std::string eventToName(WindowEvent event) const;

    std::unordered_map<std::string, NativeHandle> windows_;
    std::unordered_map<NativeHandle, std::string> handleToId_;
    std::unordered_map<std::string, WindowState> states_;
    
    // Min/max size constraints per window
    struct Point { int x; int y; };
    std::unordered_map<std::string, Point> minSizes_;
    std::unordered_map<std::string, Point> maxSizes_;

    std::unordered_map<std::string, WindowEventHandler> eventHandlers_;
    std::unordered_map<std::string, std::vector<RECT>> dragRegions_;

    // Global Hotkeys
    std::unordered_map<int, std::string> hotkeys_;
    std::unordered_map<std::string, int> acceleratorToId_;
    int nextHotkeyId_ = 1000;
};

} // namespace graft

#endif // GRAFT_WINDOW_MANAGER_H
