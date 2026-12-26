#include "db_internal.hpp"
#include "board_lock.hpp"
#include "workspace_filter.hpp"
#include "../common/win_util.hpp"
#include <set>

namespace shuji {

using db_detail::Stmt;
using db_detail::col_text;

// mirrors hub_plan(upsert_task) back to collab-bus/board.json under board.json.lock
void ShujiDb::mirror_task_to_collab_board(const std::string& code, const Json& t) {
    if (WorkspaceIsolation::is_active() && get_env_utf8(L"SHUJI_BOARD_PATH_OVERRIDE").empty()) return;
    auto board_path = resolve_collab_board_path();
    if (!std::filesystem::exists(board_path)) return;
    BoardFileLock flk(board_path);
    Json board = Json::parse_or_null(read_text_file(board_path, 8 * 1024 * 1024));
    if (!board.is_object()) return;
    if (!board.at_or_null("tasks").is_array()) board["tasks"] = Json::array();

    std::string seat_id = t.get_str("seat_id", "pm");
    std::string linked_cid;
    {
        Stmt qs(db_, "SELECT primary_session_id, session_id FROM seats WHERE id=? LIMIT 1;");
        qs.bind_text(1, seat_id);
        if (qs && sqlite3_step(qs.s) == SQLITE_ROW) {
            linked_cid = col_text(qs.s, 0);
            if (linked_cid.empty()) linked_cid = col_text(qs.s, 1);
        }
    }

    std::string raw_st = to_lower_ascii(t.get_str("status", "in_progress"));
    std::string board_st = (raw_st == "running") ? "in_progress" : raw_st;
    std::string iso = now_iso8601();

    auto& tasks = board["tasks"].as_array();
    bool found = false;
    for (auto& row : tasks) {
        if (row.get_str("id") == code) {
            found = true;
            if (!t.get_str("label").empty()) row["title"] = t.get_str("label");
            row["status"] = board_st;
            row["seat_id"] = seat_id;
            if (!linked_cid.empty()) row["linkedConversationId"] = linked_cid;
            if (!t.get_str("worktree_path").empty()) row["workspace"] = t.get_str("worktree_path");
            if (t.at_or_null("deps").is_array()) row["deps"] = t.at_or_null("deps");
            row["updatedAt"] = iso;
            row["source"] = "shuji";
            break;
        }
    }
    if (!found) {
        Json row = Json::object();
        row["id"] = code;
        row["title"] = t.get_str("label", code);
        row["status"] = board_st;
        row["priority"] = t.get_str("priority", "P1");
        row["seat_id"] = seat_id;
        if (!linked_cid.empty()) row["linkedConversationId"] = linked_cid;
        row["workspace"] = t.get_str("worktree_path");
        row["deps"] = t.at_or_null("deps").is_array() ? t.at_or_null("deps") : Json::array();
        row["createdAt"] = iso;
        row["updatedAt"] = iso;
        row["source"] = "shuji";
        tasks.push_back(std::move(row));
    }
    board["revision"] = board.get_int("revision", 0) + 1;
    write_text_file(board_path, board.dump() + "\n");
}

Json ShujiDb::upsert_task(const Json& t) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    std::string code = t.get_str("code");
    if (code.empty()) code = "T-" + generate_uuid_v4().substr(0, 4);
    std::string src = t.get_str("source", "shuji");
    Stmt st(db_, R"SQL(
        INSERT INTO tasks_dag(code,seat_id,label,x,y,mode,is_binary,deps_json,required_caps_json,worktree_path,tree_hash,status,updated_ms,source)
        VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?)
        ON CONFLICT(code) DO UPDATE SET
            seat_id=excluded.seat_id,
            label=excluded.label,
            mode=excluded.mode,
            deps_json=excluded.deps_json,
            required_caps_json=excluded.required_caps_json,
            worktree_path=excluded.worktree_path,
            tree_hash=excluded.tree_hash,
            status=excluded.status,
            updated_ms=excluded.updated_ms,
            source=excluded.source;
    )SQL");
    st.bind_text(1, code);
    st.bind_text(2, t.get_str("seat_id", "core"));
    st.bind_text(3, t.get_str("label", code));
    st.bind_int(4, t.get_int("x", 150));
    st.bind_int(5, t.get_int("y", 120));
    st.bind_text(6, t.get_str("mode", "live"));
    st.bind_int(7, t.get_bool("is_binary", false) ? 1 : 0);
    st.bind_text(8, t.at_or_null("deps").is_array() ? t.at_or_null("deps").dump() : "[]");
    st.bind_text(9, t.at_or_null("required_caps").is_array() ? t.at_or_null("required_caps").dump() : "[]");
    st.bind_text(10, t.get_str("worktree_path"));
    st.bind_text(11, t.get_str("tree_hash"));
    st.bind_text(12, t.get_str("status", "in_progress"));
    st.bind_int(13, now);
    st.bind_text(14, src);
    sqlite3_step(st.s);

    if (t.get_bool("sync_board", true)) {
        mirror_task_to_collab_board(code, t);
    }

    Json res = Json::object();
    res["ok"] = true;
    res["code"] = code;
    res["source"] = src;
    return res;
}

// NEVER deletes source='shuji' tasks, NEVER truncates to 8, NEVER fabricates fake index deps!
void ShujiDb::sync_collab_tasks_to_dag(const Json& collab_tasks) {
    if (!collab_tasks.is_array()) return;
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();

    static constexpr int kAnchors[8][2] = {
        { 68, 54 }, { 216, 62 }, { 64, 134 }, { 198, 146 },
        { 134, 198 }, { 266, 114 }, { 140, 96 }, { 246, 186 }
    };

    exec_sql("BEGIN TRANSACTION;");
    std::set<std::string> active_codes;
    const auto& arr = collab_tasks.as_array();
    for (size_t i = 0; i < arr.size(); ++i) {
        const auto& t = arr[i];
        std::string code = t.get_str("code");
        if (code.empty()) continue;
        active_codes.insert(code);

        // If this task was created via hub_plan (source='shuji'), update status/deps without downgrading source!
        std::string cur_source = "collab-bus";
        std::string cur_deps_str;
        {
            Stmt q(db_, "SELECT source, deps_json FROM tasks_dag WHERE code=? LIMIT 1;");
            q.bind_text(1, code);
            if (q && sqlite3_step(q.s) == SQLITE_ROW) {
                cur_source = col_text(q.s, 0);
                cur_deps_str = col_text(q.s, 1);
            }
        }

        Json deps = t.at_or_null("deps").is_array() ? t.at_or_null("deps") : Json::array();
        std::string deps_str = (cur_source == "shuji" && deps.as_array().empty() && !cur_deps_str.empty())
            ? cur_deps_str
            : deps.dump();
        std::string seat = t.get_str("seat_id", "pm");
        std::string mode = t.get_str("mode", "live");
        int ax = kAnchors[i % 8][0];
        int ay = kAnchors[i % 8][1];

        Stmt st(db_, R"SQL(
            INSERT INTO tasks_dag(code,seat_id,label,x,y,mode,is_binary,deps_json,required_caps_json,worktree_path,rework_count,tree_hash,status,updated_ms,source)
            VALUES(?,?,?,?,?,?,?,?,'[]',?,0,'',?,?,?)
            ON CONFLICT(code) DO UPDATE SET
                seat_id=excluded.seat_id,
                label=excluded.label,
                mode=excluded.mode,
                deps_json=excluded.deps_json,
                worktree_path=CASE WHEN excluded.worktree_path!='' THEN excluded.worktree_path ELSE tasks_dag.worktree_path END,
                status=excluded.status,
                updated_ms=excluded.updated_ms;
        )SQL");
        st.bind_text(1, code);
        st.bind_text(2, seat);
        st.bind_text(3, t.get_str("label", code));
        st.bind_int(4, ax);
        st.bind_int(5, ay);
        st.bind_text(6, mode);
        st.bind_int(7, (seat == "core" && mode == "warm") ? 1 : 0);
        st.bind_text(8, deps_str);
        st.bind_text(9, t.get_str("worktree_path"));
        st.bind_text(10, t.get_str("status", "in_progress"));
        st.bind_int(11, now);
        st.bind_text(12, cur_source == "shuji" ? "shuji" : "collab-bus");
        sqlite3_step(st.s);
    }

    // Remove ONLY stale 'collab-bus' rows that disappeared or completed on board.json (NEVER touch source='shuji'!)
    std::vector<std::string> stale;
    {
        Stmt q(db_, "SELECT code FROM tasks_dag WHERE source='collab-bus';");
        while (q && sqlite3_step(q.s) == SQLITE_ROW) {
            std::string c = col_text(q.s, 0);
            if (!active_codes.count(c)) stale.push_back(c);
        }
    }
    for (const auto& c : stale) {
        Stmt del(db_, "DELETE FROM tasks_dag WHERE code=? AND source='collab-bus';");
        del.bind_text(1, c);
        sqlite3_step(del.s);
    }
    exec_sql("COMMIT;");
}

Json ShujiDb::pull_for_seat(const std::string& seat_id) {
    std::lock_guard<std::mutex> lk(mu_);
    Json out = Json::object();
    out["ok"] = true;
    out["seat_id"] = seat_id;
    out["role_charter_md"] = read_text_file(state_dir_ / L"roles" / (utf8_to_wide(seat_id) + L".md"));

    Json tasks = Json::array();
    {
        Stmt st(db_, "SELECT code,seat_id,label,mode,deps_json,required_caps_json,worktree_path,rework_count,tree_hash,status,source FROM tasks_dag WHERE seat_id=? OR ?='all' ORDER BY updated_ms DESC;");
        st.bind_text(1, seat_id); st.bind_text(2, seat_id);
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json d = Json::object();
            d["code"] = col_text(st.s, 0);
            d["seat_id"] = col_text(st.s, 1);
            d["label"] = col_text(st.s, 2);
            d["mode"] = col_text(st.s, 3);
            d["deps"] = Json::parse_or_null(col_text(st.s, 4));
            d["required_caps"] = Json::parse_or_null(col_text(st.s, 5));
            d["worktree_path"] = col_text(st.s, 6);
            d["rework_count"] = sqlite3_column_int(st.s, 7);
            d["tree_hash"] = col_text(st.s, 8);
            d["status"] = col_text(st.s, 9);
            d["source"] = col_text(st.s, 10);
            tasks.push_back(std::move(d));
        }
    }
    out["tasks"] = std::move(tasks);

    {
        Stmt st(db_, "SELECT id,from_engine,to_engine,worktree_path,sha256,ctx_vault_ref,summary_md,created_ms FROM handoffs WHERE seat_id=? ORDER BY created_ms DESC LIMIT 1;");
        st.bind_text(1, seat_id);
        if (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json h = Json::object();
            h["id"] = col_text(st.s, 0);
            h["from_engine"] = col_text(st.s, 1);
            h["to_engine"] = col_text(st.s, 2);
            h["worktree_path"] = col_text(st.s, 3);
            h["sha256"] = col_text(st.s, 4);
            h["ctx_vault_ref"] = col_text(st.s, 5);
            h["summary_md"] = col_text(st.s, 6);
            h["created_ms"] = sqlite3_column_int64(st.s, 7);
            out["latest_handoff"] = std::move(h);
        }
    }

    Json locks = Json::array();
    {
        Stmt st(db_, "SELECT lock_key,domain_asset,shot_or_step,take_version,cost_points,status FROM spend_locks WHERE seat_id=? OR ?='all';");
        st.bind_text(1, seat_id); st.bind_text(2, seat_id);
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json l = Json::object();
            l["lock_key"] = col_text(st.s, 0);
            l["domain_asset"] = col_text(st.s, 1);
            l["shot_or_step"] = col_text(st.s, 2);
            l["take_version"] = col_text(st.s, 3);
            l["cost_points"] = sqlite3_column_double(st.s, 4);
            l["status"] = col_text(st.s, 5);
            locks.push_back(std::move(l));
        }
    }
    out["spend_locks"] = std::move(locks);
    return out;
}

Json ShujiDb::record_handoff(const std::string& seat_id, const std::string& thread_id,
                             const std::string& from_engine, const std::string& to_engine,
                             const std::string& worktree_path, const std::string& sha256,
                             const std::string& ctx_vault_ref, const std::string& summary_md) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    std::string hid = "ho_" + seat_id + "_" + std::to_string(now);
    {
        Stmt st(db_, "INSERT INTO handoffs(id,seat_id,thread_id,from_engine,to_engine,worktree_path,sha256,ctx_vault_ref,summary_md,created_ms) VALUES(?,?,?,?,?,?,?,?,?,?);");
        st.bind_text(1, hid); st.bind_text(2, seat_id); st.bind_text(3, thread_id);
        st.bind_text(4, from_engine); st.bind_text(5, to_engine);
        st.bind_text(6, worktree_path); st.bind_text(7, sha256);
        st.bind_text(8, ctx_vault_ref); st.bind_text(9, summary_md);
        st.bind_int(10, now);
        sqlite3_step(st.s);
    }
    std::string md = "# HandoffCard " + hid + "\n"
        "- **Seat**: `" + seat_id + "`\n"
        "- **Route**: `" + from_engine + "` -> `" + to_engine + "`\n"
        "- **Worktree / Dir**: `" + worktree_path + "`\n"
        "- **SHA-256**: `" + sha256 + "`\n"
        "- **ctx_vault**: `" + ctx_vault_ref + "`\n"
        "- **Time**: `" + now_iso8601() + "`\n\n## Summary\n" + summary_md + "\n";
    auto md_path = state_dir_ / L"handoffs" / (utf8_to_wide(hid) + L".md");
    write_text_file(md_path, md);

    Json res = Json::object();
    res["ok"] = true;
    res["handoff_id"] = hid;
    res["md_path"] = wide_to_utf8(md_path.wstring());
    return res;
}

Json ShujiDb::increment_rework(const std::string& task_code) {
    std::lock_guard<std::mutex> lk(mu_);
    int count = 0;
    {
        Stmt st(db_, "UPDATE tasks_dag SET rework_count = rework_count + 1, updated_ms=? WHERE code=?;");
        st.bind_int(1, now_epoch_ms()); st.bind_text(2, task_code); sqlite3_step(st.s);
    }
    {
        Stmt q(db_, "SELECT rework_count FROM tasks_dag WHERE code=?;");
        q.bind_text(1, task_code);
        if (q && sqlite3_step(q.s) == SQLITE_ROW) count = sqlite3_column_int(q.s, 0);
    }
    Json res = Json::object();
    res["ok"] = true; res["code"] = task_code; res["rework_count"] = count; res["circuit_open"] = (count >= 2);
    return res;
}

Json ShujiDb::acquire_spend_lock(const std::string& domain_asset, const std::string& shot_or_step,
                                 const std::string& take_version, double cost_points,
                                 const std::string& seat_id) {
    std::lock_guard<std::mutex> lk(mu_);
    std::string key = domain_asset + ":" + shot_or_step + ":" + take_version;
    Json res = Json::object();
    res["lock_key"] = key;
    Stmt st(db_, "INSERT OR IGNORE INTO spend_locks(lock_key,domain_asset,shot_or_step,take_version,cost_points,seat_id,status,created_ms) VALUES(?,?,?,?,?,?,'LOCKED',?);");
    st.bind_text(1, key); st.bind_text(2, domain_asset); st.bind_text(3, shot_or_step);
    st.bind_text(4, take_version); st.bind_double(5, cost_points); st.bind_text(6, seat_id);
    st.bind_int(7, now_epoch_ms());
    sqlite3_step(st.s);
    bool acquired = (sqlite3_changes(db_) > 0);
    res["ok"] = acquired; res["acquired"] = acquired;
    if (!acquired) {
        res["reason"] = "SPEND_LOCK_ALREADY_HELD";
        res["message"] = "防重扣点锁已命中：该版次已登记扣点，拒绝重复扣减。";
    }
    return res;
}

bool ShujiDb::has_spend_lock(const std::string& lock_key_or_asset) {
    if (lock_key_or_asset.empty()) return false;
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "SELECT COUNT(*) FROM spend_locks WHERE lock_key=? OR domain_asset=?;");
    st.bind_text(1, lock_key_or_asset);
    st.bind_text(2, lock_key_or_asset);
    return (st && sqlite3_step(st.s) == SQLITE_ROW && sqlite3_column_int(st.s, 0) > 0);
}

Json ShujiDb::list_spend_locks() {
    std::lock_guard<std::mutex> lk(mu_);
    Json arr = Json::array();
    Stmt st(db_, "SELECT lock_key,domain_asset,shot_or_step,take_version,cost_points,seat_id,status,created_ms FROM spend_locks ORDER BY created_ms DESC;");
    while (st && sqlite3_step(st.s) == SQLITE_ROW) {
        Json l = Json::object();
        l["lock_key"] = col_text(st.s, 0); l["domain_asset"] = col_text(st.s, 1);
        l["shot_or_step"] = col_text(st.s, 2); l["take_version"] = col_text(st.s, 3);
        l["cost_points"] = sqlite3_column_double(st.s, 4); l["seat_id"] = col_text(st.s, 5);
        l["status"] = col_text(st.s, 6); l["created_ms"] = sqlite3_column_int64(st.s, 7);
        arr.push_back(std::move(l));
    }
    return arr;
}

void ShujiDb::record_gate_ticket(const std::string& tree_hash, const std::string& repo_path,
                                 bool passed, const Json& report) {
    if (tree_hash.empty()) return;
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "INSERT OR REPLACE INTO gate_tickets(tree_hash,repo_path,passed,report_json,created_ms) VALUES(?,?,?,?,?);");
    st.bind_text(1, tree_hash);
    st.bind_text(2, repo_path);
    st.bind_int(3, passed ? 1 : 0);
    st.bind_text(4, report.dump());
    st.bind_int(5, now_epoch_ms());
    sqlite3_step(st.s);
}

bool ShujiDb::has_green_gate_ticket(const std::string& tree_hash) {
    if (tree_hash.empty()) return false;
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "SELECT passed FROM gate_tickets WHERE tree_hash=? LIMIT 1;");
    st.bind_text(1, tree_hash);
    return (st && sqlite3_step(st.s) == SQLITE_ROW && sqlite3_column_int(st.s, 0) != 0);
}

Json ShujiDb::record_decision(int tier, const std::string& title, const std::string& meta,
                              const std::string& status, const std::string& revert_point,
                              const std::string& repo_path) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    std::string id = "dec_" + std::to_string(now);
    Stmt st(db_, "INSERT INTO decisions(id,tier,title,meta,status,revert_point,repo_path,reverted,created_ms) VALUES(?,?,?,?,?,?,?,0,?);");
    st.bind_text(1, id); st.bind_int(2, tier); st.bind_text(3, title);
    st.bind_text(4, meta); st.bind_text(5, status);
    st.bind_text(6, revert_point); st.bind_text(7, repo_path); st.bind_int(8, now);
    sqlite3_step(st.s);
    Json res = Json::object();
    res["ok"] = true; res["id"] = id;
    return res;
}

Json ShujiDb::mark_decision_reverted(const std::string& decision_id, bool reverted) {
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "UPDATE decisions SET reverted=?, status=? WHERE id=?;");
    st.bind_int(1, reverted ? 1 : 0);
    st.bind_text(2, reverted ? "已撤回" : "git revert");
    st.bind_text(3, decision_id);
    sqlite3_step(st.s);
    Json res = Json::object();
    res["ok"] = (sqlite3_changes(db_) > 0); res["id"] = decision_id; res["reverted"] = reverted;
    return res;
}

Json ShujiDb::get_decision(const std::string& decision_id) {
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "SELECT id,tier,title,meta,status,revert_point,repo_path,reverted FROM decisions WHERE id=?;");
    st.bind_text(1, decision_id);
    if (st && sqlite3_step(st.s) == SQLITE_ROW) {
        Json d = Json::object();
        d["ok"] = true; d["id"] = col_text(st.s, 0); d["tier"] = sqlite3_column_int(st.s, 1);
        d["title"] = col_text(st.s, 2); d["meta"] = col_text(st.s, 3); d["status"] = col_text(st.s, 4);
        d["revert_point"] = col_text(st.s, 5); d["repo_path"] = col_text(st.s, 6);
        d["reverted"] = sqlite3_column_int(st.s, 7) != 0;
        return d;
    }
    Json e = Json::object(); e["ok"] = false; e["error"] = "decision not found";
    return e;
}

Json ShujiDb::enqueue_mobile_push(const std::string& kind, const std::string& title,
                                  const std::string& summary, const Json& payload) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    Stmt st(db_, "INSERT INTO mobile_push_events(kind,title,summary,payload_json,acked_by_json,created_ms) VALUES(?,?,?,?,'[]',?);");
    st.bind_text(1, kind); st.bind_text(2, title); st.bind_text(3, summary);
    st.bind_text(4, payload.dump()); st.bind_int(5, now);
    sqlite3_step(st.s);
    int64_t eid = sqlite3_last_insert_rowid(db_);
    Json out = Json::object();
    out["ok"] = true; out["event_id"] = eid; out["created_ms"] = now;
    return out;
}

Json ShujiDb::poll_mobile_pushes(int64_t since_id, const std::string& dev_id) {
    std::lock_guard<std::mutex> lk(mu_);
    Json arr = Json::array();
    int64_t max_id = since_id;
    Stmt st(db_, "SELECT id,kind,title,summary,payload_json,acked_by_json,created_ms FROM mobile_push_events WHERE id > ? ORDER BY id ASC LIMIT 64;");
    st.bind_int(1, since_id);
    while (st && sqlite3_step(st.s) == SQLITE_ROW) {
        int64_t eid = sqlite3_column_int64(st.s, 0);
        if (eid > max_id) max_id = eid;
        Json acks = Json::parse_or_null(col_text(st.s, 5));
        bool acked = false;
        if (!dev_id.empty() && acks.is_array()) {
            for (const auto& a : acks.as_array()) if (a.as_string() == dev_id) acked = true;
        }
        if (acked) continue;
        Json ev = Json::object();
        ev["event_id"] = eid;
        ev["kind"] = col_text(st.s, 1);
        ev["title"] = col_text(st.s, 2);
        ev["summary"] = col_text(st.s, 3);
        ev["payload"] = Json::parse_or_null(col_text(st.s, 4));
        ev["created_ms"] = sqlite3_column_int64(st.s, 6);
        arr.push_back(std::move(ev));
    }
    Json out = Json::object();
    out["ok"] = true;
    out["latest_event_id"] = max_id;
    out["events"] = std::move(arr);
    return out;
}

Json ShujiDb::ack_mobile_push(int64_t event_id, const std::string& dev_id) {
    std::lock_guard<std::mutex> lk(mu_);
    Json acks = Json::array();
    {
        Stmt q(db_, "SELECT acked_by_json FROM mobile_push_events WHERE id=?;");
        q.bind_int(1, event_id);
        if (q && sqlite3_step(q.s) == SQLITE_ROW) acks = Json::parse_or_null(col_text(q.s, 0));
    }
    if (!acks.is_array()) acks = Json::array();
    bool has = false;
    for (const auto& a : acks.as_array()) if (a.as_string() == dev_id) has = true;
    if (!has && !dev_id.empty()) acks.push_back(dev_id);

    Stmt u(db_, "UPDATE mobile_push_events SET acked_by_json=? WHERE id=?;");
    u.bind_text(1, acks.dump());
    u.bind_int(2, event_id);
    sqlite3_step(u.s);
    Json out = Json::object();
    out["ok"] = true; out["event_id"] = event_id;
    return out;
}

} // namespace shuji
