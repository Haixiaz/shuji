// Named-Pipe Daemon Actions: Dynamic Focused-Seat Tidal Handoff, ExecMode RPC, Multi-File Annot & ConPTY Probe (v1.1)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include "../kernel/guard_hook.hpp"
#include <algorithm>
#include <filesystem>
#include <thread>

namespace shuji {

using namespace uidraw;

namespace {
bool is_builtin_ws_id(const std::string& ws_id) {
    return ws_id == "ws_core" || ws_id == "ws_art" || ws_id == "ws_reel" || ws_id == "ws_isolated";
}
} // namespace

void StudioChrome::show_toast(StudioState& st, const std::string& msg) {
    st.toast_text = msg;
    st.toast_timer = 3.2f;
}

void StudioChrome::refresh_snapshot_now(StudioState& st) {
    if (!pipe_call_) return;
    Json snap;
    if (pipe_call_("get_snapshot", Json::object(), snap)) apply_daemon_snapshot(st, snap);
}

void StudioChrome::select_thread(StudioState& st, const std::string& tid) {
    auto it = st.threads.find(tid);
    if (it == st.threads.end()) return;
    it->second.has_unread = false;
    it->second.last_seen_msg_count = it->second.messages.size();
    st.ov.collab.left_section = 0;
    st.ov.collab.active_room_id.clear();
    int tp = (st.split_open && st.active_pane == 1) ? 1 : 0;
    sync_composer_draft_target(st, tp, "thread:" + tid);
    if (tp == 1) { st.split_thread_id = tid; st.split_scroll = 99999.0f; st.split_scroll_target = 99999.0f; }
    else { st.active_thread_id = tid; st.msg_scroll = 99999.0f; st.msg_scroll_target = 99999.0f; }
    st.active_annot_line = -1; st.active_annot_file.clear(); st.split_picker_open = false;
    if (!st.rail_pinned) st.left_open = false;
}

// Dynamically act on the CURRENTLY FOCUSED SEAT (never hardcoded "core" / "Codex"!)
void StudioChrome::trigger_handoff(StudioState& st) {
    auto* th = st.focused_thread();
    std::string target_seat = th ? th->id : st.active_thread_id;
    if (target_seat.empty()) target_seat = "core";
    std::string from_eng = (th && !th->platform.empty()) ? th->platform : "Codex";

    st.handoff_wave = 0.005f;
    st.handoff_active = true;
    st.target_stream = 0.82f;
    st.handoff_triggered = true;

    if (pipe_call_) {
        Json p = Json::object();
        p["seat_id"] = target_seat;
        p["from_engine"] = from_eng;
        p["spawn_worker"] = true;
        Json resp;
        if (pipe_call_("trigger_handoff", p, resp) && resp.get_bool("ok")) {
            refresh_snapshot_now(st);
            if (st.split_open && st.active_pane == 1) { st.split_scroll = 99999.0f; st.split_scroll_target = 99999.0f; }
            else { st.msg_scroll = 99999.0f; st.msg_scroll_target = 99999.0f; }
            show_toast(st, "已为「" + (th ? th->seat : target_seat) + "」落盘交接锚点并拉起独立接力副本");
            return;
        }
    }
    show_toast(st, "已触发流内接棒光波（请确认 shujid 已运行）");
}

void StudioChrome::toggle_codex(StudioState& st) {
    st.codex_disabled = !st.codex_disabled;
    st.handoff_wave = 0.005f;
    st.handoff_active = true;
    st.target_stream = 0.72f;
    if (pipe_call_) {
        Json p = Json::object();
        p["disabled"] = st.codex_disabled;
        Json resp;
        pipe_call_("toggle_codex", p, resp);
        refresh_snapshot_now(st);
    }
    show_toast(st, st.codex_disabled
        ? "已停用 Codex（engineOff）：相关席位自动启用备选接力通道"
        : "已恢复 Codex 实时通道");
}

void StudioChrome::toggle_revert(StudioState& st, const std::string& decision_id) {
    std::string did = decision_id;
    if (did.empty()) {
        for (const auto& d : st.decisions) {
            if (!d.repo_path.empty() && !d.revert_point.empty()) { did = d.id; break; }
        }
        if (did.empty() && !st.decisions.empty()) did = st.decisions.front().id;
    }
    if (did.empty()) {
        show_toast(st, "当前无带 revert_point 的历史合入决策可回滚");
        return;
    }
    if (pipe_call_) {
        Json p = Json::object();
        p["decision_id"] = did;
        Json resp;
        if (pipe_call_("revert_decision", p, resp)) {
            if (resp.get_bool("ok")) {
                refresh_snapshot_now(st);
                show_toast(st, "已执行真实 git revert 回滚 (" + did + ")");
            } else {
                show_toast(st, "回滚未执行：" + resp.get_str("error", resp.get_str("reason", "无有效提交哈希")));
            }
            return;
        }
    }
    show_toast(st, "回滚失败：未连接到 shujid 守护进程");
}

void StudioChrome::choose_cut(StudioState& st, const std::string& cut) {
    st.selected_cut = cut;
    st.target_stream = 0.65f;
    if (pipe_call_) {
        Json p = Json::object();
        p["thread_id"] = st.focused_thread() ? st.focused_thread()->id : "media";
        p["cut"] = cut;
        Json resp;
        pipe_call_("set_shot_cut", p, resp);
        refresh_snapshot_now(st);
    }
    show_toast(st, "已记录切法 " + cut + " 裁决至 shuji.db");
}

void StudioChrome::commit_ws_rename(StudioState& st, bool cancel) {
    if (st.editing_ws_id.empty()) return;
    std::string id = st.editing_ws_id;
    std::string next = cancel ? "" : wide_to_utf8(st.ws_edit_text);
    while (!next.empty() && (next.front() == ' ' || next.front() == '\t')) next.erase(next.begin());
    while (!next.empty() && (next.back() == ' ' || next.back() == '\t')) next.pop_back();
    st.editing_ws_id.clear();
    st.ws_edit_text.clear();
    st.focus = StudioState::FocusTarget::Composer;

    if (!next.empty()) {
        for (auto& w : st.workspaces) {
            if (w.id == id && w.name != next) {
                w.name = next;
                if (pipe_call_) {
                    Json p = Json::object();
                    p["ws_id"] = id;
                    p["name"] = next;
                    Json resp;
                    pipe_call_("rename_workspace", p, resp);
                }
                show_toast(st, "已保存自定义星域名称：" + next);
                break;
            }
        }
    }
}

void StudioChrome::add_custom_workspace(StudioState& st) {
    int idx = static_cast<int>(st.workspaces.size()) + 1;
    std::string name = "新建分类 " + std::to_string(idx);
    std::string new_ws = "ws_custom_" + std::to_string(now_epoch_ms());

    if (pipe_call_) {
        Json p = Json::object();
        p["name"] = name;
        p["tag"] = "Custom Domain";
        Json resp;
        if (pipe_call_("add_workspace", p, resp) && resp.get_bool("ok")) {
            new_ws = resp.get_str("ws_id", new_ws);
            refresh_snapshot_now(st);
        }
    }
    if (st.find_ws(new_ws) == nullptr || st.find_ws(new_ws)->id != new_ws) {
        st.workspaces.push_back({ new_ws, name, "Custom Domain" });
    }
    st.editing_ws_id = new_ws;
    st.ws_edit_text = utf8_w(name);
    st.focus = StudioState::FocusTarget::WsRename;
    st.rail_scroll = 99999.0f;
}

void StudioChrome::delete_custom_workspace(StudioState& st, const std::string& ws_id) {
    if (is_builtin_ws_id(ws_id)) {
        show_toast(st, "内置核心分类不可删除，可点击名称重命名");
        return;
    }
    if (pipe_call_) {
        Json p = Json::object();
        p["ws_id"] = ws_id;
        Json resp;
        if (pipe_call_("delete_workspace", p, resp) && resp.get_bool("ok")) {
            refresh_snapshot_now(st);
            show_toast(st, "已删除自定义分类（其下会话已安全归并）");
            return;
        }
    }
    st.workspaces.erase(std::remove_if(st.workspaces.begin(), st.workspaces.end(),
        [&](const WorkspaceGroup& g) { return g.id == ws_id; }), st.workspaces.end());
}

void StudioChrome::move_thread_to_ws(StudioState& st, const std::string& tid, const std::string& ws_id) {
    st.moving_thread_id.clear();
    if (tid.empty() || ws_id.empty()) return;
    if (pipe_call_) {
        Json p = Json::object();
        p["thread_id"] = tid;
        p["ws_id"] = ws_id;
        Json resp;
        if (pipe_call_("move_thread_workspace", p, resp) && resp.get_bool("ok")) {
            refresh_snapshot_now(st);
            show_toast(st, "已将该对话移入新分类");
            return;
        }
    }
    auto it = st.threads.find(tid);
    if (it != st.threads.end()) it->second.ws_id = ws_id;
}

void StudioChrome::reorder_thread_to_slot(StudioState& st, const std::string& tid, const std::string& ws_id, int insert_idx) {
    st.moving_thread_id.clear();
    if (tid.empty() || ws_id.empty()) return;
    auto tit = st.threads.find(tid);
    if (tit == st.threads.end()) return;

    tit->second.ws_id = ws_id;
    std::vector<std::string> next_order;
    next_order.reserve(st.thread_order.size() + 1);
    for (const auto& grp : st.workspaces) {
        std::vector<std::string> bucket;
        for (const auto& id : st.thread_order) {
            if (id == tid) continue;
            auto it = st.threads.find(id);
            if (it != st.threads.end() && it->second.ws_id == grp.id) bucket.push_back(id);
        }
        if (grp.id == ws_id) {
            int pos = (insert_idx < 0) ? static_cast<int>(bucket.size()) : std::clamp(insert_idx, 0, static_cast<int>(bucket.size()));
            bucket.insert(bucket.begin() + pos, tid);
        }
        for (const auto& id : bucket) next_order.push_back(id);
    }
    for (const auto& id : st.thread_order) {
        if (std::find(next_order.begin(), next_order.end(), id) == next_order.end()) next_order.push_back(id);
    }
    st.thread_order = next_order;
    int ord = 10;
    for (const auto& id : st.thread_order) {
        auto it = st.threads.find(id);
        if (it != st.threads.end()) it->second.sort_order = ord;
        ord += 10;
    }

    if (pipe_call_) {
        Json p = Json::object();
        p["thread_id"] = tid;
        p["ws_id"] = ws_id;
        Json arr = Json::array();
        for (const auto& id : st.thread_order) arr.push_back(id);
        p["ordered_ids"] = std::move(arr);
        auto cb = pipe_call_;
        std::thread([cb, p = std::move(p)]() {
            Json resp;
            cb("reorder_thread", p, resp);
        }).detach();
    }
    const auto* w = st.find_ws(ws_id);
    show_toast(st, std::string("已落盘排序 →「") + (w ? w->name : ws_id) + "」");
}

void StudioChrome::remove_custom_thread(StudioState& st, const std::string& tid) {
    if (pipe_call_) {
        Json p = Json::object();
        p["thread_id"] = tid;
        Json resp;
        if (pipe_call_("remove_thread", p, resp) && resp.get_bool("ok")) {
            refresh_snapshot_now(st);
            show_toast(st, "已从星脉解绑该自定义会话（原本地会话不受影响）");
            return;
        }
    }
    show_toast(st, "内置核心席位不可移除");
}

// Pass real st.exec_mode ("Auto"/"Review"/"Plan") & file-scoped annotations in RPC!
void StudioChrome::send_composer_message(StudioState& st, int pane_idx) {
    pane_idx = (pane_idx == 1 && st.split_open) ? 1 : 0;
    if (try_send_collab_room_message(st, pane_idx)) return;
    std::string raw = wide_to_utf8(st.composer_text[pane_idx]);
    while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\n')) raw.erase(raw.begin());
    while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\n')) raw.pop_back();
    if (raw.empty() && st.pending_annotations[pane_idx].empty() && st.composer_attachments.empty() && st.ov.collab.quote_chips[pane_idx].empty()) return;
    Json q_arr = Json::array();
    for (const auto& qc : st.ov.collab.quote_chips[pane_idx]) { Json o = Json::object(); o["author"] = qc.author; o["text"] = qc.text; q_arr.push_back(std::move(o)); }
    st.ov.collab.quote_chips[pane_idx].clear();
    Json att_arr = Json::array();
    if (!st.composer_attachments.empty()) {
        for (const auto& ap : st.composer_attachments) { att_arr.push_back(ap); if (!raw.empty()) raw += "\n"; raw += "[附件] " + ap; }
        st.composer_attachments.clear();
    }

    st.intent_menu_open = false;
    auto* th = st.pane_thread(pane_idx);
    if (!th) return;

    auto fw = GuardHook::check_command(raw);
    if (!fw.allowed) {
        show_toast(st, "[" + fw.rule_id + "] " + fw.reason);
        return;
    }
    auto pfw = GuardHook::check_claude_wall("composer_target", th->platform + " " + th->short_eng);
    if (!pfw.allowed) {
        show_toast(st, "[ENGINE_FIREWALL] 仅允许向 Antigravity / Codex / DeepSeek 三端通道发送指令");
        return;
    }

    MessageItem um;
    um.role = "user";
    um.author = st.ov.privacy_mask ? "Studio Lead" : "Studio Lead";
    um.time = now_hhmm();
    Json ann_j = Json::array();
    if (!st.pending_annotations[pane_idx].empty()) {
        std::string joined;
        for (const auto& a : st.pending_annotations[pane_idx]) {
            if (!joined.empty()) joined += "\n";
            std::string fprefix = a.file.empty() ? "" : ("[" + a.file + "] ");
            joined += fprefix + "L" + std::to_string(a.ln) + " 批注：" + a.text;
            Json aj = Json::object();
            aj["ln"] = a.ln;
            aj["text"] = a.text;
            if (!a.file.empty()) aj["file"] = a.file;
            ann_j.push_back(std::move(aj));
        }
        um.paragraphs.push_back(joined);
    }
    if (!raw.empty()) um.paragraphs.push_back(raw);
    th->messages.push_back(std::move(um));

    st.pending_annotations[pane_idx].clear();
    st.composer_text[pane_idx].clear();
    persist_active_composer_draft(st, pane_idx);
    st.target_stream = 0.84f;
    if (pane_idx == 1) { st.split_scroll = 99999.0f; st.split_scroll_target = 99999.0f; }
    else { st.msg_scroll = 99999.0f; st.msg_scroll_target = 99999.0f; }

    if (pipe_call_) {
        Json p = Json::object();
        p["thread_id"] = th->id;
        p["text"] = raw;
        p["exec_mode"] = st.exec_mode;
        p["send_mode"] = st.ov.collab.send_mode;
        p["annotations"] = std::move(ann_j);
        if (!q_arr.as_array().empty()) p["quotes"] = std::move(q_arr);
        if (!att_arr.as_array().empty()) p["attachments"] = std::move(att_arr);
        Json resp;
        if (pipe_call_("send_message", p, resp)) {
            apply_daemon_snapshot(st, resp);
            show_toast(st, "已按 [" + st.exec_mode + "/" + st.ov.collab.send_mode + "] 派发至 [" + th->platform + "] " + th->seat);
        } else {
            show_toast(st, "派发失败：未连接到 shujid 守护进程");
        }
    }
}

void StudioChrome::toggle_plugin(StudioState& st, const std::string& dir, bool enable) {
    if (!pipe_call_) return;
    Json p = Json::object();
    p["dir"] = dir;
    p["enable"] = enable;
    Json resp;
    if (pipe_call_("toggle_plugin", p, resp) && resp.get_bool("ok")) {
        refresh_snapshot_now(st);
        show_toast(st, (enable ? "已启用插件：" : "已停用插件：") + dir + "（已同步三端）");
    } else {
        show_toast(st, "插件切换受限：" + resp.get_str("error", "受保护核心插件"));
    }
}

void StudioChrome::sync_all_plugin_mirrors(StudioState& st) {
    if (!pipe_call_) return;
    Json resp;
    if (pipe_call_("sync_plugin_mirrors", Json::object(), resp) && resp.get_bool("ok")) {
        refresh_snapshot_now(st);
        show_toast(st, "已完成本地三端插件目录 SHA-256 镜像同步");
    } else {
        show_toast(st, "三端同步失败：" + resp.get_str("error", "检查权限"));
    }
}

void StudioChrome::open_in_explorer(StudioState& st, const std::string& path) {
    if (path.empty()) return;
    if (pipe_call_) {
        Json p = Json::object();
        p["path"] = path;
        Json resp;
        if (pipe_call_("open_path_in_explorer", p, resp) && resp.get_bool("ok")) {
            show_toast(st, "已在资源管理器定位文件/目录");
            return;
        }
    }
    show_toast(st, "无法定位路径：" + path);
}

void StudioChrome::open_lightbox(StudioState& st, const std::string& path, const std::string& title, const std::string& kind) {
    std::string p = path, t = title, k = kind;
    int found_idx = -1;
    if (p.empty() && !st.workspace_media.empty()) {
        found_idx = 0;
        p = st.workspace_media[0].path;
        t = st.workspace_media[0].name;
        k = st.workspace_media[0].kind;
    } else {
        for (size_t i = 0; i < st.workspace_media.size(); ++i) {
            if (to_lower_ascii(st.workspace_media[i].path) == to_lower_ascii(p)) { found_idx = static_cast<int>(i); break; }
        }
    }
    if (p.empty()) { show_toast(st, "当前多工作区未发现可预览图片或视频素材"); return; }
    st.lightbox_open = true;
    st.lightbox_path = p;
    st.lightbox_title = t.empty() ? p : t;
    st.lightbox_kind = k.empty() ? "image" : k;
    st.lightbox_media_idx = found_idx;
    st.lightbox_zoom = 1.0f;
    st.lightbox_pan_x = 0.0f;
    st.lightbox_pan_y = 0.0f;
    st.lightbox_dragging = false;
    if (st.lightbox_kind == "video") st.active_video_path = p;
}

void StudioChrome::step_lightbox_media(StudioState& st, int delta) {
    if (st.workspace_media.empty()) return;
    int n = static_cast<int>(st.workspace_media.size());
    int cur = (st.lightbox_media_idx >= 0 && st.lightbox_media_idx < n) ? st.lightbox_media_idx : 0;
    int nxt = (cur + delta + n) % n;
    const auto& m = st.workspace_media[static_cast<size_t>(nxt)];
    st.lightbox_media_idx = nxt;
    st.lightbox_path = m.path;
    st.lightbox_title = m.tag + " · " + m.name;
    st.lightbox_kind = m.kind;
    st.lightbox_zoom = 1.0f;
    st.lightbox_pan_x = 0.0f;
    st.lightbox_pan_y = 0.0f;
    st.shot_playing = false;
    if (m.kind == "video") { st.active_video_path = m.path; st.shot_time = 0.0; }
}

void StudioChrome::launch_conpty_probe(StudioState& st) {
    if (!pipe_call_) { show_toast(st, "无法启动 ConPTY：shujid 未连接"); return; }
    const auto* th = st.focused_thread();
    std::string cwd = (th && !th->repo_path.empty()) ? th->repo_path : (st.ov.workspace_only_active ? "" : wide_to_utf8(resolve_dsh_root().wstring()));
    std::string seat = th ? th->id : "maint";
    Json p = Json::object();
    p["seat_id"] = seat;
    p["label"] = "Workspace Status Probe";
    p["cwd"] = cwd;
    p["cmd"] = "cmd.exe /c \"echo [ConPTY v1.1] CWD=%CD% & git --no-optional-locks status --short -b 2>nul || dir /b\"";
    p["async"] = true;
    Json resp;
    if (pipe_call_("run_conpty_cmd", p, resp) && resp.get_bool("ok")) {
        refresh_snapshot_now(st);
        show_toast(st, "已通过原生 CreatePseudoConsole 启动诊断流");
    }
}

void StudioChrome::update_intent_menu(StudioState& st, int pane_idx) {
    pane_idx = (pane_idx == 1 && st.split_open) ? 1 : 0;
    const auto& txt = st.composer_text[pane_idx];
    if (!txt.empty() && txt.back() == L'@') {
        st.intent_menu_open = true; st.intent_mode = 1; st.intent_pane = pane_idx;
    } else if (!txt.empty() && txt.front() == L'/' && txt.size() <= 2) {
        st.intent_menu_open = true; st.intent_mode = 2; st.intent_pane = pane_idx;
    } else {
        st.intent_menu_open = false; st.intent_mode = 0;
    }
}

void StudioChrome::apply_scrub_x(StudioState& st, float x) {
    float w = std::max(1.0f, st.active_scrub_rect.right - st.active_scrub_rect.left);
    st.shot_time = static_cast<double>(std::clamp((x - st.active_scrub_rect.left) / w, 0.0f, 1.0f)) * st.shot_duration;
}

void StudioChrome::apply_scrollbar_y(StudioState& st, int pane_idx, float y) {
    if (pane_idx < 0 || pane_idx > 1) return;
    const auto& tr = st.scrollbar_track[pane_idx];
    float ratio = std::clamp((y - tr.top) / std::max(1.0f, tr.bottom - tr.top), 0.0f, 1.0f);
    if (pane_idx == 1) { st.split_scroll = ratio * st.split_max_scroll; st.split_scroll_target = st.split_scroll; }
    else { st.msg_scroll = ratio * st.msg_max_scroll; st.msg_scroll_target = st.msg_scroll; }
}

} // namespace shuji
