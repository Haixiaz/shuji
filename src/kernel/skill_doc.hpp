#pragma once
// Binary-Locked Skill Definition for ShuJi Kernel v1.3.1 (`shujid.exe --skill-doc`)
#include <string>

namespace shuji {

inline constexpr const char* kShujiVersion = "1.3.1";

inline std::string build_embedded_skill_doc() {
    return std::string(R"MD(---
name: shuji
description: Use the ShuJi Kernel v1.3.1 pure compiled Windows C++20 multi-agent orchestration microkernel (shujid.exe) with 6 unified MCP tools (hub_pull / hub_ask / hub_submit / hub_plan / hub_adopt / hub_collab), dual-section Solo vs Collab Room physical isolation, 4-turn hard circuit breaker + silent-selftest native Windows blocker toast, cold-start anchored Pulse Sync (--hook-sync), two-pass Shared Contracts & Anti-Reinvention Gatekeeper, single-workspace pure isolation, and the Star-Arc Hailan bilingual workstation.
---

# ShuJi Kernel v1.3.1 · Pure Windows Native Multi-Agent Microkernel Guide

- **Kernel Version**: `1.3.1` (exported directly by `shujid.exe --skill-doc`, byte-locked to binary)

## 1. Six Unified MCP Orchestration Tools (`shujid.exe --mcp`)

1. `hub_pull`: Statelessly pull the seat task DAG (`shuji.db` WAL bidirectional sync preserving real `deps`), latest `HandoffCard`, role Markdown, and `SpendLock` entries.
2. `hub_ask`: Insert structured approval cards (`<= 3` choices) into the dialogue stream and push them over the `:18792` AES-256-GCM LAN gateway to paired companion clients.
3. `hub_submit`: Submit stage artifact SHA-256 checksums and handoff summaries; pass `spend_lock` to enforce SQLite atomic deduplication.
4. `hub_plan`: **Lead Architect only (HMAC-SHA256 token lock)**. Supports `upsert_task` (with `auto_dispatch: true` concurrent parallel fan-out across Antigravity/Codex/DeepSeek), `trigger_handoff`, `set_engine_off`, and `emergency_room`.
5. `hub_adopt`: **Lead Architect only (HMAC lock + pre/post `TreeHash` verification)**. Enforces Code Gate (including two-pass `util/`-prioritized **Anti-Reinvention & Shared Contracts Gatekeeper** blocking `DUPLICATE_UTIL_SYMBOL`, `WHOLESALE_REWRITE_SUSPECTED`, and `SILENT_FALLBACK_MASKING`), 3D Gate, Media Gate, 2D Gate, and safe `git revert`.
6. `hub_collab`: **Available to all seats**. Multi-Agent Internal Collab Rooms (`open_room` accepting both `participants` and `members` / `post_turn` / `conclude_plan` / `report_blocker`):
   - Physically isolated from Solo Chats (`task_long` / `temp_discuss` / `ARCHIVED`).
   - Hard 4-turn AI-to-AI circuit breaker (`COLLAB_AUTO_TURN_LIMIT`): pauses room into `BLOCKED_ALERT`, triggers a native Windows bottom-right toast + in-app red banner + `:18792` push; a Lead ruling resets `auto_turn_count = 0`.
   - Zero-wait `conclude_plan`: renders a dynamically wrapped multi-line Consensus Plan Card and executes immediately without blocking, marking `CONCLUDED_UNREAD` until the Lead clicks Archive (100% lossless history retained).

## 2. Cold-Start Anchored Zero-Friction Pulse Sync (`shujid.exe --hook-sync`)

- Built-in `team_events`, `session_sync_cursors`, and `shared_contracts` tables anchor newly attached sessions to the latest cursor (filtering stale/closed/superseded >24h history to `<= 3` active unresolved events + `shared_contracts`) and deliver strict 0-byte hot-path responses when idle.
)MD");
}

} // namespace shuji
