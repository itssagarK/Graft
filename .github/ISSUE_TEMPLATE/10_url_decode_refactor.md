---
name: "[Good First Issue] Proper URL Decoding"
about: Improve the URL decoding helper to handle all edge cases
title: "[REFACTOR] Improve URL Decoding"
labels: bug, good first issue, core
assignees: ''

---

**Description**
The `helpers::url_decode` function in `helpers.cpp` is a basic implementation. It should be hardened to handle all encoded characters and potential malformed inputs.

**Tasks**
- [ ] Review `graft/src/core/helpers.cpp`.
- [ ] Ensure `%20` is correctly converted to space and handle other hex codes.
- [ ] Add basic error checking for truncated escape sequences.

**Files to check**
- `graft/src/core/helpers.cpp`
- `graft/src/core/helpers.h`
