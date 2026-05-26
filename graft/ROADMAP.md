# 🗺️ Graft Strategic "Giant Killer" Roadmap

This roadmap is designed to pivot **Graft** from a generic framework into a specialized, high-performance powerhouse that beats Electron and Tauri by focusing on **Polyglot Power, Invisible Footprints, and Instant-On speed.**

---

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

## 🛠️ Part 5: The "No-Config" CLI (Go-Based)
*Focus: Making C++ development as easy as Web development.*

- [ ] **Unified Go Binary:** A zero-dependency CLI that manages compilers, dependencies, and bundling.
- [ ] **Smart Scaffolding:** `graft create` with templates for React, Vue, Svelte, and **Native Plugins**.
- [ ] **One-Click Toolchain:** Auto-detect and configure MSVC, GCC, or Clang without user intervention.

## 📦 Part 6: Enterprise Distribution & Edge
*Focus: Production-grade deployment and low-power devices.*

- [ ] **Delta Updates:** Only download binary diffs to save user bandwidth.
- [ ] **IoT Targets:** Official support for ARM64 (Raspberry Pi) and RISC-V devices.
- [ ] **Automated Bundling:** Single-command generation of `.msi`, `.dmg`, and `.deb` packages.

---

## ✅ The Foundation (Completed)
- **Universal C-ABI Engine:** Shared `graft::App` and `IPCServer`.
- **Security & Sandboxing:** ABI v2 and Zero-Trust Pathing.
- **Core Plugin Suite:** FS, OS, Clipboard, Dialog, and Secure Storage.
