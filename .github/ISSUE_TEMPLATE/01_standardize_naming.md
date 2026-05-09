---
name: "[Good First Issue] Standardize Plugin Naming"
about: Update documentation and examples to use 'Graft' instead of 'Vela'
title: "[DOC] Standardize Plugin Naming"
labels: documentation, good first issue
assignees: ''

---

**Description**
Some files and examples still use the old project name 'Vela' (e.g., `VelaContext`, `VelaValue`). These should be updated to `GraftContext` and `GraftValue` to match the current branding.

**Tasks**
- [ ] Search for "Vela" in `graft/plugins/` and `graft/include/`.
- [ ] Update READMEs and code comments to use "Graft".
- [ ] Ensure the `graft_plugin.h` naming is consistent.

**Files to check**
- `graft/plugins/README.md`
- `graft/include/graft/graft_plugin.h`
