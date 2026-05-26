# 🌿 Graft User Guide (v1.0 Stable)

Welcome to **Graft**, the high-performance application shell that seamlessly bridges the flexibility of modern Web technologies with the raw power of Native C++.

Graft is designed for developers who want the ease of building UIs with React, Vue, or Svelte, but require the performance, low memory footprint, and deep system access that only native C++ can provide.

---

## 🚦 Getting Started

### 1. Installation
Simply download the latest `graft.exe` (the CLI) from our GitHub Releases page. For a smooth experience, add the folder containing `graft.exe` to your system's `PATH` environment variable.

### 2. Creating Your First App
The Graft CLI handles everything for you. To scaffold a new project:

```bash
graft create my-awesome-app
```

This creates a new folder with an optimized configuration, a sample glassmorphism UI, and the necessary directory structure.

### 3. Development Mode
To preview your app and use hot-reloading:

```bash
cd my-awesome-app
graft dev
```

This launches the Graft engine pointing to your local files.

### 4. Bundling for Production
When you're ready to ship, Graft can package your entire application (HTML, JS, CSS, and config) into a **single standalone executable**.

```bash
graft bundle
```

The resulting binary in `bin/graft.exe` is zero-dependency and can be distributed to users immediately.

---

## 📂 Project Anatomy

- `index.html`: The entry point for your web UI.
- `assets/`: Folder for images, styles, and extra scripts.
- `graft.config.json`: The "brain" of your application.
- `graft.log`: Real-time system logs (found in `%LocalAppData%/Graft`).

---

## ⚙️ Configuration (`graft.config.json`)

This file defines how your application behaves and what it can access.

```json
{
  "applicationId": "com.mycompany.myapp",
  "version": "1.0.0",
  "window": {
    "title": "My App",
    "width": 1200,
    "height": 800,
    "vibrancy": true,
    "vibrancyType": "mica"
  },
  "permissions": {
    "fs": ["read", "write"],
    "os": ["execute"],
    "dialog": ["*"]
  }
}
```

- **`window`**: Configure Mica/Acrylic effects, initial size, and persistence.
- **`permissions`**: Security is opt-in. You must explicitly list which APIs your JS is allowed to call.

---

## 🌈 Polyglot SDKs

Graft plugins are native DLLs. While the engine is C++, you can write your logic in any supported language:

### Zig
Include `graft.zig` in your project and export `graft_plugin_call`.
```zig
const graft = @import("graft.zig");
// ... your logic ...
```

### Go
Use the `graft` package with cgo.
```go
import "github.com/itssagarK/graft-sdk-go"
```

---

## 🛡️ Security Model

Graft is "Secure by Default":
1. **Origin Validation**: Only the internal `graft://` protocol can trigger native calls.
2. **Token Authentication**: Every message is signed with a unique session-specific token.
3. **Path Sandboxing**: The `fs` plugin prevents "Directory Traversal" attacks automatically.

---

## 📦 Distribution Best Practices

- **Code Signing**: For professional release, we recommend signing your bundled `.exe` using a certificate.
- **AppData Usage**: Graft automatically stores logs and window states in `%LocalAppData%/Graft` to ensure compatibility with restricted "Program Files" installations.

---

*Happy Grafting!* 🌿
