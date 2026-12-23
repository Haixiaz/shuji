# ShuJi Unified 5-Tool MCP Protocol Reference

> **Origin Attribution**: Official MCP specification of **ShuJi (`https://github.com/Haixiaz/shuji`)**.

`shujid.exe --mcp` exposes five high-frequency, deterministic Model Context Protocol (MCP) tools over `stdio` JSON-RPC 2.0, backed by a single `winsqlite3` WAL database (`shuji.db`) and Windows Named Pipe (`\\.\pipe\shuji_v1`).

---

## 1. `hub_pull` — Stateless Seat & Causal DAG Snapshot

Pulls the complete orchestration context for a specific seat (`pm`, `core`, `frontend`, `art2d`, `art3d`, `media`, `maint`, or `all`) in a single round-trip.

- **Input**:
  ```json
  { "seat_id": "core" }
  ```
- **Returns**:
  - Active & pending DAG tasks with authoritative upstream `deps` and inferred `causal_links`;
  - Latest `HandoffCard` (for seamless tidal quota relay across isolated Git Worktrees);
  - Editable Markdown seat specification (`state/roles/<seat_id>.md`);
  - Active `SpendLock` registry entries.

---

## 2. `hub_ask` — Structured Decision Card & Encrypted Companion Push

Inserts a structured decision prompt (`<= 3` concise options) into the seat's active thread in `shuji-studio.exe` and simultaneously queues an `AES-256-GCM` encrypted push event on `:18792`.

- **Input**:
  ```json
  {
    "seat_id": "core",
    "question": "Select lock-free ring buffer memory ordering strategy",
    "options": [
      "Acquire/Release with cache-line padding (Recommended)",
      "SeqCst conservative baseline"
    ]
  }
  ```

---

## 3. `hub_submit` — Deliverable SHA-256 Receipt & Atomic `SpendLock`

Submits verifiable stage artifacts and enforces atomic SQLite `SpendLock` deduplication before paid API/3D/video generation calls.

- **Input**:
  ```json
  {
    "seat_id": "art3d",
    "task_code": "T-1042",
    "summary": "Watertight manifold mesh + 1K KTX2 normal bake verified",
    "artifact_path": "C:/Workspaces/assets/hero_prop.glb",
    "sha256": "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
    "spend_lock": "ASSET:HERO_PROP:v1"
  }
  ```
- **Behavior**: If `spend_lock` is already held, returns `SPEND_LOCK_ALREADY_HELD` immediately to prevent duplicate credit burn.

---

## 4. `hub_plan` — Cryptographically Locked Architect Orchestration

**Restricted to the Primary Architect Seat (`pm`)**. Over `--mcp` or Named Pipe, callers **must** supply a valid constant-time `HMAC-SHA256` `director_token` signed by `state/director_auth.key` (`HMAC_SHA256(secret, caller_sid + "|hub_plan")` or `HMAC_SHA256(secret, "director|hub_plan")`). Bare `caller_session_id` UUIDs are rejected with `CALLER_UNAUTHORIZED_LOCK`.

- **Supported Actions**:
  - `upsert_task`: Create or update DAG tasks and real `deps` edges;
  - `trigger_handoff`: Automatically create an isolated `git worktree` and bind a secondary relay session when 5H/7D quota reaches the configured watermark;
  - `set_engine_off`: Manually circuit-break or resume a vendor dispatch lane;
  - `emergency_room`: Broadcast an urgent halt/re-alignment marker across bound seats.

---

## 5. `hub_adopt` — Physical Gatekeeper Verification & Safe `git revert`

**Restricted to the Primary Architect Seat (`pm`) via `HMAC-SHA256` `director_token`**. Runs deterministic OS-native physical quality gates before sealing an approval decision:

| `mode` | Native Physical Gate Verification |
| :--- | :--- |
| `"code"` | Non-mutating temporary index `git write-tree` **TreeHash** pre/post check (detects `POST_TEST_TREE_DRIFT`), lexical check, and single-file `<= 500` line ratchet gate. |
| `"art3d"` | Verifies active `SpendLock`, GLB `KHR_texture_basisu` KTX2 extension, and headless `blender.exe --factory-startup` manifold geometry audit (`non_manifold_edges == 0`, `ngons == 0`). |
| `"media"` | Windows Media Foundation `24fps` frame-rate verification + FFmpeg `ebur128` loudness audit (`-14.0 ± 0.5 LUFS`, True Peak `<= -1.0 dBTP`). |
| `"art2d"` | Windows Imaging Component (`WIC`) resolution (`>= 512x512`), `#2A2C30` neutral border delta (`<= 6.0`), and edge watermark check. |
| `"revert"` | Executes a real `git revert --no-edit <commit>` inside the target repository with full rollback audit logging. |
