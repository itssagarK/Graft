# 🗺️ Graft Strategic Evolution Roadmap

This roadmap details the step-by-step plan to evolve **Graft** from a fast Windows-only prototype into an industry-leading application shell that outperforms Electron, Tauri, and Wails. 

The strategy focuses on capitalizing on Graft's unique strengths (C++ performance, zero-overhead plugins) while methodically eliminating its weaknesses (platform lock-in, developer tooling).

---

## 📊 Competitor Beat-Chart

| Feature Target | Current Graft | Goal State | Competitor to Beat | Plan Step |
| :--- | :--- | :--- | :--- | :--- |
| **Developer Tooling** | Manual CMake | `graft-cli` 1-command setup | Electron / NPM | #3 |
| **Asset Security** | Plain files in dir | Compiled VFS / `.pak` files | Tauri (Bundled) | #2 |
| **Multi-Platform** | Windows Only | Win / Mac / Linux | Tauri / Wails | #4 & #5 |
| **System Menus** | None | Native Tray & Top Menus | Electron | #6 |
| **App Distribution** | Manual Zip | Auto-updater & MSIX/AppImage | Squirrel (Electron) | #9 & #10 |
| **Plugin Isolation** | In-Process DLLs | Out-of-process RPC plugins | Tauri (Rust) | #8 |

---

## 📈 The Master Plan (Executed 1 at a time)

### Phase 1: Core Foundation & DX (Developer Experience)
*Goal: Match Electron's ease-of-use while maintaining C++ performance.*

**1. Multi-Window Architecture (✅ Completed)**
*   **Problem:** Graft currently seems to support only a single main window. Modern apps need multiple windows (settings, popups, detached tools).
*   **Action:** Refactor `src/webview/window_manager.cpp` to support a registry of active windows. Update the IPC router to route messages to specific window IDs.

**2. Virtual File System (VFS) Asset Bundling (✅ Completed)**
*   **Problem:** `assets/app/` and `assets/client/` directories are shipped as raw folders, exposing source code and slowing down load times.
*   **Action:** Implement a build step that compiles the HTML/JS/CSS into a binary `.pak` file or embeds it directly into the C++ executable. The internal HTTP server will read from memory instead of the disk.

**3. Graft CLI (`create-graft-app`) (✅ Completed)**
*   **Problem:** Setting up CMake, downloading SDKs, and wiring up the project is too hard for Web developers.
*   **Action:** Build a Node.js/Go CLI tool that scaffolds a new Graft project with React/Vue/Svelte in one command (e.g., `npx create-graft-app my-app --template react-ts`). It will abstract away the CMake build process entirely.
*   **Progress:** Enhanced CLI with support for `vanilla`, `react-ts`, `vue-ts`, and `svelte-ts` templates using Vite.

---

### Phase 2: Global Reach (Platform Expansion)
*Goal: Neutralize Tauri and Wails' primary advantage: cross-platform support.*

**4. macOS Port (WebKit / Cocoa) (🟡 In Progress)**
*   **Problem:** C++ Win32 and WebView2 are Windows-exclusive.
*   **Action:** Abstract the OS layer. Implement a macOS backend using `WKWebView` and Cocoa native APIs (Objective-C++ bridging). Ensure the C-ABI plugin system compiles as `.dylib` on Mac.
*   **Progress:** OS layer abstracted (`WebView` interface). Windows implementation isolated to `WebViewWin`. macOS stub created (`WebViewMac`). CMake configured for cross-platform source selection.

**5. Linux Port (WebKitGTK) (🟡 In Progress)**
*   **Problem:** Linux users cannot run the app without Wine.
*   **Action:** Implement the final OS layer using `WebKitGTK` and standard Linux windowing (X11/Wayland). Compile plugins as `.so` shared objects.
*   **Progress:** Base `WebViewLinux` implementation added using GTK3 and WebKit2GTK. CMake configured for Linux dependency resolution via PkgConfig. Foundation for cross-platform Linux support is now in place.

---

### Phase 3: Deep Native Power
*Goal: Provide native features that are hard or impossible in other frameworks.*

**6. Native Menus & System Tray (✅ Completed)**
*   **Problem:** Web UIs can't draw outside the window frame natively.
*   **Action:** Add cross-platform C++ APIs to create native Application Menus (File, Edit, View), Context Menus, and System Tray/Menu Bar icons.

**7. Custom Protocol Interception (`graft://`) (✅ Completed)**
*   **Problem:** The current localhost HTTP server is fine, but custom schemes are safer and more robust.
*   **Action:** Hook into the WebView's resource request interceptor. Serve frontend assets via `graft://app/index.html` instead of HTTP, closing loop-back network ports entirely for better security.

**8. Out-of-Process Plugin Sandboxing (✅ Completed)**
*   **Problem:** A crash in a `.dll` plugin crashes the entire application because they run in the same process.
*   **Action:** Upgrade the IPC bridge to optionally run plugins in detached child processes. If a plugin faults, the app survives and can restart the plugin (similar to Chrome's isolation).

---

### Phase 4: Enterprise Distribution
*Goal: Provide a complete end-to-end pipeline for shipping commercial software.*

**9. Delta Auto-Updater Engine (✅ Completed)**
*   **Problem:** Users have to manually redownload the whole app.
*   **Action:** Implement a background C++ service that checks an endpoint for updates, downloads full binary replacements, and applies them securely using a "sidecar" updater process (`graft-updater.exe`) while the main app is closed.
*   **Progress:** Implemented Full Binary Replacement strategy with sidecar process. Native HTTP client (WinHTTP) and IPC update lifecycle integrated.

**10. Code Signing & Packaging Pipeline (✅ Completed)**
*   **Problem:** Windows SmartScreen blocks unverified `.exe` files.
*   **Action:** Integrate native bundling tools into the Graft CLI to produce signed `.msi`/`.msix` for Windows, `.dmg` for Mac, and `.AppImage`/`.deb` for Linux automatically via GitHub Actions.
*   **Progress:** Implemented `package` command in Graft CLI to generate Inno Setup scripts. Created GitHub Actions workflow for automated Release builds and installer generation.
