---
name: "[Good First Issue] Implement window.setTitle"
about: Connect the IPC handler for window.setTitle to the native window handle
title: "[FEATURE] Implement window.setTitle"
labels: enhancement, good first issue, core
assignees: ''

---

**Description**
The IPC handler for `window.setTitle` in `main.cpp` currently returns `{"ok":true}` but doesn't actually change the window title.

**Tasks**
- [ ] Update `main.cpp` to pass the `WebView` handle or use the `WindowManager`.
- [ ] Call the native `setTitle` method of the window.
- [ ] Verify it works on Windows (and ideally Mac/Linux).

**Files to check**
- `graft/src/core/main.cpp`
- `graft/src/webview/webview.h`
