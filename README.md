# 🌳 GRAFT: High-Performance Desktop Framework

**Graft** is a lightweight, plugin-first desktop application framework designed for speed and efficiency. It allows developers to "graft" native capabilities onto web-based frontends through a powerful C++ core and a native DLL-based plugin system.

---

## 🔥 Key Features

- **🚀 Sub-Millisecond IPC**: Uses a high-performance native bridge (`postMessage`) for near-zero latency communication between JavaScript and C++.
- **🔌 Native DLL Plugin Architecture**: Extend the framework with C++, Rust, Zig, Go, or any language that supports a C ABI.
- **📦 Ultra-Lightweight**: Production binaries are significantly smaller than Electron (typically < 3MB).
- **🔋 Built-in Native APIs**:
  - **graft-fs**: High-speed filesystem access.
  - **graft-os**: Platform and environment utilities.
  - **graft-clipboard**: System clipboard integration.
- **🛡️ Secure by Design**: Token-based IPC validation and origin-restricted API access.
- **📜 TypeScript SDK**: Fully typed client library for a seamless developer experience.
- **🌐 Modern Rendering**: Leverages Microsoft Edge WebView2 (Evergreen) for the latest web standards.
- **🏗️ Modular Core**: A clean C++17 core that handles windowing, lifecycle, and plugin routing.
- **🔄 Dynamic Hot-Reload**: Support for reloading native plugins without restarting the host application (Development mode).
- **🎨 Visual Fidelity**: Seamless integration of web-based UIs with native OS windowing.

---

## 🛠️ Installation & Setup

### Prerequisites
To build and run Graft, you will need:
- **Windows 10 or 11**
- **Visual Studio 2022** (with "Desktop development with C++" workload)
- **CMake 3.20+**
- **WebView2 Runtime** (Standard on modern Windows)

### Build Instructions
1. Clone this repository.
2. Open a terminal in the project folder.
3. Run the following:
   ```powershell
   mkdir build
   cd build
   cmake ..
   cmake --build . --config Release
   ```
4. The executable `graft.exe` and the native plugins will be located in the `bin/` directory.

---

## 📖 Developer Guide

### 1. How the App Works
Graft loads your web content into a native window and injects a global `graft` object into the browser environment.

### 2. Using Built-in APIs

#### **File System (`graft.fs`)**
```javascript
// Read a file's content
const result = await graft.fs.readFile('data.txt');
console.log(result.content);

// List directory contents
const files = await graft.fs.readDir('./docs');
```

#### **Operating System (`graft.os`)**
```javascript
const platform = await graft.os.getPlatform(); // "windows"
const arch = await graft.os.getArch();         // "x64"
```

#### **Clipboard (`graft.clipboard`)**
```javascript
await graft.clipboard.writeText('Hello from Graft!');
const text = await graft.clipboard.readText();
```

### 3. Creating Custom Native Plugins
Graft plugins load directly into the host process for maximum performance.

**Example Plugin (`hello_plugin.cpp`):**
```cpp
#include "sdk/graft_plugin.h"

extern "C" {
    void graft_plugin_init(GraftContext* ctx) {
        ctx->log(GRAFT_LOG_INFO, "Graft Plugin Loaded!");
    }

    GraftValue graft_plugin_call(const char* method, const char* json_args) {
        return { "{\"message\": \"Welcome to the Native side!\"}" };
    }

    void graft_plugin_shutdown() {}
}
```

---

## ⚙️ Configuration
The framework is configured via `graft.config.json`:

```json
{
  "applicationId": "com.mycompany.myapp",
  "window": {
    "title": "Graft App",
    "width": 1024,
    "height": 768
  },
  "plugins": [
    { "name": "fs", "path": "plugins/graft-fs.dll" }
  ]
}
```

---

## 📄 License
This project is licensed under the MIT License.
