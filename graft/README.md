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
