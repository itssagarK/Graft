# 🌿 Graft

**Graft** is a high-performance, lightweight application shell that bridges the gap between the flexibility of modern Web technologies and the raw power of Native C++.

Built on top of **Microsoft Edge WebView2**, Graft allows developers to create desktop applications with React, Vue, Svelte, or Vanilla JS while providing a secure, ultra-fast bridge to native system APIs through a robust C++ plugin architecture.

---

## ✨ Key Features

- 🚀 **Performance:** Lightweight C++ core (~2MB binary) with <50ms startup time.
- 🔌 **Universal C-ABI:** write high-performance native logic in **C++, Zig, Go, or Odin**.
- ⚡ **Zero-Copy IPC:** High-speed Shared Memory buffers for massive data transfer.
- 🔒 **Security First:** Token-based IPC, strict whitelists, and origin validation.
- 📦 **Zero-File Distribution:** Bundle your entire app into a **single standalone .exe**.
- 👻 **Ghost Mode:** Native Efficiency Mode integration for background-first utilities.
- 🎨 **Visual Supremacy:** Real-time sync of OS theme and accent colors to CSS.

---

## Why Graft?

| Feature | Graft | Electron | Tauri |
|---------|-------|----------|-------|
| **Binary Size** | **~2MB** | ~150MB | ~3MB |
| **Startup Time** | **~50ms** | 2-3s | ~150ms |
| **Logic Language** | **Any (C-ABI)** | JS Only | Rust Only |
| **IPC Type** | **Zero-Copy SHM** | WebSocket | Rust Bridge |
| **Distribution** | **Zero-File EXE** | Installer | Multi-file |

---

## 🛠️ The Graft Toolchain

Graft comes with a high-performance, zero-dependency CLI to manage your entire development lifecycle.

### Quick Start
```bash
# Create a new project
graft create my-app

# Start development (with Hot Reload)
cd my-app
graft dev

# Bundle into a single-file production executable
graft bundle
```

---

## 🌈 Polyglot Power

Graft's unique **Universal C-ABI** allows you to write high-performance native logic in almost any language. We provide official SDKs for:

- **Zig:** `sdks/zig/graft.zig`
- **Go:** `sdks/go/graft.go`
- **Odin:** `sdks/odin/graft.odin`
- **C/C++:** `include/graft/graft_plugin.h`

---

## 🛡️ Security & Compliance

### Zero-Trust Sandbox
Graft implements a strict whitelist-based permission system and origin validation. Only the `graft://` secure protocol can access native APIs by default.

### ⚖️ Legal Notice (Encryption)
This distribution includes cryptographic software (AES-256). Your country may have restrictions on the import, possession, and use of encryption software. Please check your local laws before downloading or using this software.

---

## 🚦 Installation

### Prerequisites
- **Windows 10 or 11** (64-bit)
- **Visual Studio 2022** (for native plugin development)
- **CMake 3.20+**

### Building the Engine
If you want to contribute to the core Graft engine:
```bash
git clone https://github.com/itssagarK/Graft.git
cd Graft
mkdir build && cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

---

## 📄 License
This project is licensed under the MIT License.

---

## Credits
- WebView2: Microsoft
- JSON: nlohmann/json
- Logging: easylogging++
- Performance: Raw C++
