#include "db_internal.hpp"
#include "workspace_filter.hpp"
#include "../common/win_util.hpp"
#include <algorithm>

namespace shuji {

using db_detail::Stmt;
using db_detail::col_text;

namespace {

Json read_room_members_locked(sqlite3* db, const std::string& room_id) {
    Json arr = Json::array();
    Stmt st(db,
        "SELECT seat_id,platform,session_id,role_label,joined_ms,last_seen_msg_id "
        "FROM collab_room_members WHERE room_id=? ORDER BY joined_ms ASC, seat_id ASC;");
    st.bind_text(1, room_id);
    while (st && sqlite3_step(st.s) == SQLITE_ROW) {
        Json m = Json::object();
        m["seat_id"] = col_text(st.s, 0);
        m["platform"] = col_text(st.s, 1);
        m["session_id"] = col_text(st.s, 2);
        m["role_label"] = col_text(st.s, 3);
        m["joined_ms"] = static_cast<int64_t>(sqlite3_column_int64(st.s, 4));
        m["last_seen_msg_id"] = static_cast<int64_t>(sqlite3_column_int64(st.s, 5));
        arr.push_back(std::move(m));
    }
    return arr;
}

Json read_room_row_locked(sqlite3* db, sqlite3_stmt* st) {
    Json r = Json::object();
    std::string rid = col_text(st, 0);
    r["room_id"] = rid;
    r["room_kind"] = col_text(st, 1);
    r["ws_id"] = col_text(st, 2);
    r["title"] = col_text(st, 3);
    r["linked_task_code"] = col_text(st, 4);
    r["initiator_seat"] = col_text(st, 5);
    r["status"] = col_text(st, 6);
    r["auto_turn_count"] = sqlite3_column_int(st, 7);
    r["max_auto_turns"] = sqlite3_column_int(st, 8);
    r["conclusion_plan_md"] = col_text(st, 9);
    Json div = Json::parse_or_null(col_text(st, 10));
    r["division"] = div.is_array() ? std::move(div) : Json::array();
    r["blocker_summary"] = col_text(st, 11);
    r["director_read"] = sqlite3_column_int(st, 12);
    r["created_ms"] = static_cast<int64_t>(sqlite3_column_int64(st, 13));
    r["updated_ms"] = static_cast<int64_t>(sqlite3_column_int64(st, 14));
    r["members"] = read_room_members_locked(db, rid);

    int msg_cnt = 0;
    std::string last_preview;
    {
        Stmt mc(db, "SELECT COUNT(*) FROM collab_room_messages WHERE room_id=?;");
        mc.bind_text(1, rid);
        if (mc && sqlite3_step(mc.s) == SQLITE_ROW) msg_cnt = sqlite3_column_int(mc.s, 0);
    }
    {
        Stmt lp(db, "SELECT body_md FROM collab_room_messages WHERE room_id=? ORDER BY id DESC LIMIT 1;");
        lp.bind_text(1, rid);
        if (lp && sqlite3_step(lp.s) == SQLITE_ROW) {
            last_preview = col_text(lp.s, 0);
            if (last_preview.size() > 140) last_preview = last_preview.substr(0, 140);
        }
    }
    r["message_count"] = msg_cnt;
    r["preview"] = last_preview;
    return r;
}

} // namespace

Json ShujiDb::create_collab_room(
    const std::string& room_kind, const std::string& ws_id,
    const std::string& title, const std::string& linked_task_code,
    const std::string& initiator_seat, const Json& members_arr,
    int max_auto_turns, const std::string& explicit_room_id)
{
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    std::string rid = explicit_room_id.empty() ? ("CR-" + generate_uuid_v4().substr(0, 8)) : explicit_room_id;
    std::string kind = (room_kind == "task_long" || room_kind == "temp_discuss") ? room_kind : "temp_discuss";
    std::string ws = ws_id.empty() ? (WorkspaceIsolation::is_active() ? "ws_isolated" : "ws_core") : ws_id;
    int max_t = std::clamp(max_auto_turns, 1, 16);

    exec_sql("BEGIN TRANSACTION;");
    {
        Stmt st(db_,
            "INSERT INTO collab_rooms("
            "room_id,room_kind,ws_id,title,linked_task_code,initiator_seat,status,"
            "auto_turn_count,max_auto_turns,conclusion_plan_md,division_json,"
            "blocker_summary,director_read,created_ms,updated_ms) "
            "VALUES(?,?,?,?,?,?,'ACTIVE',0,?,'','[]','',0,?,?);");
        st.bind_text(1, rid);
        st.bind_text(2, kind);
        st.bind_text(3, ws);
        st.bind_text(4, title.empty() ? ("协同讨论室 · " + rid) : title);
        st.bind_text(5, linked_task_code);
        st.bind_text(6, initiator_seat);
        st.bind_int(7, max_t);
        st.bind_int(8, now);
        st.bind_int(9, now);
        sqlite3_step(st.s);
    }
    if (members_arr.is_array()) {
        for (const auto& m : members_arr.as_array()) {
            std::string sid = m.is_string() ? m.as_string() : m.get_str("seat_id");
            if (sid.empty()) continue;
            Stmt ms(db_,
                "INSERT OR REPLACE INTO collab_room_members("
                "room_id,seat_id,platform,session_id,role_label,joined_ms,last_seen_msg_id) "
                "VALUES(?,?,?,?,?,?,0);");
            ms.bind_text(1, rid);
            ms.bind_text(2, sid);
            ms.bind_text(3, m.is_object() ? m.get_str("platform", "AGY") : "AGY");
            ms.bind_text(4, m.is_object() ? m.get_str("session_id") : "");
            ms.bind_text(5, m.is_object() ? m.get_str("role_label", sid) : sid);
            ms.bind_int(6, now);
            sqlite3_step(ms.s);
        }
    }
    exec_sql("COMMIT;");

    Json out = Json::object();
    out["ok"] = true;
    out["room_id"] = rid;
    out["room_kind"] = kind;
    out["ws_id"] = ws;
    out["status"] = "ACTIVE";
    out["auto_turn_count"] = 0;
    out["max_auto_turns"] = max_t;
    out["created_ms"] = now;
    return out;
}

Json ShujiDb::list_collab_rooms(const std::string& kind_filter, const std::string& status_filter, int limit) {
    std::lock_guard<std::mutex> lk(mu_);
    Json arr = Json::array();
    int lim = std::clamp(limit, 1, 200);
    Stmt st(db_,
        "SELECT room_id,room_kind,ws_id,title,linked_task_code,initiator_seat,status,"
        "auto_turn_count,max_auto_turns,conclusion_plan_md,division_json,"
        "blocker_summary,director_read,created_ms,updated_ms "
        "FROM collab_rooms ORDER BY "
        "CASE status WHEN 'BLOCKED_ALERT' THEN 0 WHEN 'ACTIVE' THEN 1 WHEN 'CONCLUDED_UNREAD' THEN 2 ELSE 3 END, "
        "updated_ms DESC LIMIT ?;");
    st.bind_int(1, lim);
    while (st && sqlite3_step(st.s) == SQLITE_ROW) {
        std::string rk = col_text(st.s, 1);
        std::string rs = col_text(st.s, 6);
        if (!kind_filter.empty() && kind_filter != "all" && rk != kind_filter) continue;
        if (!status_filter.empty() && status_filter != "all" && rs != status_filter) continue;
        arr.push_back(read_room_row_locked(db_, st.s));
    }
    return arr;
}

Json ShujiDb::get_collab_room_detail(const std::string& room_id, int msg_limit) {
    std::lock_guard<std::mutex> lk(mu_);
    Json out = Json::object();
    if (room_id.empty()) {
        out["ok"] = false; out["error"] = "MISSING_ROOM_ID"; return out;
    }
    Json room(nullptr);
    {
        Stmt st(db_,
            "SELECT room_id,room_kind,ws_id,title,linked_task_code,initiator_seat,status,"
            "auto_turn_count,max_auto_turns,conclusion_plan_md,division_json,"
            "blocker_summary,director_read,created_ms,updated_ms "
            "FROM collab_rooms WHERE room_id=?;");
        st.bind_text(1, room_id);
        if (st && sqlite3_step(st.s) == SQLITE_ROW) room = read_room_row_locked(db_, st.s);
    }
    if (!room.is_object()) {
        out["ok"] = false; out["error"] = "ROOM_NOT_FOUND"; return out;
    }

    int lim = std::clamp(msg_limit, 1, 500);
    std::vector<Json> msgs;
    {
        Stmt ms(db_,
            "SELECT id,role,author_seat,platform,body_md,extra_json,ts_label,created_ms "
            "FROM collab_room_messages WHERE room_id=? ORDER BY id DESC LIMIT ?;");
        ms.bind_text(1, room_id);
        ms.bind_int(2, lim);
        while (ms && sqlite3_step(ms.s) == SQLITE_ROW) {
            Json m = Json::object();
            m["id"] = static_cast<int64_t>(sqlite3_column_int64(ms.s, 0));
            m["room_id"] = room_id;
            m["role"] = col_text(ms.s, 1);
            m["author_seat"] = col_text(ms.s, 2);
            m["platform"] = col_text(ms.s, 3);
            m["body_md"] = col_text(ms.s, 4);
            Json ex = Json::parse_or_null(col_text(ms.s, 5));
            m["extra"] = ex.is_object() ? std::move(ex) : Json::object();
            m["ts_label"] = col_text(ms.s, 6);
            m["created_ms"] = static_cast<int64_t>(sqlite3_column_int64(ms.s, 7));
            msgs.push_back(std::move(m));
        }
    }
    std::reverse(msgs.begin(), msgs.end());
    Json msg_arr = Json::array();
    for (auto& m : msgs) msg_arr.push_back(std::move(m));

    out["ok"] = true;
    out["room"] = std::move(room);
    out["messages"] = std::move(msg_arr);
    return out;
}

Json ShujiDb::append_collab_room_message(
    const std::string& room_id, const std::string& role,
    const std::string& author_seat, const std::string& platform,
    const std::string& body_md, const Json& extra)
{
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    std::string ts = now_hhmm();
    Stmt st(db_,
        "INSERT INTO collab_room_messages(room_id,role,author_seat,platform,body_md,extra_json,ts_label,created_ms) "
        "VALUES(?,?,?,?,?,?,?,?);");
    st.bind_text(1, room_id);
    st.bind_text(2, role);
    st.bind_text(3, author_seat);
    st.bind_text(4, platform);
    st.bind_text(5, body_md);
    st.bind_text(6, extra.is_object() ? extra.dump() : "{}");
    st.bind_text(7, ts);
    st.bind_int(8, now);
    sqlite3_step(st.s);
    int64_t mid = sqlite3_last_insert_rowid(db_);

    Stmt up(db_, "UPDATE collab_rooms SET updated_ms=? WHERE room_id=?;");
    up.bind_int(1, now);
    up.bind_text(2, room_id);
    sqlite3_step(up.s);

    Json out = Json::object();
    out["ok"] = true;
    out["message_id"] = mid;
    out["room_id"] = room_id;
    out["ts_label"] = ts;
    out["created_ms"] = now;
    return out;
}

Json ShujiDb::update_collab_room_turn(const std::string& room_id, int auto_turn_count, const std::string& status) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    if (!status.empty()) {
        Stmt st(db_, "UPDATE collab_rooms SET auto_turn_count=?, status=?, updated_ms=? WHERE room_id=?;");
        st.bind_int(1, auto_turn_count); st.bind_text(2, status); st.bind_int(3, now); st.bind_text(4, room_id);
        sqlite3_step(st.s);
    } else {
        Stmt st(db_, "UPDATE collab_rooms SET auto_turn_count=?, updated_ms=? WHERE room_id=?;");
        st.bind_int(1, auto_turn_count); st.bind_int(2, now); st.bind_text(3, room_id);
        sqlite3_step(st.s);
    }
    Json out = Json::object();
    out["ok"] = true; out["room_id"] = room_id; out["auto_turn_count"] = auto_turn_count;
    if (!status.empty()) out["status"] = status;
    return out;
}

Json ShujiDb::conclude_collab_room(const std::string& room_id, const std::string& plan_md, const Json& division_arr) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    Stmt st(db_,
        "UPDATE collab_rooms SET status='CONCLUDED_UNREAD', conclusion_plan_md=?, division_json=?, "
        "director_read=0, updated_ms=? WHERE room_id=?;");
    st.bind_text(1, plan_md);
    st.bind_text(2, division_arr.is_array() ? division_arr.dump() : "[]");
    st.bind_int(3, now);
    st.bind_text(4, room_id);
    sqlite3_step(st.s);
    Json out = Json::object();
    out["ok"] = (sqlite3_changes(db_) > 0);
    out["room_id"] = room_id; out["status"] = "CONCLUDED_UNREAD"; out["director_read"] = 0;
    return out;
}

Json ShujiDb::mark_collab_room_blocked(const std::string& room_id, const std::string& blocker_summary) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    Stmt st(db_,
        "UPDATE collab_rooms SET status='BLOCKED_ALERT', blocker_summary=?, director_read=0, updated_ms=? WHERE room_id=?;");
    st.bind_text(1, blocker_summary); st.bind_int(2, now); st.bind_text(3, room_id);
    sqlite3_step(st.s);
    Json out = Json::object();
    out["ok"] = (sqlite3_changes(db_) > 0);
    out["room_id"] = room_id; out["status"] = "BLOCKED_ALERT"; out["blocker_summary"] = blocker_summary;
    return out;
}

Json ShujiDb::archive_collab_room(const std::string& room_id) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    Stmt st(db_, "UPDATE collab_rooms SET status='ARCHIVED', director_read=1, updated_ms=? WHERE room_id=?;");
    st.bind_int(1, now); st.bind_text(2, room_id);
    sqlite3_step(st.s);
    bool hit = (sqlite3_changes(db_) > 0);
    int msg_cnt = 0;
    {
        Stmt mc(db_, "SELECT COUNT(*) FROM collab_room_messages WHERE room_id=?;");
        mc.bind_text(1, room_id);
        if (mc && sqlite3_step(mc.s) == SQLITE_ROW) msg_cnt = sqlite3_column_int(mc.s, 0);
    }
    Json out = Json::object();
    out["ok"] = hit; out["room_id"] = room_id; out["status"] = "ARCHIVED";
    out["director_read"] = 1; out["message_count"] = msg_cnt;
    if (!hit) out["error"] = "ROOM_NOT_FOUND";
    return out;
}

Json ShujiDb::reset_collab_room_turns_by_director(const std::string& room_id) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    Stmt st(db_,
        "UPDATE collab_rooms SET auto_turn_count=0, "
        "status=CASE WHEN status='BLOCKED_ALERT' THEN 'ACTIVE' ELSE status END, "
        "blocker_summary=CASE WHEN status='BLOCKED_ALERT' THEN '' ELSE blocker_summary END, "
        "updated_ms=? WHERE room_id=?;");
    st.bind_int(1, now); st.bind_text(2, room_id);
    sqlite3_step(st.s);
    Json out = Json::object();
    out["ok"] = (sqlite3_changes(db_) > 0);
    out["room_id"] = room_id; out["auto_turn_count"] = 0;
    return out;
}

} // namespace shuji
