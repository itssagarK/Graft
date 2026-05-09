---
name: "[Good First Issue] Implement window.minimize/maximize"
about: Add native window control for minimize and maximize actions
title: "[FEATURE] Native Window Controls"
labels: enhancement, good first issue, core
assignees: ''

---

**Description**
The IPC handlers for `window.minimize` and `window.maximize` are currently stubs. They need to be connected to the native OS windowing APIs.

**Tasks**
- [ ] Implement the logic in `main.cpp` using the window handle.
- [ ] On Windows, use `ShowWindow(hwnd, SW_MINIMIZE)` and `SW_MAXIMIZE`.

**Files to check**
- `graft/src/core/main.cpp`
