# 🌿 The Graft Battle Plan: Roadmap to Version 2.0

This plan is divided into 5 strategic phases. Each phase is designed to solve a specific market "pain point" and establish Graft as the superior alternative to Electron and Tauri.

---

## Phase 1: The "Seamless" Foundation (Cross-Platform Parity)
**Goal:** Ensure Graft feels like a "Native First-Class Citizen" on every OS.

### 1.1 Visual Supremacy
- [ ] **macOS Vibrancy:** Implement `NSVisualEffectView` with support for `behind-window` and `selection` materials.
- [ ] **Linux Blur:** Support `KDE_NET_WM_BLUR_BEHIND_REGION` and GTK-based backdrop filters.
- [ ] **Unified Window API:** Standardize `window.setVibrancy()` so a single JS call works across all platforms with smart fallbacks.

### 1.2 The "Ghost" Lifecycle
- [ ] **Engine Suspension:** Ensure the JS engine fully freezes when the window is hidden or minimized on all platforms (not just Windows).
- [ ] **Resource Trimming:** Implement `EmptyWorkingSet` equivalents for macOS (memory compression) and Linux (cgroups/oom_score).

---

## Phase 2: The "Kingmaker" DX (Developer Experience)
**Goal:** Make Graft so easy to use that a web developer can build a native app in 60 seconds.

### 2.1 The "Graft Doctor"
- [ ] **Dependency Audit:** `graft doctor` command to check for:
    - WebView2 Runtime (Win)
    - Xcode Command Line Tools (Mac)
    - GTK3/WebKitGTK (Linux)
    - Zig/Go/Odin compilers.
- [ ] **Auto-Fix:** Add the ability for Graft to download and install missing runtimes automatically.

### 2.2 Hot-Reload 2.0
- [ ] **Native HMR:** Implement a DLL watcher. When a plugin is recompiled, Graft should:
    1. Temporarily queue IPC requests.
    2. Unload the old DLL.
    3. Load the new DLL.
    4. Resume the queue.
    *This allows developers to fix C++ bugs without restarting the app.*

### 2.3 Templates
- [ ] **Performance Starters:** Add `graft create --template high-perf`. This should include a pre-configured Shared Memory setup and a high-speed data visualizer.

---

## Phase 3: The "Speed" Moat (Performance Proof)
**Goal:** Prove that Graft is objectively faster than any competitor.

### 3.1 The "Graft Pulse" Demo
- [ ] **Killer App:** Build an official "Graft Pulse" app.
    - It must display 1,000+ real-time system metrics (CPU, Net, Disk) at 120FPS.
    - It must use **Zero-Copy Shared Memory** to stream high-resolution data to the UI.
    - **The Benchmark:** Show Graft Pulse using 15MB RAM vs. a similar Electron app using 250MB.

### 3.2 IPC Optimization
- [ ] **Zero-Serialization Mode:** Implement a way to pass raw pointers (safely) between native plugins for massive data processing before sending a final buffer to the UI.

---

## Phase 4: The "Fortress" (Enterprise Security)
**Goal:** Make Graft the only choice for secure enterprise apps (Fintech, Crypto, Medical).

### 4.1 VFS (Virtual File System)
- [ ] **Asset Bundling:** Encrypt the `assets/` folder using AES-256 (keys stored in TPM).
- [ ] **Native Mounting:** The C++ core mounts this as a virtual drive. The WebView2 never sees the actual files on disk, preventing source code theft.

### 4.2 Dynamic Permissions
- [ ] **User Consent:** Implement a "Permission Prompt" system. If a plugin calls `fs.read` on a folder not in the whitelist, Graft shows a native OS popup: *"This app is requesting access to your Documents. Allow?"*

---

## Phase 5: The "Global" Reach (Ecosystem & Distribution)
**Goal:** Handle the "boring" parts of software so developers don't have to.

### 5.1 The "Graft Hub"
- [ ] **Plugin Registry:** A centralized list of verified plugins (`graft-sqlite`, `graft-serial`, `graft-ffmpeg`).
- [ ] **Command:** `graft add plugin sqlite` should automatically download the DLL and add it to the project.

### 5.2 Native Bundler & Updater
- [ ] **One-Click Sign:** Integrate `signtool.exe` (Win) and `codesign` (Mac) directly into `graft bundle`.
- [ ] **Delta Updates:** Finalize the binary patching logic. When you push a 1MB update, users shouldn't have to download a 50MB installer.

---

## 📈 Success Metrics
1. **Startup Time:** < 40ms.
2. **Base RAM:** < 10MB.
3. **DX Rating:** A developer should be able to go from `graft create` to a signed `.exe` in under 5 minutes.
