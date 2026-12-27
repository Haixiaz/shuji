// ShuJi v1.4.1 — Snapshot Sync, Collab Room Actions, Pulse Fetch & Mouse/Key Input Dispatch
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include "../kernel/guard_hook.hpp"
#include <algorithm>

namespace shuji {

using namespace uidraw;

namespace {

CollabRoomUiItem parse_room_json(const Json& rj) {
    CollabRoomUiItem r;
    r.room_id = rj.get_str("room_id");
    r.room_kind = rj.get_str("room_kind", "temp_discuss");
    r.ws_id = rj.get_str("ws_id");
    r.title = rj.get_str("title", r.room_id);
    r.linked_task_code = rj.get_str("linked_task_code");
    r.initiator_seat = rj.get_str("initiator_seat");
    r.status = rj.get_str("status", "ACTIVE");
    r.auto_turn_count = static_cast<int>(rj.get_int("auto_turn_count", 0));
    r.max_auto_turns = static_cast<int>(rj.get_int("max_auto_turns", 4));
    r.conclusion_plan_md = rj.get_str("conclusion_plan_md");
    r.blocker_summary = rj.get_str("blocker_summary");
    r.director_read = static_cast<int>(rj.get_int("director_read", 0));
    r.message_count = static_cast<int>(rj.get_int("message_count", 0));
    r.preview = rj.get_str("preview");
    r.updated_ms = rj.get_int("updated_ms", 0);
    if (rj.at_or_null("division").is_array()) {
        for (const auto& d : rj.at_or_null("division").as_array()) {
            if (d.is_string()) r.division.push_back({ "成员", d.as_string() });
            else if (d.is_object()) r.division.push_back({ d.get_str("seat", d.get_str("seat_id")), d.get_str("task", d.get_str("work")) });
        }
    }
    if (rj.at_or_null("members").is_array()) {
        for (const auto& m : rj.at_or_null("members").as_array()) {
            r.members.push_back({ m.get_str("seat_id"), m.get_str("platform", "AGY"), m.get_str("session_id"), m.get_str("role_label") });
        }
    }
    return r;
}

} // namespace

void apply_v14_snapshot_fields(StudioState& st, const Json& snap) {
    if (!snap.is_object()) return;
    if (snap.at_or_null("collab_rooms").is_array()) {
        st.ov.v14.collab_rooms.clear();
        for (const auto& rj : snap.at_or_null("collab_rooms").as_array()) {
            auto item = parse_room_json(rj);
            if (item.room_id == st.ov.v14.active_room_id) st.ov.v14.active_room_detail = item;
            st.ov.v14.collab_rooms.push_back(std::move(item));
        }
    }
    if (snap.at_or_null("blocker_alerts").is_array()) {
        st.ov.v14.blocker_alerts.clear();
        for (const auto& aj : snap.at_or_null("blocker_alerts").as_array()) {
            st.ov.v14.blocker_alerts.push_back({
                aj.get_str("alert_id"), aj.get_str("room_id"), aj.get_str("title"),
                aj.get_str("summary"), aj.get_int("created_ms", 0)
            });
        }
    }
    if (snap.contains("pulse_latest_seq")) st.ov.v14.pulse_latest_seq = snap.get_int("pulse_latest_seq", st.ov.v14.pulse_latest_seq);
    if (snap.contains("shared_contracts_count")) st.ov.v14.shared_contracts_count = static_cast<int>(snap.get_int("shared_contracts_count", 0));
    extern void apply_kb_snapshot_fields(StudioState& st, const Json& snap);
    apply_kb_snapshot_fields(st, snap);
}

void StudioChrome::refresh_active_room_detail(StudioState& st) {
    if (!pipe_call_ || st.ov.v14.active_room_id.empty()) return;
    Json p = Json::object();
    p["room_id"] = st.ov.v14.active_room_id;
    p["limit"] = 120;
    Json resp;
    if (!pipe_call_("get_collab_room_detail", p, resp) || !resp.get_bool("ok")) return;
    if (resp.at_or_null("room").is_object()) st.ov.v14.active_room_detail = parse_room_json(resp.at_or_null("room"));
    st.ov.v14.active_room_msgs.clear();
    if (resp.at_or_null("messages").is_array()) {
        for (const auto& mj : resp.at_or_null("messages").as_array()) {
            CollabRoomMsgUiItem m;
            m.id = mj.get_int("id", 0);
            m.role = mj.get_str("role", "agent");
            m.author_seat = mj.get_str("author_seat");
            m.platform = mj.get_str("platform", "AGY");
            m.body_md = mj.get_str("body_md");
            m.ts_label = mj.get_str("ts_label");
            const Json& ex = mj.at_or_null("extra");
            if (ex.is_object()) {
                m.kind = ex.get_str("kind");
                m.plan_summary = ex.get_str("plan_summary");
                if (ex.at_or_null("division").is_array()) {
                    for (const auto& d : ex.at_or_null("division").as_array()) {
                        if (d.is_string()) m.division.push_back({ "成员", d.as_string() });
                        else if (d.is_object()) m.division.push_back({ d.get_str("seat", d.get_str("seat_id")), d.get_str("task", d.get_str("work")) });
                    }
                }
            }
            st.ov.v14.active_room_msgs.push_back(std::move(m));
        }
    }
}

void StudioChrome::jump_to_collab_room(StudioState& st, const std::string& room_id) {
    if (room_id.empty()) return;
    st.pure_canvas = false;
    st.view_mode = kViewStage;
    st.sea_anim = 0.0f;
    st.orbit_anim = 0.0f;
    st.codex_anim = 0.0f;
    st.ov.v14.left_section = 1;
    st.ov.v14.active_room_id = room_id;
    for (const auto& r : st.ov.v14.collab_rooms) {
        if (r.room_id == room_id) { st.ov.v14.active_room_detail = r; break; }
    }
    sync_composer_draft_target(st, 0, "room:" + room_id);
    refresh_active_room_detail(st);
    st.ov.v14.room_scroll = 99999.0f;
    st.ov.v14.room_scroll_target = 99999.0f;
    st.focus = StudioState::FocusTarget::Composer;
    if (!st.rail_pinned) st.left_open = false;
}

void StudioChrome::archive_active_room(StudioState& st, const std::string& room_id) {
    if (!pipe_call_ || room_id.empty()) return;
    Json p = Json::object();
    p["room_id"] = room_id;
    Json resp;
    if (pipe_call_("archive_collab_room", p, resp) && resp.get_bool("ok")) {
        refresh_snapshot_now(st);
        refresh_active_room_detail(st);
        show_toast(st, "已将该讨论室标为「已阅归档」（全量讨论记录永久保留）");
    }
}

void StudioChrome::refresh_pulse_events(StudioState& st) {
    if (!pipe_call_) return;
    Json p = Json::object();
    p["limit"] = 40;
    if (!st.ov.v14.pulse_filter_seat.empty()) p["seat_filter"] = st.ov.v14.pulse_filter_seat;
    Json resp;
    if (!pipe_call_("list_team_events", p, resp) || !resp.get_bool("ok")) return;
    st.ov.v14.pulse_events.clear();
    if (resp.at_or_null("events").is_array()) {
        for (const auto& ej : resp.at_or_null("events").as_array()) {
            st.ov.v14.pulse_events.push_back({
                ej.get_int("seq", 0), ej.get_str("actor_seat"), ej.get_str("stage", "进展"),
                ej.get_str("task_code"), ej.get_str("room_id"), ej.get_str("summary"),
                ej.get_str("next_step"), ej.get_int("created_ms", 0)
            });
        }
    }
}

void StudioChrome::refresh_workspace_files_cache(StudioState& st) {
    if (!pipe_call_) return;
    Json p = Json::object();
    if (const auto* th = st.focused_thread()) {
        p["seat_id"] = th->id;
        p["dir"] = th->repo_path;
    }
    Json resp;
    if (!pipe_call_("list_workspace_files", p, resp) || !resp.get_bool("ok")) return;
    st.ov.v14.ws_recent_files.clear();
    if (resp.at_or_null("files").is_array()) {
        for (const auto& f : resp.at_or_null("files").as_array()) {
            if (f.is_string()) st.ov.v14.ws_recent_files.push_back(f.as_string());
        }
    }
}

void StudioChrome::submit_new_collab_room(StudioState& st) {
    std::string title = wide_to_utf8(st.ov.v14.new_room_title);
    std::string topic = wide_to_utf8(st.ov.v14.new_room_topic);
    if (title.empty()) title = (st.ov.v14.new_room_kind == 1) ? "新建长任务协同室" : "新建内部临时讨论室";
    if (topic.empty()) topic = "请各位席位基于完整现役上下文对齐实现方案与分工。";
    Json parts = Json::array();
    std::string first_other;
    for (const auto& s : st.ov.v14.new_room_members) {
        parts.push_back(s);
        if (first_other.empty() && s != "pm") first_other = s;
    }
    if (parts.as_array().empty()) { parts.push_back("pm"); parts.push_back("maint"); first_other = "maint"; }

    if (pipe_call_) {
        Json args = Json::object();
        args["action"] = "open_room";
        args["room_kind"] = (st.ov.v14.new_room_kind == 1) ? "task_long" : "temp_discuss";
        args["title"] = title;
        args["initiator_seat"] = "pm";
        args["participants"] = std::move(parts);
        args["next_speaker"] = first_other;
        args["message"] = topic;
        Json req = Json::object();
        req["tool"] = "hub_collab";
        req["args"] = std::move(args);
        req["is_worker"] = false;
        Json resp;
        if (pipe_call_("mcp_tool", req, resp) && resp.get_bool("ok")) {
            st.ov.v14.new_room_open = false;
            st.ov.v14.new_room_title.clear();
            st.ov.v14.new_room_topic.clear();
            refresh_snapshot_now(st);
            jump_to_collab_room(st, resp.get_str("room_id"));
            show_toast(st, "已拉起协同讨论室：" + title);
            return;
        }
    }
    st.ov.v14.new_room_open = false;
}

bool StudioChrome::try_send_collab_room_message(StudioState& st, int pane_idx) {
    if (pane_idx != 0 || st.ov.v14.left_section != 1 || st.ov.v14.active_room_id.empty()) return false;
    std::string raw = wide_to_utf8(st.composer_text[0]);
    while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\n')) raw.erase(raw.begin());
    while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\n')) raw.pop_back();
    if (raw.empty() && st.ov.v14.quote_chips[0].empty() && st.composer_attachments.empty()) return true;

    Json qj = Json::array();
    for (const auto& q : st.ov.v14.quote_chips[0]) {
        Json qo = Json::object(); qo["author"] = q.author; qo["text"] = q.text; qj.push_back(std::move(qo));
        if (!raw.empty()) raw = "@[Quote: " + q.text + "]\n" + raw;
        else raw = "@[Quote: " + q.text + "]";
    }
    Json aj = Json::array();
    for (const auto& ap : st.composer_attachments) aj.push_back(ap);

    st.ov.v14.quote_chips[0].clear();
    st.composer_attachments.clear();
    st.composer_text[0].clear();
    st.intent_menu_open = false;
    persist_active_composer_draft(st, 0);

    if (pipe_call_) {
        Json p = Json::object();
        p["room_id"] = st.ov.v14.active_room_id;
        p["text"] = raw;
        p["quotes"] = std::move(qj);
        p["attachments"] = std::move(aj);
        Json resp;
        if (pipe_call_("post_director_room_message", p, resp) && resp.get_bool("ok")) {
            refresh_snapshot_now(st);
            refresh_active_room_detail(st);
            st.ov.v14.room_scroll = 99999.0f;
            st.ov.v14.room_scroll_target = 99999.0f;
            show_toast(st, "已以总监身份在讨论室发言（已广播成员并重置自动轮次 0/4）");
        }
    }
    return true;
}

void StudioChrome::execute_v14_slash_command(StudioState& st, int pane_idx, const std::string& cmd) {
    st.composer_text[pane_idx].clear();
    persist_active_composer_draft(st, pane_idx);
    if (cmd == "room" || cmd == "task") {
        st.ov.v14.new_room_open = true; st.ov.v14.new_room_kind = (cmd == "task") ? 1 : 0;
        st.focus = StudioState::FocusTarget::NewRoomTitle;
    } else if (cmd == "mode") {
        st.exec_mode = (st.exec_mode == "Auto") ? "Review" : (st.exec_mode == "Review" ? "Plan" : "Auto");
        show_toast(st, "执行模式已切换为：" + st.exec_mode);
    } else if (cmd == "diff") {
        if (const auto* th = st.pane_thread(pane_idx)) hydrate_seat_diff_on_demand(st, th->id + ":0");
        show_toast(st, "已刷新当前席位多文件 Diff");
    } else if (cmd == "fold") {
        if (const auto* th = st.pane_thread(pane_idx); th && !th->messages.empty()) {
            HitRect vh{}; vh.kind = HitKind::SaveVaultAnchor; vh.str_arg = th->id;
            vh.int_arg = static_cast<int>(th->messages.size()) - 1;
            handle_v14_mouse_down(st, vh);
        }
    } else if (cmd == "pulse") { st.lens_tab = 5; st.right_open = true; refresh_pulse_events(st); }
    else if (cmd == "kb") { st.lens_tab = 6; st.right_open = true; refresh_kb_library(st); }
    else if (cmd == "relay") trigger_handoff(st);
    else if (cmd == "split") st.split_open = !st.split_open;
    else if (cmd == "settings") open_settings_modal(st, 2);
    else if (cmd == "conpty") { st.lens_tab = 4; st.lens_scroll = 0.0f; st.right_open = true; }
    else if (cmd == "gallery") open_lightbox(st, "", "", "");
}

bool StudioChrome::handle_v14_mouse_down(StudioState& st, const HitRect& hr) {
    switch (hr.kind) {
        case HitKind::LeftSectionSwitch:
            st.ov.v14.left_section = (hr.int_arg == 1) ? 1 : 0;
            st.rail_scroll = 0.0f; st.rail_scroll_target = 0.0f;
            if (st.ov.v14.left_section == 0) {
                st.ov.v14.active_room_id.clear();
                sync_composer_draft_target(st, 0, "thread:" + st.active_thread_id);
            } else if (st.ov.v14.active_room_id.empty() && !st.ov.v14.collab_rooms.empty()) {
                jump_to_collab_room(st, st.ov.v14.collab_rooms.front().room_id);
            }
            return true;
        case HitKind::RoomGroupToggle:
            if (st.ov.v14.collapsed_room_groups.count(hr.str_arg)) st.ov.v14.collapsed_room_groups.erase(hr.str_arg);
            else st.ov.v14.collapsed_room_groups.insert(hr.str_arg);
            return true;
        case HitKind::CollabRoomRow:
        case HitKind::BlockerJumpRoom:
            jump_to_collab_room(st, hr.str_arg);
            return true;
        case HitKind::CollabRoomArchive:
            archive_active_room(st, hr.str_arg);
            return true;
        case HitKind::NewRoomOpen:
            st.ov.v14.new_room_open = true;
            st.ov.v14.new_room_members.clear();
            st.ov.v14.new_room_members.insert("pm");
            st.focus = StudioState::FocusTarget::NewRoomTitle;
            return true;
        case HitKind::NewRoomClose:
            st.ov.v14.new_room_open = false;
            st.focus = StudioState::FocusTarget::Composer;
            return true;
        case HitKind::NewRoomBody:
            return true;
        case HitKind::NewRoomKindToggle:
            st.ov.v14.new_room_kind = hr.int_arg;
            return true;
        case HitKind::NewRoomTitleInput:
            st.focus = StudioState::FocusTarget::NewRoomTitle;
            return true;
        case HitKind::NewRoomTopicInput:
            st.focus = StudioState::FocusTarget::NewRoomTopic;
            return true;
        case HitKind::NewRoomMemberToggle:
            if (st.ov.v14.new_room_members.count(hr.str_arg)) st.ov.v14.new_room_members.erase(hr.str_arg);
            else st.ov.v14.new_room_members.insert(hr.str_arg);
            return true;
        case HitKind::NewRoomSubmit:
            submit_new_collab_room(st);
            return true;
        case HitKind::RemoveQuoteChip: {
            int p = (hr.str_arg == "1" && st.split_open) ? 1 : 0;
            auto& v = st.ov.v14.quote_chips[p];
            if (hr.int_arg >= 0 && hr.int_arg < static_cast<int>(v.size())) v.erase(v.begin() + hr.int_arg);
            return true;
        }
        case HitKind::RemoveAttachmentChip:
            if (hr.int_arg >= 0 && hr.int_arg < static_cast<int>(st.composer_attachments.size())) {
                st.composer_attachments.erase(st.composer_attachments.begin() + hr.int_arg);
            }
            return true;
        case HitKind::ComposerSendModeToggle:
            st.ov.v14.send_mode = (st.ov.v14.send_mode == "steer") ? "queue" : "steer";
            show_toast(st, st.ov.v14.send_mode == "steer" ? "运行中策略：立即插话纠偏 (Steer)" : "运行中策略：排队顺序派发 (Queue)");
            return true;
        case HitKind::PulseRefresh:
            refresh_pulse_events(st);
            show_toast(st, "已刷新全员脉搏动态流");
            return true;
        case HitKind::PulseFilterSeat:
            st.ov.v14.pulse_filter_seat = hr.str_arg;
            refresh_pulse_events(st);
            return true;
        case HitKind::SaveVaultAnchor: {
            auto tit = st.threads.find(hr.str_arg);
            if (tit != st.threads.end() && hr.int_arg >= 0 && hr.int_arg < static_cast<int>(tit->second.messages.size()) && pipe_call_) {
                const auto& m = tit->second.messages[static_cast<size_t>(hr.int_arg)];
                std::string sum = m.paragraphs.empty() ? tit->second.title : m.paragraphs[0];
                Json p = Json::object();
                p["thread_id"] = tit->second.id;
                p["session_id"] = tit->second.session_id;
                p["title"] = tit->second.seat + " · 记忆锚点";
                p["summary"] = sum.size() > 280 ? sum.substr(0, 280) : sum;
                Json resp;
                if (pipe_call_("save_vault_anchor", p, resp) && resp.get_bool("ok")) {
                    show_toast(st, "已存入抗压缩 Vault 记忆锚点：" + resp.at_or_null("anchor").get_str("id"));
                }
            }
            return true;
        }
        default:
            return handle_kb_mouse_down(st, hr);
    }
}

bool StudioChrome::handle_v14_key_down(StudioState& st, WPARAM vk, bool shift, bool ctrl) {
    if (handle_kb_key_input(st, vk, shift, ctrl)) return true;
    if (st.ov.v14.new_room_open) {
        if (vk == VK_ESCAPE) { st.ov.v14.new_room_open = false; st.focus = StudioState::FocusTarget::Composer; return true; }
        auto* buf = (st.focus == StudioState::FocusTarget::NewRoomTopic) ? &st.ov.v14.new_room_topic : &st.ov.v14.new_room_title;
        auto* cur = (st.focus == StudioState::FocusTarget::NewRoomTopic) ? &st.ov.v14.cur_new_room_topic : &st.ov.v14.cur_new_room_title;
        if (textedit::handle_edit_key(*buf, *cur, vk, shift, ctrl, false, 240)) return true;
        if (vk == VK_RETURN && !shift) { submit_new_collab_room(st); return true; }
        return true;
    }
    // Ctrl+V bitmap screenshot capture when composer focused
    if (ctrl && (vk == 'V' || vk == 'v') && st.focus == StudioState::FocusTarget::Composer) {
        if (paste_clipboard_image_if_present(st)) return true;
    }
    // Ctrl+Shift+Q quick-quote last message into amber chip
    if (ctrl && shift && (vk == 'Q' || vk == 'q') && st.focus == StudioState::FocusTarget::Composer) {
        int p = (st.split_open && st.active_pane == 1) ? 1 : 0;
        if (const auto* th = st.pane_thread(p)) {
            if (!th->messages.empty()) {
                const auto& lm = th->messages.back();
                std::string qt = lm.paragraphs.empty() ? th->seat : lm.paragraphs[0];
                if (qt.size() > 64) qt = qt.substr(0, 64) + "...";
                st.ov.v14.quote_chips[p].push_back({ lm.author, qt });
                show_toast(st, "已将最近回复作为 @[Quote] 芯片附入发令框");
                return true;
            }
        }
    }
    return false;
}

bool StudioChrome::handle_v14_char(StudioState& st, wchar_t ch) {
    if (handle_kb_char(st, ch)) return true;
    if (!st.ov.v14.new_room_open || ch < 32) return false;
    auto* buf = (st.focus == StudioState::FocusTarget::NewRoomTopic) ? &st.ov.v14.new_room_topic : &st.ov.v14.new_room_title;
    auto* cur = (st.focus == StudioState::FocusTarget::NewRoomTopic) ? &st.ov.v14.cur_new_room_topic : &st.ov.v14.cur_new_room_title;
    textedit::insert_char(*buf, *cur, ch, 240);
    return true;
}

bool StudioChrome::handle_v14_ime(StudioState& st, const std::wstring& comp, bool finalized) {
    if (handle_kb_ime(st, comp, finalized)) return true;
    if (!st.ov.v14.new_room_open) return false;
    if (!finalized) { st.ime_comp = comp; return true; }
    st.ime_comp.clear();
    auto* buf = (st.focus == StudioState::FocusTarget::NewRoomTopic) ? &st.ov.v14.new_room_topic : &st.ov.v14.new_room_title;
    auto* cur = (st.focus == StudioState::FocusTarget::NewRoomTopic) ? &st.ov.v14.cur_new_room_topic : &st.ov.v14.cur_new_room_title;
    textedit::insert_text(*buf, *cur, comp, 240);
    return true;
}

} // namespace shuji
