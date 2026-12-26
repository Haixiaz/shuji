#include "db_internal.hpp"
#include "workspace_filter.hpp"
#include "guard_hook.hpp"
#include "../common/win_util.hpp"
#include <algorithm>

namespace shuji {

using db_detail::Stmt;
using db_detail::col_text;

std::string ShujiDb::get_pm_primary_session_id() {
    if (WorkspaceIsolation::is_active()) return "";
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "SELECT primary_session_id, session_id FROM seats WHERE id='pm' LIMIT 1;");
    if (st && sqlite3_step(st.s) == SQLITE_ROW) {
        std::string p = col_text(st.s, 0);
        if (!p.empty()) return p;
        std::string s = col_text(st.s, 1);
        if (!s.empty()) return s;
    }
    return "";
}

Json ShujiDb::get_seat_info(const std::string& seat_or_thread_id) {
    std::lock_guard<std::mutex> lk(mu_);
    Json s = Json::object();
    Stmt st(db_, "SELECT id,ws_id,name,engine,short_eng,quota_pct,session_id,capabilities_json,failover_json,engine_off,platform,repo_path,primary_session_id,active_worker_session_id,quota_7d_pct FROM seats WHERE id=? LIMIT 1;");
    st.bind_text(1, seat_or_thread_id);
    if (st && sqlite3_step(st.s) == SQLITE_ROW) {
        s["ok"] = true;
        s["id"] = col_text(st.s, 0);
        s["ws_id"] = col_text(st.s, 1);
        s["name"] = col_text(st.s, 2);
        s["engine"] = col_text(st.s, 3);
        s["short_eng"] = col_text(st.s, 4);
        s["quota_pct"] = sqlite3_column_int(st.s, 5);
        s["session_id"] = col_text(st.s, 6);
        s["capabilities"] = Json::parse_or_null(col_text(st.s, 7));
        s["failover"] = Json::parse_or_null(col_text(st.s, 8));
        s["engine_off"] = sqlite3_column_int(st.s, 9) != 0;
        s["platform"] = col_text(st.s, 10);
        s["repo_path"] = col_text(st.s, 11);
        s["primary_session_id"] = col_text(st.s, 12);
        s["active_worker_session_id"] = col_text(st.s, 13);
        s["quota_7d_pct"] = sqlite3_column_int(st.s, 14);
        return s;
    }
    s["ok"] = false;
    return s;
}

std::vector<Json> ShujiDb::list_bound_seats() {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<Json> out;
    Stmt st(db_, "SELECT id,name,platform,session_id,repo_path,short_eng,primary_session_id,active_worker_session_id FROM seats WHERE session_id != '' OR primary_session_id != '' ORDER BY rowid ASC;");
    while (st && sqlite3_step(st.s) == SQLITE_ROW) {
        Json s = Json::object();
        s["id"] = col_text(st.s, 0);
        s["name"] = col_text(st.s, 1);
        s["platform"] = col_text(st.s, 2);
        s["session_id"] = col_text(st.s, 3);
        s["repo_path"] = col_text(st.s, 4);
        s["short_eng"] = col_text(st.s, 5);
        s["primary_session_id"] = col_text(st.s, 6);
        s["active_worker_session_id"] = col_text(st.s, 7);
        out.push_back(std::move(s));
    }
    return out;
}

// supports resolving seat_id by session_id / primary_session_id / active_worker_session_id!
Json ShujiDb::heartbeat_seat(const std::string& seat_id, const std::string& session_id,
                             const std::string& engine, bool pinned, int quota_pct) {
    auto cv = GuardHook::check_claude_wall("heartbeat", seat_id + " " + engine);
    if (!cv.allowed) { Json e = cv.to_json(); e["ok"] = false; return e; }
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();

    std::string target_id = seat_id;
    if (target_id.empty() && !session_id.empty()) {
        Stmt find_s(db_, "SELECT id FROM seats WHERE primary_session_id=? OR session_id=? OR active_worker_session_id=? LIMIT 1;");
        find_s.bind_text(1, session_id);
        find_s.bind_text(2, session_id);
        find_s.bind_text(3, session_id);
        if (find_s && sqlite3_step(find_s.s) == SQLITE_ROW) {
            target_id = col_text(find_s.s, 0);
        }
    }

    Json res = Json::object();
    if (target_id.empty()) {
        res["ok"] = false;
        res["error"] = "SEAT_NOT_FOUND_FOR_SESSION";
        return res;
    }

    bool keep_old = false;
    {
        Stmt q(db_, "SELECT pinned, primary_session_id, session_id FROM seats WHERE id=?;");
        q.bind_text(1, target_id);
        if (q && sqlite3_step(q.s) == SQLITE_ROW) {
            bool old_pinned = sqlite3_column_int(q.s, 0) != 0;
            std::string old_prim = col_text(q.s, 1);
            std::string old_sid = old_prim.empty() ? col_text(q.s, 2) : old_prim;
            if (old_pinned && !pinned && !old_sid.empty() && !session_id.empty() && old_sid != session_id) {
                keep_old = true;
            }
        }
    }

    if (keep_old || session_id.empty()) {
        // Still refresh heartbeat_ms (and active_worker_session_id if unpinned worker)!
        Stmt st(db_,
            "UPDATE seats SET heartbeat_ms=?, "
            "active_worker_session_id=CASE WHEN ?!='' AND ?!=primary_session_id THEN ? ELSE active_worker_session_id END, "
            "quota_pct=CASE WHEN ?>=0 THEN ? ELSE quota_pct END WHERE id=?;");
        st.bind_int(1, now);
        st.bind_text(2, session_id);
        st.bind_text(3, session_id);
        st.bind_text(4, session_id);
        st.bind_int(5, quota_pct);
        st.bind_int(6, quota_pct);
        st.bind_text(7, target_id);
        sqlite3_step(st.s);
    } else {
        Stmt st(db_,
            "UPDATE seats SET session_id=?, primary_session_id=?, "
            "engine=CASE WHEN ?!='' THEN ? ELSE engine END, pinned=?, "
            "quota_pct=CASE WHEN ?>=0 THEN ? ELSE quota_pct END, "
            "warn=CASE WHEN ?>=85 THEN 1 WHEN ?>=0 THEN 0 ELSE warn END, heartbeat_ms=? WHERE id=?;");
        st.bind_text(1, session_id);
        st.bind_text(2, session_id);
        st.bind_text(3, engine);
        st.bind_text(4, engine);
        st.bind_int(5, pinned ? 1 : 0);
        st.bind_int(6, quota_pct);
        st.bind_int(7, quota_pct);
        st.bind_int(8, quota_pct);
        st.bind_int(9, quota_pct);
        st.bind_int(10, now);
        st.bind_text(11, target_id);
        sqlite3_step(st.s);
    }

    res["ok"] = (sqlite3_changes(db_) > 0);
    res["seat_id"] = target_id;
    res["kept_pinned"] = keep_old;
    res["heartbeat_ms"] = now;
    return res;
}

// attaches worker session to active_worker_session_id while preserving primary_session_id!
Json ShujiDb::attach_worker_session(const std::string& seat_id, const std::string& worker_sid,
                                    const std::string& engine_label, int quota_pct) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    Stmt st(db_,
        "UPDATE seats SET active_worker_session_id=?, "
        "engine=CASE WHEN ?!='' THEN ? ELSE engine END, "
        "quota_pct=CASE WHEN ?>=0 THEN ? ELSE quota_pct END, "
        "dot='live', heartbeat_ms=? WHERE id=?;");
    st.bind_text(1, worker_sid);
    st.bind_text(2, engine_label);
    st.bind_text(3, engine_label);
    st.bind_int(4, quota_pct);
    st.bind_int(5, quota_pct);
    st.bind_int(6, now);
    st.bind_text(7, seat_id);
    sqlite3_step(st.s);

    Json res = Json::object();
    res["ok"] = (sqlite3_changes(db_) > 0);
    res["seat_id"] = seat_id;
    res["active_worker_session_id"] = worker_sid;
    return res;
}

Json ShujiDb::complete_worker_handback(const std::string& seat_id) {
    std::lock_guard<std::mutex> lk(mu_);
    std::string prev_worker;
    std::string prim;
    {
        Stmt q(db_, "SELECT active_worker_session_id, primary_session_id FROM seats WHERE id=?;");
        q.bind_text(1, seat_id);
        if (q && sqlite3_step(q.s) == SQLITE_ROW) {
            prev_worker = col_text(q.s, 0);
            prim = col_text(q.s, 1);
        }
    }
    Stmt st(db_, "UPDATE seats SET active_worker_session_id='', session_id=CASE WHEN primary_session_id!='' THEN primary_session_id ELSE session_id END, heartbeat_ms=? WHERE id=?;");
    st.bind_int(1, now_epoch_ms());
    st.bind_text(2, seat_id);
    sqlite3_step(st.s);

    Json res = Json::object();
    res["ok"] = true;
    res["seat_id"] = seat_id;
    res["archived_worker_session_id"] = prev_worker;
    res["restored_primary_session_id"] = prim;
    return res;
}

Json ShujiDb::set_engine_off(const std::string& engine_key, bool disabled, bool manual) {
    std::lock_guard<std::mutex> lk(mu_);
    const char* sql = manual
        ? "UPDATE seats SET engine_off=?, manual_engine_off=?, auto_engine_off=CASE WHEN ?=0 THEN 0 ELSE auto_engine_off END, online=?, dot=? WHERE lower(short_eng)=lower(?) OR lower(platform)=lower(?);"
        : "UPDATE seats SET auto_engine_off=?, engine_off=CASE WHEN ?=1 OR manual_engine_off=1 THEN 1 ELSE 0 END, online=CASE WHEN ?=1 OR manual_engine_off=1 THEN 0 ELSE 1 END, dot=CASE WHEN ?=1 OR manual_engine_off=1 THEN 'idle' ELSE 'live' END WHERE lower(short_eng)=lower(?) OR lower(platform)=lower(?);";
    Stmt st(db_, sql);
    int d = disabled ? 1 : 0;
    if (manual) {
        st.bind_int(1, d); st.bind_int(2, d); st.bind_int(3, d);
        st.bind_int(4, disabled ? 0 : 1); st.bind_text(5, disabled ? "idle" : "live");
        st.bind_text(6, engine_key); st.bind_text(7, engine_key);
    } else {
        st.bind_int(1, d); st.bind_int(2, d); st.bind_int(3, d); st.bind_int(4, d);
        st.bind_text(5, engine_key); st.bind_text(6, engine_key);
    }
    sqlite3_step(st.s);
    Json res = Json::object();
    res["ok"] = true; res["engine"] = engine_key; res["disabled"] = disabled; res["manual"] = manual;
    return res;
}

bool ShujiDb::is_engine_manually_off(const std::string& engine_key) {
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "SELECT MAX(manual_engine_off) FROM seats WHERE lower(short_eng)=lower(?) OR lower(platform)=lower(?);");
    st.bind_text(1, engine_key); st.bind_text(2, engine_key);
    return (st && sqlite3_step(st.s) == SQLITE_ROW && sqlite3_column_int(st.s, 0) != 0);
}

bool ShujiDb::is_engine_auto_off(const std::string& engine_key) {
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "SELECT MAX(auto_engine_off) FROM seats WHERE lower(short_eng)=lower(?) OR lower(platform)=lower(?);");
    st.bind_text(1, engine_key); st.bind_text(2, engine_key);
    return (st && sqlite3_step(st.s) == SQLITE_ROW && sqlite3_column_int(st.s, 0) != 0);
}

Json ShujiDb::update_engine_quota(const std::string& engine_key, int quota_pct) {
    std::lock_guard<std::mutex> lk(mu_);
    int q = std::clamp(quota_pct, 0, 100);
    Stmt st(db_, "UPDATE seats SET quota_pct=?, warn=?, dot=CASE WHEN ?>=85 THEN 'warm' ELSE dot END WHERE short_eng=? AND engine_off=0;");
    st.bind_int(1, q); st.bind_int(2, q >= 85 ? 1 : 0); st.bind_int(3, q); st.bind_text(4, engine_key);
    sqlite3_step(st.s);
    Json res = Json::object();
    res["ok"] = true; res["engine"] = engine_key; res["quota_pct"] = q;
    return res;
}

void ShujiDb::update_engine_live_stats(const std::string& engine_key, int quota_5h, int quota_7d,
                                       bool online, double kv_hit_pct, bool exhausted) {
    std::lock_guard<std::mutex> lk(mu_);
    int q5 = std::clamp(quota_5h, 0, 100);
    int q7 = std::clamp(quota_7d, 0, 100);
    int ex = (exhausted || q5 >= 100 || q7 >= 100) ? 1 : 0;
    int warn = (q5 >= 85 || q7 >= 90) ? 1 : 0;
    const char* live_dot = warn ? "warm" : "live";
    Stmt st(db_,
        "UPDATE seats SET quota_pct=?, quota_7d_pct=?, warn=?, auto_engine_off=?, "
        "engine_off=CASE WHEN manual_engine_off=1 OR ?=1 THEN 1 ELSE 0 END, "
        "online=CASE WHEN manual_engine_off=1 OR ?=1 OR ?=0 THEN 0 ELSE 1 END, "
        "dot=CASE WHEN manual_engine_off=1 OR ?=1 OR ?=0 THEN 'idle' ELSE ? END, "
        "kv_hit_pct=CASE WHEN ?>0 THEN ? ELSE kv_hit_pct END WHERE short_eng=? OR platform=?;");
    st.bind_int(1, q5); st.bind_int(2, q7); st.bind_int(3, warn); st.bind_int(4, ex);
    st.bind_int(5, ex); st.bind_int(6, ex); st.bind_int(7, online ? 1 : 0);
    st.bind_int(8, ex); st.bind_int(9, online ? 1 : 0); st.bind_text(10, live_dot);
    st.bind_double(11, kv_hit_pct); st.bind_double(12, kv_hit_pct);
    st.bind_text(13, engine_key); st.bind_text(14, engine_key);
    sqlite3_step(st.s);
}

Json ShujiDb::append_message(const std::string& thread_id, const std::string& role,
                             const std::string& author, const std::string& engine_tag,
                             bool is_relay, const std::string& kind,
                             const Json& paragraphs, const Json& extra) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    std::string hhmm = now_hhmm();
    Stmt st(db_, "INSERT INTO messages(thread_id,role,author,engine_tag,is_relay,kind,paragraphs_json,extra_json,ts_label,created_ms) VALUES(?,?,?,?,?,?,?,?,?,?);");
    st.bind_text(1, thread_id); st.bind_text(2, role); st.bind_text(3, author);
    st.bind_text(4, engine_tag); st.bind_int(5, is_relay ? 1 : 0); st.bind_text(6, kind);
    st.bind_text(7, paragraphs.dump()); st.bind_text(8, extra.dump());
    st.bind_text(9, hhmm); st.bind_int(10, now);
    sqlite3_step(st.s);
    int64_t rowid = sqlite3_last_insert_rowid(db_);

    if (paragraphs.is_array() && !paragraphs.as_array().empty()) {
        std::string preview = paragraphs.as_array()[0].as_string();
        if (preview.size() > 96) {
            size_t n = 96;
            while (n > 0 && (static_cast<unsigned char>(preview[n]) & 0xC0) == 0x80) --n;
            preview = preview.substr(0, n) + "…";
        }
        Stmt ust(db_, "UPDATE threads SET preview=?, updated_ms=? WHERE id=?;");
        ust.bind_text(1, preview); ust.bind_int(2, now); ust.bind_text(3, thread_id);
        sqlite3_step(ust.s);
    }

    Json res = Json::object();
    res["ok"] = true;
    res["message_id"] = rowid;
    res["ts_label"] = hhmm;
    return res;
}

bool ShujiDb::append_message_if_new(const std::string& external_key, const std::string& thread_id,
                                    const std::string& role, const std::string& author,
                                    const std::string& engine_tag, bool is_relay, const std::string& kind,
                                    const Json& paragraphs, const Json& extra,
                                    const std::string& ts_label, int64_t created_ms) {
    std::lock_guard<std::mutex> lk(mu_);
    if (external_key.empty()) return false;
    std::string pjson = paragraphs.dump();
    std::string ejson = extra.dump();
    std::string tsl = ts_label.empty() ? now_hhmm() : ts_label;
    int64_t cms = created_ms > 0 ? created_ms : now_epoch_ms();

    bool exists = false;
    {
        Stmt chk(db_, "SELECT id, length(paragraphs_json), length(extra_json) FROM messages WHERE external_key=? LIMIT 1;");
        chk.bind_text(1, external_key);
        if (chk && sqlite3_step(chk.s) == SQLITE_ROW) {
            exists = true;
            int64_t mid = sqlite3_column_int64(chk.s, 0);
            if (static_cast<int>(pjson.size()) > sqlite3_column_int(chk.s, 1) ||
                static_cast<int>(ejson.size()) > sqlite3_column_int(chk.s, 2)) {
                Stmt upd(db_, "UPDATE messages SET paragraphs_json=?, extra_json=?, ts_label=?, created_ms=? WHERE id=?;");
                upd.bind_text(1, pjson); upd.bind_text(2, ejson); upd.bind_text(3, tsl);
                upd.bind_int(4, cms); upd.bind_int(5, mid);
                sqlite3_step(upd.s);
            }
        }
    }
    bool inserted = false;
    if (!exists) {
        Stmt st(db_, "INSERT OR IGNORE INTO messages(thread_id,role,author,engine_tag,is_relay,kind,paragraphs_json,extra_json,ts_label,created_ms,external_key) VALUES(?,?,?,?,?,?,?,?,?,?,?);");
        st.bind_text(1, thread_id); st.bind_text(2, role); st.bind_text(3, author);
        st.bind_text(4, engine_tag); st.bind_int(5, is_relay ? 1 : 0); st.bind_text(6, kind);
        st.bind_text(7, pjson); st.bind_text(8, ejson); st.bind_text(9, tsl);
        st.bind_int(10, cms); st.bind_text(11, external_key);
        sqlite3_step(st.s);
        inserted = (sqlite3_changes(db_) > 0);
    }
    if (paragraphs.is_array() && !paragraphs.as_array().empty()) {
        std::string preview = paragraphs.as_array()[0].as_string();
        if (preview.size() > 96) {
            size_t n = 96;
            while (n > 0 && (static_cast<unsigned char>(preview[n]) & 0xC0) == 0x80) --n;
            preview = preview.substr(0, n) + "…";
        }
        Stmt ust(db_, "UPDATE threads SET preview=?, updated_ms=? WHERE id=? AND updated_ms<=?;");
        ust.bind_text(1, preview); ust.bind_int(2, cms); ust.bind_text(3, thread_id); ust.bind_int(4, cms);
        sqlite3_step(ust.s);
    }
    return inserted;
}

void ShujiDb::purge_demo_stubs_if_synced(const std::string& thread_id) {
    std::lock_guard<std::mutex> lk(mu_);
    int synced_cnt = 0;
    {
        Stmt q(db_, "SELECT COUNT(*) FROM messages WHERE thread_id=? AND external_key != '';");
        q.bind_text(1, thread_id);
        if (q && sqlite3_step(q.s) == SQLITE_ROW) synced_cnt = sqlite3_column_int(q.s, 0);
    }
    if (synced_cnt <= 0) return;
    {
        Stmt del(db_,
            "DELETE FROM messages WHERE thread_id=? AND external_key='' AND kind='text' "
            "AND extra_json NOT LIKE '%shotReview%' AND extra_json NOT LIKE '%imagePath%' "
            "AND ts_label IN ('18:14','18:15','17:30','17:31','17:12','16:50','16:54','17:42','17:46');");
        del.bind_text(1, thread_id);
        sqlite3_step(del.s);
    }
    {
        Stmt del_rem(db_, "DELETE FROM messages WHERE thread_id=? AND external_key LIKE 'dsh:%' AND paragraphs_json LIKE '%<system-reminder>%';");
        del_rem.bind_text(1, thread_id);
        sqlite3_step(del_rem.s);
    }
    {
        Stmt lp(db_, "SELECT paragraphs_json, created_ms FROM messages WHERE thread_id=? ORDER BY created_ms DESC, id DESC LIMIT 1;");
        lp.bind_text(1, thread_id);
        if (lp && sqlite3_step(lp.s) == SQLITE_ROW) {
            Json pj = Json::parse_or_null(col_text(lp.s, 0));
            int64_t lms = sqlite3_column_int64(lp.s, 1);
            if (pj.is_array() && !pj.as_array().empty()) {
                std::string prev = GuardHook::sanitize_claude_label(pj.as_array()[0].as_string());
                for (char& ch : prev) if (ch == '\r' || ch == '\n' || ch == '\t') ch = ' ';
                if (prev.size() > 96) {
                    size_t n = 96;
                    while (n > 0 && (static_cast<unsigned char>(prev[n]) & 0xC0) == 0x80) --n;
                    prev = prev.substr(0, n) + "…";
                }
                Stmt u(db_, "UPDATE threads SET preview=?, updated_ms=? WHERE id=?;");
                u.bind_text(1, prev); u.bind_int(2, lms > 0 ? lms : now_epoch_ms()); u.bind_text(3, thread_id);
                sqlite3_step(u.s);
            }
        }
    }
}

Json ShujiDb::set_shot_cut(const std::string& thread_id, const std::string& cut_choice) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    Stmt st(db_, "UPDATE threads SET selected_cut=?, updated_ms=? WHERE id=?;");
    st.bind_text(1, cut_choice); st.bind_int(2, now); st.bind_text(3, thread_id);
    sqlite3_step(st.s);
    Json res = Json::object();
    res["ok"] = true;
    res["cut"] = cut_choice;
    return res;
}

Json ShujiDb::update_thread_vault_ref(const std::string& thread_id, const std::string& vault_ref) {
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "UPDATE threads SET vault_ref=? WHERE id=?;");
    st.bind_text(1, vault_ref);
    st.bind_text(2, thread_id);
    sqlite3_step(st.s);
    Json r = Json::object();
    r["ok"] = true;
    return r;
}

Json ShujiDb::enqueue_queued_message(const std::string& thread_id, const std::string& prompt, const std::string& exec_mode) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    Stmt st(db_, "INSERT INTO queued_messages(thread_id,prompt,exec_mode,created_ms) VALUES(?,?,?,?);");
    st.bind_text(1, thread_id);
    st.bind_text(2, prompt);
    st.bind_text(3, exec_mode.empty() ? "Auto" : exec_mode);
    st.bind_int(4, now);
    sqlite3_step(st.s);
    int64_t qid = sqlite3_last_insert_rowid(db_);
    int cnt = 0;
    {
        Stmt c(db_, "SELECT COUNT(*) FROM queued_messages WHERE thread_id=?;");
        c.bind_text(1, thread_id);
        if (c && sqlite3_step(c.s) == SQLITE_ROW) cnt = sqlite3_column_int(c.s, 0);
    }
    Json out = Json::object();
    out["ok"] = true;
    out["queue_id"] = qid;
    out["thread_id"] = thread_id;
    out["queued_count"] = cnt;
    return out;
}

std::vector<Json> ShujiDb::pop_queued_messages(const std::string& thread_id) {
    std::lock_guard<std::mutex> lk(mu_);
    std::vector<Json> out;
    {
        Stmt st(db_, "SELECT id,thread_id,prompt,exec_mode,created_ms FROM queued_messages WHERE thread_id=? ORDER BY id ASC;");
        st.bind_text(1, thread_id);
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json q = Json::object();
            q["id"] = sqlite3_column_int64(st.s, 0);
            q["thread_id"] = col_text(st.s, 1);
            q["prompt"] = col_text(st.s, 2);
            q["exec_mode"] = col_text(st.s, 3);
            q["created_ms"] = sqlite3_column_int64(st.s, 4);
            out.push_back(std::move(q));
        }
    }
    if (!out.empty()) {
        Stmt del(db_, "DELETE FROM queued_messages WHERE thread_id=?;");
        del.bind_text(1, thread_id); sqlite3_step(del.s);
    }
    return out;
}

Json ShujiDb::list_queued_messages(const std::string& thread_id) {
    std::lock_guard<std::mutex> lk(mu_);
    Json arr = Json::array();
    const char* sql = thread_id.empty()
        ? "SELECT id,thread_id,prompt,exec_mode,created_ms FROM queued_messages ORDER BY id ASC LIMIT 32;"
        : "SELECT id,thread_id,prompt,exec_mode,created_ms FROM queued_messages WHERE thread_id=? ORDER BY id ASC LIMIT 32;";
    Stmt st(db_, sql);
    if (!thread_id.empty()) st.bind_text(1, thread_id);
    while (st && sqlite3_step(st.s) == SQLITE_ROW) {
        Json q = Json::object();
        q["id"] = sqlite3_column_int64(st.s, 0);
        q["thread_id"] = col_text(st.s, 1);
        q["prompt"] = col_text(st.s, 2);
        q["exec_mode"] = col_text(st.s, 3);
        q["created_ms"] = sqlite3_column_int64(st.s, 4);
        arr.push_back(std::move(q));
    }
    return arr;
}

} // namespace shuji
