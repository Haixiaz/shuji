# Changelog

All notable changes to **ShuJi (枢机 · 星弧海澜)** are documented in this file.

## [1.0.1] - 2026-12-23

### Native Bilingual UI Localization & DirectWrite English Typography
- **Full Live English ↔ Simplified Chinese UI Engine (`ui_i18n_core.cpp`, `ui_i18n_settings.cpp`)**:
  - Complete native localization across all spatial viewports (**Stage**, **Sea**, **Orbit**), 3-stage Review Triage, 5-tab Right Observatory, Local 3-Vendor Account Switcher, High-Risk `PreToolUse` Confirmation Cards, 7-page Smoked-Crystal Settings Observatory, Onboarding Intro, and Win32 system tray menus.
  - Zero-restart hot-switching: toggle between **English (`en-US`)** and **简体中文 (`zh-CN`)** instantaneously from **Settings → General & Viewport → Interface Language & Native Font Stack** or directly inside the bottom-left **Account Switcher Popover** (`Interface Language`).
  - Automatic OS locale default detection (`GetUserDefaultUILanguage()`) with CLI override (`--lang en` / `--lang zh`) and persistent synchronization across `state/kernel_settings.json` and `state/studio_prefs.json`.
- **Native DirectWrite English Font Stack (`gpu_init.cpp`, `gpu_glass_text.cpp`)**:
  - Rebuilds the DirectWrite `FontVault` and flushes the 512-slot `IDWriteTextLayout` cache in `< 1 ms` when switching languages:
    - **English (`en-US`)**: `Georgia` (display serif) + `Segoe UI Variable Display / Text / Small` (optical sans-serif) + `Cascadia Mono` (code/diff/ConPTY) with calibrated Latin letter-spacing tracking (`<= 0.055 em`).
    - **Simplified Chinese (`zh-CN`)**: `Noto Serif SC` + `Noto Sans SC` + `Cascadia Mono`.
- **Bilingual Pure Native Offline Installer (`ShuJi-Setup-v1.0.1-win64.exe`)**:
  - Added top-right `[EN / 中文]` live language switcher pill and `--lang en|zh` CLI flag to the Direct2D setup wizard.
  - Persists the user's chosen installer language directly into `state/studio_prefs.json` and launches `shuji-studio.exe` in the selected language on first boot.
- **Bilingual Homepage & Dual-Language Native Screenshot Galleries**:
  - Upgraded `README.md` (English primary) with full English Direct3D 11 / Direct2D screenshots (`assets/screenshots/en/`) alongside `README.zh-CN.md` (Simplified Chinese).

## [1.0.0] - 2026-12-23

### Initial Public Cleanroom Release
- **Headless C++20 Microkernel (`shujid.exe`)**:
  - Sub-2ms length-prefixed JSON-RPC over Windows Named Pipe (`\\.\pipe\shuji_v1`) and stdio MCP server (`--mcp`).
  - Five unified multi-agent orchestration tools: `hub_pull`, `hub_ask`, `hub_submit`, `hub_plan`, and `hub_adopt`.
  - Constant-time `HMAC-SHA256` cryptographic authority lock (`director_auth.key`) protecting `hub_plan` and `hub_adopt`.
  - Embedded `winsqlite3` WAL transactional store with atomic `SpendLock` deduplication and automatic `git worktree` tidal handoff.
  - Physical `Gatekeeper` verification engine: non-mutating `git write-tree` TreeHash check, single-file `<= 500` line ratchet, Windows Media Foundation 24fps inspector, FFmpeg EBU R128 (`-14 LUFS / <= -1.0 dBTP`) loudness gate, Windows WIC pixel boundary validator, and headless Blender manifold geometry check.
  - Native `CreatePseudoConsole` (`ConPTY`) live diagnostic stream hub and `:18792` Windows CNG `AES-256-GCM + AAD` (256-packet sliding anti-replay window) LAN companion gateway.
- **Star-Arc Hailan Native Workstation (`shuji-studio.exe`)**:
  - 100% pure compiled Win32 + Direct3D 11 (HLSL SM5.0 procedural ocean caustics, Kawase dual-filter bloom, AgX tonemapping) + Direct2D 1.3 + DirectWrite + DirectComposition (`WS_EX_NOREDIRECTIONBITMAP`) — zero WebView2, zero Electron, zero HTML/JS.
  - Three spatial orchestration viewports: **Stage (司天主座)** dual-pane live diff & inline critique, **Sea (星海观澜)** ambient seat constellation, and **Orbit (星轨穹顶)** causal DAG & 3-stage review triage workbench.
  - Real-time adaptive 3-vendor quota & balance ledger (`Antigravity` 5H+7D dual pool, `Codex` Pro 7D-only / Plus dual pool, `DeepSeek` CNY balance) with strict three-engine firewall isolation.
  - Two-way real-time `PreToolUse` high-risk command approval cards (`GuardHook Ask`) and 7-page Smoked-Crystal Settings Observatory.
- **4px Bottom-Edge Star-Arc Companion (`shuji-tide.exe`)**:
  - `< 10 MB` RAM click-through DirectComposition filament (`~3 FPS` idle throttling, `180ms` dwell zero-focus foreground wake).
- **Pure Windows Native Offline Installer (`ShuJi-Setup-v1.0.0-win64.exe`)**:
  - Self-contained static-CRT (`/MT`) Win32 + Direct2D wizard and silent CLI (`--silent`) installer with embedded Zstd Level-19 archive, Windows CNG SHA-256 payload verification, and native uninstaller (`shuji-uninstall.exe`).
