#include "db_internal.hpp"
#include "guard_hook.hpp"
#include "skill_doc.hpp"
#include "workspace_filter.hpp"
#include "../common/win_util.hpp"
#include <algorithm>

namespace shuji {

using db_detail::Stmt;
using db_detail::col_text;

namespace {

std::string utf8_cap(const std::string& s, size_t max_bytes) {
    if (s.size() <= max_bytes) return s;
    size_t n = max_bytes;
    while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
    return s.substr(0, n) + "…";
}

Json slim_paragraphs_json(const Json& raw, size_t per_para_cap) {
    if (!raw.is_array()) return Json::array();
    Json out = Json::array();
    int cnt = 0;
    for (const auto& p : raw.as_array()) {
        if (cnt >= 4) break;
        if (p.is_string()) out.push_back(utf8_cap(p.as_string(), per_para_cap));
        ++cnt;
    }
    return out;
}

Json slim_extra_json(const Json& raw) {
    if (!raw.is_object()) return Json::object();
    Json out = Json::object();
    for (const auto& [k, v] : raw.as_object()) {
        if (k == "diff" && v.is_object()) {
            Json d = Json::object();
            if (v.contains("file")) d["file"] = v.at_or_null("file");
            if (v.contains("add")) d["add"] = v.at_or_null("add");
            if (v.contains("del")) d["del"] = v.at_or_null("del");
            if (v.contains("file_count")) d["file_count"] = v.at_or_null("file_count");
            out[k] = std::move(d);
        } else if (v.is_string()) {
            out[k] = utf8_cap(v.as_string(), 320);
        } else if (k == "options" || k == "shotReview" || k == "imagePath" || k == "imageCaption" ||
                   k == "exec_mode" || k == "ok" || k == "platform") {
            out[k] = v;
        }
    }
    return out;
}

} // namespace

Json ShujiDb::get_full_snapshot(int msg_limit, bool slim_messages) {
    std::lock_guard<std::mutex> lk(mu_);
    int lim = std::clamp(msg_limit, 4, 60);
    Json out = Json::object();
    out["ok"] = true;
    out["version"] = kShujiVersion;
    out["ts_ms"] = now_epoch_ms();

    Json ws_arr = Json::array();
    {
        Stmt st(db_, "SELECT id,name,tag,sort_order FROM workspaces ORDER BY sort_order ASC, rowid ASC;");
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json w = Json::object();
            w["id"] = col_text(st.s, 0);
            w["name"] = col_text(st.s, 1);
            w["tag"] = col_text(st.s, 2);
            w["sort_order"] = sqlite3_column_int(st.s, 3);
            ws_arr.push_back(std::move(w));
        }
    }
    out["workspaces"] = std::move(ws_arr);

    Json seats_arr = Json::array();
    {
        Stmt st(db_, "SELECT id,ws_id,name,role_spec,engine,short_eng,quota_pct,warn,dot,session_id,capabilities_json,failover_json,engine_off,pinned,heartbeat_ms,platform,repo_path,kv_hit_pct,quota_7d_pct,online,primary_session_id,active_worker_session_id FROM seats ORDER BY rowid ASC;");
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json s = Json::object();
            s["id"] = col_text(st.s, 0);
            s["ws_id"] = col_text(st.s, 1);
            s["name"] = col_text(st.s, 2);
            s["role_spec"] = col_text(st.s, 3);
            s["engine"] = col_text(st.s, 4);
            s["short_eng"] = col_text(st.s, 5);
            s["quota_pct"] = sqlite3_column_int(st.s, 6);
            s["warn"] = sqlite3_column_int(st.s, 7) != 0;
            s["dot"] = col_text(st.s, 8);
            s["session_id"] = col_text(st.s, 9);
            s["capabilities"] = Json::parse_or_null(col_text(st.s, 10));
            s["failover"] = Json::parse_or_null(col_text(st.s, 11));
            s["engine_off"] = sqlite3_column_int(st.s, 12) != 0;
            s["pinned"] = sqlite3_column_int(st.s, 13) != 0;
            s["heartbeat_ms"] = sqlite3_column_int64(st.s, 14);
            s["platform"] = col_text(st.s, 15);
            s["repo_path"] = col_text(st.s, 16);
            s["kv_hit_pct"] = sqlite3_column_double(st.s, 17);
            s["quota_7d_pct"] = sqlite3_column_int(st.s, 18);
            s["online"] = sqlite3_column_int(st.s, 19) != 0;
            s["primary_session_id"] = col_text(st.s, 20);
            s["active_worker_session_id"] = col_text(st.s, 21);
            seats_arr.push_back(std::move(s));
        }
    }
    out["seats"] = std::move(seats_arr);

    Json threads_arr = Json::array();
    {
        Stmt st(db_, "SELECT id,ws_id,seat_id,title,vault_ref,preview,selected_cut,updated_ms,sort_order FROM threads ORDER BY sort_order ASC, rowid ASC;");
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json th = Json::object();
            std::string tid = col_text(st.s, 0);
            th["id"] = tid;
            th["ws_id"] = col_text(st.s, 1);
            th["seat_id"] = col_text(st.s, 2);
            th["title"] = col_text(st.s, 3);
            th["vault_ref"] = col_text(st.s, 4);
            th["preview"] = col_text(st.s, 5);
            th["selected_cut"] = col_text(st.s, 6);
            th["updated_ms"] = sqlite3_column_int64(st.s, 7);
            th["sort_order"] = sqlite3_column_int(st.s, 8);

            int total_msgs = 0;
            {
                Stmt cst(db_, "SELECT COUNT(*) FROM messages WHERE thread_id=?;");
                cst.bind_text(1, tid);
                if (cst && sqlite3_step(cst.s) == SQLITE_ROW) total_msgs = sqlite3_column_int(cst.s, 0);
            }
            th["total_messages"] = total_msgs;
            th["has_more_history"] = (total_msgs > lim);

            std::vector<Json> raw_msgs;
            Stmt mst(db_,
                "SELECT id,role,author,engine_tag,is_relay,kind,paragraphs_json,extra_json,ts_label,created_ms "
                "FROM (SELECT id,role,author,engine_tag,is_relay,kind,paragraphs_json,extra_json,ts_label,created_ms "
                "      FROM messages WHERE thread_id=? ORDER BY created_ms DESC, id DESC LIMIT ?) "
                "ORDER BY created_ms ASC, id ASC;");
            mst.bind_text(1, tid);
            mst.bind_int(2, lim);
            while (mst && sqlite3_step(mst.s) == SQLITE_ROW) {
                Json m = Json::object();
                m["id"] = sqlite3_column_int64(mst.s, 0);
                m["role"] = col_text(mst.s, 1);
                m["author"] = col_text(mst.s, 2);
                m["engine_tag"] = col_text(mst.s, 3);
                m["is_relay"] = sqlite3_column_int(mst.s, 4) != 0;
                m["kind"] = col_text(mst.s, 5);
                m["paragraphs"] = Json::parse_or_null(col_text(mst.s, 6));
                m["extra"] = Json::parse_or_null(col_text(mst.s, 7));
                m["ts_label"] = col_text(mst.s, 8);
                m["created_ms"] = sqlite3_column_int64(mst.s, 9);
                raw_msgs.push_back(std::move(m));
            }
            Json msgs = Json::array();
            const size_t n_m = raw_msgs.size();
            for (size_t i = 0; i < n_m; ++i) {
                auto& m = raw_msgs[i];
                if (slim_messages) {
                    bool is_recent = (i + 4 >= n_m);
                    m["paragraphs"] = slim_paragraphs_json(m.at_or_null("paragraphs"), is_recent ? 680u : 260u);
                    m["extra"] = slim_extra_json(m.at_or_null("extra"));
                }
                msgs.push_back(std::move(m));
            }
            th["messages"] = std::move(msgs);
            threads_arr.push_back(std::move(th));
        }
    }
    out["threads"] = std::move(threads_arr);

    Json dag_arr = Json::array();
    {
        Stmt st(db_, "SELECT code,seat_id,label,x,y,mode,is_binary,deps_json,required_caps_json,worktree_path,rework_count,tree_hash,status,source FROM tasks_dag ORDER BY updated_ms DESC, rowid ASC;");
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json d = Json::object();
            d["code"] = col_text(st.s, 0);
            d["seat_id"] = col_text(st.s, 1);
            d["label"] = col_text(st.s, 2);
            d["x"] = sqlite3_column_int(st.s, 3);
            d["y"] = sqlite3_column_int(st.s, 4);
            d["mode"] = col_text(st.s, 5);
            d["is_binary"] = sqlite3_column_int(st.s, 6) != 0;
            d["deps"] = Json::parse_or_null(col_text(st.s, 7));
            d["required_caps"] = Json::parse_or_null(col_text(st.s, 8));
            d["worktree_path"] = col_text(st.s, 9);
            d["rework_count"] = sqlite3_column_int(st.s, 10);
            d["tree_hash"] = col_text(st.s, 11);
            d["status"] = col_text(st.s, 12);
            d["source"] = col_text(st.s, 13);
            dag_arr.push_back(std::move(d));
        }
    }
    out["dag"] = std::move(dag_arr);

    Json dec_arr = Json::array();
    {
        Stmt st(db_, "SELECT id,tier,title,meta,status,revert_point,repo_path,reverted,created_ms FROM decisions ORDER BY created_ms DESC, rowid ASC LIMIT 40;");
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json d = Json::object();
            d["id"] = col_text(st.s, 0);
            d["tier"] = sqlite3_column_int(st.s, 1);
            d["title"] = col_text(st.s, 2);
            d["meta"] = col_text(st.s, 3);
            d["status"] = col_text(st.s, 4);
            d["revert_point"] = col_text(st.s, 5);
            d["repo_path"] = col_text(st.s, 6);
            d["reverted"] = sqlite3_column_int(st.s, 7) != 0;
            d["created_ms"] = sqlite3_column_int64(st.s, 8);
            dec_arr.push_back(std::move(d));
        }
    }
    out["decisions"] = std::move(dec_arr);

    Json locks_arr = Json::array();
    {
        Stmt st(db_, "SELECT lock_key,domain_asset,shot_or_step,take_version,cost_points,seat_id,status,created_ms FROM spend_locks ORDER BY created_ms DESC LIMIT 40;");
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            Json l = Json::object();
            l["lock_key"] = col_text(st.s, 0);
            l["domain_asset"] = col_text(st.s, 1);
            l["shot_or_step"] = col_text(st.s, 2);
            l["take_version"] = col_text(st.s, 3);
            l["cost_points"] = sqlite3_column_double(st.s, 4);
            l["seat_id"] = col_text(st.s, 5);
            l["status"] = col_text(st.s, 6);
            l["created_ms"] = sqlite3_column_int64(st.s, 7);
            locks_arr.push_back(std::move(l));
        }
    }
    out["spend_locks"] = std::move(locks_arr);
    return out;
}

Json ShujiDb::get_thread_history(const std::string& thread_id, int64_t before_id, int limit) {
    std::lock_guard<std::mutex> lk(mu_);
    int lim = std::clamp(limit, 1, 100);
    Json out = Json::object();
    out["ok"] = true;
    out["thread_id"] = thread_id;
    int total = 0;
    {
        Stmt c(db_, "SELECT COUNT(*) FROM messages WHERE thread_id=?;");
        c.bind_text(1, thread_id);
        if (c && sqlite3_step(c.s) == SQLITE_ROW) total = sqlite3_column_int(c.s, 0);
    }
    out["total_messages"] = total;

    Json msgs = Json::array();
    int64_t min_id = 0;
    if (before_id > 0) {
        Stmt st(db_,
            "SELECT id,role,author,engine_tag,is_relay,kind,paragraphs_json,extra_json,ts_label,created_ms "
            "FROM (SELECT id,role,author,engine_tag,is_relay,kind,paragraphs_json,extra_json,ts_label,created_ms "
            "      FROM messages WHERE thread_id=? AND id < ? ORDER BY id DESC LIMIT ?) "
            "ORDER BY created_ms ASC, id ASC;");
        st.bind_text(1, thread_id); st.bind_int(2, before_id); st.bind_int(3, lim);
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            int64_t mid = sqlite3_column_int64(st.s, 0);
            if (min_id == 0 || mid < min_id) min_id = mid;
            Json m = Json::object();
            m["id"] = mid; m["role"] = col_text(st.s, 1); m["author"] = col_text(st.s, 2);
            m["engine_tag"] = col_text(st.s, 3); m["is_relay"] = sqlite3_column_int(st.s, 4) != 0;
            m["kind"] = col_text(st.s, 5); m["paragraphs"] = Json::parse_or_null(col_text(st.s, 6));
            m["extra"] = Json::parse_or_null(col_text(st.s, 7)); m["ts_label"] = col_text(st.s, 8);
            m["created_ms"] = sqlite3_column_int64(st.s, 9);
            msgs.push_back(std::move(m));
        }
    } else {
        Stmt st(db_,
            "SELECT id,role,author,engine_tag,is_relay,kind,paragraphs_json,extra_json,ts_label,created_ms "
            "FROM (SELECT id,role,author,engine_tag,is_relay,kind,paragraphs_json,extra_json,ts_label,created_ms "
            "      FROM messages WHERE thread_id=? ORDER BY id DESC LIMIT ?) "
            "ORDER BY created_ms ASC, id ASC;");
        st.bind_text(1, thread_id); st.bind_int(2, lim);
        while (st && sqlite3_step(st.s) == SQLITE_ROW) {
            int64_t mid = sqlite3_column_int64(st.s, 0);
            if (min_id == 0 || mid < min_id) min_id = mid;
            Json m = Json::object();
            m["id"] = mid; m["role"] = col_text(st.s, 1); m["author"] = col_text(st.s, 2);
            m["engine_tag"] = col_text(st.s, 3); m["is_relay"] = sqlite3_column_int(st.s, 4) != 0;
            m["kind"] = col_text(st.s, 5); m["paragraphs"] = Json::parse_or_null(col_text(st.s, 6));
            m["extra"] = Json::parse_or_null(col_text(st.s, 7)); m["ts_label"] = col_text(st.s, 8);
            m["created_ms"] = sqlite3_column_int64(st.s, 9);
            msgs.push_back(std::move(m));
        }
    }
    bool has_more = false;
    if (min_id > 0) {
        Stmt mc(db_, "SELECT COUNT(*) FROM messages WHERE thread_id=? AND id < ?;");
        mc.bind_text(1, thread_id); mc.bind_int(2, min_id);
        if (mc && sqlite3_step(mc.s) == SQLITE_ROW) has_more = (sqlite3_column_int(mc.s, 0) > 0);
    }
    out["oldest_id"] = min_id;
    out["has_more"] = has_more;
    out["messages"] = std::move(msgs);
    return out;
}

Json ShujiDb::rename_workspace(const std::string& ws_id, const std::string& new_name) {
    std::lock_guard<std::mutex> lk(mu_);
    Json res = Json::object();
    if (ws_id.empty() || new_name.empty()) {
        res["ok"] = false; res["error"] = "ws_id and name required"; return res;
    }
    Stmt st(db_, "UPDATE workspaces SET name=?, updated_ms=? WHERE id=?;");
    st.bind_text(1, new_name);
    st.bind_int(2, now_epoch_ms());
    st.bind_text(3, ws_id);
    sqlite3_step(st.s);
    res["ok"] = (sqlite3_changes(db_) > 0);
    res["id"] = ws_id;
    res["name"] = new_name;
    return res;
}

// creates ONLY the clean workspace group (zero empty-session dummy seat!)
Json ShujiDb::add_custom_workspace(const std::string& name, const std::string& tag) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    int idx = 4;
    {
        Stmt st(db_, "SELECT COUNT(*) FROM workspaces;");
        if (st && sqlite3_step(st.s) == SQLITE_ROW) idx = sqlite3_column_int(st.s, 0) + 1;
    }
    std::string ws_id = "ws_custom_" + std::to_string(now);
    std::string ws_name = name.empty() ? ("新建星域 " + std::to_string(idx)) : name;
    std::string ws_tag = tag.empty() ? "Custom Domain" : tag;

    Stmt st(db_, "INSERT INTO workspaces(id,name,tag,sort_order,updated_ms) VALUES(?,?,?,?,?);");
    st.bind_text(1, ws_id);
    st.bind_text(2, ws_name);
    st.bind_text(3, ws_tag);
    st.bind_int(4, idx);
    st.bind_int(5, now);
    sqlite3_step(st.s);

    Json res = Json::object();
    res["ok"] = true;
    res["ws_id"] = ws_id;
    res["name"] = ws_name;
    return res;
}

Json ShujiDb::delete_workspace(const std::string& ws_id) {
    std::lock_guard<std::mutex> lk(mu_);
    Json res = Json::object();
    if (ws_id.empty() || ws_id == "ws_core" || ws_id == "ws_art" || ws_id == "ws_reel") {
        res["ok"] = false;
        res["error"] = "内置核心星域不可删除，仅支持自定义星域删除或原地改名";
        return res;
    }
    exec_sql("BEGIN TRANSACTION;");
    { Stmt st(db_, "UPDATE seats SET ws_id='ws_core' WHERE ws_id=?;"); st.bind_text(1, ws_id); sqlite3_step(st.s); }
    { Stmt st(db_, "UPDATE threads SET ws_id='ws_core' WHERE ws_id=?;"); st.bind_text(1, ws_id); sqlite3_step(st.s); }
    { Stmt st(db_, "DELETE FROM workspaces WHERE id=?;"); st.bind_text(1, ws_id); sqlite3_step(st.s); }
    exec_sql("COMMIT;");
    res["ok"] = true;
    res["deleted_ws_id"] = ws_id;
    return res;
}

Json ShujiDb::bind_existing_conversation(const std::string& ws_id, const std::string& platform,
                                         const std::string& session_id, const std::string& title,
                                         const std::string& cwd, const std::string& target_seat_id) {
    auto cv = GuardHook::check_claude_wall("bind_conversation", platform + " " + session_id + " " + title);
    if (!cv.allowed) { Json e = cv.to_json(); e["ok"] = false; e["error"] = cv.reason; return e; }
    std::lock_guard<std::mutex> lk(mu_);
    Json res = Json::object();
    if (session_id.empty()) { res["ok"] = false; res["error"] = "session_id required"; return res; }
    int64_t now = now_epoch_ms();
    std::string plat = platform.empty() ? "AGY" : platform;
    if (plat != "AGY" && plat != "Codex" && plat != "DSH") {
        res["ok"] = false; res["rule_id"] = "CLAUDE_FIREWALL_BLOCK";
        res["error"] = "仅允许接入 AGY / Codex / DSH 三端合法引擎";
        return res;
    }
    std::string use_ws = ws_id.empty() ? (WorkspaceIsolation::is_active() ? "ws_isolated" : "ws_core") : ws_id;

    if (!target_seat_id.empty()) {
        Stmt st(db_, "UPDATE seats SET platform=?, session_id=?, primary_session_id=?, active_worker_session_id='', repo_path=?, engine=?, short_eng=?, pinned=1, heartbeat_ms=? WHERE id=?;");
        st.bind_text(1, plat); st.bind_text(2, session_id); st.bind_text(3, session_id);
        st.bind_text(4, cwd); st.bind_text(5, plat + " · 真实绑定"); st.bind_text(6, plat);
        st.bind_int(7, now); st.bind_text(8, target_seat_id);
        sqlite3_step(st.s);

        Stmt tst(db_, "UPDATE threads SET vault_ref=?, updated_ms=? WHERE id=?;");
        tst.bind_text(1, plat + " · " + session_id.substr(0, std::min<size_t>(session_id.size(), 12)));
        tst.bind_int(2, now); tst.bind_text(3, target_seat_id);
        sqlite3_step(tst.s);

        res["ok"] = true; res["thread_id"] = target_seat_id; res["rebound"] = true;
        return res;
    }

    {
        Stmt q(db_, "SELECT id FROM seats WHERE session_id=? OR primary_session_id=? LIMIT 1;");
        q.bind_text(1, session_id); q.bind_text(2, session_id);
        if (q && sqlite3_step(q.s) == SQLITE_ROW) {
            std::string existing_id = col_text(q.s, 0);
            Stmt u1(db_, "UPDATE seats SET ws_id=? WHERE id=?;");
            u1.bind_text(1, use_ws); u1.bind_text(2, existing_id); sqlite3_step(u1.s);
            Stmt u2(db_, "UPDATE threads SET ws_id=?, updated_ms=? WHERE id=?;");
            u2.bind_text(1, use_ws); u2.bind_int(2, now); u2.bind_text(3, existing_id); sqlite3_step(u2.s);
            res["ok"] = true; res["thread_id"] = existing_id; res["moved_existing"] = true;
            return res;
        }
    }

    std::string sid_clean = (session_id.rfind("session-", 0) == 0 && session_id.size() > 8) ? session_id.substr(8) : session_id;
    std::string short_sid = sid_clean.substr(0, std::min<size_t>(sid_clean.size(), 8));
    std::string new_id = "link_" + to_lower_ascii(plat) + "_" + short_sid;
    std::string disp_name = title.empty() ? (plat + " · " + short_sid) : title;
    if (disp_name.size() > 42) {
        size_t n = 42;
        while (n > 0 && (static_cast<unsigned char>(disp_name[n]) & 0xC0) == 0x80) --n;
        disp_name = disp_name.substr(0, n) + "…";
    }

    exec_sql("BEGIN TRANSACTION;");
    {
        Stmt st(db_, "INSERT OR REPLACE INTO seats(id,ws_id,name,role_spec,engine,short_eng,quota_pct,warn,dot,session_id,primary_session_id,active_worker_session_id,capabilities_json,failover_json,engine_off,pinned,heartbeat_ms,platform,repo_path,online) VALUES(?,?,?,?,?,?,0,0,'live',?,?,'','[\"general\"]','[\"AGY\",\"Codex\",\"DSH\"]',0,1,?,?,?,1);");
        st.bind_text(1, new_id); st.bind_text(2, use_ws); st.bind_text(3, disp_name);
        st.bind_text(4, plat + " 真实本地会话 · " + short_sid);
        st.bind_text(5, plat + " · 实机直连"); st.bind_text(6, plat);
        st.bind_text(7, session_id); st.bind_text(8, session_id);
        st.bind_int(9, now); st.bind_text(10, plat); st.bind_text(11, cwd);
        sqlite3_step(st.s);
    }
    {
        Stmt st(db_, "INSERT OR REPLACE INTO threads(id,ws_id,seat_id,title,vault_ref,preview,selected_cut,updated_ms) VALUES(?,?,?,?,?,?,'',?);");
        st.bind_text(1, new_id); st.bind_text(2, use_ws); st.bind_text(3, new_id);
        st.bind_text(4, title.empty() ? disp_name : title);
        st.bind_text(5, plat + " · " + session_id.substr(0, std::min<size_t>(session_id.size(), 12)));
        st.bind_text(6, "已接入真实 " + plat + " 对话，正在同步历史记录…");
        st.bind_int(7, now);
        sqlite3_step(st.s);
    }
    exec_sql("COMMIT;");

    res["ok"] = true; res["thread_id"] = new_id; res["ws_id"] = use_ws; res["session_id"] = session_id;
    return res;
}

Json ShujiDb::move_thread_to_workspace(const std::string& thread_id, const std::string& new_ws_id) {
    std::lock_guard<std::mutex> lk(mu_);
    Json res = Json::object();
    if (thread_id.empty() || new_ws_id.empty()) { res["ok"] = false; return res; }
    int64_t now = now_epoch_ms();
    exec_sql("BEGIN TRANSACTION;");
    { Stmt st(db_, "UPDATE seats SET ws_id=? WHERE id=?;"); st.bind_text(1, new_ws_id); st.bind_text(2, thread_id); sqlite3_step(st.s); }
    { Stmt st(db_, "UPDATE threads SET ws_id=?, updated_ms=? WHERE id=?;"); st.bind_text(1, new_ws_id); st.bind_int(2, now); st.bind_text(3, thread_id); sqlite3_step(st.s); }
    exec_sql("COMMIT;");
    res["ok"] = true; res["thread_id"] = thread_id; res["ws_id"] = new_ws_id;
    return res;
}

Json ShujiDb::reorder_thread(const std::string& thread_id, const std::string& new_ws_id, const std::vector<std::string>& ordered_ids) {
    std::lock_guard<std::mutex> lk(mu_);
    Json res = Json::object();
    if (thread_id.empty() || new_ws_id.empty()) { res["ok"] = false; return res; }
    int64_t now = now_epoch_ms();
    exec_sql("BEGIN TRANSACTION;");
    { Stmt st(db_, "UPDATE seats SET ws_id=? WHERE id=?;"); st.bind_text(1, new_ws_id); st.bind_text(2, thread_id); sqlite3_step(st.s); }
    { Stmt st(db_, "UPDATE threads SET ws_id=?, updated_ms=? WHERE id=?;"); st.bind_text(1, new_ws_id); st.bind_int(2, now); st.bind_text(3, thread_id); sqlite3_step(st.s); }
    int ord = 10;
    for (const auto& id : ordered_ids) {
        if (id.empty()) continue;
        Stmt st(db_, "UPDATE threads SET sort_order=? WHERE id=?;");
        st.bind_int(1, ord); st.bind_text(2, id); sqlite3_step(st.s);
        ord += 10;
    }
    exec_sql("COMMIT;");
    res["ok"] = true; res["thread_id"] = thread_id; res["ws_id"] = new_ws_id; res["count"] = static_cast<int>(ordered_ids.size());
    return res;
}

Json ShujiDb::remove_thread(const std::string& thread_id) {
    std::lock_guard<std::mutex> lk(mu_);
    Json res = Json::object();
    if (!WorkspaceIsolation::is_active() && (thread_id == "pm" || thread_id == "core" || thread_id == "frontend" ||
        thread_id == "art2d" || thread_id == "art3d" || thread_id == "media" || thread_id == "maint")) {
        res["ok"] = false; res["error"] = "核心固定席位不可移除"; return res;
    }
    exec_sql("BEGIN TRANSACTION;");
    { Stmt st(db_, "DELETE FROM messages WHERE thread_id=?;"); st.bind_text(1, thread_id); sqlite3_step(st.s); }
    { Stmt st(db_, "DELETE FROM threads WHERE id=?;"); st.bind_text(1, thread_id); sqlite3_step(st.s); }
    { Stmt st(db_, "DELETE FROM seats WHERE id=?;"); st.bind_text(1, thread_id); sqlite3_step(st.s); }
    exec_sql("COMMIT;");
    res["ok"] = true; res["removed"] = thread_id;
    return res;
}

} // namespace shuji
