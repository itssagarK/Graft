---
name: "[Good First Issue] Configurable HTTP Port"
about: Allow users to change the internal HTTP server port via graft.config.json
title: "[CONFIG] Make HTTP Port Configurable"
labels: enhancement, good first issue, core
assignees: ''

---

**Description**
The HTTP server port is currently hardcoded or partially implemented. It should strictly follow the `httpPort` setting in `graft.config.json`.

**Tasks**
- [ ] Verify `settings.cpp` correctly parses `httpPort`.
- [ ] Update `main.cpp` to use this value when starting the server.
- [ ] Add a fallback mechanism if the port is 0 (automatic assignment).

**Files to check**
- `graft/src/core/main.cpp`
- `graft/src/core/settings.cpp`
