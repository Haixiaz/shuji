## Summary

- Describe the architectural or UI change concisely.

## Invariant Checklist

- [ ] **100% Pure Native Windows C++20**: Zero WebView2 / Electron / JS runtime dependencies added.
- [ ] **File-Length Ratchet (`<= 500` lines)**: Every touched `.cpp` / `.hpp` file is `<= 500` physical lines, UTF-8 without BOM, pure LF (`\n`).
- [ ] **Cleanroom Audit Passed**: `node scripts/audit-cleanroom.mjs` exits `0` with `0` personal/path leaks in source and compiled PE binaries.
- [ ] **License Compliance**: Complies with `LICENSE` & `NOTICE` (Non-Commercial Share-Alike, zero Anthropic/Claude code or model usage, preserves `Haixiaz/shuji` origin attribution).
