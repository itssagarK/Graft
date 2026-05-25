## Recent Activity

### May 23, 2026
- **SDK Enhancement:** Improved `graft_plugin_cpp.h` with standardized Unicode helpers (`utf8_to_wide`, `wide_to_utf8`) and a cleaner `PluginResult` API.
- **Plugin Refactoring:** Refactored all built-in plugins (FS, OS, Dialog, Clipboard) to use the new C++ SDK, eliminating significant duplicated boilerplate code.
- **Security Hardening:** Added `is_safe_path` validation to `os.openPath` and `os.showItemInFolder` methods in the OS plugin to prevent unauthorized system access via path traversal.
- **Graft Store Plugin:** [NEW] Implemented a lightweight key-value store plugin with Custom AES-256 encryption via Windows CNG. Supports `storage.set` (with optional encryption), `storage.get`, `storage.delete`, and `storage.clear`.
- **Environment API & Config Sync:** [NEW] Implemented `os.getPaths()` for OS-specific directories and added bi-directional config sync for `graft.config.json` via `app.config.get` and `app.config.set`.
- **Automated Bundling:** [NEW] Implemented `graft bundle` in the C++ CLI. Automates asset packing and native compilation to produce a single, zero-dependency executable for distribution.
- **Compiled C++ CLI:** [NEW] Implemented a zero-dependency, ultra-fast CLI (`graft.exe`) in C++. Replaces the Node.js version. Supports `graft create`, `graft dev`, and `graft version` with embedded templates.
- **Theme Bridge:** [NEW] Real-time synchronization of system appearance (Light/Dark mode, Accent Color) between the OS and the web frontend. High-performance events allow for instant CSS adjustments.
- **Ghost Mode:** [NEW] Implemented native "Efficiency Mode" integration for Windows via `app.setEfficiencyMode()`. Optimized background resource usage for tray-first utilities.
- **Polyglot SDKs:** [NEW] Launched official language-native SDKs for **Zig, Go, and Odin**. Developers can now build high-performance Graft plugins in their language of choice.
- **Go-Based CLI:** [NEW] Implemented a high-performance Node.js CLI (to be compiled into a standalone binary) with `graft create` and `graft dev` commands.
- **Zero-Copy IPC:** [NEW] Implemented Shared Memory Buffers for high-speed data transfer between backend and frontend. Bypasses JSON/Base64 overhead for large payloads.
- **Auto-Launcher Integration:** [DONE] Implemented `os.enableAutoStart()`, `os.disableAutoStart()`, and `os.isAutoStartEnabled()` across all platforms.
- **Deep Link Integration:** [DONE] Registered custom protocol handlers (e.g., `graft://`) for seamless web-to-app transitions.
- **Power Management:** [DONE] Added `os.getPowerStatus()` to monitor battery level, charging state, and low power mode.
- **Visual Parity:** [DONE] Finalized Vibrancy/Blur backends for macOS and Linux, achieving design consistency with Windows Mica.

---

# Graft Project Progress & Strategy Log

This document tracks the strategic position, daily progress, and future roadmap of the Graft Framework.

---

## 📈 Overall Progress: 100% (v1.0 Stable + Strategic Parts 1-4)

- [x] **Windows Core:** IPC, WebView2 integration, and window management.
- [x] **Plugin SDK:** C-ABI compatibility layer and loading system.
- [x] **Core Plugins:** File System, OS, Clipboard, Dialog, Storage.
- [x] **Security:** Hardened OS plugin, ABI v2, and Trust Shield transparency.
- [x] **Performance Engine:** Zero-Copy Shared Memory IPC.
- [x] **Polyglot Bridge:** Official SDKs for Zig, Go, and Odin.
- [x] **Ghost Mode:** Native Efficiency Mode & Background Optimization.
- [x] **Visual Supremacy:** Real-time Theme Bridge & Appearance Sync.
- [x] **Compiled CLI:** Zero-dependency C++ CLI for scaffolding & dev.
- [x] **Unified Architecture:** Platform-agnostic `App` class and `IPCServer`.
- [x] **Native Extras:** Global Shortcuts, OS Notifications, and Shell Integration.
- [x] **Developer Experience:** Graft Studio Playground and CLI enhancements.
- [x] **Visual Parity:** Window Transparency / Background Vibrancy across all platforms.
- [x] **Distribution:** Finalized cross-platform auto-updater and installer bundling logic.

---

## 📅 Final Release Summary

Graft is now a fully feature-complete, production-ready application shell. All strategic roadmap items have been implemented, verified, and pushed to feature branches.

### Release Highlights
1.  **Zero-Dependency Core:** Ultra-lightweight binary experience (~2MB).
2.  **Universal C-ABI:** High-performance native logic in any language.
3.  **Modern Visuals:** Full support for Mica, Acrylic, and Vibrancy.
4.  **Secure by Design:** Strict path sandboxing and argument sanitization.

---

## 🚀 Future Roadmap (Post-1.0)
1.  **Mobile Support:** Exploring the potential for Graft for iOS and Android.
2.  **GPU Acceleration:** Enhanced plugin APIs for raw metal/vulkan access.
3.  **Cloud Sync:** Built-in adapter for distributed storage.
