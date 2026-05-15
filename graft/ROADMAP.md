# 🗺️ Graft Strategic Evolution Roadmap

This roadmap details the journey of **Graft** from a fast prototype into an industry-leading application shell.

---

## 🏆 Current Milestone: v1.0 Beta
**Graft has achieved full architectural parity across Windows, macOS, and Linux.** 
The core engine is now stable, sandboxed, and performance-optimized.

---

## ✅ Phase 1 & 2: The Foundation (Completed)

### 1. Unified Cross-Platform Engine
*   **Agnostic App Lifecycle:** A centralized `graft::App` class replaces platform-specific main loops.
*   **Universal IPC:** Native communication via **Named Pipes** (Windows) and **Unix Domain Sockets** (macOS/Linux) using a shared `IPCServer` interface.
*   **Native UI Backends:** Zero-dependency rendering using **WebView2** (Win), **WebKitGTK** (Linux), and **Cocoa WebKit** (macOS).

### 2. Security & Sandboxing (ABI v2)
*   **Out-of-Process Isolation:** Support for running plugins in sidecar processes with IPC handshakes.
*   **Zero-Trust Pathing:** Strict path sandboxing in the `graft-fs` plugin, preventing directory traversal.
*   **Thread-Safe ABI:** Standardized C-ABI that handles concurrent requests with `thread_local` state.

### 3. Developer Tooling
*   **VFS Bundling:** `graft-packer` embeds assets directly into the C++ binary for single-file distribution.
*   **Graft CLI:** Project scaffolding for React, Vue, and Svelte.

---

## 🚀 Phase 3: Native Polish (Current Focus)

### 4. Advanced Windowing
*   **Vibrancy & Transparency:** Support for Mica/Acrylic (Windows) and Vibrancy (macOS) background effects.
*   **Frameless Interaction:** Improved drag-and-drop areas for custom title bars across all platforms.
*   **Multi-Monitor Support:** Smart window positioning and DPI scaling for complex display setups.

### 5. OS Services
*   **Native Notifications:** High-level API for OS-level toasts and alerts.
*   **Global Shortcuts:** Registering system-wide hotkeys via the `os` plugin.
*   **Deep Link Integration:** Handling custom URL schemes (e.g., `my-app://open`) from the browser.

---

## 🛠️ Phase 4: Enterprise Ecosystem

### 6. Distribution & Tooling
*   **Compiled CLI:** Migrating the Python CLI to a standalone **Go/Rust** binary for zero-dependency usage.
*   **One-Click Packaging:** Automated GitHub Actions to produce signed `.msi`, `.dmg`, and `.AppImage`.
*   **Plugin Registry:** A centralized hub for the community to share and version C-ABI plugins.

### 7. Performance Hardening
*   **Binary Size Optimization:** Removing redundant libraries and optimizing asset compression.
*   **Cold-Start Benchmarking:** Targeting <50ms startup time on all platforms.
