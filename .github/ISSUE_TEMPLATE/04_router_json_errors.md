---
name: "[Good First Issue] Use nlohmann::json for Router errors"
about: Refactor error responses in router.cpp to use the JSON library
title: "[REFACTOR] Secure Router Error Responses"
labels: bug, good first issue, security
assignees: ''

---

**Description**
`router.cpp` currently constructs JSON error strings manually (e.g., `"{ \"error\": ... }"`). This can lead to broken JSON if the error message contains quotes.

**Tasks**
- [ ] Replace manual string concatenation with `nlohmann::json` objects.
- [ ] Use `j.dump()` to generate the final response string.

**Files to check**
- `graft/src/ipc/router.cpp`
