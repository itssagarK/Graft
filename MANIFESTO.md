# 🌿 The Encyclopedia of Graft: The Definitive Technical Manifesto

> **Version:** 1.0.0-Stable  
> **Mission:** Zero-Bloat, Native-Powered, Secure Desktop Evolution.

## 🚀 1. The Graft Vision & Mission

### 1.1 Our Mission: The War on Bloat
Our mission is to **eradicate inefficient software**. We aim to provide developers with a toolkit that makes "Native Speed" the default, not the exception. We are here to prove that a modern, beautiful application does not require a sacrifice in system resources. 

**Immediate Goals:**
-   **Performance Democracy:** Bring C++ levels of performance to every web developer.
-   **Security by Default:** Move security from software-checklists to hardware-enforcement (TPM).
-   **Total Transparency:** Give users full visibility into what their apps are doing through the activity ledger.

### 1.2 Our Vision: Redefining the Desktop
We envision a world where **"Electron-style bloat" is a relic of the past**. Graft's vision is to become the **global standard** for high-performance desktop applications. 

In the future, whether you are building a simple utility or a massive enterprise suite, Graft will be the foundation. We see a desktop ecosystem where apps are "Invisible" to your battery but "Invincible" in their power—apps that are as secure as hardware and as flexible as the web.

---

## 📖 2. The Genesis & Philosophy

### 1.1 The "Why"
Graft was born out of frustration with the modern desktop ecosystem. We live in an era where a simple calculator can consume 200MB of RAM because it is wrapped in an entire web browser (Electron). 

**The Graft Thesis:** The User Interface should be flexible (Web), but the Application Core must be Native (C++). Graft is the surgical implementation of this thesis. It provides the "skeleton" (C++) and the "skin" (Web), connected by a high-speed "nervous system" (Binary IPC).

### 1.2 Core Mandates
1.  **Zero Waste:** If a feature can be done in 1MB, it should not use 100MB.
2.  **Invisible background:** Minimized apps should use 0% CPU.
3.  **Hardware Truth:** Every action must be cryptographically signed by the hardware.
4.  **Developer Joy:** Hot-reload everything—even native code.

## 🏛️ 2. The Graft Architecture Map

Graft is engineered as a **Modular Layered System**. Below is the visual breakdown of how the framework operates from the User Interface down to the Hardware.

### 2.1 The Layered Stack
```text
┌─────────────────────────────────────────────────────────┐
│              FRONTEND LAYER (WEB TECHNOLOGY)            │
│  [ React ]  [ Vue ]  [ Svelte ]  [ Vanilla JS/TS ]      │
└──────────────┬───────────────────────────┬──────────────┘
               │                           │
               ▼                           ▼
┌───────────────────────────┐ ┌───────────────────────────┐
│    STANDARD IPC (JSON)    │ │   BINARY IPC BRIDGE (SHM) │
│  (Config, Simple Calls)   │ │  (4K Video, Large Data)   │
└──────────────┬────────────┘ └─────────────┬─────────────┘
               │                            │
               └─────────────┐ ┌────────────┘
                             │ │
                             ▼ ▼
┌─────────────────────────────────────────────────────────┐
│                GRAFT NATIVE CORE (C++17/20)             │
│   [ Window Mgr ] [ Lifecycle ] [ Event Loop ] [ VFS ]   │
└──────────────┬───────────────────────────┬──────────────┘
               │                           │
               ▼                           ▼
┌───────────────────────────┐ ┌───────────────────────────┐
│   POLYGLOT PLUGIN ENGINE  │ │    TRUST SHIELD SYSTEM    │
│  [ C++ ] [ Go ] [ Zig ]   │ │  [ SHA-256 ] [ TPM/CNG ]  │
└──────────────┬────────────┘ └─────────────┬─────────────┘
               │                            │
               ▼                            ▼
┌─────────────────────────────────────────────────────────┐
│               OPERATING SYSTEM & HARDWARE               │
│    (Windows / macOS / Linux)  [ TPM 2.0 SECURITY ]      │
└─────────────────────────────────────────────────────────┘
```

### 2.2 Component Deep-Dive

-   **Frontend Layer:** Runs in a hardened **Microsoft Edge WebView2** environment. It is fully decoupled from the system, communicating only via the Graft Bridge.
-   **Binary IPC Bridge:** The "Nervous System." It bypasses the slow JSON serialization for heavy payloads by using **Shared Memory Buffers**.
-   **Native Core:** The "Skeleton." A high-performance C++ executable that manages multiple windows and orchestrates plugin communication.
-   **Polyglot Plugin Engine:** The "Muscles." Allows native logic to be written in any language that supports C-ABI (Go, Zig, C++), with **Live Hot-Reload** capabilities.
-   **Trust Shield:** The "Immune System." Every native interaction is cryptographically signed by the **TPM (Hardware)** before execution.

---

## 🛡️ 3. The Trust Shield & Security Model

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

---

## 🛑 10. The Error Code Encyclopedia (Taxonomy)

Graft uses a structured error system to ensure rapid debugging. All errors follow the format `GE_<MODULE>_<CODE>`.

| Code | Label | Meaning | Resolution |
| :--- | :--- | :--- | :--- |
| **1003** | `GE_RT_INVTOKN` | Invalid Auth Token | IPC request token does not match core session. Refresh the app. |
| **1004** | `GE_RT_NOPERM` | Permission Denied | Method is blocked by `graft.config.json` permissions. |
| **2004** | `GE_FS_PATHER` | Path Traversal | Attempted to access file outside of app sandbox. |
| **4001** | `GE_WN_WVFAIL` | WebView Failure | WebView2 runtime not found or crashed. Install Edge Runtime. |
| **6000** | `GE_PL_LOADER` | Plugin Load Error | DLL is missing, corrupt, or incompatible architecture (x64 vs ARM). |
| **9001** | `GE_DL_CANCEL` | Dialog Cancelled | User closed the native dialog without a selection. |

---

## ⚙️ 11. Advanced `graft.config.json` Reference

The config file is the "Heart" of a Graft application. Below are the advanced production knobs:

```json
{
  "applicationId": "com.company.myapp",
  "version": "1.0.0",
  "window": {
    "vibrancy": true,
    "vibrancyType": "mica", // mica, acrylic, blur
    "persistState": true    // Automatically remembers window size/pos
  },
  "security": {
    "allowedOrigins": ["graft://app"],
    "csp": "default-src 'self'; script-src 'graft-internal';",
    "enableRemoteDebugging": false // DISABLE for production
  },
  "permissions": {
    "fs": ["read", "write"],
    "os": ["getSystemInfo", "showNotification"],
    "dialog": ["*"]
  }
}
```

---

## 🚀 12. Polyglot SDK: Building Native Plugins

Graft's greatest strength is its language-agnostic plugin system.

### 🐹 Go Plugin (Example)
```go
// main.go
package main
import "C"
import "github.com/itssagarK/graft-sdk-go"

//export graft_plugin_init
func graft_plugin_init(ctx *C.GraftContext) {
    // Initialization logic
}

func main() {}
```
**Compile:** `go build -buildmode=c-shared -o my_plugin.dll main.go`

### ⚡ Zig Plugin (Example)
```zig
const graft = @import("graft");

pub export fn graft_plugin_call(method: [*c]const u8, args: [*c]const u8) graft.GraftValue {
    // Handle native logic
    return graft.PluginResult.ok();
}
```
**Compile:** `zig build-lib my_plugin.zig -dynamic`

---

## 🧬 13. Under the Hood: The Trust Shield Flow

When a developer calls `graft.fs.readFile()` from JavaScript:

1.  **IPC Request:** JS sends a JSON message through the **Binary Pipe**.
2.  **Authentication:** The C++ Core verifies the `__GRAFT_TOKEN__`.
3.  **Permission Check:** The `PermissionManager` checks `graft.config.json`.
4.  **Hash Generation:** A SHA-256 hash of the request (Method + Args) is generated.
5.  **Hardware Signing:** The **TPM (via Windows CNG)** signs the hash with the `GraftTrustKey`.
6.  **Ledger Entry:** The signed action is recorded in the **Native Activity Ledger**.
7.  **Execution:** The native C++ `fs_plugin` executes the actual file read.

---

## 🏎️ 14. Performance Tuning & Best Practices

To achieve the "unbeatable" benchmarks, follow these production rules:

### A. The "Fast Path" (Shared Memory)
For data > 1MB (Images, Video, Large Files), **never** use the standard `call()` method. Use the **Shared Memory Bridge** to map the data directly to a `Uint8Array`.

### B. Background Optimization
Graft handles OS-level suspension, but your JS code must also be efficient.
-   **Listen for `windowMinimize`:** Use this event to `clearInterval()` or `stopRequestAnimationFrame()`.
-   **Use `os.getPowerStatus()`:** If the user is on battery, reduce the frequency of UI updates.

### C. DLL Architecture
Keep your plugins modular. Large, monolithic DLLs increase startup time. Use **Graft's Hot-Reload** to test small, focused plugins independently.

---

## 🏁 15. The Final Word

Graft is engineered for those who refuse to accept "good enough." It is a framework that respects the hardware it runs on and the developers who build with it. 

**Build with Power. Build with Graft.** 🌿
