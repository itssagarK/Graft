# ⛵ VELA: High-Performance Desktop Framework

**Vela** is a lightweight, plugin-first desktop application framework designed for speed and efficiency. It allows developers to build professional-grade desktop applications using modern web technologies (HTML, CSS, TypeScript) while leveraging a powerful C++ core and a native DLL-based plugin system.

---

## ✨ Key Features

- **🚀 Ultra-Fast IPC**: Uses a high-performance native bridge (`postMessage`) for sub-millisecond communication between JavaScript and C++.
- **📦 Tiny Footprint**: Binaries are significantly smaller than Electron (typically < 5MB).
- **🔌 Native Plugin System**: Extend the framework with C++, Rust, or any language that supports a C ABI. Plugins load directly into the host process.
- **🌐 Modern WebView**: Powered by Microsoft Edge WebView2 for a consistent, modern rendering experience on Windows.
- **⚡ Low Latency**: Native calls are up to 10x faster than traditional HTTP-based frameworks.

---

## 🛠️ Installation & Setup

### Prerequisites
To build and run Vela, you will need:
- **Windows 10 or 11**
- **Visual Studio 2022** (with "Desktop development with C++" workload)
- **CMake 3.20+**
- **WebView2 Runtime** (Standard on modern Windows)

### Build Instructions
1. Clone this repository.
2. Open a terminal (PowerShell or Command Prompt) in the project folder.
3. Run the following:
   ```powershell
   mkdir build
   cd build
   cmake ..
   cmake --build . --config Release
   ```
4. The executable `vela.exe` and the native plugins will be located in the `bin/` directory.

---

## 📖 Developer Guide

### 1. How the App Works
Vela loads your web content (HTML/JS) into a native window. It injects a global `vela` object into the browser environment, which serves as your gateway to native OS features.

### 2. Using Built-in APIs
Vela comes with pre-installed plugins for common tasks.

#### **File System (`vela.fs`)**
```javascript
// Check if a file exists
const { exists } = await vela.fs.exists('settings.json');

// Read a file's content
const result = await vela.fs.readFile('data.txt');
console.log(result.content);

// List directory contents
const files = await vela.fs.readDir('./docs');
```

#### **Operating System (`vela.os`)**
```javascript
// Get OS platform and architecture
const platform = await vela.os.getPlatform(); // "windows"
const arch = await vela.os.getArch();         // "x64"

// Get environment variables
const path = await vela.os.getEnv({ key: 'PATH' });
```

#### **Clipboard (`vela.clipboard`)**
```javascript
// Write text to the system clipboard
await vela.clipboard.writeText('Hello from Vela!');

// Read text from clipboard
const text = await vela.clipboard.readText();
```

### 3. Creating Custom Native Plugins
You can write your own plugins in C++ to add heavy-duty processing or custom OS integrations.

**Example Plugin (`hello_plugin.cpp`):**
```cpp
#include "sdk/vela_plugin.h"

extern "C" {
    void vela_plugin_init(VelaContext* ctx) {
        ctx->log(VELA_LOG_INFO, "Hello Plugin Loaded!");
    }

    VelaValue vela_plugin_call(const char* method, const char* json_args) {
        if (std::string(method) == "greet") {
            return { "{\"message\": \"Welcome to the Native side!\"}" };
        }
        return { "{\"ok\": true}" };
    }

    void vela_plugin_shutdown() {}
}
```

---

## ⚙️ Configuration
The framework is configured via `vela.config.json` in the root directory:

```json
{
  "applicationId": "com.mycompany.myapp",
  "window": {
    "title": "My Custom App",
    "width": 1024,
    "height": 768,
    "resizable": true
  },
  "plugins": [
    { "name": "fs", "path": "plugins/vela-fs.dll" },
    { "name": "os", "path": "plugins/vela-os.dll" },
    { "name": "clipboard", "path": "plugins/vela-clipboard.dll" }
  ]
}
```

---

## 🔍 Debugging
- **Native Side**: Check the console output or the generated log files for C++ errors and plugin initialization status.
- **Frontend Side**: While the app is running, right-click anywhere and select **"Inspect"** to open the standard Browser Developer Tools.

---

## 📄 License
This project is licensed under the MIT License.
