# 🌿 Graft

**Graft** is a high-performance, lightweight application shell that bridges the gap between the flexibility of modern Web technologies and the raw power of Native C++.

Built on top of **Microsoft Edge WebView2**, Graft allows developers to create desktop applications with React, Vue, Svelte, or Vanilla JS while providing a secure, ultra-fast bridge to native system APIs through a robust C++ plugin architecture.

---

## ✨ Key Features

- 🚀 **Performance:** Lightweight C++ core with minimal overhead.
- 🔌 **Plugin Architecture:** Extend functionality using C-compatible DLLs with a simple SDK.
- ⚡ **Hot Reload:** Native plugins support hot-reloading during development.
- 🔒 **Security First:** Token-based IPC authentication and granular permission system.
- 🌉 **Dual-Mode IPC:** High-speed `postMessage` bridge for production and HTTP/REST fallback for remote debugging.
- 📦 **Built-in Power:** Comes with batteries-included plugins for:
  - **File System:** Deep system access with permission control.
  - **OS:** Execute commands, manage env variables, and system info.
  - **Dialogs:** Native OS file/folder pickers and message boxes.
  - **Clipboard:** Full control over system copy/paste.
- 🖼️ **Window Management:** Full control over window state, size, and positioning.

---

## 🏗️ Architecture

Graft operates on a client-server model where the "Server" is the native C++ process and the "Client" is the WebView-rendered frontend.

```mermaid
graph TD
    A[Frontend: JS/TS/React] -- postMessage/JSON-RPC --> B[Graft Bridge]
    B -- Token Auth --> C[Graft Core: C++]
    C -- Native Calls --> D[Built-in Plugins]
    C -- Dynamic Load --> E[Custom C++ Plugins]
    D -- OS API --> F[Windows/System]
    E -- OS API --> F
```

---

## 🚦 Getting Started

### Prerequisites
- **Windows 10/11**
- **CMake** (3.20+)
- **Visual Studio 2019/2022** (C++17 support)
- **WebView2 Runtime**

### Building from Source
```bash
git clone https://github.com/your-repo/graft.git
cd graft
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

### Configuration
Graft is configured via a simple `graft.config.json` file in your application root:

```json
{
  "applicationId": "com.graft.demo",
  "version": "1.0.0",
  "window": {
    "title": "GRAFT App",
    "width": 1200,
    "height": 800
  },
  "permissions": {
    "fs": ["read", "write"],
    "os": ["execute"]
  }
}
```

---

## 💻 Developer Experience

### Frontend (TypeScript)
Interact with the system as easily as calling a local function.

```typescript
import graft from './client/graft';

// Read a file natively
const content = await graft.fs.readFile('C:/data.json');

// Execute a system command
const output = await graft.os.execCommand('git version');

// Show a native dialog
const path = await graft.dialog.openFile({ title: 'Select Data' });
```

### Native (C++ Plugin SDK)
Create your own native extensions with the Graft SDK.

```cpp
#include "graft_plugin.h"
#include <nlohmann/json.hpp>

GRAFT_PLUGIN_API void graft_plugin_init(GraftContext* ctx) {
    ctx->log(GRAFT_LOG_INFO, "Custom Plugin Loaded!");
}

GRAFT_PLUGIN_API GraftValue graft_plugin_call(const char* method, const char* json_args) {
    if (std::string(method) == "my.nativeMethod") {
        return { "{\"status\": \"success\"}" };
    }
    return { "{}" };
}
```

---

## 📂 Project Structure

- `/auth`: Security token and permission management.
- `/client`: TypeScript bridge and API wrappers.
- `/core`: Application entry, settings, and lifecycle.
- `/ipc`: JSON-RPC router and Pipe/HTTP servers.
- `/plugins`: Core plugin loader and hot-reload logic.
- `/plugins_builtin`: Native implementations for FS, OS, Dialog, etc.
- `/sdk`: Header-only SDK for building custom plugins.
- `/webview`: WebView2 integration and Window management.

---

## 🛡️ Security

Graft is designed with security as a core principle:
1. **Token Auth:** Every IPC request must include a cryptographically secure token generated at startup.
2. **Local Only:** The built-in HTTP server binds exclusively to `127.0.0.1`.
3. **Permissions:** Plugins and features can be restricted per application through the configuration file.

---

## 📄 License
This project is licensed under the MIT License.

# GRAFT: Lightweight, Plugin-First Desktop Framework

<p align="center">
  <strong>A high-performance desktop application framework that loads native DLL plugins directly into the host process</strong>
</p>

---

## Overview

Graft is a Windows-first, lightweight desktop framework (under 3MB binary, ~80ms startup) that lets developers build cross-platform apps using web technologies (HTML, CSS, JavaScript) while calling native OS capabilities through a first-class plugin system.

Unlike Electron (too heavy, bundles Chrome) or Neutralinojs (plugin system is an afterthought), Graft's core design decision is: **plugins are native shared libraries (.dll/.so/.dylib) loaded directly into the host process**.

**Any language with a C ABI can write a plugin:** C, C++, Rust, Zig, Go (via CGo), D, etc.

---

## Why Graft?

| Feature | Graft | Electron | Neutralinojs | Tauri |
|---------|-------|----------|---------------|-------|
| Binary Size | ~2MB | ~150MB | ~2MB | ~3MB |
| Startup Time | ~80ms | 2-3s | ~200ms | ~150ms |
| Plugin System | Any lang DLL | npm packages | Weak | Rust only |
| IPC Speed | Named Pipes | WebSocket | WebSocket | Rust commands |
| Uses OS WebView | Yes (WebView2) | Bundles Chromium | Yes | WebView2 |

---

## Architecture

### Core Components

```
graft/
├── core/                    # Entry point, lifecycle, settings, logging
├── ipc/                     # Named pipe server, JSON routing
├── plugins/                 # Plugin loader, registry, hot-reload, sandbox
├── webview/                 # WebView2 window + WindowManager
├── auth/                    # Token generation, permissions
├── sdk/                     # graft_plugin.h (the ABI)
├── client/                  # graft.js (JavaScript client)
├── plugins_builtin/         # Built-in plugins (fs, os, clipboard, dialog)
└── app/                     # Your web app content
```

### How IPC Works

1. JS calls: `await graft.fs.readFile({ path: 'data.bin' })`
2. graft.js serializes to JSON and sends via WebView message or HTTP POST
3. Router validates token, checks permissions
4. Registry looks up handler -> function pointer in plugin DLL
5. Plugin executes, returns JSON result
6. Promise resolves with result

---

## Installation

### Prerequisites

- **Windows 10 or 11** (64-bit)
- **Visual Studio 2022** with "Desktop development with C++" workload
- **CMake 3.20+**
- **WebView2 Runtime** (pre-installed on Windows 10 1803+ and Windows 11)

### Building

```powershell
# Clone the repository
git clone https://github.com/your-repo/graft.git
cd graft/graft

# Create build directory
mkdir build
cd build

# Configure with CMake
cmake .. -G "Visual Studio 17 2022" -A x64

# Build
cmake --build . --config Release

# Output is in bin/ directory
```

---

## Quick Start

### 1. Run the Demo App

After building, run `bin/graft.exe` — it will open a demo window with working examples of all built-in APIs.

### 2. Configure Your App

Edit `graft.config.json`:

```json
{
  "applicationId": "com.mycompany.myapp",
  "version": "1.0.0",
  "startUrl": "app/index.html",
  "httpPort": 0,
  "window": {
    "title": "My Graft App",
    "width": 1200,
    "height": 800,
    "minWidth": 400,
    "minHeight": 300,
    "resizable": true,
    "center": true
  },
  "plugins": [],
  "permissions": {
    "fs": ["read", "write"],
    "os": ["read"],
    "clipboard": ["*"],
    "dialog": ["*"],
    "window": ["*"]
  }
}
```

### 3. Add Your Web Content

Place your HTML/CSS/JS files in the `app/` folder. They will be served from `http://127.0.0.1:<port>/`.

---

## JavaScript API

The global `graft` object provides access to all built-in APIs:

### File System (`graft.fs`)

```javascript
// Read file
const result = await graft.fs.readFile('config.json');
console.log(result.content);

// Write file
await graft.fs.writeFile('output.txt', 'Hello world!');

// Check existence
const exists = await graft.fs.exists('data.txt');

// List directory
const dir = await graft.fs.readDir('./my-folder');

// Create directory
await graft.fs.createDir('./new-folder');

// Delete file
await graft.fs.deleteFile('old.txt');

// Delete directory
await graft.fs.deleteDir('./folder');

// Copy file
await graft.fs.copyFile('src.txt', 'dest.txt');

// Get file stats
const stats = await graft.fs.getStats('file.txt');
```

### Operating System (`graft.os`)

```javascript
const platform = await graft.os.getPlatform();    // "windows"
const arch = await graft.os.getArch();             // "x64"
const home = await graft.os.getHomeDir();         // "C:\\Users\\..."
const temp = await graft.os.getTempDir();         // "C:\\Users\\...\\AppData\\Local\\Temp"
const hostname = await graft.os.getHostname();   // "DESKTOP-ABC123"
const env = await graft.os.getEnv('PATH');        // Get environment variable
await graft.os.setEnv('MY_VAR', 'value');         // Set environment variable
```

### Clipboard (`graft.clipboard`)

```javascript
await graft.clipboard.writeText('Copy this!');
const text = await graft.clipboard.readText();
const has = await graft.clipboard.hasText();
```

### Dialogs (`graft.dialog`)

```javascript
// Open file dialog
const file = await graft.dialog.openFile({
    title: 'Select a file',
    filters: [
        { name: 'Text Files', extensions: ['txt', 'md'] },
        { name: 'Images', extensions: ['png', 'jpg'] }
    ]
});

// Open folder dialog
const folder = await graft.dialog.openFolder({
    title: 'Select a folder'
});

// Save file dialog
const save = await graft.dialog.saveFile({
    title: 'Save as',
    filters: [{ name: 'Text Files', extensions: ['txt'] }]
});

// Show message box
const result = await graft.dialog.showMessage({
    title: 'Confirm',
    message: 'Are you sure?',
    type: 'question'  // info, warning, error, question
});
```

### Window (`graft.window`)

```javascript
await graft.window.setTitle('My Window Title');
await graft.window.setSize(1024, 768);
const size = await graft.window.getSize();
await graft.window.setPosition(100, 100);
const pos = await graft.window.getPosition();
await graft.window.setFullscreen(true);
await graft.window.minimize();
await graft.window.maximize();
await graft.window.unmaximize();
await graft.window.close();
await graft.window.setAlwaysOnTop(true);
```

### App (`graft.app`)

```javascript
await graft.app.exit(0);
const version = await graft.app.getVersion();
const name = await graft.app.getName();
```

---

## Creating Custom Plugins

### The Plugin ABI

Graft plugins export exactly two symbols:

```c
// graft_plugin.h — The only header plugin authors need to include
#include <stdint.h>

#define GRAFT_ABI_VERSION 1

typedef struct GraftValue {
    const char* json;   // All data is JSON strings for simplicity
} GraftValue;

typedef struct GraftContext {
    int abi_version;
    void (*emit_event)(const char* event_name, const char* json_payload);
    void (*log)(int level, const char* message);
    const char* (*get_config)(const char* key);
} GraftContext;

#define GRAFT_LOG_DEBUG 0
#define GRAFT_LOG_INFO  1
#define GRAFT_LOG_WARN  2
#define GRAFT_LOG_ERROR 3

// Every plugin exports these two functions:
void graft_plugin_init(GraftContext* ctx);
GraftValue graft_plugin_call(const char* method, const char* json_args);
void graft_plugin_shutdown(void);
```

### Example: C++ Plugin

```cpp
// my_plugin.cpp
#include "sdk/graft_plugin.h"
#include <nlohmann/json.hpp>
#include <cstring>

using json = nlohmann::json;

static GraftContext* g_ctx = nullptr;

static GraftValue make_result(const json& j) {
    thread_local std::string buffer;
    buffer = j.dump();
    return { buffer.c_str() };
}

extern "C" {
    void graft_plugin_init(GraftContext* ctx) {
        g_ctx = ctx;
        if (g_ctx) {
            g_ctx->log(GRAFT_LOG_INFO, "my_plugin initialized");
        }
    }

    GraftValue graft_plugin_call(const char* method, const char* json_args) {
        std::string m(method);
        json args;
        try {
            args = json::parse(json_args);
        } catch (...) {
            return make_result({{"error", "Invalid JSON"}});
        }

        if (m == "myPlugin.greet") {
            std::string name = args.value("name", "World");
            return make_result({{"message", "Hello, " + name + "!"}});
        }

        return make_result({{"error", "Unknown method: " + m}});
    }

    void graft_plugin_shutdown() {
        if (g_ctx) {
            g_ctx->log(GRAFT_LOG_INFO, "my_plugin shutting down");
        }
    }
}
```

### Using Plugins from JavaScript

```javascript
// Access any loaded plugin via graft.plugins
const result = await graft.plugins.myPlugin.greet({ name: "Alice" });
console.log(result.message);  // "Hello, Alice!"
```

---

## Configuration Reference

### graft.config.json

| Field | Type | Description | Default |
|-------|------|-------------|---------|
| `applicationId` | string | Unique app identifier | `com.graft.app` |
| `version` | string | App version | `1.0.0` |
| `startUrl` | string | Entry HTML file | `app/index.html` |
| `httpPort` | int | HTTP server port (0 = auto) | `0` |
| `devMode` | bool | Enable hot-reload | `false` |
| `window.title` | string | Window title | `Graft App` |
| `window.width` | int | Initial width | `1200` |
| `window.height` | int | Initial height | `800` |
| `window.minWidth` | int | Minimum width | `400` |
| `window.minHeight` | int | Minimum height | `300` |
| `window.resizable` | bool | Allow resize | `true` |
| `window.fullScreen` | bool | Start fullscreen | `false` |
| `window.center` | bool | Center on screen | `true` |
| `window.alwaysOnTop` | bool | Always on top | `false` |
| `plugins` | array | External plugins | `[]` |
| `permissions` | object | API permissions | see below |

### Default Permissions

```json
{
  "permissions": {
    "fs": ["read", "write"],
    "os": ["read", "execute"],
    "clipboard": ["*"],
    "dialog": ["*"],
    "window": ["*"]
  }
}
```

---

## Security

- **Token-based IPC**: Every request must include a cryptographically generated token injected at startup.
- **Path traversal protection**: Built-in fs plugin blocks `..` escapes.
- **CORS restrictions**: HTTP server only binds to localhost.
- **Permission system**: Each plugin method checks permissions before execution.

---

## Events

Listen for window events:

```javascript
graft.on('windowClose', () => {
    console.log('Window is closing!');
});

graft.on('windowResize', (data) => {
    console.log(`New size: ${data.width}x${data.height}`);
});

graft.on('windowFocus', () => {
    console.log('Window gained focus');
});
```

Available events: `windowClose`, `windowFocus`, `windowBlur`, `windowFullscreenEnter`, `windowFullscreenExit`, `windowMinimize`, `windowRestore`, `windowShow`, `windowHide`, `windowMaximize`, `windowResize`, `windowMove`

---

## Development

### Hot Reload

In dev mode, changes to plugin DLLs in the `plugins/` folder trigger automatic reload without restarting the app.

### Debugging

Enable remote debugging in config:

```json
{
  "security": {
    "enableRemoteDebugging": true
  }
}
```

Then access `http://127.0.0.1:<port>/devtools` in Edge.

---

## Building for Release

The GitHub Actions workflow (`release.yml`) builds and packages the app:

```powershell
# Build locally
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release

# Output structure:
# bin/
#   graft.exe           # Main executable
#   app/                # Web content
#   client/             # JS client
#   graft.config.json   # Config
#   plugins/            # Built-in plugins
#       graft-fs.dll
#       graft-os.dll
#       graft-clipboard.dll
#       graft-dialog.dll
```

---

## License

MIT License — see LICENSE file.

---

## Credits

- WebView2: Microsoft
- JSON: nlohmann/json
- Logging: easylogging++

---
