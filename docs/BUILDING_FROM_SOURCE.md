# Building ShuJi From Source (Windows x64 Native)

> **Origin Attribution**: Official build guide of **ShuJi (`https://github.com/Haixiaz/shuji`)**.

## Prerequisites

- **OS**: Windows 10 (`20H2+`) or Windows 11 (`x64`)
- **Compiler**: Visual Studio 2022 (or **Visual Studio 2022 Build Tools**) with:
  - *Desktop development with C++* (`MSVC v143 x64`)
  - *Windows 10 / 11 SDK* (`10.0.19041.0` or newer — includes `d3d11`, `d2d1`, `dwrite`, `dcomp`, `winsqlite3`, `bcrypt`, `windowscodecs`, `mfplat`)
- **CMake**: `>= 3.24` (bundled with VS 2022 Build Tools or standalone)
- **Node.js**: `>= 22.15` / `24.x` (used only at build time by `installer/pack_payload.mjs` for Zstd Level-19 payload compression and `scripts/audit-cleanroom.mjs`)

> **Zero Third-Party C++ Package Manager Needed**: ShuJi requires no `vcpkg`, no `Conan`, no Boost, no Qt, and no Chromium/WebView2 SDK. Every runtime dependency is part of the Windows OS + bundled BSD Zstd decompressor (`src/third_party/`).

## One-Command Release Build & Offline Installer Packaging

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-release.ps1
```

This single script performs:
1. **Stage 1 CMake Release Build (`/O2 /MT /Brepro`)**: Compiles `shujid.exe`, `shuji-studio.exe`, `shuji-tide.exe`, and `shuji-uninstall.exe` with static CRT (zero `vcruntime140.dll` dependency on target PCs and zero `/DEBUG` PDB path leakage).
2. **Zstd Offline Payload Archiving**: Runs `node installer/pack_payload.mjs` to pack binaries, icons, plugin templates, `LICENSE`, `NOTICE`, and `README.md` into `build/generated/payload_embedded.hpp` with an embedded SHA-256 digest.
3. **Stage 2 Native Offline Installer Build**: Compiles `dist/ShuJi-Setup-v1.0.0-win64.exe` and creates `dist/ShuJi-Portable-v1.0.0-win64.zip` + `dist/SHA256SUMS.txt`.

## Running the Cleanroom Source & PE Binary Auditor

```powershell
node .\scripts\audit-cleanroom.mjs
```

Verifies:
- All hand-written `.cpp` / `.hpp` files are `<= 500` lines, pure LF (`\n`), UTF-8 without BOM;
- Zero personal identifiers, machine paths, orPDB build-path strings exist in either source files or compiled `.exe` binaries (scanned in both UTF-8/ASCII and UTF-16LE).
