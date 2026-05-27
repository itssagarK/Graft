# 🌿 The Graft Manifesto: The Future of Desktop Evolution

> "Native Power. Web Flexibility. Zero Compromise."

Graft is not just another application framework. It is a **High-Performance Application Shell** designed to bridge the gap between the raw, hardware-level power of C++ and the rapid, flexible development cycle of modern Web technologies.

This document contains everything you need to know about Graft: why it exists, how it works, and why it is the superior choice for the next generation of desktop software.

---

## 🎯 1. The "Why": The Problem with Modern Apps

For years, developers have been forced to choose between two extremes:
1.  **Native Development (C++, Rust, Swift):** Blistering speed and full hardware access, but slow development cycles and complex UI management.
2.  **Web-Based Frameworks (Electron):** Beautiful UIs and fast development, but massive memory bloat (200MB+ for a 'Hello World'), slow startup times, and high CPU usage.

**Graft was created to kill this compromise.** 

We believe you shouldn't need 16GB of RAM to run a chat app or a text editor. We believe an app should be "invisible" to the system when not in use. We believe in **Technical Supremacy.**

---

## 🛠️ 2. What is Graft? (The Main Job)

Graft's main job is to act as a **Hyper-Efficient Bridge**. It provides:
-   **A C++ Core:** Handling the heavy lifting (File System, Networking, OS Integration).
-   **A WebView2 Frontend:** Rendering the UI using the latest Edge/Blink engine.
-   **A Binary IPC Bridge:** A high-speed "nervous system" that moves data between the two without the overhead of standard frameworks.

---

## 💎 3. The "Unbeatable" Moats (Technical Supremacy)

Graft includes four unique "Technical Moats" that make it impossible for standard frameworks to compete:

### 🚀 A. High-Speed Shared Memory Bridge
Graft uses raw shared memory buffers (`ICoreWebView2SharedBuffer`) for IPC. 
-   **The Benefit:** Transfer large images, 4K video frames, or massive databases between Native and Web in sub-milliseconds. 
-   **The Moat:** No JSON overhead. No Base64 encoding. Just raw speed.

### 👻 B. Ghost Mode (Zero-Resource Suspension)
When you minimize a Graft app, it enters "Ghost Mode."
-   **The Benefit:** It triggers Windows Efficiency Mode, suspends the JS engine, and trims its memory working set.
-   **The Moat:** 0% CPU and near-zero RAM usage while in the background. Your app won't drain your user's battery.

### 🛡️ C. Hardware-Bound Trust Shield
Every native call in Graft is logged and cryptographically signed using the **TPM (Trusted Platform Module)**.
-   **The Benefit:** A tamper-proof "Security Ledger" that shows exactly what the app is doing.
-   **The Moat:** Enterprise-grade security that makes Graft safe for banking, healthcare, and sensitive data.

### 🔄 D. Polyglot Hot-Reload
Graft supports native plugins written in **C++, Go, Zig, or Odin**.
-   **The Benefit:** Change your native logic and see it update *instantly* in the running app without a restart.
-   **The Moat:** The world's best Developer Experience (DX) for native-web hybrid apps.

---

## 👤 4. How Users Use Graft

### For Developers:
1.  **Scaffold:** Use the Graft CLI to create a project: `graft create my-app`.
2.  **Develop:** Write your UI in React, Vue, or Vanilla HTML/CSS. Write your native logic in C++, Go, or Zig.
3.  **Monitor:** Press `Ctrl + Shift + S` at any time to open the **Native Monitor** and see your app's performance in real-time.
4.  **Bundle:** Run `graft bundle` to produce a single, tiny (~2MB) executable.

### For End-Users:
-   **Speed:** Apps that open instantly.
-   **Beauty:** Premium visuals with Mica, Acrylic, and Glassmorphism.
-   **Trust:** A "Trust Shield" that guarantees the app isn't doing anything malicious.

---

## 🎁 5. What Users Get

When a user runs a Graft application, they get:
-   **Minimal Footprint:** Apps that use 15MB of RAM instead of 150MB.
-   **System Harmony:** An app that respects their battery and CPU.
-   **Modern Aesthetics:** Deep integration with Windows 11/12 design language.
-   **Total Transparency:** No "hidden" background processes or telemetry.

---

## 🗺️ 6. The Architecture of Excellence

-   **Core:** Modern C++17/20.
-   **Frontend:** Microsoft Edge WebView2 (Chromium).
-   **IPC:** Named Pipes (Windows) / Unix Sockets (Linux/Mac).
-   **Security:** Windows CNG (TPM) / SHA-256 Signing.
-   **UI:** Glassmorphism-first templates.

---

## 🏁 Conclusion

Graft is built for the developer who cares about quality. It is built for the user who cares about performance. It is the result of a "Performance-First" philosophy, engineered to be the best-in-class foundation for every desktop application on the planet.

**Welcome to the era of the Lightweight Desktop.** 🌿
