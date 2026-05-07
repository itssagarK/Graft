# 📜 Changelog

All notable changes to the **Graft** project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

---

## [Unreleased]

### 🚀 Roadmap Phase 1: Core Foundation & DX
- [x] Multi-window architecture support ([Step #1])
- [x] VFS asset bundling system ([Step #2])
- [x] Graft CLI tool ([Step #3])

### 🚀 Roadmap Phase 2: Global Reach (Platform Expansion)
- [ ] macOS Port (`WKWebView` / Cocoa) ([Step #4]) - *In Progress: OS layer abstracted.*

### Added
- Cross-platform `WebView` interface to abstract the OS layer.
- `WebViewMac` stub and Objective-C++ compilation support in CMake.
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
