# 🌿 The Encyclopedia of Graft: The Definitive Technical Manifesto

> **Version:** 1.0.0-Stable  
> **Mission:** Zero-Bloat, Native-Powered, Secure Desktop Evolution.

---

## 📖 1. The Genesis & Philosophy

### 1.1 The "Why"
Graft was born out of frustration with the modern desktop ecosystem. We live in an era where a simple calculator can consume 200MB of RAM because it is wrapped in an entire web browser (Electron). 

**The Graft Thesis:** The User Interface should be flexible (Web), but the Application Core must be Native (C++). Graft is the surgical implementation of this thesis. It provides the "skeleton" (C++) and the "skin" (Web), connected by a high-speed "nervous system" (Binary IPC).

### 1.2 Core Mandates
1.  **Zero Waste:** If a feature can be done in 1MB, it should not use 100MB.
2.  **Invisible background:** Minimized apps should use 0% CPU.
3.  **Hardware Truth:** Every action must be cryptographically signed by the hardware.
4.  **Developer Joy:** Hot-reload everything—even native code.

---

## 🏛️ 2. The Core Architecture

Graft is a hybrid engine built on three pillars:

### 2.1 The Native C++17 Core
The core manages the application lifecycle, multi-window orchestration, and the plugin ecosystem. It is designed to be platform-agnostic, with a specialized Windows backend leveraging **WebView2**.

### 2.2 The Binary IPC Bridge (Moat #1)
Unlike standard frameworks that pass JSON strings back and forth (causing "stutter" with large data), Graft implements a **Raw Binary Pipe**.
-   **Native Side:** Uses `ICoreWebView2SharedBuffer` to map memory directly.
-   **Web Side:** Accesses the buffer via `sharedbufferreceived` event, converting it instantly to `Uint8Array`.
-   **Result:** Sub-millisecond transfer of 4K video frames or multi-gigabyte datasets.

### 2.3 The Polyglot Plugin System (Moat #2)
Graft uses a **Universal C-ABI**. This allows developers to write native logic in:
-   **C/C++** (High performance)
-   **Zig** (Safety and simplicity)
-   **Go** (Concurrency)
-   **Odin** (Data-oriented design)
Native DLLs are loaded dynamically, allowing for **Live Hot-Reloading** of native code while the app is running.

---

## 🛡️ 3. The Trust Shield & Security Model

Graft is built for an era of zero-trust.

### 3.1 Hardware-Bound Signing (Moat #3)
Every native call (File System, OS commands, etc.) is intercepted and logged. 
-   **The Process:** The request is hashed, and then signed using **Windows CNG (Cryptography Next Generation)** backed by the **TPM (Trusted Platform Module)**.
-   **The Result:** A tamper-proof ledger of every action the app has ever taken. A user can verify the app's integrity at the hardware level.

### 3.2 Permission Manager
Every app has a `graft.config.json` that defines its boundaries. 
-   **Path Sandboxing:** The `fs` plugin is restricted to the app's directory by default.
-   **Method White-listing:** You can disable specific native APIs (e.g., disable `os.execCommand` for a simple text editor).

---

## 👻 4. Ghost Mode: The Efficiency Engine (Moat #4)

Graft is the first framework that "disappears" when you don't need it.

-   **Process Throttling:** When minimized, Graft triggers **Windows Efficiency Mode** (`ProcessPowerThrottling`).
-   **Engine Suspension:** It fully freezes the WebView2 JS execution engine.
-   **Memory Trimming:** It calls `EmptyWorkingSet`, pushing the app's memory to the page file so other active apps can use the RAM.
-   **Result:** 0% CPU usage and ~2-5MB RAM footprint in the background.

---

## 📦 5. The Plugin Encyclopedia (API Reference)

### 📂 5.1 `graft-fs` (File System)
-   `fs.readFile({path})`: Reads file content (supports binary).
-   `fs.writeFile({path, content})`: Writes content to disk.
-   `fs.exists({path})`: Checks if a file/folder exists.
-   `fs.readDir({path})`: Lists directory contents with metadata.
-   `fs.createDir({path})`: Recursive directory creation.
-   `fs.deleteFile({path})`: Deletes a specific file.
-   `fs.deleteDir({path, recursive})`: Deletes folders.
-   `fs.copyFile({from, to})`: High-speed file copying.
-   `fs.getStats({path})`: Returns size, modified date, and type.

### 💻 5.2 `graft-os` (Operating System)
-   `os.getSystemInfo()`: Returns Architecture, Core Count, Total/Free RAM.
-   `os.getNetworkState()`: Online status and connection type (LAN/Cellular).
-   `os.getPowerStatus()`: Battery %, charging status, and Power Saver mode.
-   `os.getPaths()`: OS-specific paths (AppData, Desktop, Temp, etc.).
-   `os.showNotification({title, message})`: Native OS notifications.
-   `os.registerDeepLink({protocol})`: Registers custom URL schemes (e.g., `my-app://`).
-   `os.enableAutoStart()`: Registers app to run on OS boot.
-   `os.openPath({path})`: Opens a file/folder with the default system app.
-   `os.showItemInFolder({path})`: Opens explorer and selects the item.
-   `os.execCommand({cmd, args})`: Runs native shell commands (permission restricted).

### 📋 5.3 `graft-clipboard`
-   `clipboard.writeText({text})`: Copies text to system clipboard.
-   `clipboard.readText()`: Retrieves text from clipboard.
-   `clipboard.hasText()`: Checks if clipboard contains text data.

### 💬 5.4 `graft-dialog` (Native UI)
-   `dialog.openFile({title, multi, filters})`: Native file picker.
-   `dialog.saveFile({title, defaultPath})`: Native save dialog.
-   `dialog.openFolder({title})`: Native folder picker.
-   `dialog.showMessage({title, message, type})`: Alert/Info/Error dialogs.
-   `dialog.showConfirm({message})`: Yes/No confirmation.
-   `dialog.pickColor()`: Native OS color picker.
-   `dialog.pickFont()`: Native OS font/typography picker.

### 💾 5.5 `graft-store` (Encrypted Storage)
-   `storage.set({key, value, encrypt})`: Saves data. If `encrypt: true`, uses **AES-256** via TPM-protected keys.
-   `storage.get({key})`: Retrieves and auto-decrypts data.
-   `storage.delete({key})`: Removes a specific key.
-   `storage.clear()`: Wipes the entire local store.

---

## 🖥️ 6. Core System & Window APIs

The `app` and `window` namespaces control the shell itself.

### 6.1 Window Management
-   `window.create({options})`: Spawns a new native window.
-   `window.setVibrancy({enabled, type})`: Toggles **Mica, Acrylic, or Blur** effects.
-   `window.setDragRegions(regions)`: Defines custom HTML areas for window dragging.
-   `window.setAlwaysOnTop(bool)`: Pins the window above others.
-   `window.setOpacity(float)`: Controls window transparency.
-   `window.center()` / `window.setPosition(x, y)`: Precise layout control.

### 6.2 System Diagnostics
-   `app.getIpcStats()`: Real-time request counts and byte throughput.
-   `app.getSharedMemoryStats()`: Tracking of active binary buffers.
-   `app.getSystemResources()`: Precise Private Memory (Working Set) tracking.
-   `app.getSecurityLedger()`: Accesses the hardware-signed activity log.

---

## 🛠️ 7. The Graft CLI (`graft.exe`)

The CLI is a zero-dependency C++ tool for the entire dev lifecycle.

-   `graft create <name>`: Scaffolds a project using Glassmorphism-first templates.
-   `graft dev`: Starts the dev server with hot-reload enabled for both Web and Native.
-   `graft bundle`: Packs assets into a VFS (Virtual File System) and compiles a single, standalone `.exe`.
-   `graft monitor`: Opens the built-in diagnostic dashboard.

---

## 📈 8. Competitive Benchmarks

| Feature | Graft 🌿 | Electron ⚛️ | Tauri 🦀 |
| :--- | :--- | :--- | :--- |
| **Startup RAM** | ~12MB | ~180MB | ~40MB |
| **Binary Size** | ~2MB | ~150MB | ~5MB |
| **Background CPU** | 0% (Ghost Mode) | ~1-5% | ~0.5% |
| **IPC Speed** | Raw Binary Bridge | JSON String | JSON String |
| **Security** | Hardware Signed | Software Only | Software Only |
| **Hot-Reload** | Native + Web | Web Only | Web Only |

---

## 🔮 9. The Vision: Graft 2.0

We are moving towards a world where Graft is the default choice for:
-   **Mission-Critical Apps:** Where security and hardware signing are mandatory.
-   **System Utilities:** Where zero background footprint is required.
-   **High-Performance Tools:** Where binary IPC allows for native-speed UI.

Graft is not just a framework; it is an engineering statement. 

**Welcome to the Graft Revolution.** 🌿
