# Changelog

All notable changes to **ShuJi (枢机 · 星弧海澜)** are documented in this file.

## [1.4.1] - 2026-12-27

### 4th Main View Celestial Codex (星典), Translucent Markdown Monograph Scroll & De-Plasticized Observatory
- **Full-Canvas Celestial Codex (`ui_modes_codex.cpp`, `ui_modes_codex_reader.cpp`, `kb_title_clean.hpp`)**: Added `kViewCodex = 3` to the top crown (`Sea | Stage | Orbit | Codex`) with GPU HDR stars, quadratic Bezier relation arcs, 84-pass collision-free short titles (0 machine prefixes, 0 overlaps), translucent gold-hairline rich Markdown reader, lossless Raw Core appendix, and on-demand `ⓘ Source` provenance.
- **Observatory 6-Tab Restoration & Frameless Review Whisper Guide (`ui_lens_kb_library.cpp`, `ui_right_lens.cpp`)**: Removed cramped 7th Observatory tab and replaced boxed review cheat sheets with a frameless `0.5px` antique-gold hairline whisper guide + `Open Codex ↗` action (0 empty boxes for pure-text canons).

## [1.4.0] - 2026-12-27

### Dual-Layer Knowledge Graph Network, 10-Second Review Cheat Sheets, Flashcards & Tier-S Conflict Hard Fuse
- **Pure C++20 Knowledge Graph Microkernel (`kb_graph_bridge.hpp/.cpp`, `kb_graph_govern.cpp`, `kb_graph_rpc.cpp`)**: Added zero-Node SQLite knowledge graph querying (`kb_graph_locate`, 100% lossless `kb_expand_node`, `kb_get_envelope` with byte-identical `canonical_body_sha256` & mid-turn 0-byte prefix-cache safety, `kb_fenjue_preflight`, `kb_match_error`, `kb_review_cheatsheet`, `get_kb_flashcards`, `kb_quick_drop`, `kb_write_node` with `TIER_S_CONFLICT_FUSED` hard fuse, and `kb_resolve_conflict`).
- **Direct2D Observatory Library & Review Cheat Sheet Strip (`ui_kb_types.hpp`, `ui_lens_kb_library.cpp`, `ui_lens_orbit_review.cpp`)**: Added 7th Observatory tab featuring interactive Knowledge Star-Graph with superseded dashed-edge toggle, 3-card flashcard carousel with WIC comparison thumbnails, Quick Drop input bar, pending Tier-S conflict binary decision cards, and inline 10-second review cheat sheet strips on expanded review tasks.

## [1.3.1] - 2026-12-26

### Silent Blocker Toast Self-Test, Collab/Pulse Boundary Hardening, Behavior-Equivalent Dedup & First-Party `src/` Isolation
- **Silent Self-Test & Per-Target PE Metadata (`studio_win_notify.cpp`, `studio_main.cpp`, `res/shuji.rc`)**: Added `--selftest-blocker-toast` (keeping `--test-blocker-toast` alias) to validate `NOTIFYICONDATAW` and `NIN_BALLOONUSERCLICK` room-jump routing in-process without triggering real OS desktop notifications (`os_desktop_notified: false`); updated PE `FileDescription` / `ProductName` resources with explicit UTF-16 per-target labels to eliminate Windows 11 notification header truncation.
- **Collab Room, Pulse Cold-Start & Anti-Reinvention Gatekeeper Hardening (`collab_room_router.cpp`, `ui_collab_room_view.cpp`, `db_pulse_contracts.cpp`, `pulse_sync.cpp`, `gatekeeper_antireinvent.cpp`)**: `open_room` now accepts both `participants` and `members`; Consensus Plan Cards wrap multi-line summaries and divisions dynamically via DirectWrite Markdown layout; newly attached Pulse sessions anchor to `latest_seq` and filter closed/superseded/>24h history to `<= 3` unresolved events + `shared_contracts` (0-byte second pull); `Gatekeeper` runs a two-pass scan prioritizing `util/common/shared/helper` before base files while skipping `tests`/`test`/`third_party` and generic entrypoints.
- **Behavior-Equivalent Deduplication & Physical Third-Party Isolation (`win_str_fs.hpp`, `lb_internal.hpp`, `gpu_internal.hpp`, `third_party/`)**: Converged `file_mtime_ns`/`file_size_bytes`, `extract_task_codes`, `winhttp_read_response_body`, and D3D11 constant-buffer/RT definitions; physically moved BSD Zstd (`zstd.h`, `zstddeclib.c`, noted in unchanged `LICENSE` Section 5) from `src/third_party/` to root `third_party/` so `src/` is 100% first-party original code; purified process-tracking comments.

## [1.3.0] - 2026-12-26

### Multi-Agent Collab Rooms, Best-of-3 Composer Engine, Built-In Pulse Sync & Anti-Reinvention Gatekeeper
- **Dual-Section Isolation & `hub_collab` Collab Rooms (`db_collab_pulse.cpp`, `collab_room_router.cpp`, `ui_left_collab_rooms.cpp`, `ui_collab_room_view.cpp`, `studio_win_notify.cpp`)**: Physically separated Solo Chats from Multi-Agent Collab Rooms (`task_long` / `temp_discuss` / `ARCHIVED`), added 4-turn hard circuit breaker (`COLLAB_AUTO_TURN_LIMIT`) with Windows native `Shell_NotifyIconW` (`NIF_INFO`) bottom-right toast and click-to-jump (`NIN_BALLOONUSERCLICK`), zero-wait Consensus Plan Cards, and lossless Archive.
- **Best-of-3 Native Composer Engine (`ui_composer_editor.cpp`, `ui_v14_actions.cpp`, `shujid_v14_rpc.cpp`)**: Added auto-growing 1–7 line DirectWrite input, WIC `Ctrl+V` clipboard PNG save, Explorer `WM_DROPFILES`, removable `@[Quote]` & attachment chips, `[Queue]`/`[Steer]` mode toggle, unified `@` (Seats + Workspace Files + Tasks) & `/` command palette, per-target draft persistence, and single-message Save to Vault.
- **Built-In Pulse Sync & Anti-Reinvention Gatekeeper (`db_pulse_contracts.cpp`, `pulse_sync.cpp`, `gatekeeper_antireinvent.cpp`, `ui_lens_pulse.cpp`)**: Added `shujid.exe --hook-sync` per-session incremental sync with 0-byte idle hot path, Observatory Tab 6 (`Pulse`), `shared_contracts` auto-extraction, and static checks for `DUPLICATE_UTIL_SYMBOL`, `WHOLESALE_REWRITE_SUSPECTED`, and `SILENT_FALLBACK_MASKING`.

## [1.2.0] - 2026-12-26

### Real Multi-Agent Collaboration Loop: Single-Workspace Pure Isolation, `hub_plan` Auto-Fanout & Interactive ConPTY
- **Single-Workspace Pure Isolation & Privacy Mask (`workspace_filter.hpp`, `win_str_fs.hpp`, `ipc_pipe.hpp`, `shujid_main.cpp`, `studio_main.cpp`)**: Added `--workspace-only <dir>` / `SHUJI_WORKSPACE_ONLY` and `--privacy-mask` / `SHUJI_PRIVACY_MASK` modes with automatically derived isolated Named Pipe (`\\.\pipe\shuji_ws_<hash10>`), isolated state storage, zero exposure of unrelated host conversations/tasks/media, and dynamic OS username/email/path masking.
- **`hub_plan` Concurrent Auto-Dispatch Fan-Out & Lightweight Role Seat Creation (`plan_autofanout.cpp`, `seat_conpty_rpc.cpp`, `lb_dispatch.cpp`, `ui_new_seat_modal.cpp`)**: Extended `hub_plan(action="upsert_task")` with `auto_dispatch: true` and batch `tasks[]` parallel fan-out via `LiveBridge` (with upstream `deps` gating, firewall checks, `(task_id + rev)` idempotency locks, and live Star Orbit `running` pulses), plus `create_role_seat` RPC and native bilingual **New Role Seat** UI.
- **Interactive ConPTY Terminal Command Bar (`ui_conpty_bar.cpp`, `seat_conpty_rpc.cpp`, `ui_right_lens.cpp`)**: Added a native Direct2D/DirectWrite + IME command bar to Right Observatory Tab 4 (`Terminal`) backed by `conpty_exec` / `conpty_kill` RPCs with live output streaming, command history, and full `GuardHook` redline + inline high-risk confirmation card routing.

## [1.1.0] - 2026-12-26

### License v1.1 & Repository Positioning Update
- **Adopted ShuJi Non-Commercial Share-Alike License v1.1 (`LICENSE`, `NOTICE`, `README.md`, `README.zh-CN.md`, `CONTRIBUTING.md`, `.github/PULL_REQUEST_TEMPLATE.md`, `installer/setup_main.cpp`, `res/shuji.rc`)**:
  - Unified positioning: *Source Available · Free for Non-Commercial Use · Commercial Licensing Available* (`源码公开 · 非商业使用免费 · 商业授权可申请`).
  - Clarified that private non-commercial modifications and private collaboration do not trigger source-publication obligations (source publication applies only to publicly distributed modified versions).
  - Removed repeated UI/installer credit requirements (standard unchanged `LICENSE` + `NOTICE` retention only).
  - Removed the vendor-specific exclusion clause from the license while keeping existing runtime isolation intact.
  - Moved the full license terms summary to the bottom of both READMEs and added a pre-filled GitHub Issues entry point for commercial licensing inquiries.

### Microkernel Performance, Slim Snapshot & Idle CPU Reduction
- **Incremental Transcript Watermarks (`lb_session_agy_codex.cpp`, `lb_session_dsh.cpp`)**: Tracks `(mtime_ns, file_size, parsed_offset)` per session so unchanged transcripts read 0 bytes and perform 0 JSON parses on fast-loop ticks.
- **Git Metadata Stamp Cache (`lb_git_diff.cpp`)**: Stamps `.git/index`, `HEAD`, `packed-refs`, and `refs/heads` with a 60-second TTL cache, eliminating background `git.exe` storms during idle monitoring.
- **Slim Default Snapshot (`<= 120 KB`) & `since_revision` Short-Circuit (`shujid_mobile_media.cpp`, `shujid_sync.cpp`)**: Keeps default `get_snapshot` payloads strictly under `120 KB` with on-demand `get_seat_diff`, `list_visual_deliverables`, and `get_thread_history` RPCs, plus `< 512 B` `{ unchanged: true }` delta responses when `since_revision` matches.
- **True Elapsed-Window Burn-Rate & Automatic Quota Cycle Recovery (`lb_telemetry.cpp`, `shujid_sync.cpp`)**: Computes real elapsed-time burn rates from reset timestamps and cleanly separates manual `set_engine_off` locks from automatic quota-exhaustion circuit breakers so engines automatically re-enable once a new quota cycle restores remaining capacity.

### Honest Tiered Local Account Switching
- **Atomic Credential Swapping for Codex & DeepSeek (`local_accounts.cpp`, `local_accounts_switch.cpp`)**: Preserves immutable `codex_builtin_live_auth.json` and `dsh_builtin_live_credentials.yaml` baselines for true bidirectional atomic swapping (with post-write SHA-256 verification and live DeepSeek `/user/balance` refresh).
- **Honest Host-Managed Read-Only Mode for Antigravity**: Removes synthetic override flags and clearly labels Antigravity slots as `Host Login (Read-Only)` with a one-click **Focus Antigravity Host** action.

### Desktop Workstation, DirectWrite Editing, Queueing & Unified `:18792` Gateway
- **Idle GPU Downclocking & Zero-GPU Tray Hibernation (`studio_main.cpp`)**: Drops visible idle rendering after `2.5 s` without input to `~13.5 FPS`, releases `timeBeginPeriod(1)` immediately when idle or minimized, and reduces tray background polling to a `15 s` lightweight `since_revision` heartbeat.
- **Clean `shuji-tide.exe` Lifecycle Reclamation**: Disabling `tide_companion_enabled` now stops any running `shuji-tide.exe` instance cleanly and prevents cold-start race launches before the first kernel snapshot arrives.
- **Full DirectWrite Text Editing (`ui_text_edit.hpp`)**: Adds full caret navigation, `Shift` selection, `Ctrl+A/C/X/V` clipboard operations, and `Shift+Enter` multiline composition across composer and settings inputs.
- **SQLite Busy-Seat Queueing & Interactive ConPTY Control (`db_messages.cpp`, `conpty_runner.hpp`, `ui_right_lens.cpp`)**: Persists follow-up prompts to `queued_messages` when `queue_mode=queue` and auto-dispatches once the target seat finishes; assigns unique `stream_id` handles with `■ Stop` (`kill_conpty_session`) controls in the ConPTY panel.
- **Unified `:18792` Encrypted LAN RPCs (`shujid_mobile_rpc.cpp`, `shujid_mobile_media.cpp`, `board_lock.hpp`)**: Adds WIC JPEG thumbnail & chunked HD media streaming, cross-process `board.json.lock` mutex protection on visual reviews and board mutations, and 4-room group chat (`director_room` / `maint_room` / `art_2d` / `model_3d`) with base64 image attachment persistence.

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
