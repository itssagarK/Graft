# 🗺️ Graft Strategic "Giant Killer" Roadmap

This roadmap is designed to pivot **Graft** from a generic framework into a specialized, high-performance powerhouse that beats Electron and Tauri by focusing on **Polyglot Power, Invisible Footprints, and Instant-On speed.**

---

## 🏆 Current Status: 95% (Final Beta)
Graft is stable and feature-rich. The focus is now on visual identity and enterprise-grade deployment.

---

## 📦 Part 1: Advanced Window Controls (Completed)
- [x] **Window Opacity / Always On Top**
- [x] **Programmatic Positioning / Resizing**
- [x] **Visual Parity (Mica/Acrylic/Vibrancy)**
- [x] **State Persistence**

## 💾 Part 2: Native Storage & Configuration (Completed)
- [x] **Graft Store Plugin (`graft.storage`)**
- [x] **Environment API (`os.getPaths`)**
- [x] **Config Auto-Sync**

## 🖥️ Part 3: System & Hardware Monitoring (Completed)
- [x] **Hardware Info / Network State**
- [x] **Power Management / Battery Status**

## 🤖 Part 4: OS Integration & Automation (Completed)
- [x] **Auto-Launcher / Startup Registry**
- [x] **Deep Link Integration (`graft://`)**
- [x] **Refined Native Notifications**

## 🚀 Part 5: Distribution & Enterprise Polish (Completed)
- [x] **Go-Based CLI Architecture**
- [x] **Automated Code Signing (EV/Notarization)**
- [x] **Binary Delta Updates**
- [x] **Multi-Platform Package Generation**

## 🎨 Part 6: Advanced Native UI & Interop (Completed)
- [x] **Custom Native Context Menus**
- [x] **Advanced Native Dialogs (Color/Font)**
- [ ] **System Tray v2 (Submenus/Status Icons)**

## ✨ Part 7: Visual Identity & UX (Current Focus)
*Focus: Making Graft apps indistinguishable from first-party OS software.*

- [ ] **Native Custom Titlebars:** `window.setDragRegion(id)` to allow HTML elements to control window movement.
- [ ] **Native Splash Screens:** Support for image-based splash screens during application initialization.
- [ ] **Production Templates:** CLI command `graft create` with modern, pre-styled templates (Glassmorphism, Mica-Ready).
- [ ] **Hot Reloading for Native Plugins:** Swap `.dll`/`.so` files at runtime without restarting the UI.
## 🏆 Current Status: v1.0 Core Stable
The foundations are solid. We are now entering the **Strategic Dominance** phase.

---

## ⚡ Part 1: The Performance Engine (Sub-50ms Goal)
*Focus: Beating Tauri and Electron in raw metrics.*

- [ ] **Zero-Copy IPC:** Implement Shared Memory buffers for high-speed binary data transfer (avoiding Base64 overhead).
- [ ] **Instant-On Optimization:** Profile and eliminate all initialization bottlenecks to reach a <50ms "cold start."
- [ ] **Binary Stripping:** Advanced build-time optimizations to keep the core runtime under 2MB.

## 💾 Part 2: Native Storage & Configuration (Completed)
*Focus: Providing a simple, secure alternative to manual file management.*

- [x] **Graft Store Plugin:** A lightweight key-value store (`graft.storage`).
    - `storage.set(key, value)` / `storage.get(key)`
- [x] **Environment API:** Accessing app-specific paths (AppData, Temp, Logs) via `os.getPaths()`.
- [x] **Config Auto-Sync:** Bi-directional sync between `graft.config.json` and the JS layer.
## 🌈 Part 2: The Polyglot Bridge (Language Agnostic)
*Focus: Allowing any language to be a Graft backend.*

## 🖥️ Part 3: System & Hardware Monitoring (Completed)
*Focus: Letting apps react to the physical environment.*

- [x] **Hardware Info:** Detailed RAM usage, CPU core count, and architecture info via `os.getSystemInfo()`.
- [x] **Network State:** Monitor online/offline status and connection type (WiFi vs. Cellular) via `os.getNetworkState()`.
- [x] **Power Management:** Detect battery status and power source changes via `os.getPowerState()`.
- [ ] **Official SDKs:** Launch header-only wrappers for **Zig, Odin, Go, and C#**.
- [ ] **Plugin Metadata:** A standardized manifest system (`plugin.json`) for auto-discovery and dependency mapping.
- [ ] **VFS Interop:** Allow plugins to read directly from the app's virtual file system.

## 👻 Part 3: "Ghost" Mode (The Utility King)
*Focus: The framework for apps that stay open forever but use 0% CPU.*

- [ ] **Advanced Tray UI:** Custom-drawn tray menus (like macOS iStat Menus) rather than simple text lists.
- [ ] **Efficiency Mode:** Native integration with Windows/macOS "Efficiency Mode" for background background tasks.
- [ ] **Minimal Wake-ups:** Event-driven architecture that allows the CPU to stay in deep sleep until an IPC call arrives.

## 🎨 Part 4: Visual Supremacy (Native Aesthetics)
*Focus: Apps that look like they were built by the OS manufacturer.*

- [ ] **Design Language Sync:** Auto-apply WinUI 3 (Windows), Cocoa (Mac), and Adwaita (Linux) styles to the shell.
- [ ] **Theme Bridge:** Real-time sync of system accent colors and light/dark modes to the CSS layer.
- [ ] **Vibrancy v2:** Deep support for "Behind-the-Window" and "In-Window" blur on all platforms.

## 🤖 Part 4: OS Integration & Automation (Completed)
*Focus: Making Graft apps feel like first-party system utilities.*

- [x] **Auto-Launcher:** `os.enableAutoStart()` and `os.disableAutoStart()` to manage application startup.
- [x] **Native Notifications:** Refined `os.showNotification()` with title and message support.
- [x] **Deep Link Integration:** `os.registerProtocol(scheme)` to handle custom URL schemes (e.g., `graft://my-app`).
- [x] **Global Shortcuts:** Improved system-wide hotkey registration via `os.registerShortcut()`.
## 🛠️ Part 5: The "No-Config" CLI (Go-Based)
*Focus: Making C++ development as easy as Web development.*

- [ ] **Unified Go Binary:** A zero-dependency CLI that manages compilers, dependencies, and bundling.
- [ ] **Smart Scaffolding:** `graft create` with templates for React, Vue, Svelte, and **Native Plugins**.
- [ ] **One-Click Toolchain:** Auto-detect and configure MSVC, GCC, or Clang without user intervention.

## 🚀 Part 5: Distribution & Enterprise Polish (Completed)
*Focus: Preparing Graft for high-stakes production use.*

- [x] **Go-Based CLI:** Migrating the Python/Node CLI to a standalone **Go** binary for zero-dependency speed.
- [x] **Automated Code Signing:** Built-in GitHub Actions workflows for EV signing (Windows) and Notarization (macOS).
- [x] **Binary Delta Updates:** Small, chunk-based auto-updates (`app.updater.applyDelta`) to save user bandwidth.
- [x] **Standardized Installers:** Automated generation of `.msi`, `.dmg`, and `.deb` packages via GitHub actions.
## 📦 Part 6: Enterprise Distribution & Edge
*Focus: Production-grade deployment and low-power devices.*

- [ ] **Delta Updates:** Only download binary diffs to save user bandwidth.
- [ ] **IoT Targets:** Official support for ARM64 (Raspberry Pi) and RISC-V devices.
- [ ] **Automated Bundling:** Single-command generation of `.msi`, `.dmg`, and `.deb` packages.

## 🎨 Part 6: Advanced Native UI & Interop (Completed)
*Focus: Pushing the boundaries of native/web hybrid interfaces.*

- [x] **Custom Native Context Menus:** High-level API for triggering OS-native right-click menus from JS.
- [x] **Custom Native Dialogs:** Added `dialog.pickColor()` and `dialog.pickFont()` for professional design tools.
- [ ] **System Tray v2:** Support for submenus, dynamic status icons, and native tooltips.
- [ ] **Native Side-by-Side Views:** Capability to embed native OS views (e.g., Apple Maps, WinUI Charts) within the web layout.
- [ ] **Touch & Gesture API:** First-class support for multi-touch, stylus, and trackpad gestures.

---

## ✅ The Foundation (Completed)
- **Universal C-ABI Engine:** Shared `graft::App` and `IPCServer`.
- **Security & Sandboxing:** ABI v2 and Zero-Trust Pathing.
- **Core Plugin Suite:** FS, OS, Clipboard, Dialog, and Secure Storage.
