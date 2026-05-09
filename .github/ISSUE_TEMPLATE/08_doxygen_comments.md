---
name: "[Good First Issue] Doxygen comments for graft_plugin.h"
about: Improve the developer documentation for the plugin SDK
title: "[DOC] Add Doxygen to graft_plugin.h"
labels: documentation, good first issue, sdk
assignees: ''

---

**Description**
The core plugin header `graft_plugin.h` needs better inline documentation to help plugin authors understand the ABI.

**Tasks**
- [ ] Add Doxygen-style comments (`/** ... */`) to all structs and function pointers.
- [ ] Document the expected JSON format for `graft_plugin_call`.

**Files to check**
- `graft/include/graft/graft_plugin.h`
