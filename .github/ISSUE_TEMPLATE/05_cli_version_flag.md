---
name: "[Good First Issue] Add --version to Graft CLI"
about: Implement a version flag for the CLI tool
title: "[CLI] Add --version flag"
labels: enhancement, good first issue, cli
assignees: ''

---

**Description**
The `graft-cli` should report its current version when the `--version` or `-v` flag is used.

**Tasks**
- [ ] Update `cli/graft-cli.py` to handle the version flag.
- [ ] Read the version from `package.json` or a central constant.

**Files to check**
- `cli/graft-cli.py`
