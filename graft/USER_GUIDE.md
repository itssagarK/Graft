# 🌿 Graft User Guide

Welcome to **Graft**, the high-performance application shell that seamlessly bridges the flexibility of modern Web technologies with the raw power of Native C++.

Graft is designed for developers who want the ease of building UIs with React, Vue, or Svelte, but require the performance, low memory footprint, and deep system access that only native C++ can provide.

---

## 🚀 Key Features: What You Get

- **Lightning-Fast Core:** Written in modern C++17, Graft has minimal overhead compared to Electron.
- **WebView2 Power:** Uses the latest Microsoft Edge (Chromium) engine for rendering, ensuring modern web standards support.
- **Native Plugin Architecture:** Extend your app with C-compatible DLLs. If C++ can do it, Graft can do it.
- **Secure IPC:** A robust, token-authenticated bridge between your JavaScript and Native code.
- **Granular Permissions:** Control exactly what parts of the system your app can access (FS, OS, etc.) via configuration.
- **Built-in APIs:**
    - 📂 **File System:** Read, write, and manage files with high performance.
    - 💻 **OS:** Execute system commands, manage environment variables, and get system info.
    - 🖼️ **Window Management:** Complete control over window size, position, transparency, and state.
    - 📋 **Clipboard:** Full system clipboard integration.
    - 📁 **Native Dialogs:** Use standard OS file pickers and message boxes.
- **Hot Reloading:** Change your native plugin code and see it update without restarting the whole app (in dev mode).

---

## 🚦 Getting Started

### 1. Prerequisites
To build and run Graft applications, you need:
- **Windows 10 or 11**
- **Visual Studio 2019/2022** (with C++ Desktop Development workload)
- **CMake** (3.20 or higher)
- **Node.js** (for the CLI and frontend tooling)
- **WebView2 Runtime** (usually pre-installed on Windows 10/11)

### 2. Creating Your First App
Since Graft is in active development, the CLI is run locally from the source. To create a new project:

1. Navigate to the Graft root directory.
2. Run the CLI tool:
   ```bash
   node tools/graft-cli/src/index.js my-awesome-app
   ```
3. Navigate to your new app and install dependencies:
   ```bash
   cd my-awesome-app
   npm install
   ```

### 3. Running Your App
To run your app, you must first build the Graft engine:
1. Follow the **Building from Source** instructions below.
2. Once built, copy the `graft.exe` (and its `.dll` dependencies) from `bin/Release` to your app folder, or update the `graft.config.json` in the root to point to your app's `index.html`.

### 4. Building from Source
If you want to build the Graft engine itself:
```bash
git clone https://github.com/your-repo/graft.git
cd graft
mkdir build && cd build
cmake ..
cmake --build . --config Release
```

---

## 🛠️ The Graft CLI

The `graft-cli` is your command-center for development.

- **`create-graft-app <name>`**: Scaffolds a new project from a template.
- **`npm run dev`**: Starts the application in development mode with hot-reloading.
- **`npm run build`**: Compiles the frontend and packages the application for distribution.

---

## 📂 Project Anatomy

A typical Graft project looks like this:

- `assets/app/`: Your frontend source code (HTML, CSS, JS/TS).
- `assets/client/`: The `graft.js` bridge library.
- `plugins/`: C++ source code for your custom native extensions.
- `graft.config.json`: The "brain" of your application.
- `CMakeLists.txt`: Build instructions for the native engine.

---

## ⚙️ Configuration (`graft.config.json`)

This file defines how your application behaves and what it can access.

```json
{
  "applicationId": "com.mycompany.myapp",
  "version": "1.0.0",
  "window": {
    "title": "My App",
    "width": 1024,
    "height": 768,
    "resizable": true
  },
  "permissions": {
    "fs": ["read", "write"],
    "os": ["execute"],
    "dialog": ["*"]
  }
}
```

- **`window`**: Set the initial size, title, and behavior of your app window.
- **`permissions`**: Security is opt-in. You must explicitly list which APIs your JS is allowed to call. Use `"*"` for full access (use with caution!).

---

## 🌐 Frontend API: Calling Native from JS

Graft provides a global `graft` object (or you can import it in TS) that serves as the gateway to native power.

### File System Example
```javascript
// Read a text file
const content = await graft.fs.readFile("C:/config.txt");

// Write a file
await graft.fs.writeFile("C:/logs.txt", "Operation successful");
```

### OS & Commands
```javascript
// Execute a shell command
const output = await graft.os.execCommand("git --version");
console.log(output);
```

### Native Dialogs
```javascript
// Open a file picker
const file = await graft.dialog.openFile({
    title: "Select your image",
    filters: [{ name: "Images", extensions: ["jpg", "png"] }]
});
```

---

## 🔌 Native Plugin Development

Graft is infinitely extensible. To create a native plugin, you implement a simple C-ABI interface.

**1. Create `my_plugin.cpp`:**
```cpp
#include "graft_plugin.h"

GRAFT_PLUGIN_API void graft_plugin_init(GraftContext* ctx) {
    ctx->log(GRAFT_LOG_INFO, "My Plugin Initialized!");
}

GRAFT_PLUGIN_API GraftValue graft_plugin_call(const char* method, const char* json_args) {
    if (std::string(method) == "hello") {
        return { "{\"message\": \"Hello from C++!\"}" };
    }
    return { "{}" };
}
```

**2. Call it from JavaScript:**
```javascript
const response = await graft.plugins.my_plugin.hello();
console.log(response.message); // "Hello from C++!"
```

---

## 🛡️ Security Model

Graft is "Secure by Default". 
1. **IPC Token:** Every message between JS and C++ is signed with a unique session token. External browsers or malicious sites cannot hijack your native APIs.
2. **Permission Gatekeeping:** Even if a malicious script runs in your WebView, it can only call the APIs you've whitelisted in `graft.config.json`.

---

## 📦 Packaging & Distribution

When you're ready to ship, Graft helps you bundle everything into a single, optimized package.

1. **Frontend Bundling:** Your JS/HTML is minified.
2. **VFS Packing:** Assets can be compiled directly into the binary or a `.pak` file, hiding your source code from users.
3. **Native Compilation:** The C++ core and plugins are compiled into a high-performance executable.

---

*Happy Grafting!* 🌿
