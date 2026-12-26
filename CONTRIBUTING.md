# Contributing to ShuJi (枢机)

Thank you for your interest in contributing to **ShuJi (`https://github.com/Haixiaz/shuji`)**.

## 1. License & Origin Attribution Compliance

Before submitting pull requests or publishing forks, please review [LICENSE](./LICENSE) and [NOTICE](./NOTICE):

1. Submit only material you have the right to contribute under the [project license](./LICENSE). Identify third-party material and its separate license.
2. Redistribution must preserve LICENSE and NOTICE. Document modifications separately. Public distribution of modified versions requires corresponding source under the same license.
3. For commercial use, obtain [prior written authorization](./README.md#license-and-commercial-use).

## 2. Engineering & Code Quality Invariants

Every pull request must satisfy our deterministic native engineering gates:

- **100% Pure Compiled Windows C++20**: Zero WebView2, zero Electron, zero embedded Node/Chromium runtime dependencies. Link only against standard Windows 10/11 OS system libraries (`d3d11`, `d2d1`, `dwrite`, `dcomp`, `winsqlite3`, `bcrypt`, `winhttp`, `ws2_32`, `windowscodecs`, `mfplat`) with static MSVC CRT (`/MT` in Release).
- **Single-File `<= 500` Line Hard Ceiling**: Every hand-written `.cpp`, `.hpp`, and `.h` file under `src/` and `installer/` must be `<= 500` physical lines, UTF-8 without BOM, and pure LF (`\n`) line endings.
- **Zero C-Drive Temp Pollution in Build/Tests**: Build scripts and test suites must respect `TEMP` / `TMP` overrides and clean up temporary sandboxes on exit.
- **Zero Personal/Machine Path Hardcoding**: Resolve all paths dynamically via `SHUJI_ROOT`, `%LOCALAPPDATA%\ShuJi`, `%USERPROFILE%`, or `GetModuleFileNameW`. Always run `node scripts/audit-cleanroom.mjs` before opening a PR.

## 3. Verification Before Submitting a PR

```powershell
# 1. Build all 5 Release executables and the native offline installer
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-release.ps1

# 2. Run the source + PE binary cleanroom & line-limit audit
node .\scripts\audit-cleanroom.mjs
```
