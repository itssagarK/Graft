---
name: "[Good First Issue] Add getHomeDir to graft-os"
about: Implement a new method to retrieve the user's home directory
title: "[FEATURE] Add getHomeDir to graft-os"
labels: enhancement, good first issue, plugins
assignees: ''

---

**Description**
The `graft-os` plugin provides OS information but lacks a way to get the user's home directory.

**Tasks**
- [ ] Implement `getHomeDir` in `os_plugin.cpp`.
- [ ] Use `SHGetKnownFolderPath` with `FOLDERID_Profile` on Windows.
- [ ] Ensure the result is returned as a JSON string via `make_result`.

**Files to check**
- `graft/plugins/graft-os/os_plugin.cpp`
