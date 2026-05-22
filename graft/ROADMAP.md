# 🗺️ Graft Strategic Evolution Roadmap

This roadmap details the journey of **Graft** from a fast prototype into an industry-leading application shell. It is organized into logical parts to ensure a structured and manageable evolution.

---

## 🏆 Current Status: 90% (Final Beta)
Graft is stable and cross-platform. The focus is now on deep OS integration and production-grade polish.

---

## 📦 Part 1: Advanced Window Controls (Completed)
*Focus: Giving developers complete control over the visual shell.*

- [x] **Window Opacity:** `window.setOpacity(float)` support for transparent/semi-transparent UI.
- [x] **Always On Top:** `window.setAlwaysOnTop(bool)` for utility and overlay apps.
- [x] **Programmatic Positioning:** `window.center()`, `window.setPosition(x, y)`, and `window.getPosition()`.
- [x] **Window Resizing:** `window.setSize(w, h)`, `window.getSize()`, and `window.setResizable(bool)`.
- [x] **Visual Parity:** Standardize Mica/Acrylic (Windows) and Vibrancy (macOS) across all platform backends. (Windows implemented, platform-agnostic API exposed).
- [x] **State Persistence:** Automatically remember and restore window size/position on app restart.

## 💾 Part 2: Native Storage & Configuration
*Focus: Providing a simple, secure alternative to manual file management.*

- [ ] **Graft Store Plugin:** A lightweight key-value store (`graft.storage`).
    - `storage.set(key, value)` / `storage.get(key)`
    - Encrypted storage for sensitive data (tokens, keys).
- [ ] **Environment API:** Accessing app-specific paths (AppData, Temp, Logs) via `os.getPaths()`.
- [ ] **Config Auto-Sync:** Bi-directional sync between `graft.config.json` and the JS layer.

## 🖥️ Part 3: System & Hardware Monitoring
*Focus: Letting apps react to the physical environment.*

- [ ] **Hardware Info:** Detailed RAM usage, CPU core count, and architecture info via `os.getSystemInfo()`.
- [ ] **Network State:** Monitor online/offline status and connection type (WiFi vs. Cellular).
- [ ] **Power Management:** Detect battery status and power source changes.

## 🤖 Part 4: OS Integration & Automation
*Focus: Making Graft apps feel like first-party system utilities.*

- [ ] **Auto-Launcher:** `os.enableAutoStart()` to register the app in the system startup menu.
- [ ] **Native Notifications (v2):** Support for interactive actions and images in OS toasts.
- [ ] **Deep Link Integration:** Handling custom protocol registration (e.g., `graft://my-app`) for inter-app communication.
- [ ] **Global Shortcuts (v2):** Better event-based handling for complex hotkey combinations.

## 🚀 Part 5: Distribution & Enterprise Polish
*Focus: Preparing Graft for high-stakes production use.*

- [ ] **Go-Based CLI:** Migrating the Python/Node CLI to a standalone **Go** binary for zero-dependency speed.
- [ ] **Automated Code Signing:** Built-in CLI commands for EV signing (Windows) and Notarization (macOS).
- [ ] **Binary Delta Updates:** Small, chunk-based auto-updates to save user bandwidth.
- [ ] **Standardized Installers:** Generation of `.msi`, `.dmg`, and `.deb` packages via one command.

## 🎨 Part 6: Advanced Native UI & Interop (Completed)
*Focus: Pushing the boundaries of native/web hybrid interfaces.*

- [x] **Custom Native Context Menus:** High-level API for triggering OS-native right-click menus from JS.
- [x] **Custom Native Dialogs:** Added `dialog.pickColor()` and `dialog.pickFont()` for professional design tools.
- [ ] **System Tray v2:** Support for submenus, dynamic status icons, and native tooltips.
- [ ] **Native Side-by-Side Views:** Capability to embed native OS views (e.g., Apple Maps, WinUI Charts) within the web layout.
- [ ] **Touch & Gesture API:** First-class support for multi-touch, stylus, and trackpad gestures.

---

## ✅ The Foundation (Completed)
- **Unified Cross-Platform Engine:** Shared `graft::App` and `IPCServer`.
- **Security & Sandboxing:** ABI v2 and Zero-Trust Pathing in `graft-fs`.
- **Developer Tooling:** VFS Bundling and initial CLI.
- **Core Plugins:** Initial FS, OS, Clipboard, and Dialog support.
