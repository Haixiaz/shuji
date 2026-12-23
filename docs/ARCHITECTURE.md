# ShuJi System Architecture (枢机纯原生微内核架构深度解析)

> **Origin Attribution**: Official upstream architecture documentation of **ShuJi (`https://github.com/Haixiaz/shuji`)**.

## 1. Zero-Web Native Design Philosophy

Traditional AI orchestration dashboards rely on Electron, Tauri/WebView2, or local Node.js web servers, consuming `600 MB – 1.5 GB` of RAM, introducing multi-second cold-start latency, and fighting the developer's primary browser for focus and GPU memory.

**ShuJi (枢机 · 星弧海澜)** eliminates the entire web stack:
- **0 WebView2 / 0 Chromium / 0 Electron / 0 HTML / 0 CSS / 0 JavaScript Runtime**
- **100% Compiled Modern C++20** with static MSVC runtime (`/MT`) linking directly against Windows 10/11 OS kernel and DirectX system DLLs (`d3d11.dll`, `dxgi.dll`, `d2d1.dll`, `dwrite.dll`, `dcomp.dll`, `winsqlite3.dll`, `bcrypt.dll`, `winhttp.dll`, `ws2_32.dll`, `windowscodecs.dll`, `mfplat.dll`).

## 2. Three-Process Microkernel Topology

```mermaid
flowchart TB
    subgraph Clients["AI Coding Hosts & Companion Clients"]
        AGY["Antigravity IDE / CLI<br/>(5H + 7D Dual Quota Pool)"]
        CDX["Codex Desktop / CLI<br/>(Pro 7D-Only / Plus Dual Pool)"]
        DSH["DeepSeek Client / API<br/>(Real-Time CNY Balance)"]
        LAN["Encrypted Companion (:18792)<br/>AES-256-GCM + 256-Window Anti-Replay"]
    end

    subgraph Kernel["shujid.exe — Headless Native Microkernel"]
        MCP["Stdio MCP Server (--mcp)<br/>5 Unified High-Frequency Tools"]
        GUARD["PreToolUse GuardHook (--guard-check)<br/>HMAC-SHA256 + Firewall + Ask Queue"]
        PIPE["Named Pipe RPC Server<br/>\\\\.\\pipe\\shuji_v1 (< 2ms 4B+JSON)"]
        DB[("winsqlite3 WAL Store<br/>shuji.db + SpendLock + Triage")]
        GATE["Physical Gatekeeper Engine<br/>TreeHash / MF 24fps / EBU R128 / WIC / Blender"]
        PTY["ConPTY Pseudo-Console Hub<br/>Live Terminal Stream Slices"]
    end

    subgraph Surfaces["Zero-Web DirectX Native Surfaces"]
        STUDIO["shuji-studio.exe<br/>D3D11 HLSL SM5.0 + Direct2D 1.3 + DComp<br/>Stage / Sea / Orbit + Settings Observatory"]
        TIDE["shuji-tide.exe<br/>4px Bottom-Edge Click-Through Star-Arc<br/>~3 FPS Idle / 180ms Zero-Focus Wake"]
    end

    AGY <-->|"MCP & PreToolUse Hook"| MCP
    AGY <-->|"HandleCascadeUserInteraction"| GUARD
    CDX <-->|"Session Rollout & SQLite Probe"| Kernel
    DSH <-->|"Balance & Stream Probe"| Kernel
    LAN <-->|"CNG AES-256-GCM"| Kernel

    MCP --- DB
    GUARD --- DB
    PIPE --- DB
    PIPE --- GATE
    PIPE --- PTY

    STUDIO <-->|"4B+JSON Named Pipe"| PIPE
    TIDE <-->|"Telemetry & Wake Signal"| PIPE
    TIDE -.->|"WM_SHUJI_WAKE"| STUDIO
```

## 3. Rendering Pipeline (`shuji-studio.exe`)

1. **DirectComposition Transparent SwapChain (`WS_EX_NOREDIRECTIONBITMAP`)**:
   - Pre-loads `studio_prefs.json` before Frame 0 so cold startup has **zero white flash**.
2. **Direct3D 11 HLSL Shader Model 5.0 Pass**:
   - `ps_xinghu_hailan.hlsl`: Procedural deep-ocean caustics (`oceanCaustics` driven strictly by monotonic time `t`), atmospheric horizon rim scattering, and dynamic multi-seat starfield energy response.
   - `ps_bloom_extract.hlsl` + `ps_kawase_blur.hlsl`: Dual-filter Kawase bloom for cobalt (`海澜青`) and star-arc gold (`星弧金`) highlights.
   - `ps_agx_dither.hlsl`: Filmic AgX tonemapping with sub-bit blue-noise dithering to eliminate dark-gradient banding on 8-bit/10-bit displays.
3. **Direct2D 1.3 + DirectWrite 3 Optical Vector Overlay**:
   - Smoked-crystal ledger slabs with `0% -> 100% -> 0%` zero-end feathered hairlines (`0.68px – 1.0px`).
   - Inline custom `DirectWrite` + Win32 `IMM32` IME composition engine supporting smooth CJK input inside chat composers, review critique boxes, and profile cards.
   - Zero-power tray hibernation: halts the 60 FPS GPU timer and blocks on `GetMessageW` (`0.0%` CPU/GPU) whenever minimized to the system tray.

## 4. Zero-C-Drive Default & Portable Data Resolution

- **Non-C-Drive Priority Installation (`D:\ShuJi`)**:
  - `ShuJi-Setup-v1.0.0-win64.exe` automatically probes fixed local drives via `GetDriveTypeW`: whenever `D:\` exists (or another non-C fixed drive `E:\..Z:\`), it defaults directly to **`D:\ShuJi`**, storing binaries in `D:\ShuJi\bin\`, SQLite WAL state (`shuji.db`) in `D:\ShuJi\state\`, and temporary caches in `D:\ShuJi\.cache\` (**zero C-drive footprint**).
  - Only on single-drive machines that possess solely a `C:\` drive does the installer fall back to `%LOCALAPPDATA%\Programs\ShuJi` (and `%LOCALAPPDATA%\ShuJi\state\`).
- **Portable Mode (`portable.flag`)**:
  - When `portable.flag` is present in the application root (or `--portable` is selected in `ShuJi-Setup-v1.0.0-win64.exe`), `shujid.exe` and `shuji-studio.exe` lock 100% of `state/` and `.cache/` inside that directory with zero writes to `%LOCALAPPDATA%`.
