#include "db_internal.hpp"
#include "guard_hook.hpp"
#include "workspace_filter.hpp"
#include "../common/win_util.hpp"

namespace shuji {

using db_detail::Stmt;
using db_detail::col_text;

bool ShujiDb::exec_sql(const char* sql, std::string* err) {
    char* errmsg = nullptr;
    int rc = sqlite3_exec(db_, sql, nullptr, nullptr, &errmsg);
    if (rc != SQLITE_OK) {
        if (err && errmsg) *err = errmsg;
        if (errmsg) sqlite3_free(errmsg);
        return false;
    }
    return true;
}

bool ShujiDb::open(const std::filesystem::path& db_path, std::string* err) {
    std::lock_guard<std::mutex> lk(mu_);
    state_dir_ = db_path.parent_path();
    std::error_code ec;
    std::filesystem::create_directories(state_dir_, ec);

    std::string u8 = wide_to_utf8(db_path.wstring());
    if (sqlite3_open_v2(u8.c_str(), &db_, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK) {
        if (err) *err = db_ ? sqlite3_errmsg(db_) : "sqlite3_open_v2 failed";
        return false;
    }

    const char* pragmas =
        "PRAGMA journal_mode=WAL;"
        "PRAGMA synchronous=NORMAL;"
        "PRAGMA busy_timeout=5000;"
        "PRAGMA foreign_keys=ON;";
    if (!exec_sql(pragmas, err)) return false;

    const char* schema = R"SQL(
CREATE TABLE IF NOT EXISTS workspaces (
    id TEXT PRIMARY KEY,
    name TEXT NOT NULL,
    tag TEXT NOT NULL,
    sort_order INTEGER NOT NULL DEFAULT 0,
    updated_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS seats (
    id TEXT PRIMARY KEY,
    ws_id TEXT NOT NULL,
    name TEXT NOT NULL,
    role_spec TEXT NOT NULL,
    engine TEXT NOT NULL,
    short_eng TEXT NOT NULL,
    quota_pct INTEGER NOT NULL DEFAULT 0,
    warn INTEGER NOT NULL DEFAULT 0,
    dot TEXT NOT NULL DEFAULT 'live',
    session_id TEXT NOT NULL DEFAULT '',
    primary_session_id TEXT NOT NULL DEFAULT '',
    active_worker_session_id TEXT NOT NULL DEFAULT '',
    capabilities_json TEXT NOT NULL DEFAULT '[]',
    failover_json TEXT NOT NULL DEFAULT '[]',
    engine_off INTEGER NOT NULL DEFAULT 0,
    manual_engine_off INTEGER NOT NULL DEFAULT 0,
    auto_engine_off INTEGER NOT NULL DEFAULT 0,
    pinned INTEGER NOT NULL DEFAULT 0,
    heartbeat_ms INTEGER NOT NULL DEFAULT 0,
    platform TEXT NOT NULL DEFAULT 'AGY',
    repo_path TEXT NOT NULL DEFAULT '',
    kv_hit_pct REAL NOT NULL DEFAULT 0.0,
    quota_7d_pct INTEGER NOT NULL DEFAULT 0,
    online INTEGER NOT NULL DEFAULT 1
);

CREATE TABLE IF NOT EXISTS threads (
    id TEXT PRIMARY KEY,
    ws_id TEXT NOT NULL,
    seat_id TEXT NOT NULL,
    title TEXT NOT NULL,
    vault_ref TEXT NOT NULL DEFAULT '',
    preview TEXT NOT NULL DEFAULT '',
    selected_cut TEXT NOT NULL DEFAULT '',
    updated_ms INTEGER NOT NULL,
    sort_order INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS messages (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    thread_id TEXT NOT NULL,
    role TEXT NOT NULL,
    author TEXT NOT NULL,
    engine_tag TEXT NOT NULL DEFAULT '',
    is_relay INTEGER NOT NULL DEFAULT 0,
    kind TEXT NOT NULL DEFAULT 'text',
    paragraphs_json TEXT NOT NULL DEFAULT '[]',
    extra_json TEXT NOT NULL DEFAULT '{}',
    ts_label TEXT NOT NULL DEFAULT '',
    created_ms INTEGER NOT NULL,
    external_key TEXT NOT NULL DEFAULT ''
);
CREATE INDEX IF NOT EXISTS idx_messages_thread ON messages(thread_id, id);

CREATE TABLE IF NOT EXISTS tasks_dag (
    code TEXT PRIMARY KEY,
    seat_id TEXT NOT NULL,
    label TEXT NOT NULL,
    x INTEGER NOT NULL DEFAULT 100,
    y INTEGER NOT NULL DEFAULT 100,
    mode TEXT NOT NULL DEFAULT 'live',
    is_binary INTEGER NOT NULL DEFAULT 0,
    deps_json TEXT NOT NULL DEFAULT '[]',
    required_caps_json TEXT NOT NULL DEFAULT '[]',
    worktree_path TEXT NOT NULL DEFAULT '',
    rework_count INTEGER NOT NULL DEFAULT 0,
    tree_hash TEXT NOT NULL DEFAULT '',
    status TEXT NOT NULL DEFAULT 'running',
    updated_ms INTEGER NOT NULL,
    source TEXT NOT NULL DEFAULT 'shuji'
);

CREATE TABLE IF NOT EXISTS handoffs (
    id TEXT PRIMARY KEY,
    seat_id TEXT NOT NULL,
    thread_id TEXT NOT NULL,
    from_engine TEXT NOT NULL,
    to_engine TEXT NOT NULL,
    worktree_path TEXT NOT NULL DEFAULT '',
    sha256 TEXT NOT NULL DEFAULT '',
    ctx_vault_ref TEXT NOT NULL DEFAULT '',
    summary_md TEXT NOT NULL DEFAULT '',
    created_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS decisions (
    id TEXT PRIMARY KEY,
    tier INTEGER NOT NULL,
    title TEXT NOT NULL,
    meta TEXT NOT NULL DEFAULT '',
    status TEXT NOT NULL DEFAULT '',
    revert_point TEXT NOT NULL DEFAULT '',
    repo_path TEXT NOT NULL DEFAULT '',
    reverted INTEGER NOT NULL DEFAULT 0,
    created_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS spend_locks (
    lock_key TEXT PRIMARY KEY,
    domain_asset TEXT NOT NULL,
    shot_or_step TEXT NOT NULL,
    take_version TEXT NOT NULL,
    cost_points REAL NOT NULL DEFAULT 0.0,
    seat_id TEXT NOT NULL,
    status TEXT NOT NULL DEFAULT 'LOCKED',
    created_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS collab_rooms (
    room_id TEXT PRIMARY KEY,
    room_kind TEXT NOT NULL DEFAULT 'temp_discuss',
    ws_id TEXT NOT NULL DEFAULT 'ws_core',
    title TEXT NOT NULL,
    linked_task_code TEXT NOT NULL DEFAULT '',
    initiator_seat TEXT NOT NULL DEFAULT '',
    status TEXT NOT NULL DEFAULT 'ACTIVE',
    auto_turn_count INTEGER NOT NULL DEFAULT 0,
    max_auto_turns INTEGER NOT NULL DEFAULT 4,
    conclusion_plan_md TEXT NOT NULL DEFAULT '',
    division_json TEXT NOT NULL DEFAULT '[]',
    blocker_summary TEXT NOT NULL DEFAULT '',
    director_read INTEGER NOT NULL DEFAULT 0,
    created_ms INTEGER NOT NULL,
    updated_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS collab_room_members (
    room_id TEXT NOT NULL,
    seat_id TEXT NOT NULL,
    platform TEXT NOT NULL DEFAULT 'AGY',
    session_id TEXT NOT NULL DEFAULT '',
    role_label TEXT NOT NULL DEFAULT '',
    joined_ms INTEGER NOT NULL,
    last_seen_msg_id INTEGER NOT NULL DEFAULT 0,
    PRIMARY KEY (room_id, seat_id)
);

CREATE TABLE IF NOT EXISTS collab_room_messages (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    room_id TEXT NOT NULL,
    role TEXT NOT NULL,
    author_seat TEXT NOT NULL,
    platform TEXT NOT NULL DEFAULT '',
    body_md TEXT NOT NULL,
    extra_json TEXT NOT NULL DEFAULT '{}',
    ts_label TEXT NOT NULL DEFAULT '',
    created_ms INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_collab_room_msgs ON collab_room_messages(room_id, id);

CREATE TABLE IF NOT EXISTS team_events (
    seq INTEGER PRIMARY KEY AUTOINCREMENT,
    event_uid TEXT UNIQUE NOT NULL,
    actor_seat TEXT NOT NULL,
    actor_session_id TEXT NOT NULL DEFAULT '',
    stage TEXT NOT NULL DEFAULT '',
    task_code TEXT NOT NULL DEFAULT '',
    room_id TEXT NOT NULL DEFAULT '',
    summary TEXT NOT NULL,
    next_step TEXT NOT NULL DEFAULT '',
    target_mentions_json TEXT NOT NULL DEFAULT '[]',
    ws_id TEXT NOT NULL DEFAULT '',
    created_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS session_sync_cursors (
    session_id TEXT PRIMARY KEY,
    platform TEXT NOT NULL DEFAULT 'AGY',
    seat_id TEXT NOT NULL DEFAULT '',
    last_seq INTEGER NOT NULL DEFAULT 0,
    updated_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS shared_contracts (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    ws_id TEXT NOT NULL DEFAULT '',
    module_path TEXT NOT NULL,
    exported_symbols_json TEXT NOT NULL DEFAULT '[]',
    invariants_md TEXT NOT NULL DEFAULT '',
    owner_seat TEXT NOT NULL DEFAULT '',
    updated_ms INTEGER NOT NULL,
    UNIQUE(ws_id, module_path)
);

CREATE TABLE IF NOT EXISTS gate_tickets (
    tree_hash TEXT PRIMARY KEY,
    repo_path TEXT NOT NULL,
    passed INTEGER NOT NULL DEFAULT 0,
    report_json TEXT NOT NULL DEFAULT '{}',
    created_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS mobile_push_events (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    kind TEXT NOT NULL,
    title TEXT NOT NULL,
    summary TEXT NOT NULL DEFAULT '',
    payload_json TEXT NOT NULL DEFAULT '{}',
    acked_by_json TEXT NOT NULL DEFAULT '[]',
    created_ms INTEGER NOT NULL
);

CREATE TABLE IF NOT EXISTS queued_messages (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    thread_id TEXT NOT NULL,
    prompt TEXT NOT NULL,
    exec_mode TEXT NOT NULL DEFAULT 'Auto',
    created_ms INTEGER NOT NULL
);
CREATE INDEX IF NOT EXISTS idx_queued_messages_thread ON queued_messages(thread_id, id);
)SQL";

    if (!exec_sql(schema, err)) return false;
    run_migrations();
    seed_initial_state_if_empty();
    backfill_pinned_bindings();
    sync_role_markdown_files(state_dir_);
    DirectorAuth::ensure_secret_key();
    return true;
}

void ShujiDb::run_migrations() {
    auto add_col = [&](const char* sql) {
        char* em = nullptr;
        sqlite3_exec(db_, sql, nullptr, nullptr, &em);
        if (em) sqlite3_free(em);
    };
    add_col("ALTER TABLE seats ADD COLUMN platform TEXT NOT NULL DEFAULT 'AGY';");
    add_col("ALTER TABLE seats ADD COLUMN repo_path TEXT NOT NULL DEFAULT '';");
    add_col("ALTER TABLE seats ADD COLUMN kv_hit_pct REAL NOT NULL DEFAULT 0.0;");
    add_col("ALTER TABLE seats ADD COLUMN quota_7d_pct INTEGER NOT NULL DEFAULT 0;");
    add_col("ALTER TABLE seats ADD COLUMN online INTEGER NOT NULL DEFAULT 1;");
    add_col("ALTER TABLE seats ADD COLUMN primary_session_id TEXT NOT NULL DEFAULT '';");
    add_col("ALTER TABLE seats ADD COLUMN active_worker_session_id TEXT NOT NULL DEFAULT '';");
    add_col("ALTER TABLE messages ADD COLUMN external_key TEXT NOT NULL DEFAULT '';");
    add_col("CREATE UNIQUE INDEX IF NOT EXISTS idx_messages_ext ON messages(external_key) WHERE external_key != '';");
    add_col("ALTER TABLE tasks_dag ADD COLUMN source TEXT NOT NULL DEFAULT 'shuji';");
    add_col("ALTER TABLE threads ADD COLUMN sort_order INTEGER NOT NULL DEFAULT 0;");
    add_col("ALTER TABLE seats ADD COLUMN manual_engine_off INTEGER NOT NULL DEFAULT 0;");
    add_col("ALTER TABLE seats ADD COLUMN auto_engine_off INTEGER NOT NULL DEFAULT 0;");

    // Backfill primary_session_id from session_id if not yet populated
    exec_sql("UPDATE seats SET primary_session_id=session_id WHERE primary_session_id='' AND session_id!='';");
    exec_sql("UPDATE threads SET title='枢机 v1.3.0 原生微内核与跨端底座维护' WHERE id='maint' AND (title LIKE '%枢机 v1.0%' OR title LIKE '%枢机原生微内核%');");
    exec_sql("DELETE FROM threads WHERE id LIKE 'seat_custom_%' AND id IN (SELECT id FROM seats WHERE session_id='' AND primary_session_id='');");
    exec_sql("DELETE FROM seats WHERE id LIKE 'seat_custom_%' AND session_id='' AND primary_session_id='';");
}

void ShujiDb::backfill_pinned_bindings() {
    if (WorkspaceIsolation::is_active()) return;
    exec_sql("UPDATE seats SET short_eng='DSH', engine='DeepSeek · 热驻留' WHERE platform='DSH' AND short_eng!='DSH';");
    exec_sql("UPDATE seats SET failover_json='[\"AGY\",\"Codex\",\"DSH\"]' WHERE lower(failover_json) LIKE '%clau%';");
}

void ShujiDb::close() {
    std::lock_guard<std::mutex> lk(mu_);
    if (db_) {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

void ShujiDb::seed_initial_state_if_empty() {
    int count = 0;
    {
        Stmt st(db_, "SELECT COUNT(*) FROM workspaces;");
        if (st && sqlite3_step(st.s) == SQLITE_ROW) count = sqlite3_column_int(st.s, 0);
    }
    if (count > 0) return;

    int64_t now = now_epoch_ms();
    if (WorkspaceIsolation::is_active()) {
        Stmt st(db_, "INSERT INTO workspaces(id,name,tag,sort_order,updated_ms) VALUES('ws_isolated',?,'Isolated Workspace',1,?);");
        st.bind_text(1, WorkspaceIsolation::workspace_basename());
        st.bind_int(2, now);
        sqlite3_step(st.s);
        return;
    }
    exec_sql("BEGIN TRANSACTION;");

    auto ins_ws = [&](const char* id, const char* name, const char* tag, int ord) {
        Stmt st(db_, "INSERT INTO workspaces(id,name,tag,sort_order,updated_ms) VALUES(?,?,?,?,?);");
        st.bind_text(1, id); st.bind_text(2, name); st.bind_text(3, tag); st.bind_int(4, ord); st.bind_int(5, now);
        sqlite3_step(st.s);
    };
    ins_ws("ws_core", "核心引擎与系统底座", "Git Worktree", 1);
    ins_ws("ws_art",  "视觉设计与三维资产", "Folder Workspace", 2);
    ins_ws("ws_reel", "多模态制片与发布管线", "Independent Pipeline", 3);

    auto ins_seat = [&](const char* id, const char* ws, const char* name, const char* spec,
                        const char* eng, const char* short_eng, const char* plat, const char* caps, const char* fail) {
        Stmt st(db_, "INSERT INTO seats(id,ws_id,name,role_spec,engine,short_eng,platform,quota_pct,warn,dot,capabilities_json,failover_json,heartbeat_ms) VALUES(?,?,?,?,?,?,?,0,0,'live',?,?,?);");
        st.bind_text(1, id); st.bind_text(2, ws); st.bind_text(3, name); st.bind_text(4, spec);
        st.bind_text(5, eng); st.bind_text(6, short_eng); st.bind_text(7, plat);
        st.bind_text(8, caps); st.bind_text(9, fail); st.bind_int(10, now);
        sqlite3_step(st.s);
    };
    ins_seat("core",     "ws_core", "核心引擎攻坚席",   "确定性状态机 · 触顶自动接棒",     "Codex · 热驻留",       "Codex", "Codex",
             "[\"git_core_write\",\"unit_test\"]", "[\"Codex\",\"AGY\",\"DSH\"]");
    ins_seat("pm",       "ws_core", "主控架构席",       "旗舰重脑锁 · 独占 hub_plan/adopt", "Antigravity · 主控",   "AGY",   "AGY",
             "[\"flagship_brain\",\"dag_orchestrate\",\"mcp_hub\"]", "[\"AGY\",\"DSH\"]");
    ins_seat("frontend", "ws_core", "前端与渲染交互席", "图形着色器与视图同步 · DeepSeek",  "DeepSeek · 热驻留",    "DSH",   "DSH",
             "[\"git_frontend_write\",\"shader_tuning\"]", "[\"DSH\",\"AGY\",\"Codex\"]");
    ins_seat("art2d",    "ws_art",  "2D 视觉定调席",    "正交设定母版 · WIC 纯灰底门禁",   "Antigravity · 视觉锁", "AGY",   "AGY",
             "[\"flagship_brain\",\"image_gen_2d\",\"wic_pixel_gate\"]", "[\"AGY\"]");
    ins_seat("art3d",    "ws_art",  "3D 几何与资产席",  "高精拓扑精修 · Blender 无头门禁", "Antigravity · 几何锁", "AGY",   "AGY",
             "[\"flagship_brain\",\"mesh_topology\",\"blender_mcp\"]", "[\"AGY\",\"DSH\"]");
    ins_seat("media",    "ws_reel", "多模态分镜制片席", "24fps 帧级时间轴 · SpendLock",    "Antigravity · 制片流", "AGY",   "AGY",
             "[\"timeline_24fps\",\"ebur128_loudness\",\"spend_lock\"]", "[\"AGY\"]");
    ins_seat("maint",    "ws_core", "原生工具底座席",   "纯原生 Win32/D3D11 · 零 C 盘污染", "Antigravity · 维护",   "AGY",   "AGY",
             "[\"win32_native_build\",\"plugin_sync\"]", "[\"AGY\",\"DSH\",\"Codex\"]");

    auto ins_thread = [&](const char* id, const char* ws, const char* seat, const char* title, const char* vref) {
        Stmt st(db_, "INSERT INTO threads(id,ws_id,seat_id,title,vault_ref,preview,updated_ms) VALUES(?,?,?,?,?,'等待绑定本地实时会话…',?);");
        st.bind_text(1, id); st.bind_text(2, ws); st.bind_text(3, seat); st.bind_text(4, title);
        st.bind_text(5, vref); st.bind_int(6, now);
        sqlite3_step(st.s);
    };
    ins_thread("core",     "ws_core", "core",     "确定性微内核状态机与回归测试套件", "Git Worktree");
    ins_thread("pm",       "ws_core", "pm",       "跨席因果 DAG 编排与原生物理门禁终审", "shuji.db (WAL)");
    ins_thread("frontend", "ws_core", "frontend", "HLSL 光学着色器与视图同步流水线", "Git Worktree");
    ins_thread("art2d",    "ws_art",  "art2d",    "正交视觉概念设定与 WIC 像素体检", "Folder Workspace");
    ins_thread("art3d",    "ws_art",  "art3d",    "高模水密拓扑精修与 KTX2 纹理烘焙", "Folder Workspace");
    ins_thread("media",    "ws_reel", "media",    "24fps 分镜时间轴合成与 -14 LUFS 校音", "Independent Pipeline");
    ins_thread("maint",    "ws_core", "maint",    "枢机 v1.3.0 原生微内核与跨端底座维护", "Git Worktree");

    exec_sql("COMMIT;");
}

void ShujiDb::sync_role_markdown_files(const std::filesystem::path& state_dir) {
    if (WorkspaceIsolation::is_active()) return;
    auto roles_dir = state_dir / L"roles";
    auto handoffs_dir = state_dir / L"handoffs";
    std::error_code ec;
    std::filesystem::create_directories(roles_dir, ec);
    std::filesystem::create_directories(handoffs_dir, ec);

    struct RoleDef { const char* id; const char* md; };
    const RoleDef defs[] = {
        { "pm", "# 主控架构席 (pm)\n- 权限: 凭主控绑定身份或 HMAC-SHA256 权杖独占 `hub_plan` 与 `hub_adopt`\n- 职责: 双向同步任务 DAG、签发 Gatekeeper 物理门禁票据、记录三级裁决与安全 `git revert`。\n" },
        { "core", "# 核心引擎攻坚席 (core)\n- 能力标签: `git_core_write`, `unit_test`\n- 顶班顺位: Codex -> Antigravity -> DeepSeek\n- 硬红线: 单文件 <= 500 行棘轮门禁，验收前后验证 `git write-tree` TreeHash 零漂移。\n" },
        { "frontend", "# 前端与渲染交互席 (frontend)\n- 能力标签: `git_frontend_write`, `shader_tuning`\n- 顶班顺位: DeepSeek -> Antigravity -> Codex\n- 职责: 维护高帧率着色器与交互视图投影，支持非 Git 文件夹工作区资产快照。\n" },
        { "art2d", "# 2D 视觉定调席 (art2d)\n- 能力标签: `flagship_brain`, `image_gen_2d`, `wic_pixel_gate`\n- 顶班顺位: Antigravity\n- 硬红线: 交付图像须通过 Windows WIC 原生分辨率、纯灰底框与零边缘伪字门禁。\n" },
        { "art3d", "# 3D 几何与资产席 (art3d)\n- 能力标签: `flagship_brain`, `mesh_topology`, `blender_mcp`\n- 顶班顺位: Antigravity -> DeepSeek\n- 硬红线: 付费生成先登记 `SpendLock`，交付须过无头 Blender 洁净拓扑门禁（0 非流形 / 0 N-gon / KTX2）。\n" },
        { "media", "# 多模态分镜制片席 (media)\n- 能力标签: `timeline_24fps`, `ebur128_loudness`, `spend_lock`\n- 顶班顺位: Antigravity\n- 硬红线: 扣点前强制 `SpendLock`，成片硬验 Media Foundation 24fps 与 FFmpeg `-14 LUFS / <= -1.0 dBTP`。\n" },
        { "maint", "# 原生工具底座席 (maint)\n- 能力标签: `win32_native_build`, `plugin_sync`\n- 顶班顺位: Antigravity -> DeepSeek -> Codex\n- 硬红线: 100% 纯 Windows C++20 编译，单文件 <= 500 行，零外部可见浏览器干扰。\n" }
    };
    for (const auto& r : defs) {
        auto fp = roles_dir / (utf8_to_wide(r.id) + L".md");
        std::string cur = read_text_file(fp, 16384);
        if (cur.empty() || GuardHook::is_claude_token(cur)) {
            write_text_file(fp, r.md);
        }
    }
}

} // namespace shuji
