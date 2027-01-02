// 枢机多席位全上下文内部协作讨论室路由器与四轮自动协商熔断控制模块
#include <winsock2.h>
#include <ws2tcpip.h>
#include "shujid_kernel.hpp"
#include "lb_internal.hpp"
#include <algorithm>
#include <set>

namespace shuji {

namespace {

std::string normalize_plat_code(const std::string& raw) {
    std::string lo = to_lower_ascii(raw);
    if (lo == "agy" || lo == "antigravity") return "AGY";
    if (lo == "codex") return "Codex";
    if (lo == "dsh" || lo == "deepseek") return "DSH";
    return raw.empty() ? "AGY" : raw;
}

Json resolve_member_info(const std::vector<Json>& bound_seats, const std::string& token) {
    Json m = Json::object();
    std::string lo = to_lower_ascii(token);
    for (const auto& s : bound_seats) {
        std::string sid = s.get_str("id");
        std::string nm = s.get_str("name");
        std::string sess = s.get_str("primary_session_id", s.get_str("session_id"));
        std::string aw = s.get_str("active_worker_session_id");
        if (to_lower_ascii(sid) == lo || to_lower_ascii(nm) == lo ||
            (!sess.empty() && to_lower_ascii(sess) == lo) ||
            (!aw.empty() && to_lower_ascii(aw) == lo)) {
            m["seat_id"] = sid;
            m["platform"] = normalize_plat_code(s.get_str("platform", "AGY"));
            m["session_id"] = !aw.empty() ? aw : sess;
            m["role_label"] = nm.empty() ? sid : nm;
            m["repo_path"] = s.get_str("repo_path");
            return m;
        }
    }
    m["seat_id"] = token;
    m["platform"] = (token.rfind("session-", 0) == 0) ? "DSH" : "AGY";
    m["session_id"] = (token.find('-') != std::string::npos) ? token : "";
    m["role_label"] = token;
    m["repo_path"] = "";
    return m;
}

Json dispatch_room_prompt_to_member(
    const Json& member, const std::string& prompt,
    bool dry_run, bool codex_disabled)
{
    Json r = Json::object();
    std::string plat = normalize_plat_code(member.get_str("platform", "AGY"));
    std::string sid = member.get_str("session_id");
    std::string repo = member.get_str("repo_path");
    std::string label = member.get_str("role_label", member.get_str("seat_id"));
    r["seat_id"] = member.get_str("seat_id");
    r["platform"] = plat;
    r["session_id"] = sid;

    auto cv = GuardHook::check_claude_wall("collab_room_dispatch", plat + " " + sid);
    if (!cv.allowed || (plat != "AGY" && plat != "Codex" && plat != "DSH")) {
        r["ok"] = false; r["rule_id"] = "CLAUDE_FIREWALL_BLOCK"; r["error"] = cv.reason;
        return r;
    }
    if (dry_run) {
        r["ok"] = true; r["dry_run"] = true; r["dispatched"] = true;
        return r;
    }
    if (sid.empty()) {
        r["ok"] = false; r["dispatched"] = false; r["error"] = "NO_BOUND_SESSION";
        return r;
    }
    if (plat == "Codex" && codex_disabled) {
        r["ok"] = false; r["dispatched"] = false; r["error"] = "CODEX_DISABLED";
        return r;
    }
    if (plat == "AGY") return LiveBridge::dispatch_agy_message(sid, prompt);
    if (plat == "Codex") return LiveBridge::dispatch_codex_message(sid, repo, prompt, false);
    return LiveBridge::dispatch_dsh_message(sid, repo, label, prompt);
}

std::string build_room_dispatch_envelope(
    const std::string& room_id, const std::string& title,
    const std::string& sender, int turn_now, int max_turns,
    const std::string& participants_str, const std::string& body_md,
    bool from_director)
{
    std::string hdr = from_director
        ? ("[枢机协同房间 · 总监插话裁决 · " + room_id + " · " + title + "]\n")
        : ("[枢机内部协同房间 · " + room_id + " · " + title + " · 自动轮次 " +
           std::to_string(turn_now) + "/" + std::to_string(max_turns) + "]\n");
    hdr += "参与席位: " + participants_str + " | 发言方: " + sender + "\n";
    if (!from_director) {
        hdr += "规则: 请直接基于你的完整上下文调用 hub_collab(post_turn) 回复，或达成一致后调用 hub_collab(conclude_plan) 立即分工落地；遇无法对齐或阻塞请调 hub_collab(report_blocker)。\n";
    }
    hdr += "---\n" + body_md;
    return hdr;
}

} // namespace

void ShujiKernel::push_blocker_alert(const std::string& room_id, const std::string& title, const std::string& summary) {
    Json a = Json::object();
    a["alert_id"] = "BLK-" + generate_uuid_v4().substr(0, 8);
    a["room_id"] = room_id;
    a["title"] = title;
    a["summary"] = summary;
    a["created_ms"] = now_epoch_ms();
    {
        std::lock_guard<std::mutex> lk(cache_mu_);
        if (!cached_blocker_alerts_.is_array()) cached_blocker_alerts_ = Json::array();
        cached_blocker_alerts_.push_back(a);
        if (cached_blocker_alerts_.as_array().size() > 24) {
            Json trimmed = Json::array();
            const auto& arr = cached_blocker_alerts_.as_array();
            for (size_t i = arr.size() - 24; i < arr.size(); ++i) trimmed.push_back(arr[i]);
            cached_blocker_alerts_ = std::move(trimmed);
        }
    }
    Json push_pl = Json::object();
    push_pl["room_id"] = room_id;
    push_pl["title"] = title;
    push_pl["blocker_summary"] = summary;
    push_pl["alert_id"] = a.get_str("alert_id");
    db_.enqueue_mobile_push("collab_blocker", "枢机阻碍提醒 · " + title, summary, push_pl);
}

Json ShujiKernel::handle_hub_collab(const Json& args) {
    std::string action = args.get_str("action");
    bool dry_run = args.get_bool("dry_run", false);
    auto bound_seats = db_.list_bound_seats();

    if (action == "open_room") {
        std::string kind = args.get_str("room_kind", "temp_discuss");
        std::string title = lb_detail::trim_ws(args.get_str("title"));
        std::string linked_task = args.get_str("linked_task_code");
        std::string initiator = args.get_str("initiator_seat", args.get_str("author_seat", "pm"));
        std::string msg = lb_detail::trim_ws(args.get_str("message", args.get_str("body_md")));
        std::string next_sp = args.get_str("next_speaker");
        std::string ws_id = args.get_str("ws_id");
        int max_turns = static_cast<int>(args.get_int("max_auto_turns", 4));
        if (title.empty()) title = (kind == "task_long" ? "长任务协同室" : "内部临时讨论室");

        auto cw = GuardHook::check_claude_wall("hub_collab.open_room", title + " " + msg);
        if (!cw.allowed) { guard_blocked_count_.fetch_add(1); Json e = cw.to_json(); e["ok"] = false; return e; }
        auto cg = GuardHook::check_command(msg);
        if (!cg.allowed) { guard_blocked_count_.fetch_add(1); Json e = cg.to_json(); e["ok"] = false; return e; }

        std::set<std::string> seen;
        Json members = Json::array();
        std::string plist;
        auto add_member = [&](const std::string& tok) {
            if (tok.empty()) return;
            Json m = resolve_member_info(bound_seats, tok);
            std::string sid = m.get_str("seat_id");
            if (seen.count(sid)) return;
            seen.insert(sid);
            if (!plist.empty()) plist += ", ";
            plist += m.get_str("role_label", sid);
            members.push_back(std::move(m));
        };
        add_member(initiator);
        for (const char* mkey : { "participants", "members" }) {
            if (args.at_or_null(mkey).is_array()) {
                for (const auto& p : args.at_or_null(mkey).as_array()) {
                    if (p.is_string()) add_member(p.as_string());
                    else if (p.is_object()) add_member(p.get_str("seat_id", p.get_str("session_id")));
                }
            }
        }
        if (!next_sp.empty()) add_member(next_sp);

        Json created = db_.create_collab_room(kind, ws_id, title, linked_task, initiator, members, max_turns);
        std::string rid = created.get_str("room_id");
        Json init_m = resolve_member_info(bound_seats, initiator);
        if (!msg.empty()) {
            Json ex = Json::object();
            ex["kind"] = "open_topic";
            ex["next_speaker"] = next_sp;
            db_.append_collab_room_message(rid, "agent", init_m.get_str("seat_id"), init_m.get_str("platform"), msg, ex);
        }

        Json dispatch_res(nullptr);
        if (!next_sp.empty() && !msg.empty()) {
            Json nm = resolve_member_info(bound_seats, next_sp);
            std::string env = build_room_dispatch_envelope(rid, title, init_m.get_str("role_label"), 0, max_turns, plist, msg, false);
            dispatch_res = dispatch_room_prompt_to_member(nm, env, dry_run, codex_disabled_.load());
        }

        Json mentions = Json::array();
        if (!next_sp.empty()) mentions.push_back(next_sp);
        db_.record_team_event("room_open:" + rid, init_m.get_str("seat_id"), init_m.get_str("session_id"),
            "讨论开立", linked_task, rid, title + "：" + lb_detail::utf8_truncate(msg, 96),
            next_sp.empty() ? "待组员进入讨论" : ("待 @" + next_sp + " 接话"), mentions, ws_id);
        bump_revision();

        Json out = db_.get_collab_room_detail(rid, 40);
        out["room_id"] = rid; out["status"] = "ACTIVE"; out["auto_turn_count"] = 0;
        if (!dispatch_res.is_null()) out["dispatch_result"] = std::move(dispatch_res);
        return out;
    }

    std::string rid = args.get_str("room_id");
    Json detail = db_.get_collab_room_detail(rid, 40);
    if (!detail.get_bool("ok")) return detail;
    const Json& room = detail.at_or_null("room");
    std::string title = room.get_str("title", rid);
    std::string linked_task = room.get_str("linked_task_code");
    std::string ws_id = room.get_str("ws_id");
    int cur_turns = static_cast<int>(room.get_int("auto_turn_count", 0));
    int max_turns = static_cast<int>(room.get_int("max_auto_turns", 4));
    std::string author_raw = args.get_str("author_seat", args.get_str("seat_id", "agent"));
    Json author_m = resolve_member_info(bound_seats, author_raw);

    std::string plist;
    if (room.at_or_null("members").is_array()) {
        for (const auto& m : room.at_or_null("members").as_array()) {
            if (!plist.empty()) plist += ", ";
            plist += m.get_str("role_label", m.get_str("seat_id"));
        }
    }

    if (action == "post_turn") {
        std::string msg = lb_detail::trim_ws(args.get_str("message", args.get_str("body_md")));
        std::string next_sp = args.get_str("next_speaker");
        if (msg.empty()) { Json e = Json::object(); e["ok"] = false; e["error"] = "EMPTY_MESSAGE"; return e; }
        auto cg = GuardHook::check_command(msg);
        if (!cg.allowed) { guard_blocked_count_.fetch_add(1); Json e = cg.to_json(); e["ok"] = false; return e; }

        if (room.get_str("status") == "BLOCKED_ALERT" || cur_turns >= max_turns) {
            std::string bsum = "已满 " + std::to_string(max_turns) + " 轮 AI 自动协商仍未达成共识，已硬熔断等待总监裁决。";
            db_.mark_collab_room_blocked(rid, bsum);
            Json ex = Json::object();
            ex["kind"] = "blocker_card"; ex["rule_id"] = "COLLAB_AUTO_TURN_LIMIT";
            ex["blocked_body"] = lb_detail::utf8_truncate(msg, 240);
            db_.append_collab_room_message(rid, "system", "枢机熔断守卫", "Kernel", bsum, ex);
            push_blocker_alert(rid, title, bsum);
            db_.record_team_event("room_blk_" + rid + "_" + std::to_string(now_epoch_ms()),
                author_m.get_str("seat_id"), author_m.get_str("session_id"),
                "阻碍告警", linked_task, rid, title + " · " + bsum, "待总监前往房间裁决", Json::array(), ws_id);
            bump_revision();

            Json e = Json::object();
            e["ok"] = false; e["circuit_broken"] = true; e["rule_id"] = "COLLAB_AUTO_TURN_LIMIT";
            e["room_id"] = rid; e["status"] = "BLOCKED_ALERT"; e["auto_turn_count"] = cur_turns;
            e["max_auto_turns"] = max_turns; e["blocker_summary"] = bsum; e["error"] = bsum;
            return e;
        }

        int next_turns = cur_turns + 1;
        Json ex = Json::object();
        ex["kind"] = "turn"; ex["turn_index"] = next_turns; ex["next_speaker"] = next_sp;
        Json mres = db_.append_collab_room_message(rid, "agent", author_m.get_str("seat_id"), author_m.get_str("platform"), msg, ex);
        db_.update_collab_room_turn(rid, next_turns, "ACTIVE");

        Json dispatch_res(nullptr);
        if (!next_sp.empty()) {
            Json nm = resolve_member_info(bound_seats, next_sp);
            std::string env = build_room_dispatch_envelope(rid, title, author_m.get_str("role_label"), next_turns, max_turns, plist, msg, false);
            dispatch_res = dispatch_room_prompt_to_member(nm, env, dry_run, codex_disabled_.load());
        }
        bump_revision();

        Json out = Json::object();
        out["ok"] = true; out["room_id"] = rid; out["status"] = "ACTIVE";
        out["auto_turn_count"] = next_turns; out["max_auto_turns"] = max_turns;
        out["remaining_turns"] = max_turns - next_turns; out["message_id"] = mres.get_int("message_id", 0);
        if (!dispatch_res.is_null()) out["dispatch_result"] = std::move(dispatch_res);
        return out;
    }

    if (action == "conclude_plan") {
        std::string plan = lb_detail::trim_ws(args.get_str("plan_summary", args.get_str("summary")));
        Json division = args.at_or_null("division");
        if (!division.is_array()) division = Json::array();
        if (plan.empty()) { Json e = Json::object(); e["ok"] = false; e["error"] = "MISSING_PLAN_SUMMARY"; return e; }

        std::string card_md = "《讨论共识：最终实施方案与分工卡》\n方案摘要：" + plan;
        if (!division.as_array().empty()) {
            card_md += "\n分工清单：";
            for (const auto& d : division.as_array()) {
                if (d.is_string()) card_md += "\n- " + d.as_string();
                else if (d.is_object()) card_md += "\n- " + d.get_str("seat", d.get_str("seat_id")) + "：" + d.get_str("task", d.get_str("work"));
            }
        }
        Json ex = Json::object();
        ex["kind"] = "consensus_card"; ex["plan_summary"] = plan; ex["division"] = division;
        db_.append_collab_room_message(rid, "system", author_m.get_str("seat_id"), "Consensus", card_md, ex);
        db_.conclude_collab_room(rid, plan, division);

        if (args.at_or_null("shared_contracts").is_array()) {
            for (const auto& sc : args.at_or_null("shared_contracts").as_array()) {
                if (!sc.is_object() || sc.get_str("module_path").empty()) continue;
                db_.upsert_shared_contract(
                    sc.get_str("ws_id", ws_id), sc.get_str("module_path"),
                    sc.at_or_null("exported_symbols"), sc.get_str("invariants_md"),
                    sc.get_str("owner_seat", author_m.get_str("seat_id")));
            }
        }

        db_.record_team_event("room_conclude:" + rid, author_m.get_str("seat_id"), author_m.get_str("session_id"),
            "方案共识", linked_task, rid, title + " · " + lb_detail::utf8_truncate(plan, 120),
            "免拍板立即按分工落地（总监可随时阅后归档）", Json::array(), ws_id);
        bump_revision();

        Json out = db_.get_collab_room_detail(rid, 60);
        out["room_id"] = rid; out["status"] = "CONCLUDED_UNREAD"; out["director_read"] = 0; out["execute_immediately"] = true;
        return out;
    }

    if (action == "report_blocker") {
        std::string bsum = lb_detail::trim_ws(args.get_str("blocker_summary", args.get_str("summary", args.get_str("message"))));
        if (bsum.empty()) bsum = "组员上报重大阻碍，需总监介入裁决。";
        Json ex = Json::object();
        ex["kind"] = "blocker_card"; ex["rule_id"] = "EXPLICIT_BLOCKER_REPORT";
        if (args.at_or_null("options").is_array()) ex["options"] = args.at_or_null("options");
        db_.append_collab_room_message(rid, "system", author_m.get_str("seat_id"), "Blocker", "【重大阻碍上报】" + bsum, ex);
        db_.mark_collab_room_blocked(rid, bsum);
        push_blocker_alert(rid, title, bsum);
        db_.record_team_event("room_blocker:" + rid + ":" + std::to_string(now_epoch_ms()),
            author_m.get_str("seat_id"), author_m.get_str("session_id"),
            "阻碍告警", linked_task, rid, title + " · " + lb_detail::utf8_truncate(bsum, 120),
            "待总监前往讨论室裁决", Json::array(), ws_id);
        bump_revision();

        Json out = db_.get_collab_room_detail(rid, 60);
        out["room_id"] = rid; out["status"] = "BLOCKED_ALERT"; out["blocker_summary"] = bsum; out["toast_enqueued"] = true;
        return out;
    }

    Json e = Json::object(); e["ok"] = false; e["error"] = "unknown hub_collab action: " + action; return e;
}

Json ShujiKernel::handle_graph_rpc(const std::string& method, const Json& params, const std::string& /*e2ee_dev_id*/) {
    if (method == "hub_collab") return handle_hub_collab(params);
    if (method == "list_collab_rooms") {
        Json out = Json::object(); out["ok"] = true;
        out["rooms"] = db_.list_collab_rooms(params.get_str("room_kind"), params.get_str("status"),
            static_cast<int>(params.get_int("limit", 80)));
        return out;
    }
    if (method == "get_collab_room_detail") {
        return db_.get_collab_room_detail(params.get_str("room_id"), static_cast<int>(params.get_int("limit", 120)));
    }
    if (method == "post_director_room_message") {
        std::string rid = params.get_str("room_id");
        std::string text = lb_detail::trim_ws(params.get_str("text", params.get_str("message", params.get_str("content"))));
        bool dry_run = params.get_bool("dry_run", false);
        if (rid.empty() || text.empty()) { Json e = Json::object(); e["ok"] = false; e["error"] = "MISSING_ROOM_OR_TEXT"; return e; }
        auto cg = GuardHook::check_command(text);
        if (!cg.allowed) { guard_blocked_count_.fetch_add(1); Json e = cg.to_json(); e["ok"] = false; return e; }

        Json det = db_.get_collab_room_detail(rid, 20);
        if (!det.get_bool("ok")) return det;
        const Json& room = det.at_or_null("room");
        std::string author = WorkspaceIsolation::is_privacy_mask_enabled() ? "Studio Lead" : accounts_.get_settings().director_name;
        Json ex = Json::object(); ex["kind"] = "director_turn";
        if (params.at_or_null("quotes").is_array()) ex["quotes"] = params.at_or_null("quotes");
        if (params.at_or_null("attachments").is_array()) ex["attachments"] = params.at_or_null("attachments");
        db_.append_collab_room_message(rid, "director", author, "Director", text, ex);
        db_.reset_collab_room_turns_by_director(rid);

        auto bound_seats = db_.list_bound_seats();
        std::vector<Json> targets;
        std::string plist;
        const Json& members = room.at_or_null("members");
        if (members.is_array()) {
            for (const auto& m : members.as_array()) {
                if (!plist.empty()) plist += ", ";
                plist += m.get_str("role_label", m.get_str("seat_id"));
                std::string sid = m.get_str("seat_id"), rl = m.get_str("role_label");
                if (text.find("@" + sid) != std::string::npos || (!rl.empty() && text.find("@" + rl) != std::string::npos)) {
                    targets.push_back(resolve_member_info(bound_seats, sid));
                }
            }
            if (targets.empty()) {
                for (const auto& m : members.as_array()) targets.push_back(resolve_member_info(bound_seats, m.get_str("seat_id")));
            }
        }
        Json disp_arr = Json::array();
        std::string env = build_room_dispatch_envelope(rid, room.get_str("title", rid), author, 0,
            static_cast<int>(room.get_int("max_auto_turns", 4)), plist, text, true);
        for (const auto& t : targets) disp_arr.push_back(dispatch_room_prompt_to_member(t, env, dry_run, codex_disabled_.load()));
        bump_revision();
        Json out = db_.get_collab_room_detail(rid, 80);
        out["auto_turn_count"] = 0; out["dispatched_members"] = std::move(disp_arr);
        return out;
    }
    if (method == "archive_collab_room") {
        Json r = db_.archive_collab_room(params.get_str("room_id"));
        if (r.get_bool("ok")) bump_revision();
        return r;
    }
    return handle_graph_util_rpc(method, params);
}

} // namespace shuji
