#pragma once
// Binary-Locked Skill Definition for ShuJi Kernel v1.1.0 (`shujid.exe --skill-doc`)
#include <string>

namespace shuji {

inline constexpr const char* kShujiVersion = "1.1.0";

inline std::string build_embedded_skill_doc() {
    return std::string(R"MD(---
name: shuji
description: Use the ShuJi Kernel v1.1.0 pure compiled Windows C++20 multi-agent orchestration microkernel (shujid.exe) with 5 unified MCP tools (hub_pull / hub_ask / hub_submit / hub_plan / hub_adopt) and the Star-Arc Hailan native bilingual workstation (shuji-studio.exe / shuji-tide.exe) for Antigravity, Codex, and DeepSeek quota tracking, causal DAG triage, honest tiered local account switching, and OS-native physical quality gates.
---

# ShuJi Kernel v1.1.0 · Pure Windows Native Multi-Agent Microkernel Guide

- **Kernel Version**: `1.1.0` (exported directly by `shujid.exe --skill-doc`, byte-locked to binary)

## 1. Five Unified MCP Orchestration Tools (`shujid.exe --mcp`)

1. `hub_pull`: Statelessly pull the seat task DAG (`shuji.db` WAL bidirectional sync preserving real `deps`), latest `HandoffCard`, role Markdown, and `SpendLock` entries.
2. `hub_ask`: Insert structured approval cards (`<= 3` choices) into the dialogue stream and push them over the `:18792` AES-256-GCM LAN gateway to paired companion clients.
3. `hub_submit`: Submit stage artifact SHA-256 checksums and handoff summaries; pass `spend_lock` to enforce SQLite atomic deduplication (`SPEND_LOCK_ALREADY_HELD` on re-entry).
4. `hub_plan`: **Lead Architect only (host identity + HMAC-SHA256 token lock `CALLER_UNAUTHORIZED_LOCK`)**. Supports `upsert_task`, `trigger_handoff` (dynamic seat + real `git worktree` isolation), `set_engine_off` (separates manual lock vs automatic quota exhaustion recovery), and `emergency_room`.
5. `hub_adopt`: **Lead Architect only (HMAC lock + pre/post `TreeHash` verification)**. Built-in Code Gate (`<= 500`-line ratchet + `git write-tree`), 3D Gate (headless Blender manifold + KTX2), Media Gate (Media Foundation 24fps + FFmpeg `-14 LUFS / <= -1.0 dBTP`), 2D Gate (Windows WIC resolution & clean border scan), and safe `git revert`.

## 2. Native Binary Suite & v1.1.0 Engineering Capabilities

- **Headless Microkernel (`shujid.exe`)**: Incremental transcript watermarks, Git metadata stamp caching (zero idle `git.exe` storm), slim `<= 120 KB` default snapshot with `since_revision` `< 512 B` short-circuit, honest tiered account switching (Codex `auth.json` & DeepSeek `credentials.yaml` atomic swap; Antigravity read-only host follow), and unified `:18792` E2EE RPCs (media thumbnails/HD chunks, visual review lock, 4 group rooms + image upload persistence, board tasks).
- **Star-Arc Hailan Workstation (`shuji-studio.exe`)**: 100% pure C++20 + D3D11/HLSL SM5.0 + Direct2D 1.3 + DirectWrite 3 + DirectComposition (0 WebView2 / 0 Electron / 0 JS), instant English / Simplified Chinese switching (`--lang en|zh`), zero-GPU tray hibernation + 2.5s idle downclocking, full DirectWrite cursor/selection/clipboard editing, SQLite busy-seat queueing, and interactive ConPTY kill controls.
- **4px Bottom-Edge Star-Arc Companion (`shuji-tide.exe`)**: `~3 FPS` idle click-through filament; 180ms bottom-edge dwell raises workstation without stealing focus; cleanly reclaimed when `tide_companion_enabled` is disabled.
- **IDE `PreToolUse` GuardHook (`shujid.exe --guard-check`)**: Credential vault & custom `guard_policy.json` path locks, focus-safe external browser block (`EXT_BROWSER_LOCK`), three-vendor firewall (Antigravity / Codex / DeepSeek only), and inline high-risk confirmation cards.
)MD");
}

} // namespace shuji
