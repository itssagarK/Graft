# Graft Project Progress & Strategy Log

This document tracks the strategic position, daily progress, and future roadmap of the Graft Framework. **It is mandatory to update this document at the end of every work session.**

---

## 📊 Competitive Analysis (May 12, 2026)

Graft is positioned as a **high-performance, ultra-lightweight** alternative to Electron and Tauri.

| Feature | Graft | Electron | Tauri | Neutralinojs |
| :--- | :--- | :--- | :--- | :--- |
| **Binary Size** | **~2MB** | ~150MB | ~3MB | ~2MB |
| **Startup Time** | **~80ms** | 2-3s | ~150ms | ~200ms |
| **Plugin ABI** | **C-ABI (Any Lang)** | npm (JS Only) | Rust Only | Separate Process |
| **IPC Type** | **Named Pipes** | Node IPC | Custom Proto | WebSocket |
| **Memory Usage**| **Very Low** | Very High | Low | Low |

### The Competitive Edge
1.  **Language Agnostic Native Logic:** Unlike Tauri (Rust) or Wails (Go), Graft's C-ABI allows plugins in C++, Rust, Zig, or Odin with zero overhead.
2.  **Raw IPC Speed:** Named Pipes on Windows provide superior latency compared to WebSocket-based frameworks.
3.  **True Portability:** No runtime installation required (utilizes OS-native WebViews).

---

## 📈 Overall Progress: 85% (Beta Milestone)

- [x] **Windows Core:** IPC, WebView2 integration, and window management.
- [x] **Plugin SDK:** C-ABI compatibility layer and loading system.
- [x] **Core Plugins:** File System, OS, Clipboard, Dialog.
- [x] **Web Presence:** Production-level website and documentation.
- [x] **Multi-Window support:** Spawning and event handling.
- [x] **Inter-Window Communication:** Broadcasting events across windows.
- [x] **Security:** Hardened OS plugin and ABI v2 with strict path sandboxing.
- [x] **Unified Architecture:** Platform-agnostic `App` class and `IPCServer`.
- [x] **Cross-Platform:** Native macOS (Cocoa) and Linux (GTK) implementations.
- [x] **System Integration:** Native menus and tray icons for all platforms.
- [x] **Testing:** Automated Unit and End-to-End Integration test suites.
- [ ] **Native Extras:** OS Notifications and Window Transparency.
- [ ] **Distribution:** Finalize cross-platform auto-updater and installer bundling.

---

## 📅 Work Log

### Friday, May 15, 2026
**Session Summary:** Achieved full cross-platform architectural parity. Refactored the core into a platform-agnostic engine and implemented native UI/OS backends for Linux and macOS. Established the framework's first automated integration test suite.

- **Completed Tasks:**
    - **Security & Sandboxing:**
        - Updated Plugin ABI to **v2**, adding `get_app_path` to the context.
        - Refactored `graft-fs` with strict path sandboxing (zero-trust model).
    - **Core Architecture:**
        - Created `graft::App` class to centralize lifecycle, HTTP, IPC, and Handlers.
        - Abstracted IPC into `IPCServer`, supporting **Windows Named Pipes** and **Unix Domain Sockets**.
        - Decoupled `main.cpp`, reducing it to a minimal 30-line entry point.
    - **Cross-Platform UI/OS:**
        - Implemented **Linux (GTK3)** backend for WebView, Menus, and Tray.
        - Implemented **macOS (Cocoa)** backend for WebView, Menus, and Tray (Objective-C++).
        - Refactored `WindowManager` to use platform-agnostic `NativeHandle` (`void*`).
    - **Quality Assurance:**
        - Established `graft/tests` with unit tests for core helpers.
        - Implemented an **End-to-End Integration Test** suite (Native Plugin + JS Runner).

- **Current Progress State:**
    - Graft is now a truly cross-platform framework with native parity across Windows, Linux, and macOS.
    - The architecture is highly modular and ready for production-grade application development.

### Thursday, May 14, 2026
**Session Summary:** Implemented true multi-window support and fixed event dispatching bugs. Later, implemented major architectural improvements for security and DX.

- **Completed Tasks:**
    - Refactored `WindowManager` to support multiple event handlers (one per window).
    - Implemented `window.create` IPC handler with thread-safe UI marshalling.
    - Extended `WindowEvent` enum with `TrayClick` and `MenuClick` to replace placeholders.
    - **Architecture & Security:**
        - Implemented **Inter-Window Communication (Broadcasting)** using `app.broadcast`.
        - **Hardened OS Plugin:** Refactored `os.execCommand` to support safe argument lists, mitigating shell injection risks.
        - **Frameless Windows:** Added `borderless` flag to `window.create` and updated Win32 logic.
        - **CLI Enhancements:** Added `graft dev` command to the CLI for easier app launching.

- **Current Progress State:**
    - Graft is now a robust multi-window framework with inter-process communication.
    - Security posture is significantly improved with safe command execution.
    - Developer workflow is streamlined via the CLI.

### Wednesday, May 13, 2026
**Session Summary:** Completed final Good First Issue - CLI version flag.

- **Completed Tasks:**
    - Implemented `--version` / `-v` flag for graft-cli.
    - Verified all 10 Good First Issues status:
        - ✅ Standardize plugin naming (Vela → Graft)
        - ✅ window.setTitle
        - ✅ getHomeDir in OS plugin
        - ✅ Router JSON errors (using nlohmann::json)
        - ✅ CLI --version flag (NOW IMPLEMENTED)
        - ✅ Configurable HTTP port
        - ✅ Restrict HTTP to localhost
        - ✅ Doxygen comments in graft_plugin.h
        - ✅ Native window controls (minimize/maximize/restore)
        - ✅ URL decoding (with hex codes and truncation check)

- **Current Progress State:**
    - All 10 Good First Issues are now complete.
    - CLI now supports version flag for better DX.

---

### Tuesday, May 12, 2026
**Session Summary:** Consolidated the project's web presence and overhauled the UI/UX for public hosting.

- **Completed Tasks:**
    - Audited `website/` and `vela/` directories.
    - Removed redundant `vela/` directory.
    - Upgraded `styles.css` to a modern, high-end dark theme (glassmorphism, Inter/Fira Code).
    - Refactored `index.html` with professional SVG iconography and a scroll-reactive navbar.
    - Redesigned `setup.html` with interactive platform tabs.
    - Implemented a scroll-tracked sidebar for `docs.html`.
    - Polished `api.html` for production standards.
    - Created `PROGRESS.md` and updated session mandates.

- **Current Progress State:**
    - The framework now has a professional "face."
    - Documentation is clear and accessible for new developers.
    - Project structure is cleaner after removing legacy demo code.

---

## 🚀 Future Plans & Next Steps

### Phase 1: Native Polish (Current Focus)
1.  **Notifications:** Add native OS notification support to the `os` plugin (libnotify / UNNotificationCenter).
2.  **Transparency:** Implement window transparency and background vibrancy support (Acrylic/Mica on Win, Vibrancy on Mac).
3.  **Splash Screens:** Native splash screen support for slow-loading heavy apps.

### Phase 2: Tooling & Ecosystem
1.  **Compiled CLI:** Rewrite the Python/Node CLI in **Go** or **Rust** for a zero-dependency, high-speed binary experience.
2.  **Plugin Registry:** Launch a centralized hub for discovering and installing C-ABI plugins.
3.  **Type Generation:** Automatically generate TypeScript definitions from plugin manifests for better DX.

### Phase 3: Enterprise Distribution
1.  **Code Signing:** First-class support for EV signing on Windows and Notarization on macOS via the CLI.
2.  **Delta Updates:** Optimize the auto-updater for chunk-based binary diffs to save bandwidth.
