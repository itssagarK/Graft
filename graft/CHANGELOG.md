# 📜 Changelog

All notable changes to the **Graft** project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [Unreleased]

### 🚀 Roadmap Phase 1: Core Foundation & DX
- [x] Multi-window architecture support ([Step #1])
- [x] VFS asset bundling system ([Step #2])
- Graft CLI tool ([Step #3]) - *Enhanced with React, Vue, and Svelte templates.*

### 🚀 Roadmap Phase 2: Global Reach (Platform Expansion)
- [x] macOS Port (`WKWebView` / Cocoa) ([Step #4])
- [ ] Linux Port (WebKitGTK) ([Step #5]) - *In Progress: WebKitGTK abstraction implemented.*

### Added
- Full macOS implementation using Cocoa and `WKWebView`.
- Objective-C++ bridging for native IPC on macOS.
- Linux implementation foundation using `WebKitGTK` and `GTK3`.
- `WebViewLinux` for native Linux windowing support.
- CMake support for PkgConfig and Linux dependency management.
- Multi-framework template support in `graft-cli` (`react-ts`, `vue-ts`, `svelte-ts`).
- Delta Auto-Updater Engine (WinHTTP-based download + sidecar replacement logic).
- Code Signing & Packaging Pipeline (Inno Setup integration + GitHub Actions automation).
- Out-of-Process Plugin Sandboxing (isolated plugin execution via `graft-plugin-host.exe`).
- Native Menus & System Tray API (Windows implementation via Win32 `Shell_NotifyIcon` and `CreateMenu`).
- TypeScript client API for menus and tray (`graft.menu.*` and `graft.tray.*`).
- Custom Protocol Interception (`graft://`) to serve assets directly from VFS/Disk without a loopback HTTP server.
- Cross-platform `WebView` interface to abstract the OS layer.
- `WebViewMac` implementation and Objective-C++ compilation support in CMake.
- `create-graft-app` CLI tool for rapid project scaffolding.
- Vanilla JS project template with built-in system monitoring example.
- Professional project restructuring:
  - `src/`: Core engine source code.
  - `include/`: Public API and SDK headers.
  - `assets/`: Frontend resources.
  - `plugins/`: Native plugin implementations.
  - `tools/`: Development and build utilities.
- Cleaned up all AI-related boilerplate and ensured brand neutrality.
- Updated CMake build system for the new directory layout.
- Virtual File System (VFS) for embedding frontend assets directly into the C++ binary.
- `graft-packer` build tool to automate asset bundling.
- High-priority VFS lookup in `Resources` class, significantly improving security and load speed.

### Changed
- Refactored `WebViewWin` to implement the new `WebView` interface.
- Updated `main.cpp` to construct windows via `WebView::create()` factory.
- Moved default application navigation from `http://127.0.0.1` to `graft://app/index.html`.

---

## [1.0.0] - 2026-05-05

### Added
- Initial release of the Graft application shell.
- WebView2 integration for Windows.
- C++ Plugin SDK (C-ABI compatible).
- Built-in plugins: `fs`, `os`, `clipboard`, `dialog`.
- Token-based secure IPC bridge.
- TypeScript client library (`client/graft.ts`).
- Basic project structure and CMake build system.
- Comprehensive `README.md` and `ROADMAP.md`.

---

[Step #1]: /graft-evolution-roadmap.md
[Step #2]: /graft-evolution-roadmap.md
[Step #3]: /graft-evolution-roadmap.md
