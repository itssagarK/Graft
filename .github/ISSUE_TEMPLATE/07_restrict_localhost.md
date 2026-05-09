---
name: "[Good First Issue] Restrict HTTP to localhost"
about: Ensure the internal HTTP server only binds to 127.0.0.1 for security
title: "[SECURITY] Bind HTTP Server to Localhost"
labels: security, good first issue, core
assignees: ''

---

**Description**
The internal HTTP server should only be accessible from the local machine. We need to ensure it binds to `127.0.0.1` and not `0.0.0.0` (all interfaces).

**Tasks**
- [ ] Check `main.cpp` socket binding logic.
- [ ] Explicitly set `sin_addr.s_addr` to `inet_addr("127.0.0.1")`.

**Files to check**
- `graft/src/core/main.cpp`
