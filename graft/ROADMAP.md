# 🗺️ Graft Strategic Evolution Roadmap

This roadmap details the journey of **Graft** from a fast prototype into an industry-leading application shell. It is organized into logical parts to ensure a structured and manageable evolution.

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

---

## ✅ The Foundation (Completed)
- **Unified Cross-Platform Engine:** Shared `graft::App` and `IPCServer`.
- **Security & Sandboxing:** ABI v2 and Zero-Trust Pathing in `graft-fs`.
- **Developer Tooling:** VFS Bundling and initial CLI.
- **Core Plugins:** Initial FS, OS, Clipboard, and Dialog support.
