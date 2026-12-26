// 脉搏增量事件流（team_events）、会话同步游标（session_sync_cursors）与公共契约 SQLite 持久化层
#include "db_internal.hpp"
#include "../common/win_util.hpp"
#include <algorithm>

namespace shuji {

using db_detail::Stmt;
using db_detail::col_text;

Json ShujiDb::record_team_event(
    const std::string& event_uid, const std::string& actor_seat,
    const std::string& actor_session_id, const std::string& stage,
    const std::string& task_code, const std::string& room_id,
    const std::string& summary, const std::string& next_step,
    const Json& target_mentions, const std::string& ws_id)
{
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    std::string uid = event_uid.empty() ? ("ev_" + generate_uuid_v4().substr(0, 12)) : event_uid;
    Stmt st(db_,
        "INSERT OR IGNORE INTO team_events("
        "event_uid,actor_seat,actor_session_id,stage,task_code,room_id,summary,next_step,target_mentions_json,ws_id,created_ms) "
        "VALUES(?,?,?,?,?,?,?,?,?,?,?);");
    st.bind_text(1, uid);
    st.bind_text(2, actor_seat);
    st.bind_text(3, actor_session_id);
    st.bind_text(4, stage.empty() ? "进展" : stage);
    st.bind_text(5, task_code);
    st.bind_text(6, room_id);
    st.bind_text(7, summary);
    st.bind_text(8, next_step);
    st.bind_text(9, target_mentions.is_array() ? target_mentions.dump() : "[]");
    st.bind_text(10, ws_id);
    st.bind_int(11, now);
    sqlite3_step(st.s);
    bool inserted = (sqlite3_changes(db_) > 0);
    int64_t seq = inserted ? sqlite3_last_insert_rowid(db_) : 0;
    if (!inserted) {
        Stmt q(db_, "SELECT seq FROM team_events WHERE event_uid=?;");
        q.bind_text(1, uid);
        if (q && sqlite3_step(q.s) == SQLITE_ROW) seq = sqlite3_column_int64(q.s, 0);
    }
    Json out = Json::object();
    out["ok"] = true;
    out["inserted"] = inserted;
    out["seq"] = seq;
    out["event_uid"] = uid;
    return out;
}

int64_t ShujiDb::get_latest_team_event_seq() {
    std::lock_guard<std::mutex> lk(mu_);
    Stmt st(db_, "SELECT COALESCE(MAX(seq), 0) FROM team_events;");
    if (st && sqlite3_step(st.s) == SQLITE_ROW) return sqlite3_column_int64(st.s, 0);
    return 0;
}

namespace {

bool is_stale_or_closed_pulse_stage(const std::string& stage_raw) {
    std::string lo = to_lower_ascii(stage_raw);
    return lo.find("superseded") != std::string::npos ||
           lo.find("approved") != std::string::npos ||
           lo.find("done") != std::string::npos ||
           lo.find("archived") != std::string::npos ||
           lo.find("rejected") != std::string::npos ||
           stage_raw.find("被替代") != std::string::npos ||
           stage_raw.find("通过") != std::string::npos ||
           stage_raw.find("已结") != std::string::npos ||
           stage_raw.find("已阅归档") != std::string::npos ||
           stage_raw.find("驳回") != std::string::npos;
}

} // namespace

Json ShujiDb::pull_team_events_for_session(
    const std::string& session_id, const std::string& platform,
    const std::string& seat_id, int limit)
{
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    int64_t prev_seq = 0;
    bool has_cursor = false;
    if (!session_id.empty()) {
        Stmt cq(db_, "SELECT last_seq FROM session_sync_cursors WHERE session_id=?;");
        cq.bind_text(1, session_id);
        if (cq && sqlite3_step(cq.s) == SQLITE_ROW) {
            prev_seq = sqlite3_column_int64(cq.s, 0);
            has_cursor = true;
        }
    }
    bool cold_start = !has_cursor;
    int64_t latest_seq = 0;
    {
        Stmt mq(db_, "SELECT COALESCE(MAX(seq), 0) FROM team_events;");
        if (mq && sqlite3_step(mq.s) == SQLITE_ROW) latest_seq = sqlite3_column_int64(mq.s, 0);
    }

    Json events = Json::array();
    if (latest_seq > prev_seq) {
        int lim = cold_start ? 32 : std::clamp(limit, 1, 64);
        int64_t cutoff_ms = now - 24LL * 3600LL * 1000LL;
        std::vector<Json> tmp;
        Stmt eq(db_,
            "SELECT seq,event_uid,actor_seat,actor_session_id,stage,task_code,room_id,"
            "summary,next_step,target_mentions_json,ws_id,created_ms "
            "FROM team_events WHERE seq > ? ORDER BY seq DESC LIMIT ?;");
        eq.bind_int(1, prev_seq);
        eq.bind_int(2, lim);
        while (eq && sqlite3_step(eq.s) == SQLITE_ROW) {
            std::string stage = col_text(eq.s, 4);
            int64_t c_ms = static_cast<int64_t>(sqlite3_column_int64(eq.s, 11));
            if (cold_start) {
                // 新接入会话首次建游标时过滤已结/被替代与超过 24h 的陈旧流水，仅保留最近 <=3 条活跃未结动态
                if (c_ms < cutoff_ms || is_stale_or_closed_pulse_stage(stage)) continue;
                if (tmp.size() >= 3) break;
            }
            Json e = Json::object();
            e["seq"] = static_cast<int64_t>(sqlite3_column_int64(eq.s, 0));
            e["event_uid"] = col_text(eq.s, 1);
            e["actor_seat"] = col_text(eq.s, 2);
            e["actor_session_id"] = col_text(eq.s, 3);
            e["stage"] = stage;
            e["task_code"] = col_text(eq.s, 5);
            e["room_id"] = col_text(eq.s, 6);
            e["summary"] = col_text(eq.s, 7);
            e["next_step"] = col_text(eq.s, 8);
            Json tm = Json::parse_or_null(col_text(eq.s, 9));
            e["target_mentions"] = tm.is_array() ? std::move(tm) : Json::array();
            e["ws_id"] = col_text(eq.s, 10);
            e["created_ms"] = c_ms;
            tmp.push_back(std::move(e));
        }
        std::reverse(tmp.begin(), tmp.end());
        for (auto& e : tmp) events.push_back(std::move(e));
    }

    if (!session_id.empty()) {
        Stmt up(db_,
            "INSERT INTO session_sync_cursors(session_id,platform,seat_id,last_seq,updated_ms) "
            "VALUES(?,?,?,?,?) "
            "ON CONFLICT(session_id) DO UPDATE SET platform=excluded.platform, "
            "seat_id=CASE WHEN excluded.seat_id!='' THEN excluded.seat_id ELSE session_sync_cursors.seat_id END, "
            "last_seq=excluded.last_seq, updated_ms=excluded.updated_ms;");
        up.bind_text(1, session_id);
        up.bind_text(2, platform.empty() ? "AGY" : platform);
        up.bind_text(3, seat_id);
        up.bind_int(4, latest_seq);
        up.bind_int(5, now);
        sqlite3_step(up.s);
    }

    Json out = Json::object();
    out["ok"] = true;
    out["session_id"] = session_id;
    out["cold_start"] = cold_start;
    out["prev_seq"] = prev_seq;
    out["latest_seq"] = latest_seq;
    out["events"] = std::move(events);
    return out;
}

Json ShujiDb::list_team_events(int64_t before_seq, int limit, const std::string& seat_filter, const std::string& task_filter) {
    std::lock_guard<std::mutex> lk(mu_);
    int lim = std::clamp(limit, 1, 200);
    Json arr = Json::array();
    const char* sql = (before_seq > 0)
        ? "SELECT seq,event_uid,actor_seat,actor_session_id,stage,task_code,room_id,summary,next_step,target_mentions_json,ws_id,created_ms "
          "FROM team_events WHERE seq < ? ORDER BY seq DESC LIMIT ?;"
        : "SELECT seq,event_uid,actor_seat,actor_session_id,stage,task_code,room_id,summary,next_step,target_mentions_json,ws_id,created_ms "
          "FROM team_events ORDER BY seq DESC LIMIT ?;";
    Stmt st(db_, sql);
    if (before_seq > 0) { st.bind_int(1, before_seq); st.bind_int(2, lim); }
    else { st.bind_int(1, lim); }
    std::string sf = to_lower_ascii(seat_filter);
    std::string tf = to_lower_ascii(task_filter);
    while (st && sqlite3_step(st.s) == SQLITE_ROW) {
        std::string actor = col_text(st.s, 2);
        std::string tcode = col_text(st.s, 5);
        if (!sf.empty() && to_lower_ascii(actor).find(sf) == std::string::npos) continue;
        if (!tf.empty() && to_lower_ascii(tcode).find(tf) == std::string::npos) continue;
        Json e = Json::object();
        e["seq"] = static_cast<int64_t>(sqlite3_column_int64(st.s, 0));
        e["event_uid"] = col_text(st.s, 1);
        e["actor_seat"] = actor;
        e["actor_session_id"] = col_text(st.s, 3);
        e["stage"] = col_text(st.s, 4);
        e["task_code"] = tcode;
        e["room_id"] = col_text(st.s, 6);
        e["summary"] = col_text(st.s, 7);
        e["next_step"] = col_text(st.s, 8);
        Json tm = Json::parse_or_null(col_text(st.s, 9));
        e["target_mentions"] = tm.is_array() ? std::move(tm) : Json::array();
        e["ws_id"] = col_text(st.s, 10);
        e["created_ms"] = static_cast<int64_t>(sqlite3_column_int64(st.s, 11));
        arr.push_back(std::move(e));
    }
    Json out = Json::object();
    out["ok"] = true;
    out["events"] = std::move(arr);
    return out;
}

Json ShujiDb::upsert_shared_contract(
    const std::string& ws_id, const std::string& module_path,
    const Json& exported_symbols, const std::string& invariants_md,
    const std::string& owner_seat)
{
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    std::string key_src = to_lower_ascii(ws_id + "|" + module_path);
    std::string id = "SC-" + sha256_hex(key_src.data(), key_src.size()).substr(0, 10);
    Stmt st(db_,
        "INSERT INTO shared_contracts(id,ws_id,module_path,exported_symbols_json,invariants_md,owner_seat,updated_ms) "
        "VALUES(?,?,?,?,?,?,?) "
        "ON CONFLICT(id) DO UPDATE SET exported_symbols_json=excluded.exported_symbols_json, "
        "invariants_md=CASE WHEN excluded.invariants_md!='' THEN excluded.invariants_md ELSE shared_contracts.invariants_md END, "
        "owner_seat=CASE WHEN excluded.owner_seat!='' THEN excluded.owner_seat ELSE shared_contracts.owner_seat END, "
        "updated_ms=excluded.updated_ms;");
    st.bind_text(1, id);
    st.bind_text(2, ws_id);
    st.bind_text(3, module_path);
    st.bind_text(4, exported_symbols.is_array() ? exported_symbols.dump() : "[]");
    st.bind_text(5, invariants_md);
    st.bind_text(6, owner_seat);
    st.bind_int(7, now);
    sqlite3_step(st.s);

    Json out = Json::object();
    out["ok"] = true;
    out["id"] = id;
    out["ws_id"] = ws_id;
    out["module_path"] = module_path;
    out["updated_ms"] = now;
    return out;
}

Json ShujiDb::list_shared_contracts(const std::string& ws_filter, int limit) {
    std::lock_guard<std::mutex> lk(mu_);
    int lim = std::clamp(limit, 1, 100);
    Json arr = Json::array();
    Stmt st(db_,
        "SELECT id,ws_id,module_path,exported_symbols_json,invariants_md,owner_seat,updated_ms "
        "FROM shared_contracts ORDER BY updated_ms DESC LIMIT ?;");
    st.bind_int(1, lim);
    std::string wf = to_lower_ascii(ws_filter);
    for (char& c : wf) if (c == '/') c = '\\';
    while (st && sqlite3_step(st.s) == SQLITE_ROW) {
        std::string w = col_text(st.s, 1);
        std::string mp = col_text(st.s, 2);
        std::string lw = to_lower_ascii(w), lmp = to_lower_ascii(mp);
        for (char& c : lw) if (c == '/') c = '\\';
        for (char& c : lmp) if (c == '/') c = '\\';
        if (!wf.empty() && !lw.empty() && lw != wf && lw.find(wf) == std::string::npos &&
            wf.find(lw) == std::string::npos && lmp.find(wf) == std::string::npos) {
            continue;
        }
        Json c = Json::object();
        c["id"] = col_text(st.s, 0);
        c["ws_id"] = w;
        c["module_path"] = mp;
        Json syms = Json::parse_or_null(col_text(st.s, 3));
        c["exported_symbols"] = syms.is_array() ? std::move(syms) : Json::array();
        c["invariants_md"] = col_text(st.s, 4);
        c["owner_seat"] = col_text(st.s, 5);
        c["updated_ms"] = static_cast<int64_t>(sqlite3_column_int64(st.s, 6));
        arr.push_back(std::move(c));
    }
    return arr;
}

} // namespace shuji
