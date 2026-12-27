<div align="center">

<img src="./res/shuji_icon_preview_1024.png" alt="ShuJi Logo" width="128" height="128" />

# ShuJi · Star-Arc Hailan (枢机 · 星弧海澜)

**100% Pure Compiled Windows C++20 Multi-Agent Orchestration Microkernel & Direct3D 11 Optical Workstation**

*Zero WebView2 · Zero Electron · Zero JS Runtime · Sub-2ms Named Pipe IPC · Physical Gatekeeper*

**Source Available · Free for Non-Commercial Use · Commercial Licensing Available**

[![Release](https://img.shields.io/badge/Release-v1.4.1_Win64_Offline_Setup-0ea5e9?style=flat-square)](https://github.com/Haixiaz/shuji/releases/tag/v1.4.1)
[![Platform](https://img.shields.io/badge/Platform-Windows_10_%2F_11_x64-1d4ed8?style=flat-square)](#windows-native-offline-installer)
[![Language](https://img.shields.io/badge/C%2B%2B20-MSVC_Static_CRT_(%2FMT)-0284c7?style=flat-square)](./docs/BUILDING_FROM_SOURCE.md)
[![Localization](https://img.shields.io/badge/Native_UI-English_%E2%86%94_%E7%AE%80%E4%BD%93%E4%B8%AD%E6%96%87-38bdf8?style=flat-square)](#live-native-ui-gallery)
[![Graphics](https://img.shields.io/badge/GPU-D3D11_HLSL_SM5.0_%2B_Direct2D_1.3-6366f1?style=flat-square)](./docs/ARCHITECTURE.md)
[![WebView](https://img.shields.io/badge/WebView2_%2F_Electron-0_Bytes-10b981?style=flat-square)](./docs/ARCHITECTURE.md)
[![License](https://img.shields.io/badge/License-Source--Available_NC_SA_v1.1-f59e0b?style=flat-square)](./LICENSE)

**English** | **[简体中文](./README.zh-CN.md)**

[Download Offline Installer](https://github.com/Haixiaz/shuji/releases/tag/v1.4.1) · [What's New in v1.4.1](#whats-new-in-v141) · [Feature Matrix](#why-shuji-pure-native-microkernel-vs-web-shells) · [Live UI Gallery](#live-native-ui-gallery) · [Architecture](#three-process-native-architecture) · [5-Tool MCP Protocol](#unified-5-tool-mcp-protocol) · [Build From Source](#building-from-source--cleanroom-audit) · [License and commercial use](#license-and-commercial-use)

</div>

---

> [Source available](./LICENSE) · Free for non-commercial use · [Commercial use requires prior written permission](#license-and-commercial-use) · [Original v1.0.1 terms](https://github.com/Haixiaz/shuji/blob/v1.0.1/LICENSE)

---

## Overview

**ShuJi (枢机)** is a zero-web, 100% compiled Windows C++20 multi-agent orchestration microkernel and GPU-accelerated command workstation engineered for high-throughput parallel development across **Antigravity**, **Codex**, and **DeepSeek**.

When orchestrating multiple coding, architecture, 3D, and media agents concurrently, traditional Electron or WebView2 shells consume `650 MB – 1.5 GB` of RAM, flash white on cold boot, compete with your primary browser for focus, and lack physical verification gates or vendor-accurate quota physics.

**ShuJi** eliminates the entire browser stack by compiling directly to **static-CRT (`/MT`) native Win64 binaries** with zero external runtime dependencies:

- **`shujid.exe` (Headless Native Microkernel)**: Single-process daemon combining sub-2ms `\\.\pipe\shuji_v1` length-prefixed JSON-RPC, 5 unified `stdio` MCP tools (`--mcp`), embedded `winsqlite3` WAL transactional storage, constant-time `HMAC-SHA256` authority locking, `PreToolUse` physical guardrails (`--guard-check`), native `CreatePseudoConsole` (`ConPTY`) live terminal stream slicing, deterministic OS-level **Physical Gatekeepers** (`git write-tree` TreeHash, Windows Media Foundation 24fps, FFmpeg EBU R128 `-14 LUFS / -1 dBTP`, Windows WIC pixel verification, headless Blender manifold audit), and a `:18792` Windows CNG `AES-256-GCM` LAN companion gateway.
- **`shuji-studio.exe` (Star-Arc Hailan Native Workstation)**: Custom `Direct3D 11 (HLSL SM5.0)` + `Direct2D 1.3` + `DirectWrite 3` + `DirectComposition (WS_EX_NOREDIRECTIONBITMAP)` GPU compositor running in `< 35 MB` RAM with Frame-0 zero-flash startup and **0.0% CPU/GPU** power consumption (`GetMessageW` idle hibernation) when minimized to the system tray.
- **`shuji-tide.exe` (4px Bottom-Edge Star-Arc Companion)**: `< 10 MB` RAM click-through 4-pixel breathing filament along the bottom edge of the screen (`~3 FPS` idle throttling, `180ms` cursor-dwell zero-focus foreground wake).

---

## What's New in v1.4.1

- **4th Top-Bar Main View (`Codex` / 星典) & Celestial Knowledge Constellation (`ui_modes_codex`, `ui_modes_codex_reader`)**: Elevates the local knowledge graph out of the narrow Observatory sidebar into a full-canvas Star-Arc Hailan celestial view (`Sea | Stage | Orbit | Codex`), rendering quadratic Bezier relation arcs, HDR GPU stars, collision-free short book titles (0 machine code prefixes, 0 overlaps), and a translucent gold-hairline Markdown monograph scroll with frameless WIC plates, lossless Raw Core appendix, and on-demand `ⓘ Source` provenance.
- **De-Plasticized Observatory Review Whisper Guide & 6-Tab Restoration**: Restores the Observatory drawer to 6 spacious tabs (`Orbit | Seats | Ledger | Plugins | CLI | Pulse`) and replaces boxed review cheat sheets with a frameless `0.5px` antique-gold hairline `Review Guide` + `Open Codex ↗` shortcut (strictly 0 empty wireframe placeholders when a monograph has no images).
- **4th Top-Bar Main View (`Codex` / 星典) & Celestial Knowledge Constellation (`ui_modes_codex`, `ui_modes_codex_reader`)**: Elevates the local knowledge graph out of the narrow Observatory sidebar into a full-canvas Star-Arc Hailan celestial view (`Sea | Stage | Orbit | Codex`), rendering quadratic Bezier relation arcs, HDR GPU stars, collision-free short book titles (0 machine code prefixes, 0 overlaps), and a translucent gold-hairline Markdown monograph scroll with frameless WIC plates, lossless Raw Core appendix, and on-demand `ⓘ Source` provenance.
- **De-Plasticized Observatory Review Whisper Guide & 6-Tab Restoration**: Restores the Observatory drawer to 6 spacious tabs (`Orbit | Seats | Ledger | Plugins | CLI | Pulse`) and replaces boxed review cheat sheets with a frameless `0.5px` antique-gold hairline `Review Guide` + `Open Codex ↗` shortcut (strictly 0 empty wireframe placeholders when a monograph has no images).
- **Dual-Layer Local Knowledge Graph Network & Anti-Laziness Library (`kb_graph_bridge`, `ui_lens_kb_library`)**: Adds a zero-redundancy local SQLite + Markdown knowledge graph with outer Index Shell (searchable) vs inner Raw Core (100% lossless zero-truncation expansion via `kb_expand_node`), 4-touchpoint active trigger RPCs (`kb_fenjue_preflight`, `hub_pull` `must_follow_kb_nodes`, `kb_match_error`), and platform-adapted rule envelopes preserving identical `canonical_body_sha256`.
- **Observatory 7th Tab (`Library`) & 10-Second Review Cheat Sheets**: Expanded review cards automatically surface a 10-second plain-language cheat sheet (`placard_3lines` + side-by-side comparison thumbnails via `kb_review_cheatsheet`), while the dedicated Library tab renders interactive Knowledge Star-Graph navigation, a 3-card flashcard carousel (`get_kb_flashcards`), Quick Drop offline filing (`kb_quick_drop`), and `Tier-S` conflict hard-fuse binary decision cards (`TIER_S_CONFLICT_FUSED` / `kb_resolve_conflict`).
- **Silent Blocker Toast Self-Test & Crisp Per-Target PE Metadata**: Added `--selftest-blocker-toast` (compatible with `--test-blocker-toast`) to validate `NOTIFYICONDATAW` and `NIN_BALLOONUSERCLICK` room-jump routing in-process with `os_desktop_notified: false` (zero desktop popup spam during automated CI/QA), plus explicit UTF-16 per-target `FileDescription` resources to prevent Windows 11 notification header truncation.
- **Collab Room & Pulse Sync Hardening**: `hub_collab(open_room)` now accepts both `participants` and `members` arrays; Consensus Plan Cards wrap multi-line summaries and divisions dynamically via DirectWrite Markdown layout with zero ellipsis truncation; newly attached `--hook-sync` sessions anchor to the latest cursor while filtering stale/closed >24h history (`<= 3` unresolved recent events + `shared_contracts`, 0-byte second pull); `Gatekeeper` switches to a two-pass scanner prioritizing `util/common/shared/helper` before base files.
- **Repository-Wide Behavior-Equivalent Deduplication & Pure First-Party `src/`**: Converged `file_mtime_ns`/`file_size_bytes`, `extract_task_codes`, `winhttp_read_response_body`, and D3D11 constant-buffer/RT helpers (`gpu_internal.hpp`); physically moved BSD Zstd (`zstd.h`/`zstddeclib.c`) from `src/third_party/` to root `third_party/` so `src/` is 100% first-party original C++20 code.
- **Dual-Section Isolation (Solo Chats vs Collab Rooms) & `hub_collab` MCP Tool**: Physically separates 1-on-1 seat chats from multi-agent `Long Tasks` and `Temp Discussions` in SQLite and Left Star Vein; includes a **4-turn hard AI circuit breaker (`COLLAB_AUTO_TURN_LIMIT`)** that fires a native Windows bottom-right toast + in-app red banner + `:18792` push on blocker, zero-wait Consensus Plan Cards, and lossless Archive.
- **Best-of-3 Native Composer Engine**: Auto-growing 1–7 line DirectWrite editor, WIC `Ctrl+V` clipboard PNG paste, Explorer `WM_DROPFILES` drag-and-drop, removable amber `@[Quote]` & attachment chips, `[Queue]` / `[Steer]` immediate-delivery toggle, unified `@` (Seats + Workspace Files + Tasks) & `/` command palette, and per-target persistent drafts.
- **Zero-Friction Built-In Pulse Sync (`--hook-sync`) & Anti-Reinvention Gatekeeper**: Per-session cursors automatically inject `<= 12`-line incremental team updates and `shared_contracts` invariants across Antigravity, Codex, and DeepSeek (0-byte hot path when idle), while Gatekeeper statically blocks duplicate util symbols (`DUPLICATE_UTIL_SYMBOL`), unauthorized wholesale rewrites (`WHOLESALE_REWRITE_SUSPECTED`), and bare-catch/empty-wrapper masking (`SILENT_FALLBACK_MASKING`).
- **Single-Workspace Pure Isolation & Privacy Mask (`--workspace-only <dir> --privacy-mask`)**: Keeps 100% live Antigravity / Codex / DeepSeek execution on an isolated derived pipe (`\\.\pipe\shuji_ws_<hash10>`) while scoping Star Sea, Left Star Vein, Star Orbit DAG, and Observatory strictly to one project folder — 0 unrelated host sessions exposed and automatic OS username/email/path masking for demos and screen recordings.
- **`hub_plan` Concurrent Auto-Dispatch Fan-Out & New Role Seat Modal**: Passing `auto_dispatch: true` (single `task` or batch `tasks[]`) lets the microkernel verify upstream `deps`, enforce `CLAUDE_FIREWALL_BLOCK` and `(task_id + rev)` idempotency locks, and concurrently wake or spawn real multi-vendor seats while lighting up Star Orbit `running` nodes; Left Star Vein and Conversation Picker now include a native **New Role Seat** modal (`create_role_seat`).
- **Interactive Native ConPTY Terminal Command Bar (`conpty_exec`)**: Execute live build, test, and verification commands directly from the Right Observatory Terminal tab with ANSI-stripped streaming output, `EXIT 0` badges, command history (`Up`/`Down`), and full `GuardHook` redline + inline high-risk confirmation card enforcement.
- **Ultra-Low-Idle Microkernel & `<= 120 KB` Slim Snapshots**: Incremental `(mtime, size, offset)` transcript watermarks, Git metadata stamp caching (zero idle `git.exe` storms), slim `<= 120 KB` default snapshots with `< 512 B` `since_revision` short-circuit responses, and on-demand `get_seat_diff` / `list_visual_deliverables` / `get_thread_history` RPCs.
- **Honest Tiered Local Account Switching & Auto Cycle Recovery**: Real bidirectional atomic file swapping for **Codex** (`auth.json` + SHA-256 readback) and **DeepSeek** (`credentials.yaml` + live `/user/balance` probe), honest `Host Login (Read-Only)` status with one-click **Focus Antigravity Host** for Antigravity, plus separated manual vs. automatic quota-exhaustion breakers that auto-recover when a new quota cycle opens.
- **Workstation Power, Editing & Queueing Upgrades**: `2.5 s` visible idle GPU downclocking (`~13.5 FPS` + releasing `timeBeginPeriod(1)`), `15 s` lightweight tray heartbeats, full DirectWrite caret/selection/clipboard/`Shift+Enter` editing, SQLite persistent busy-seat prompt queueing, interactive ConPTY `■ Stop` termination, and clean `shuji-tide.exe` process reclamation when disabled.
- **Unified `:18792` Encrypted LAN RPCs**: Adds WIC thumbnail + chunked HD image reads, cross-process `.lock` file guards for board and visual review mutations, and 4-room group chat with base64 image attachment persistence.

---

## Why ShuJi? Pure Native Microkernel vs. Web Shells

| Capability | Typical Electron / WebView2 Orchestration UI | ShuJi v1.4.1 (Pure Compiled Windows C++20) |
| :--- | :--- | :--- |
| **UI & Rendering Stack** | Chromium + HTML/CSS/JS (multi-process) | **C++20 + Direct3D 11 HLSL SM5.0 + Direct2D 1.3 + DirectComposition** |
| **Native Localization & Fonts** | Single-locale CSS web fonts | **Instant live `English ↔ 简体中文` switch in Settings & Installer** with dedicated DirectWrite font stacks (`Georgia + Segoe UI Variable + Cascadia Mono` / `Noto Serif SC + Noto Sans SC`) |
| **Memory & Idle Footprint** | `650 MB – 1.5 GB` RAM, continuous JS timers | **`< 35 MB` Studio / `< 10 MB` Tide bar**; **0.0% CPU/GPU** in tray |
| **Inter-Process Latency** | Local HTTP / WebSocket (`8 – 25 ms`) | **Windows Named Pipe `\\.\pipe\shuji_v1` 4B+JSON (`< 2 ms`)** |
| **Adaptive 3-Vendor Quota Physics** | Generic percentage or single token counter | **True per-vendor billing models**: `Antigravity` (`5H + 7D` dual pool) · `Codex` (`Pro` 7D-only / `Plus` dual pool) · `DeepSeek` (real-time CNY balance) |
| **High-Risk Command Approval** | Single-IDE chat modal; prone to chat-queue spam | **Two-way `PreToolUse` inline confirmation cards** synced in `< 1s` via native `HandleCascadeUserInteraction` |
| **Privilege Escalation Guard** | Plaintext `session_id` self-declaration | **`state/director_auth.key` constant-time `HMAC-SHA256` token lock (`CALLER_UNAUTHORIZED_LOCK`)** |
| **Deliverable Verification** | Trusts LLM verbal claims ("Done") | **OS-native Physical Gatekeepers**: non-mutating `git write-tree` TreeHash, `<= 500`-line ratchet, MF 24fps, EBU R128 `-14 LUFS`, WIC border scan, headless Blender |
| **Offline Distribution** | Bundles 100+ MB Chromium/Node or requires internet | **Single-file `< 2 MB` static-CRT offline installer (`Zstd L19 + CNG SHA-256`, defaults to `D:\ShuJi`, 0 C-drive bloat)** |

---

## Live Native UI Gallery

> Every screenshot below is captured directly from the cleanroom `shuji-studio.exe --lang en` Direct3D 11 / Direct2D pipeline (`Georgia` + `Segoe UI Variable` + `Cascadia Mono` native DirectWrite stack) and `ShuJi-Setup-v1.4.1-win64.exe --lang en` (`1440 × 900`). Switch between **English** and **简体中文** live anytime in **Settings → General & Viewport** or the bottom-left **Account Switcher** without restarting.

### 1. Stage Viewport — Dual-Seat Parallel Orchestration & Full Git Diff Drawer
![Stage Viewport](./assets/screenshots/en/01_stage_main.png)

### 2. Orbit Viewport — Causal DAG & 3-Stage Review Triage Workbench
![Orbit Causal DAG](./assets/screenshots/en/02_orbit_causal_dag.png)

| Sea Viewport (HLSL Ocean Caustics Constellation) | Local 3-Vendor Quota & Balance Popover |
| :---: | :---: |
| ![Sea Viewport](./assets/screenshots/en/03_sea_caustics.png) | ![Account Popover](./assets/screenshots/en/04_accounts_popover.png) |

| Smoked-Crystal Settings Observatory (Live Language & Font Switcher) | Inline High-Risk Approval Card & ConPTY Stream |
| :---: | :---: |
| ![Settings Observatory](./assets/screenshots/en/05_settings_observatory.png) | ![Risk Approval & ConPTY](./assets/screenshots/en/06_risk_approval_conpty.png) |

### 3. Bilingual Win32 + Direct2D Native Offline Installer (`ShuJi-Setup-v1.4.1-win64.exe`)
![Native Offline Installer](./assets/screenshots/en/07_native_offline_installer.png)

---

## Windows Native Offline Installer

Download pre-built static-CRT Windows x64 offline binaries directly from **[GitHub Releases (`v1.4.1`)](https://github.com/Haixiaz/shuji/releases/tag/v1.4.1)** (verified by `SHA256SUMS.txt`):

| Release Asset | Format | Recommended Use |
| :--- | :--- | :--- |
| **`ShuJi-Setup-v1.4.1-win64.exe`** | **Pure Native Bilingual GUI & Silent CLI Offline Installer** | **Recommended**. Embeds a Zstd Level-19 payload verified via Windows CNG `SHA-256` prior to extraction, with a live top-right **`[EN / 中文]`** switcher. **Defaults to `D:\ShuJi` whenever a `D:` drive exists (keeping `0` bytes of runtime state/cache on `C:`), falling back to `%LOCALAPPDATA%\Programs\ShuJi` only on single-drive `C:`-only PCs**. Registers shortcuts, Windows Installed Apps uninstaller, and local MCP configuration without UAC admin elevation. |
| **`ShuJi-Portable-v1.4.1-win64.zip`** | **Zero-Registry Portable Archive** | Unzip and run (`portable.flag` enabled). Locks 100% of SQLite WAL state, keys, and caches inside the extracted directory. |
| **`SHA256SUMS.txt`** | **SHA-256 Checksum Manifest** | Cryptographic integrity manifest for offline verification. |

### Silent CLI Deployment & Uninstallation

```powershell
# 1. Silent offline install (auto-selects D:\ShuJi when D: exists; falls back to %LOCALAPPDATA%\Programs\ShuJi on C:-only PCs)
.\ShuJi-Setup-v1.4.1-win64.exe --silent --lang en

# 2. Silent portable extraction to a custom directory (zero registry or shortcut modifications)
.\ShuJi-Setup-v1.4.1-win64.exe --silent --portable --no-shortcuts --no-registry --lang en --dir "D:\Tools\ShuJi"

# 3. Clean silent uninstallation (preserves state/ by default; append --purge-data to remove state too)
& "D:\ShuJi\bin\shuji-uninstall.exe" --silent
```

---

## Three-Process Native Architecture

For full shader passes, frame composition invariants, and Named Pipe packet structures, see **[`docs/ARCHITECTURE.md`](./docs/ARCHITECTURE.md)**.

```mermaid
flowchart LR
    subgraph Hosts["Three-Vendor Agent Hosts (Hard Isolation Wall)"]
        A["Antigravity<br/>5H + 7D Dual Pool"]
        C["Codex<br/>Pro 7D / Plus Dual Pool"]
        D["DeepSeek<br/>Real-Time Balance"]
    end

    subgraph Microkernel["shujid.exe (Headless C++20 Microkernel)"]
        M["5-Tool MCP (--mcp)<br/>hub_pull / ask / submit / plan / adopt"]
        G["PreToolUse GuardHook<br/>HMAC Lock + Privacy Vault + Ask Card"]
        S[("winsqlite3 WAL<br/>shuji.db + SpendLock")]
        K["Physical Gatekeeper<br/>TreeHash / MF / FFmpeg / WIC / Blender"]
    end

    subgraph NativeUI["DirectX Native Optical Surfaces"]
        U["shuji-studio.exe<br/>Stage · Sea · Orbit · Settings Observatory"]
        T["shuji-tide.exe<br/>4px Bottom-Edge Zero-Focus Filament"]
    end

    Hosts <-->|"stdio MCP & Hooks"| Microkernel
    M --- S
    G --- S
    Microkernel --- K
    U <-->|"\\\\.\\pipe\\shuji_v1 (<2ms)"| Microkernel
    T <-->|"Telemetry & 180ms Wake"| Microkernel
```

---

## Unified 5-Tool MCP Protocol

Complete JSON schemas and HMAC token derivation details are documented in **[`docs/MCP_PROTOCOL.md`](./docs/MCP_PROTOCOL.md)** and **[`docs/SECURITY_AND_GUARDHOOK.md`](./docs/SECURITY_AND_GUARDHOOK.md)**:

| MCP Tool | Authority Scope | Responsibility |
| :--- | :--- | :--- |
| **`hub_pull`** | All Seats (Read-Only) | Stateless single-call pull of causal task DAG (preserving real upstream `deps`), latest `HandoffCard`, editable role Markdown, and active `SpendLock` entries. |
| **`hub_ask`** | All Seats | Posts a structured `<= 3` option decision card into `shuji-studio.exe` and pushes an `AES-256-GCM` encrypted event onto `:18792`. |
| **`hub_submit`** | Execution Seats | Submits stage artifact paths and `SHA-256` receipts; enforces atomic SQLite `SpendLock` deduplication (`SPEND_LOCK_ALREADY_HELD` on duplicate credit spend). |
| **`hub_plan`** | **Architect Only (`HMAC-SHA256`)** | Manages DAG edges (`upsert_task`), creates isolated `git worktree` tidal handoffs (`trigger_handoff`), controls engine circuit-breakers, and broadcasts emergency alignment. |
| **`hub_adopt`** | **Architect Only (`HMAC-SHA256`)** | Executes OS-native physical quality gates (`code` TreeHash + `<= 500`-line ratchet / `art3d` headless Blender manifold / `media` MF 24fps + `-14 LUFS` / `art2d` WIC border scan) and real `git revert`. |

---

## Repository Structure

```text
shuji/
├── .github/workflows/       # Reproducible Windows Server 2022 MSVC C++20 build, audit & silent-install CI
├── assets/screenshots/      # Cleanroom Direct3D 11 / Direct2D 1440×900 live UI & installer captures
├── config/                  # GuardHook custom protected-path policy template (guard_policy.example.json)
├── docs/                    # Architecture deep dive, MCP protocol spec, GuardHook security & build manual
├── installer/               # Pure Win32 + Direct2D offline installer, uninstaller & Zstd L19 payload packer
├── plugin/                  # MCP server config template, PreToolUse hooks template & binary-locked SKILL.md
├── res/                     # Multi-DPI native icon (shuji.ico) and Win32 VERSIONINFO resource (shuji.rc)
├── scripts/                 # One-command Release builder (build-release.ps1) & binary/source cleanroom auditor
├── src/
│   ├── common/              # Windows CNG crypto, Named Pipe RPC, ConPTY hub & zero-C-drive path resolver
│   ├── kernel/              # shujid microkernel, SQLite WAL, 3-vendor quota probe, Gatekeeper & E2EE server
│   ├── shaders/             # HLSL SM5.0 ocean caustics, dual-filter Kawase bloom & AgX dithering shaders
│   ├── studio/              # shuji-studio native workstation (strictly <= 500 lines per hand-written file)
│   └── tide/
├── third_party/             # Bundled BSD-licensed Zstd decompressor (physically isolated outside src/)                # shuji-tide 4px click-through bottom-edge companion
├── CMakeLists.txt           # CMake >= 3.24 static-CRT Release build (/O2 /MT /Brepro, zero PDB path leaks)
├── LICENSE                  # ShuJi Non-Commercial Share-Alike License v1.1
├── NOTICE                   # Copyright and origin notice for redistribution
├── README.md                # Primary English homepage
└── README.zh-CN.md          # Complete Simplified Chinese homepage
```

---

## Building From Source & Cleanroom Audit

Prerequisites: **Windows 10/11 x64**, **Visual Studio 2022** (or Build Tools with *Desktop development with C++* & Windows 10/11 SDK), **CMake >= 3.24**, and **Node.js >= 22.15** (build-time Zstd payload compression only). **Zero `vcpkg` or external C++ libraries required.**

```powershell
# 1. Build all 5 static-CRT Release binaries, native offline installer, and portable archive
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-release.ps1

# 2. Verify <= 500-line source ratchet, pure LF hygiene, and zero PE binary path leaks
node .\scripts\audit-cleanroom.mjs
```

See **[`docs/BUILDING_FROM_SOURCE.md`](./docs/BUILDING_FROM_SOURCE.md)** for full details.

---

## License and commercial use

**Source Available · Free for Non-Commercial Use · Commercial Licensing Available**

ShuJi is source available under the custom [ShuJi Non-Commercial Share-Alike License v1.1](./LICENSE).

- **Personal use and study**: Non-commercial use, builds and modifications are free. Private changes and private collaboration do not require publication.
- **Redistribution**: Distribute free of charge for non-commercial purposes under the same terms. Include [LICENSE](./LICENSE) and [NOTICE](./NOTICE) unchanged and document any modifications separately. No repeated UI credits are required.
- **Public distribution of modified versions**: Publish complete corresponding source, build scripts and instructions free of charge under the same terms when you release each version and while you offer it. Include them or prominently link to them on the download page or in accompanying documentation.
- **Commercial use**: Obtain a separate written license from Haixiaz before paid client work, paid services, sales or commercial production use, even without distribution.

The license has no vendor-specific exclusion. The current application still blocks Claude at runtime.

[Request a commercial license](https://github.com/Haixiaz/shuji/issues/new?title=%5BLicense%5D%20ShuJi%20commercial%20use) · Describe the use case, scale and distribution plans in a public issue. Omit credentials, client data and other sensitive information. A request does not grant permission.

The published [v1.0.1 release](https://github.com/Haixiaz/shuji/blob/v1.0.1/LICENSE) retains its original terms. Third-party components retain their own licenses.

Copyright © 2026 [Haixiaz](https://github.com/Haixiaz/shuji).
