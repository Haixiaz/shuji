#pragma once
// Binary-Locked Skill Definition for ShuJi Kernel v1.2.0 (`shujid.exe --skill-doc`)
#include <string>

namespace shuji {

inline constexpr const char* kShujiVersion = "1.2.0";

inline std::string build_embedded_skill_doc() {
    return std::string(R"MD(---
name: shuji
description: Use the ShuJi Kernel v1.2.0 pure compiled Windows C++20 multi-agent orchestration microkernel (shujid.exe) with single-workspace pure isolation (--workspace-only + --privacy-mask), hub_plan concurrent auto-dispatch fan-out, interactive ConPTY execution with GuardHook confirmation cards, 5 unified MCP tools (hub_pull / hub_ask / hub_submit / hub_plan / hub_adopt), and the Star-Arc Hailan bilingual native workstation (shuji-studio.exe / shuji-tide.exe).
---

# ShuJi Kernel v1.2.0 · Pure Windows Native Multi-Agent Microkernel Guide

- **Kernel Version**: `1.2.0` (exported directly by `shujid.exe --skill-doc`, byte-locked to binary)

## 1. Five Unified MCP Orchestration Tools (`shujid.exe --mcp`)

1. `hub_pull`: Statelessly pull the seat task DAG (`shuji.db` WAL bidirectional sync preserving real `deps`), latest `HandoffCard`, role Markdown, and `SpendLock` entries.
2. `hub_ask`: Insert structured approval cards (`<= 3` choices) into the dialogue stream and push them over the `:18792` AES-256-GCM LAN gateway to paired companion clients.
3. `hub_submit`: Submit stage artifact SHA-256 checksums and handoff summaries; pass `spend_lock` to enforce SQLite atomic deduplication (`SPEND_LOCK_ALREADY_HELD` on re-entry).
4. `hub_plan`: **Lead Architect only (host identity + HMAC-SHA256 token lock `CALLER_UNAUTHORIZED_LOCK`)**. Supports `upsert_task` (with **`auto_dispatch: true` concurrent parallel fan-out** across real Antigravity/Codex/DeepSeek seats, batch `tasks[]`, upstream `deps` gating, and `(task_id + rev)` idempotency locks), `trigger_handoff`, `set_engine_off`, and `emergency_room`.
5. `hub_adopt`: **Lead Architect only (HMAC lock + pre/post `TreeHash` verification)**. Built-in Code Gate (`<= 500`-line ratchet + `git write-tree`), 3D Gate (headless Blender manifold + KTX2), Media Gate (Media Foundation 24fps + FFmpeg `-14 LUFS / <= -1.0 dBTP`), 2D Gate (Windows WIC resolution & clean border scan), and safe `git revert`.

## 2. Single-Workspace Pure Isolation & Interactive ConPTY (`v1.2.0`)

- **Single-Workspace Pure Isolation (`--workspace-only <dir> --privacy-mask`)**: Keeps 100% live Antigravity / Codex / DeepSeek execution while isolating Star Sea, Left Star Vein, Star Orbit DAG, Observatory, and Settings strictly to `<dir>` on an isolated derived pipe (`\\.\pipe\shuji_ws_<hash10>`) and state directory — 0 exposure of unrelated host sessions and dynamic OS username/path privacy masking.
- **Lightweight New Role Seat (`create_role_seat`)**: Create and bind a live Antigravity, Codex, or DeepSeek role seat directly from Left Star Vein or the Conversation Picker modal.
- **Interactive ConPTY Terminal (`conpty_exec` / `conpty_kill`)**: Execute real build and verification commands directly from the Observatory Terminal input bar with live ANSI-stripped streaming, `EXIT 0` status, and full `GuardHook` redline + inline confirmation card protection.
)MD");
}

} // namespace shuji
