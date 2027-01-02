// Cleanroom SQLite WAL Orbital Task Ledger Implementation (<= 340L, UTF-8 LF, 0 Hardcoded Host Paths)
#include "mandate_db.hpp"
#include "../common/json.hpp"
#include "../common/win_str_fs.hpp"
#include <winsqlite/winsqlite3.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <sstream>

namespace shuji::mandate {
namespace {

struct SqliteGuard {
    sqlite3* db = nullptr;
    ~SqliteGuard() { if (db) sqlite3_close(db); }
};

bool open_rw(const std::string& path_u8, SqliteGuard& g) {
    std::error_code ec;
    std::filesystem::path p(utf8_to_wide(path_u8));
    if (p.has_parent_path()) std::filesystem::create_directories(p.parent_path(), ec);
    if (sqlite3_open_v2(path_u8.c_str(), &g.db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK) return false;
    sqlite3_busy_timeout(g.db, 5000);
    sqlite3_exec(g.db, "PRAGMA journal_mode=WAL; PRAGMA synchronous=NORMAL;", nullptr, nullptr, nullptr);
    return true;
}

bool exec_sql(sqlite3* db, const char* sql) {
    char* err = nullptr;
    int rc = sqlite3_exec(db, sql, nullptr, nullptr, &err);
    if (err) sqlite3_free(err);
    return rc == SQLITE_OK;
}

std::string col_s(sqlite3_stmt* st, int i) {
    const unsigned char* t = sqlite3_column_text(st, i);
    return t ? sanitize_utf8_no_fffd(reinterpret_cast<const char*>(t)) : "";
}

std::string make_uid(const char* prefix) {
    static std::atomic<uint32_t> seq{ 0 };
    uint64_t v = (static_cast<uint64_t>(now_epoch_ms()) ^ (static_cast<uint64_t>(GetCurrentProcessId()) << 16))
               + (++seq * 2654435761ULL);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%s-%08X", prefix, static_cast<uint32_t>(v & 0xFFFFFFFFu));
    return buf;
}

int64_t bump_clock_tx(sqlite3* db, const char* writer, int64_t ts_ms) {
    sqlite3_stmt* st = nullptr;
    const char* sql =
        "INSERT INTO mandate_sync_clock(id,revision,updated_at_ms,last_writer_client) VALUES(1,1,?,?) "
        "ON CONFLICT(id) DO UPDATE SET revision=revision+1, updated_at_ms=excluded.updated_at_ms, "
        "last_writer_client=excluded.last_writer_client";
    if (sqlite3_prepare_v2(db, sql, -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(st, 1, ts_ms);
        sqlite3_bind_text(st, 2, writer, -1, SQLITE_TRANSIENT);
        sqlite3_step(st);
        sqlite3_finalize(st);
    }
    int64_t rev = 1;
    if (sqlite3_prepare_v2(db, "SELECT revision FROM mandate_sync_clock WHERE id=1", -1, &st, nullptr) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) rev = sqlite3_column_int64(st, 0);
        sqlite3_finalize(st);
    }
    return rev;
}

std::vector<std::string> parse_str_array(const std::string& raw, const std::string& fallback_single = "") {
    std::vector<std::string> out;
    if (!raw.empty() && raw[0] == '[') {
        Json j;
        if (Json::parse(raw, j) && j.is_array()) {
            for (const auto& el : j.as_array()) {
                std::string s = el.as_string();
                if (!s.empty() && std::find(out.begin(), out.end(), s) == out.end()) out.push_back(s);
            }
        }
    }
    if (out.empty() && !fallback_single.empty()) out.push_back(fallback_single);
    return out;
}

void parse_live_steps(const std::string& raw, MandateLiveStepsSummary& out) {
    out = MandateLiveStepsSummary{};
    if (raw.empty()) return;
    Json j;
    if (!Json::parse(raw, j) || !j.is_object()) return;
    const auto& arr = j.at_or_null("steps");
    if (!arr.is_array()) return;
    out.present = true;
    out.done = static_cast<int>(j.get_int("done", 0));
    out.total = static_cast<int>(j.get_int("total", static_cast<int64_t>(arr.as_array().size())));
    out.elapsed_sec = static_cast<int>(j.get_int("elapsedSec", 0));
    for (const auto& item : arr.as_array()) {
        if (item.is_object()) out.steps.push_back({ item.get_str("title"), item.get_str("status", "pending") });
    }
}

void fill_profile_metadata(MandateTask& t) {
    std::string pid = t.profile_id;
    if (pid.empty()) {
        if (t.partition == MandatePartition::EngineCore) pid = "ENGINE_MICROKERNEL";
        else if (t.partition == MandatePartition::NativeUi) pid = "NATIVE_GPU_UI";
        else if (t.partition == MandatePartition::Toolchain) pid = "PLUGIN_TOOLCHAIN";
        else pid = "DOCS_CLEANROOM_RELEASE";
        t.profile_id = pid;
    }
    t.profile_zh = profile_label_zh(pid);
    if (t.partition == MandatePartition::EngineCore) {
        t.stages = { "需求拆解", "协议定案", "微内核实装", "压力与边界测试", "异席交叉复核", "基线封签" };
        t.five_questions = {
            "Q1 全部需求子项与协议边界 100% 对齐",
            "Q2 本地实机回归与边界压力测试全绿",
            "Q3 单文件 <=500 行、零裸异常与零隐私残留",
            "Q4 异席独立只读复核通过 (verifier != author)",
            "Q5 可重复编译与回滚方案核验就绪"
        };
    } else if (t.partition == MandatePartition::NativeUi) {
        t.stages = { "设计定调", "着色器与排版", "交互与热键接入", "高分屏双语验收", "异席逐像素盲审", "发布归档" };
        t.five_questions = {
            "Q1 光学排版与双语界面规范完整对齐",
            "Q2 1080p 离屏实拍与中英文防碰撞核验通过",
            "Q3 纯原生零 Web 依赖且零字形截断",
            "Q4 异席独立逐像素盲审通过 (verifier != author)",
            "Q5 空闲低功耗与流畅度回归达标"
        };
    } else if (t.partition == MandatePartition::Toolchain) {
        t.stages = { "接口契约", "隔离沙盒开发", "净室门禁校验", "实机端到端测试", "异席安全复核", "工具链入库" };
        t.five_questions = {
            "Q1 工具契约与命令行参数完整覆盖",
            "Q2 本地真实目录与管道实测通过",
            "Q3 零敏感路径外泄且生产目录零误伤",
            "Q4 异席独立黑盒复测通过 (verifier != author)",
            "Q5 产物校验哈希一致且支持秒级回滚"
        };
    } else {
        t.stages = { "提纲定案", "双语文档编撰", "对比套件装配", "全字节零泄漏扫描", "主理人审定" };
        t.five_questions = {
            "Q1 中英文文档与发行说明准确一致",
            "Q2 对比演示包与脚本实测可运行",
            "Q3 全字节扫描 0 私密信息与 0 调试路径残留",
            "Q4 异席独立净室审计通过 (verifier != author)",
            "Q5 归档包结构清晰待主理人终审"
        };
    }
    const bool done_all = !t.checkbox_locked || t.route_health == "completed_verified";
    int idx = resolve_pipeline_stage_index(t.stages, t.pipeline_stage, t.overall_pct, done_all);
    if (idx >= 0 && idx < static_cast<int>(t.stages.size())) {
        t.pipeline_stage = t.stages[static_cast<size_t>(idx)];
    }
}

void evaluate_runtime_health(MandateTask& t, int64_t now_ms) {
    bool active_step = false;
    if (t.live_steps.present) {
        for (const auto& s : t.live_steps.steps) {
            if (s.status == "in_progress") { active_step = true; break; }
        }
    }
    t.bg_task_active = active_step;
    t.rework_active = (t.route_health == "reopened_kickback") &&
        (!t.actual_executor.empty() && t.last_heartbeat_ms > 0 && (now_ms - t.last_heartbeat_ms) <= kDefaultStallThresholdMs);
    if (t.route_health == "reopened_kickback") {
        t.effective_health_zh = t.rework_active ? "返修施工中" : "打回待接单";
    } else if (t.route_health == "flowing" && active_step) {
        t.effective_health_zh = "流转中（活跃）";
    } else {
        t.effective_health_zh = health_label_zh(t.route_health);
    }
}

} // namespace

std::string resolve_mandate_db_path(const std::string& cli_override) {
    if (!cli_override.empty()) return cli_override;
    for (const wchar_t* k : { L"SHUJI_MANDATE_DB_PATH", L"MANDATE_LEDGER_DB" }) {
        std::string env = get_env_utf8(k);
        if (!env.empty()) return env;
    }
    std::error_code ec;
    auto bin_dir = resolve_install_bin_dir();
    auto app_root = (bin_dir.filename() == L"bin") ? bin_dir.parent_path() : bin_dir;
    auto data_db = app_root / L"data" / L"mandate_ledger.db";
    if (std::filesystem::exists(data_db, ec)) return wide_to_utf8(data_db.wstring());
    return wide_to_utf8((resolve_state_dir() / L"mandate_ledger.db").wstring());
}

std::wstring resolve_mandate_sync_event_name() {
    std::string pipe_ov = get_env_utf8(L"SHUJI_PIPE_NAME_OVERRIDE");
    if (pipe_ov.empty()) return L"Local\\ShuJiOrbitLedgerSyncEventV1";
    uint32_t h = 2166136261u;
    for (unsigned char c : pipe_ov) { h ^= c; h *= 16777619u; }
    wchar_t buf[64];
    std::swprintf(buf, 64, L"Local\\ShuJiOrbitLedgerSyncEvent_%08X", h);
    return buf;
}

void signal_mandate_ledger_changed() {
    std::wstring ev = resolve_mandate_sync_event_name();
    HANDLE h = CreateEventW(nullptr, TRUE, FALSE, ev.c_str());
    if (!h) return;
    SetEvent(h);
    Sleep(15);
    ResetEvent(h);
    CloseHandle(h);
}

MandateDb::MandateDb(std::string db_path) : db_path_(resolve_mandate_db_path(db_path)) {}

bool MandateDb::ensure_schema_and_migrate() {
    SqliteGuard g;
    if (!open_rw(db_path_, g)) return false;
    const char* ddl =
        "CREATE TABLE IF NOT EXISTS raw_director_utterances(d_id TEXT PRIMARY KEY,conversation_id TEXT,utterance_verbatim TEXT NOT NULL,attachments_json TEXT NOT NULL DEFAULT '[]',recorded_at_ms INTEGER NOT NULL,decomposed_status TEXT NOT NULL DEFAULT 'decomposed');"
        "CREATE TABLE IF NOT EXISTS mandate_tasks(mandate_id TEXT PRIMARY KEY,parent_d_id TEXT,title TEXT NOT NULL,partition TEXT NOT NULL,sub_category TEXT NOT NULL DEFAULT '',pipeline_stage TEXT NOT NULL DEFAULT '',dispatched_to_seat TEXT NOT NULL DEFAULT '',actual_executor_seat TEXT NOT NULL DEFAULT '',overall_progress_pct INTEGER NOT NULL DEFAULT 0,live_steps_json TEXT,route_health TEXT NOT NULL DEFAULT 'flowing',last_heartbeat_ms INTEGER NOT NULL,final_destination TEXT NOT NULL DEFAULT '',checkbox_locked INTEGER NOT NULL DEFAULT 1,checked_at_ms INTEGER,signoff_tier TEXT NOT NULL DEFAULT 'DIRECTOR_CAN_SIGNOFF',producer_decision_d_id TEXT,profile_id TEXT NOT NULL DEFAULT '',touched_paths_json TEXT NOT NULL DEFAULT '[]',risk_flags_json TEXT NOT NULL DEFAULT '[]',is_archived INTEGER NOT NULL DEFAULT 0,archived_at_ms INTEGER,defer_reason TEXT NOT NULL DEFAULT '');"
        "CREATE TABLE IF NOT EXISTS mandate_subitems(subitem_id TEXT PRIMARY KEY,mandate_id TEXT NOT NULL,seq INTEGER NOT NULL,verbatim_clause TEXT NOT NULL,status TEXT NOT NULL DEFAULT 'open',evidence_path TEXT NOT NULL DEFAULT '',evidence_sha256 TEXT NOT NULL DEFAULT '');"
        "CREATE TABLE IF NOT EXISTS causal_lineage_events(event_id TEXT PRIMARY KEY,mandate_id TEXT NOT NULL,parent_event_id TEXT,ts_ms INTEGER NOT NULL,event_kind TEXT NOT NULL,from_actor TEXT NOT NULL DEFAULT '',to_actor TEXT NOT NULL DEFAULT '',route_state TEXT NOT NULL DEFAULT 'flowing',pause_duration_ms INTEGER NOT NULL DEFAULT 0,detail_summary TEXT NOT NULL DEFAULT '',ref_anchor TEXT NOT NULL DEFAULT '',parent_event_ids_json TEXT NOT NULL DEFAULT '[]',lane_key TEXT NOT NULL DEFAULT 'main');"
        "CREATE TABLE IF NOT EXISTS active_canons(canon_id TEXT PRIMARY KEY,domain_scope TEXT NOT NULL,rule_summary TEXT NOT NULL,source_d_id TEXT NOT NULL,status TEXT NOT NULL,superseded_by_canon_id TEXT);"
        "CREATE TABLE IF NOT EXISTS five_question_audits(audit_id TEXT PRIMARY KEY,mandate_id TEXT NOT NULL,partition TEXT NOT NULL,q1_pass INTEGER NOT NULL,q2_pass INTEGER NOT NULL,q3_pass INTEGER NOT NULL,q4_pass INTEGER NOT NULL,q5_pass INTEGER NOT NULL,q1_proof TEXT NOT NULL,q2_proof TEXT NOT NULL,q3_proof TEXT NOT NULL,q4_proof TEXT NOT NULL,q5_proof TEXT NOT NULL,author_seat TEXT NOT NULL,verifier_seat TEXT NOT NULL,audited_at_ms INTEGER NOT NULL);"
        "CREATE TABLE IF NOT EXISTS workflow_feedback_log(feedback_id TEXT PRIMARY KEY,mandate_id TEXT,profile_id TEXT NOT NULL DEFAULT '',reporter_seat TEXT NOT NULL,feedback_kind TEXT NOT NULL,detail_summary TEXT NOT NULL,proposed_rule_change TEXT NOT NULL DEFAULT '',status TEXT NOT NULL DEFAULT 'open',created_at_ms INTEGER NOT NULL,resolved_at_ms INTEGER);"
        "CREATE TABLE IF NOT EXISTS mandate_sync_clock(id INTEGER PRIMARY KEY CHECK(id=1),revision INTEGER NOT NULL,updated_at_ms INTEGER NOT NULL,last_writer_client TEXT NOT NULL DEFAULT '');";
    if (!exec_sql(g.db, ddl)) return false;
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(g.db, "INSERT OR IGNORE INTO mandate_sync_clock(id,revision,updated_at_ms,last_writer_client) VALUES(1,1,?,'init')", -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(st, 1, now_epoch_ms());
        sqlite3_step(st);
        sqlite3_finalize(st);
    }
    return true;
}

bool MandateDb::read_sync_clock(int64_t& out_rev, int64_t& out_dver, int64_t& out_ms, std::string& out_writer) const {
    SqliteGuard g;
    if (sqlite3_open_v2(db_path_.c_str(), &g.db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) return false;
    sqlite3_busy_timeout(g.db, 2000);
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(g.db, "PRAGMA data_version", -1, &st, nullptr) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) out_dver = sqlite3_column_int64(st, 0);
        sqlite3_finalize(st);
    }
    if (sqlite3_prepare_v2(g.db, "SELECT revision,updated_at_ms,last_writer_client FROM mandate_sync_clock WHERE id=1", -1, &st, nullptr) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) { out_rev = sqlite3_column_int64(st, 0); out_ms = sqlite3_column_int64(st, 1); out_writer = col_s(st, 2); }
        sqlite3_finalize(st);
    }
    return true;
}

bool MandateDb::load_snapshot(MandateSnapshot& out, const std::string& active_id) const {
    SqliteGuard g;
    if (sqlite3_open_v2(db_path_.c_str(), &g.db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) return false;
    sqlite3_busy_timeout(g.db, 3000);
    out = MandateSnapshot{};
    out.db_path = db_path_;
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(g.db, "SELECT revision,updated_at_ms,last_writer_client FROM mandate_sync_clock WHERE id=1", -1, &st, nullptr) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) { out.revision = sqlite3_column_int64(st, 0); out.updated_at_ms = sqlite3_column_int64(st, 1); out.last_writer = col_s(st, 2); }
        sqlite3_finalize(st);
    }
    const char* task_sql =
        "SELECT mandate_id,parent_d_id,title,partition,sub_category,pipeline_stage,dispatched_to_seat,actual_executor_seat,"
        "overall_progress_pct,live_steps_json,route_health,last_heartbeat_ms,final_destination,checkbox_locked,checked_at_ms,"
        "signoff_tier,producer_decision_d_id,profile_id,is_archived,archived_at_ms,defer_reason FROM mandate_tasks "
        "ORDER BY is_archived ASC, CASE route_health WHEN 'reopened_kickback' THEN 0 WHEN 'blocked_gate' THEN 0 WHEN 'stalled_timeout' THEN 0 WHEN 'paused_network' THEN 0 "
        "WHEN 'awaiting_producer_signoff' THEN 1 WHEN 'flowing' THEN 2 WHEN 'completed_verified' THEN 3 WHEN 'deferred_backlog' THEN 4 ELSE 2 END ASC, last_heartbeat_ms DESC, mandate_id ASC";
    const int64_t snap_now = now_epoch_ms();
    if (sqlite3_prepare_v2(g.db, task_sql, -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            MandateTask t;
            t.mandate_id = col_s(st, 0); t.parent_d_id = col_s(st, 1); t.title = normalize_human_title(col_s(st, 2));
            t.partition_key = col_s(st, 3); t.partition = partition_from_key(t.partition_key);
            t.sub_category = col_s(st, 4); t.pipeline_stage = col_s(st, 5);
            t.dispatched_to = col_s(st, 6); t.actual_executor = col_s(st, 7);
            t.overall_pct = sqlite3_column_int(st, 8); parse_live_steps(col_s(st, 9), t.live_steps);
            t.route_health = col_s(st, 10); t.last_heartbeat_ms = sqlite3_column_int64(st, 11);
            t.final_destination = col_s(st, 12); t.checkbox_locked = sqlite3_column_int(st, 13) != 0;
            t.checked_at_ms = sqlite3_column_int64(st, 14); t.signoff_tier = col_s(st, 15);
            t.producer_decision_d_id = col_s(st, 16); t.profile_id = col_s(st, 17);
            t.is_archived = sqlite3_column_int(st, 18) != 0 || !t.checkbox_locked || t.route_health == "completed_verified";
            t.archived_at_ms = sqlite3_column_int64(st, 19); t.defer_reason = col_s(st, 20);
            fill_profile_metadata(t);
            evaluate_runtime_health(t, snap_now);
            if (!t.checkbox_locked || t.route_health == "completed_verified") out.summary.verified++;
            if (t.is_archived) {
                out.summary.archived_count++;
            } else {
                out.summary.total++;
                out.summary.locked++;
                if (t.route_health == "awaiting_producer_signoff") out.summary.awaiting_producer++;
                if (t.route_health == "deferred_backlog") { out.summary.deferred++; out.summary.deferred_count++; }
                if (t.route_health == "stalled_timeout") out.summary.stalled++;
                if (t.route_health == "paused_network") out.summary.paused++;
                if (t.route_health == "blocked_gate") out.summary.blocked++;
                if (t.route_health == "reopened_kickback") {
                    if (t.rework_active) out.summary.rework_active++; else out.summary.blocked++;
                }
                if (t.partition == MandatePartition::EngineCore) out.summary.count_engine++;
                else if (t.partition == MandatePartition::NativeUi) out.summary.count_ui++;
                else if (t.partition == MandatePartition::Toolchain) out.summary.count_toolchain++;
                else if (t.partition == MandatePartition::DocsRelease) out.summary.count_docs++;
            }
            out.tasks.push_back(std::move(t));
        }
        sqlite3_finalize(st);
    }
    out.summary.true_alerts = out.summary.stalled + out.summary.paused + out.summary.blocked;
    out.active_mandate_id = !active_id.empty() ? active_id : (out.tasks.empty() ? "" : out.tasks[0].mandate_id);
    if (!out.active_mandate_id.empty()) {
        for (auto& tk : out.tasks) {
            if (tk.mandate_id != out.active_mandate_id) continue;
            if (!tk.parent_d_id.empty() && sqlite3_prepare_v2(g.db, "SELECT d_id,conversation_id,utterance_verbatim,attachments_json,recorded_at_ms,decomposed_status FROM raw_director_utterances WHERE d_id=?", -1, &st, nullptr) == SQLITE_OK) {
                sqlite3_bind_text(st, 1, tk.parent_d_id.c_str(), -1, SQLITE_TRANSIENT);
                if (sqlite3_step(st) == SQLITE_ROW) tk.utterance = { col_s(st, 0), col_s(st, 1), col_s(st, 2), parse_str_array(col_s(st, 3)), sqlite3_column_int64(st, 4), col_s(st, 5) };
                sqlite3_finalize(st);
            }
            if (sqlite3_prepare_v2(g.db, "SELECT subitem_id,mandate_id,seq,verbatim_clause,status,evidence_path,evidence_sha256 FROM mandate_subitems WHERE mandate_id=? ORDER BY seq ASC", -1, &st, nullptr) == SQLITE_OK) {
                sqlite3_bind_text(st, 1, tk.mandate_id.c_str(), -1, SQLITE_TRANSIENT);
                while (sqlite3_step(st) == SQLITE_ROW) tk.subitems.push_back({ col_s(st, 0), col_s(st, 1), sqlite3_column_int(st, 2), col_s(st, 3), col_s(st, 4), col_s(st, 5), col_s(st, 6) });
                sqlite3_finalize(st);
            }
            break;
        }
        if (sqlite3_prepare_v2(g.db, "SELECT event_id,mandate_id,parent_event_id,ts_ms,event_kind,from_actor,to_actor,route_state,pause_duration_ms,detail_summary,ref_anchor,parent_event_ids_json,lane_key FROM causal_lineage_events WHERE mandate_id=? ORDER BY ts_ms ASC, rowid ASC", -1, &st, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(st, 1, out.active_mandate_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(st) == SQLITE_ROW) {
                MandateEvent ev;
                ev.event_id = col_s(st, 0); ev.mandate_id = col_s(st, 1); ev.parent_event_id = col_s(st, 2);
                ev.ts_ms = sqlite3_column_int64(st, 3); ev.event_kind = col_s(st, 4); ev.from_actor = col_s(st, 5);
                ev.to_actor = col_s(st, 6); ev.route_state = col_s(st, 7); ev.pause_ms = sqlite3_column_int64(st, 8);
                ev.detail_summary = col_s(st, 9); ev.ref_anchor = col_s(st, 10);
                ev.parent_event_ids = parse_str_array(col_s(st, 11), ev.parent_event_id);
                ev.lane_key = col_s(st, 12);
                out.active_events.push_back(std::move(ev));
            }
            sqlite3_finalize(st);
        }
        std::vector<bool> has_child(out.active_events.size(), false);
        for (const auto& ev : out.active_events) {
            for (const auto& pid : ev.parent_event_ids)
                for (size_t i = 0; i < out.active_events.size(); ++i) if (out.active_events[i].event_id == pid) has_child[i] = true;
        }
        for (size_t i = 0; i < out.active_events.size(); ++i) {
            auto& ev = out.active_events[i];
            bool unresolved = (ev.event_kind == "KICKED_BACK" || ev.event_kind == "GATE_REJECTED" || ev.event_kind == "STALLED") && !has_child[i];
            bool leaf_live = !has_child[i] && ev.route_state != "completed_verified";
            ev.is_active_focus = unresolved || leaf_live || (i + 1 == out.active_events.size());
        }
        if (sqlite3_prepare_v2(g.db, "SELECT audit_id,mandate_id,partition,q1_pass,q2_pass,q3_pass,q4_pass,q5_pass,q1_proof,q2_proof,q3_proof,q4_proof,q5_proof,author_seat,verifier_seat,audited_at_ms FROM five_question_audits WHERE mandate_id=? ORDER BY audited_at_ms DESC", -1, &st, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(st, 1, out.active_mandate_id.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(st) == SQLITE_ROW) {
                MandateAudit a;
                a.audit_id = col_s(st, 0); a.mandate_id = col_s(st, 1); a.partition = col_s(st, 2);
                for (int q = 0; q < 5; ++q) { a.q_pass[q] = sqlite3_column_int(st, 3 + q) != 0; a.q_proof[q] = col_s(st, 8 + q); }
                a.author_seat = col_s(st, 13); a.verifier_seat = col_s(st, 14); a.audited_at_ms = sqlite3_column_int64(st, 15);
                out.audits.push_back(std::move(a));
            }
            sqlite3_finalize(st);
        }
    }
    if (sqlite3_prepare_v2(g.db, "SELECT feedback_id,mandate_id,profile_id,reporter_seat,feedback_kind,detail_summary,proposed_rule_change,status,created_at_ms,resolved_at_ms FROM workflow_feedback_log ORDER BY created_at_ms DESC LIMIT 80", -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            MandateFeedback fb{ col_s(st, 0), col_s(st, 1), col_s(st, 2), col_s(st, 3), col_s(st, 4), col_s(st, 5), col_s(st, 6), col_s(st, 7), sqlite3_column_int64(st, 8), sqlite3_column_int64(st, 9) };
            if (fb.status == "open") out.summary.open_feedback++;
            out.feedback.push_back(std::move(fb));
        }
        sqlite3_finalize(st);
    }
    return true;
}

bool MandateDb::submit_five_question_audit(
    const std::string& mandate_id, const bool q_pass[5], const std::string q_proof[5],
    const std::string& author_seat, const std::string& verifier_seat, std::string& out_audit_id, std::string& out_err) {
    if (author_seat.empty() || verifier_seat.empty() || author_seat == verifier_seat) {
        out_err = "复核席与作者席必须异席且非空"; return false;
    }
    for (int i = 0; i < 5; ++i) {
        if (!q_pass[i] || q_proof[i].empty()) { out_err = "五问须全部勾选并填写证据"; return false; }
    }
    SqliteGuard g;
    if (!open_rw(db_path_, g)) { out_err = "数据库打开失败"; return false; }
    const int64_t now_ms = now_epoch_ms();
    out_audit_id = make_uid("AUD");
    exec_sql(g.db, "BEGIN IMMEDIATE");
    sqlite3_stmt* st = nullptr;
    const char* ins = "INSERT INTO five_question_audits(audit_id,mandate_id,partition,q1_pass,q2_pass,q3_pass,q4_pass,q5_pass,q1_proof,q2_proof,q3_proof,q4_proof,q5_proof,author_seat,verifier_seat,audited_at_ms) VALUES(?,?,'ENGINE_CORE',1,1,1,1,1,?,?,?,?,?,?,?,?)";
    if (sqlite3_prepare_v2(g.db, ins, -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, out_audit_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 2, mandate_id.c_str(), -1, SQLITE_TRANSIENT);
        for (int i = 0; i < 5; ++i) sqlite3_bind_text(st, 3 + i, q_proof[i].c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 8, author_seat.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 9, verifier_seat.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(st, 10, now_ms);
        sqlite3_step(st);
        sqlite3_finalize(st);
    }
    if (sqlite3_prepare_v2(g.db, "UPDATE mandate_tasks SET overall_progress_pct=100, route_health='completed_verified', checkbox_locked=0, checked_at_ms=?, is_archived=1, archived_at_ms=?, last_heartbeat_ms=? WHERE mandate_id=?", -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(st, 1, now_ms); sqlite3_bind_int64(st, 2, now_ms); sqlite3_bind_int64(st, 3, now_ms);
        sqlite3_bind_text(st, 4, mandate_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(st); sqlite3_finalize(st);
    }
    bump_clock_tx(g.db, "shuji", now_ms);
    exec_sql(g.db, "COMMIT");
    signal_mandate_ledger_changed();
    return true;
}

bool MandateDb::submit_lead_signoff(const std::string& mandate_id, const std::string& decision_code, const std::string& signer_seat, std::string& out_err) {
    if (decision_code.empty() || signer_seat.empty()) { out_err = "请填写拍板编号与签署席"; return false; }
    SqliteGuard g;
    if (!open_rw(db_path_, g)) { out_err = "数据库打开失败"; return false; }
    const int64_t now_ms = now_epoch_ms();
    exec_sql(g.db, "BEGIN IMMEDIATE");
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(g.db, "UPDATE mandate_tasks SET producer_decision_d_id=?, overall_progress_pct=100, route_health='completed_verified', checkbox_locked=0, checked_at_ms=?, is_archived=1, archived_at_ms=?, last_heartbeat_ms=? WHERE mandate_id=?", -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, decision_code.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(st, 2, now_ms); sqlite3_bind_int64(st, 3, now_ms); sqlite3_bind_int64(st, 4, now_ms);
        sqlite3_bind_text(st, 5, mandate_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(st); sqlite3_finalize(st);
    }
    bump_clock_tx(g.db, "shuji", now_ms);
    exec_sql(g.db, "COMMIT");
    signal_mandate_ledger_changed();
    return true;
}

bool MandateDb::kickback_task(const std::string& mandate_id, const std::string& reason, const std::string& by_actor, std::string& out_err) {
    if (reason.empty()) { out_err = "请填写退回返修原因"; return false; }
    SqliteGuard g;
    if (!open_rw(db_path_, g)) { out_err = "数据库打开失败"; return false; }
    const int64_t now_ms = now_epoch_ms();
    exec_sql(g.db, "BEGIN IMMEDIATE");
    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(g.db, "UPDATE mandate_tasks SET route_health='reopened_kickback', checkbox_locked=1, is_archived=0, last_heartbeat_ms=? WHERE mandate_id=?", -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_int64(st, 1, now_ms); sqlite3_bind_text(st, 2, mandate_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(st); sqlite3_finalize(st);
    }
    std::string eid = make_uid("EV");
    if (sqlite3_prepare_v2(g.db, "INSERT INTO causal_lineage_events(event_id,mandate_id,ts_ms,event_kind,from_actor,to_actor,route_state,detail_summary,lane_key) VALUES(?,?,?,'KICKED_BACK',?,?,'reopened_kickback',?,'rework')", -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, eid.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 2, mandate_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(st, 3, now_ms);
        sqlite3_bind_text(st, 4, by_actor.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 5, "执行席", -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 6, reason.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(st); sqlite3_finalize(st);
    }
    bump_clock_tx(g.db, "shuji", now_ms);
    exec_sql(g.db, "COMMIT");
    signal_mandate_ledger_changed();
    return true;
}

bool MandateDb::submit_feedback(
    const std::string& mandate_id, const std::string& profile_id, const std::string& reporter_seat,
    const std::string& kind, const std::string& detail, const std::string& proposed_change, std::string& out_err) {
    if (detail.empty()) { out_err = "请填写具体反馈内容"; return false; }
    SqliteGuard g;
    if (!open_rw(db_path_, g)) { out_err = "数据库打开失败"; return false; }
    const int64_t now_ms = now_epoch_ms();
    exec_sql(g.db, "BEGIN IMMEDIATE");
    sqlite3_stmt* st = nullptr;
    std::string fid = make_uid("FB");
    if (sqlite3_prepare_v2(g.db, "INSERT INTO workflow_feedback_log(feedback_id,mandate_id,profile_id,reporter_seat,feedback_kind,detail_summary,proposed_rule_change,status,created_at_ms) VALUES(?,?,?,?,?,?,?,'open',?)", -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, fid.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 2, mandate_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 3, profile_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 4, reporter_seat.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 5, kind.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 6, detail.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 7, proposed_change.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int64(st, 8, now_ms);
        sqlite3_step(st); sqlite3_finalize(st);
    }
    bump_clock_tx(g.db, "shuji", now_ms);
    exec_sql(g.db, "COMMIT");
    signal_mandate_ledger_changed();
    return true;
}

bool MandateDb::compile_scoped_card(const std::string& mandate_id, std::string& out_markdown) const {
    MandateSnapshot snap;
    if (!load_snapshot(snap, mandate_id)) return false;
    const MandateTask* target = nullptr;
    for (const auto& t : snap.tasks) if (t.mandate_id == mandate_id) { target = &t; break; }
    if (!target) return false;
    std::ostringstream oss;
    oss << "# 执行契约卡 · " << target->mandate_id << " (" << target->parent_d_id << ")\n";
    oss << "- 分区：" << partition_label_zh(target->partition) << " | 流程：" << target->profile_zh << "\n";
    oss << "- 派发：" << alias_seat_zh(target->dispatched_to) << " → 实执：" << alias_seat_zh(target->actual_executor) << "\n\n";
    if (!target->utterance.verbatim.empty()) oss << "## 指令原文\n" << target->utterance.verbatim << "\n\n";
    out_markdown = oss.str();
    return true;
}

} // namespace shuji::mandate
