// Mouse Move & Click Hit-Testing Engine (Multi-File Diff Tabs, File-Scoped Annot & ConPTY Trigger)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <commdlg.h>
#include <shellapi.h>

namespace shuji {

using namespace uidraw;

namespace {
void split_pane_and_file(const std::string& arg, bool split_open, int& out_pane, std::string& out_file) {
    auto pos = arg.find('|');
    std::string pstr = (pos != std::string::npos) ? arg.substr(0, pos) : arg;
    out_file = (pos != std::string::npos) ? arg.substr(pos + 1) : "";
    out_pane = (pstr == "1" && split_open) ? 1 : 0;
}
} // namespace

void StudioChrome::on_mouse_move(StudioState& st, float x, float y, float w, float h) {
    st.cursor_x = x;
    st.cursor_y = y;
    st.target_mx = (x / std::max(1.0f, w) - 0.5f) * 2.0f;
    st.target_my = (0.5f - y / std::max(1.0f, h)) * 2.0f;

    if (st.dragging_scrollbar_pane >= 0) {
        apply_scrollbar_y(st, st.dragging_scrollbar_pane, y);
        return;
    }
    if (st.lightbox_dragging && st.lightbox_open) {
        st.lightbox_pan_x = st.lightbox_pan_sx + (x - st.lightbox_drag_sx);
        st.lightbox_pan_y = st.lightbox_pan_sy + (y - st.lightbox_drag_sy);
        return;
    }
    if (st.scrubbing) {
        apply_scrub_x(st, x);
        return;
    }
    if (!st.drag_press_tid.empty()) {
        if (st.dragging_thread_id.empty()) {
            float ddx = x - st.drag_press_x, ddy = y - st.drag_press_y;
            if (ddx * ddx + ddy * ddy > 18.0f) {
                st.dragging_thread_id = st.drag_press_tid;
                st.drag_card_y = y - st.drag_grab_dy;
                st.left_open = true;
            }
        }
        if (!st.dragging_thread_id.empty()) {
            st.left_open = true;
            st.drag_hover_ws_id.clear();
            float probe_y = (y - st.drag_grab_dy) + 28.0f;
            for (const auto& [ws_id, zrc] : st.ws_drop_zones) {
                if (probe_y >= zrc.top - 4.0f && probe_y <= zrc.bottom + 8.0f && x <= zrc.right + 72.0f) {
                    st.drag_hover_ws_id = ws_id;
                    break;
                }
            }
            if (st.drag_hover_ws_id.empty() && !st.ws_drop_zones.empty()) {
                if (probe_y < st.ws_drop_zones.front().second.top) st.drag_hover_ws_id = st.ws_drop_zones.front().first;
                else if (probe_y > st.ws_drop_zones.back().second.bottom) st.drag_hover_ws_id = st.ws_drop_zones.back().first;
            }
            return;
        }
    }

    st.hovered_hit_idx = -1;
    st.hovered_dag.clear();
    for (int i = static_cast<int>(st.hits.size()) - 1; i >= 0; --i) {
        if (pt_in_rect(x, y, st.hits[i].rect)) {
            st.hovered_hit_idx = i;
            if (st.hits[i].kind == HitKind::DagNode) {
                auto pos = st.hits[i].str_arg.find('|');
                if (pos != std::string::npos) st.hovered_dag = st.hits[i].str_arg.substr(pos + 1);
            } else if (st.hits[i].kind == HitKind::ReviewCardToggle) {
                st.hovered_dag = st.hits[i].str_arg;
            }
            break;
        }
    }

    if (st.pure_canvas || st.xray_on() || st.lightbox_open || st.conv_picker_open || st.ov.settings_open || st.ov.new_seat_open || st.intro_active) return;

    st.left_prox = std::max(0.16f, 1.0f - x / 136.0f);
    st.right_prox = std::max(0.16f, 1.0f - (w - x) / 116.0f);

    if (y <= 26.0f && x > 220.0f && x < w - 210.0f) st.top_engaged = true;
    else if (y > 62.0f) st.top_engaged = false;

    if (x <= 46.0f && y > 52.0f && y < h - 52.0f) st.left_open = true;
    else if (!st.rail_pinned && !st.ov.account_popover_open && st.left_open && st.editing_ws_id.empty() && st.moving_thread_id.empty() &&
             st.dragging_thread_id.empty() && st.drag_press_tid.empty() && x > 344.0f) st.left_open = false;

    if (x >= w - 34.0f && y > 52.0f && y < h - 52.0f) st.right_open = true;
    else if (st.right_open && st.focus != StudioState::FocusTarget::ConPtyInput && x < w - 410.0f) st.right_open = false;
}

void StudioChrome::on_mouse_down(StudioState& st, float x, float y, float w, float h) {
    if (st.intro_active) {
        if (st.intro_elapsed < st.intro_duration * 0.72f) {
            st.intro_speed = 5.0f;
            return;
        }
    }
    if (!st.editing_ws_id.empty() && x > 312.0f) commit_ws_rename(st, false);

    if (st.split_open && !st.pure_canvas && !st.xray_on() && !st.lightbox_open && !st.conv_picker_open && !st.ov.settings_open && !st.ov.new_seat_open) {
        float left_pad = st.rail_pinned ? (312.0f * st.left_anim) : 0.0f;
        bool in_left_veil = (st.left_anim > 0.5f && x < 312.0f);
        bool in_right_lens = (st.right_anim > 0.5f && x > w - 378.0f);
        if (!in_left_veil && !in_right_lens && y > 52.0f) {
            float mid = left_pad + (w - left_pad) * 0.5f;
            st.active_pane = (x >= mid) ? 1 : 0;
        }
    }

    for (int i = static_cast<int>(st.hits.size()) - 1; i >= 0; --i) {
        const auto& hr = st.hits[i];
        if (!pt_in_rect(x, y, hr.rect)) continue;
        switch (hr.kind) {
            case HitKind::WinMin: if (on_min_) on_min_(); return;
            case HitKind::WinMax: if (on_max_) on_max_(); return;
            case HitKind::WinClose: if (on_close_) on_close_(); return;
            case HitKind::CornerTL:
            case HitKind::PinRail:
                st.rail_pinned = !st.rail_pinned;
                st.left_open = st.rail_pinned;
                show_toast(st, st.rail_pinned ? "已钉住左缘星脉轨" : "星脉已恢复隐性边缘自动显露");
                return;
            case HitKind::CornerTR:
            case HitKind::LensPure: st.pure_canvas = !st.pure_canvas; return;
            case HitKind::CornerBL:
                st.lens_tab = 3;
                st.lens_scroll = 0.0f;
                st.right_open = true;
                return;
            case HitKind::CornerBR:
            case HitKind::TopCmdSplit:
                st.split_open = !st.split_open;
                st.split_picker_open = false;
                if (!st.split_open) st.active_pane = 0;
                return;
            case HitKind::TopCmdGallery: open_lightbox(st, "", "", ""); return;
            case HitKind::EdgeLeft: st.left_open = true; return;
            case HitKind::EdgeRight: st.right_open = true; return;
            case HitKind::TopCmdRelay: trigger_handoff(st); return;
            case HitKind::TopCmdXray: st.xray_pinned = !st.xray_pinned; return;
            case HitKind::LensTab: st.lens_tab = hr.int_arg; st.lens_scroll = 0.0f; return;
            case HitKind::ToggleCodex: toggle_codex(st); return;
            case HitKind::ConPtyProbe: launch_conpty_probe(st); return;
            case HitKind::ConPtyKill:
                if (pipe_call_ && !hr.str_arg.empty()) {
                    Json p = Json::object(); p["stream_id"] = hr.str_arg;
                    Json resp;
                    if (pipe_call_("kill_conpty_session", p, resp) && resp.get_bool("ok", false)) {
                        refresh_snapshot_now(st);
                        show_toast(st, "已终止 ConPTY 子进程：" + hr.str_arg);
                    }
                }
                return;
            case HitKind::WsTitle:
                if (!st.editing_ws_id.empty()) commit_ws_rename(st, false);
                st.editing_ws_id = hr.str_arg;
                if (auto* g = st.find_ws(hr.str_arg)) st.ws_edit_text = utf8_w(g->name);
                st.focus = StudioState::FocusTarget::WsRename;
                return;
            case HitKind::WsAdd: add_custom_workspace(st); return;
            case HitKind::WsDelete: delete_custom_workspace(st, hr.str_arg); return;
            case HitKind::WsAttachConv: open_conv_picker(st, hr.str_arg); return;
            case HitKind::WsDropTarget: move_thread_to_ws(st, st.moving_thread_id, hr.str_arg); return;
            case HitKind::ThreadMove:
                st.moving_thread_id = (st.moving_thread_id == hr.str_arg) ? "" : hr.str_arg;
                if (!st.moving_thread_id.empty()) show_toast(st, "请点击目标分类右侧「移入此处」");
                return;
            case HitKind::ThreadUnlink: remove_custom_thread(st, hr.str_arg); return;
            case HitKind::SeatRow:
                if (st.left_anim > 0.5f && x < 312.0f) {
                    st.drag_press_tid = hr.str_arg;
                    st.drag_press_x = x; st.drag_press_y = y; st.drag_press_s = st.elapsed_s;
                    st.drag_grab_dy = std::clamp(y - hr.rect.top, 8.0f, 48.0f);
                    st.drag_card_y = hr.rect.top;
                    st.dragging_thread_id.clear();
                    st.drag_hover_ws_id.clear();
                } else {
                    select_thread(st, hr.str_arg);
                }
                return;
            case HitKind::DelegationRow:
                st.active_pane = hr.int_arg;
                select_thread(st, hr.str_arg);
                return;
            case HitKind::DagNode: {
                auto pos = hr.str_arg.find('|');
                select_thread(st, pos != std::string::npos ? hr.str_arg.substr(0, pos) : hr.str_arg);
                return;
            }
            case HitKind::SplitThreadSwitch: st.split_picker_open = !st.split_picker_open; return;
            case HitKind::SplitThreadPick:
                st.split_thread_id = hr.str_arg;
                st.split_scroll = 0.0f;
                st.split_picker_open = false;
                st.active_pane = 1;
                return;
            case HitKind::SplitClose:
                st.split_open = false;
                st.split_picker_open = false;
                st.active_pane = 0;
                return;
            case HitKind::ScrollbarTrack:
                st.dragging_scrollbar_pane = hr.int_arg;
                apply_scrollbar_y(st, hr.int_arg, y);
                return;
            case HitKind::ConvPickerClose:
            case HitKind::ConvPickerLater: close_conv_picker(st); return;
            case HitKind::ConvPickerFilter:
                st.conv_picker_filter = hr.int_arg;
                st.conv_picker_scroll = 0.0f;
                return;
            case HitKind::ConvPickerToggle:
                if (hr.int_arg >= 0 && hr.int_arg < static_cast<int>(st.local_convs.size())) {
                    auto& lc = st.local_convs[static_cast<size_t>(hr.int_arg)];
                    if (!lc.bound) lc.selected = !lc.selected;
                }
                return;
            case HitKind::ConvPickerSelectAll: {
                const char* want = (st.conv_picker_filter == 1) ? "AGY" : (st.conv_picker_filter == 2 ? "Codex" : (st.conv_picker_filter == 3 ? "DSH" : ""));
                for (auto& lc : st.local_convs) {
                    if (lc.bound) continue;
                    if (want[0] && lc.platform != want) continue;
                    lc.selected = true;
                }
                return;
            }
            case HitKind::ConvPickerClear:
                for (auto& lc : st.local_convs) lc.selected = false;
                return;
            case HitKind::ConvPickerTargetWs:
                if (!st.workspaces.empty()) {
                    size_t cur = 0;
                    for (size_t wi = 0; wi < st.workspaces.size(); ++wi) {
                        if (st.workspaces[wi].id == st.conv_picker_ws_id) { cur = wi; break; }
                    }
                    st.conv_picker_ws_id = st.workspaces[(cur + 1) % st.workspaces.size()].id;
                }
                return;
            case HitKind::ConvPickerBatchBind: bind_selected_convs(st); return;
            case HitKind::ViewModeSwitch: set_view_mode(st, hr.int_arg); return;
            case HitKind::SeaStar:
            case HitKind::OrbitNode:
                set_view_mode(st, kViewStage);
                select_thread(st, hr.str_arg);
                return;
            case HitKind::OpenLightbox: {
                auto p1 = hr.str_arg.find('|');
                auto p2 = (p1 != std::string::npos) ? hr.str_arg.find('|', p1 + 1) : std::string::npos;
                if (p1 != std::string::npos && p2 != std::string::npos) {
                    open_lightbox(st, hr.str_arg.substr(p1 + 1, p2 - p1 - 1), hr.str_arg.substr(p2 + 1), hr.str_arg.substr(0, p1));
                } else {
                    open_lightbox(st, hr.str_arg, hr.str_arg, "image");
                }
                return;
            }
            case HitKind::OpenPathExplorer:
            case HitKind::PluginOpenDir: open_in_explorer(st, hr.str_arg); return;
            case HitKind::LightboxClose:
                st.lightbox_open = false;
                st.lightbox_dragging = false;
                st.shot_playing = false;
                return;
            case HitKind::LightboxPrev: step_lightbox_media(st, -1); return;
            case HitKind::LightboxNext: step_lightbox_media(st, +1); return;
            case HitKind::LightboxZoomIn: st.lightbox_zoom = std::clamp(st.lightbox_zoom * 1.25f, 0.25f, 6.0f); return;
            case HitKind::LightboxZoomOut: st.lightbox_zoom = std::clamp(st.lightbox_zoom * 0.80f, 0.25f, 6.0f); return;
            case HitKind::LightboxReset: st.lightbox_zoom = 1.0f; st.lightbox_pan_x = 0.0f; st.lightbox_pan_y = 0.0f; return;
            case HitKind::LightboxOpenFolder: open_in_explorer(st, st.lightbox_path); return;
            case HitKind::LightboxStage:
                st.lightbox_dragging = true;
                st.lightbox_drag_sx = x; st.lightbox_drag_sy = y;
                st.lightbox_pan_sx = st.lightbox_pan_x; st.lightbox_pan_sy = st.lightbox_pan_y;
                return;
            case HitKind::ShotPlayPause: st.shot_playing = !st.shot_playing; return;
            case HitKind::ShotStepPrev:
                st.shot_playing = false;
                st.shot_time = std::max(0.0, st.shot_time - (1.0 / 24.0));
                return;
            case HitKind::ShotStepNext:
                st.shot_playing = false;
                st.shot_time = std::min(st.shot_duration, st.shot_time + (1.0 / 24.0));
                return;
            case HitKind::ScrubStage:
                st.shot_playing = false;
                st.scrubbing = true;
                st.active_scrub_rect = hr.rect;
                apply_scrub_x(st, x);
                return;
            case HitKind::DiffFileTab:
                st.active_diff_file_idx[hr.str_arg] = hr.int_arg;
                st.active_annot_line = -1;
                return;
            case HitKind::DiffLine: {
                int p_idx = 0; std::string dfile;
                split_pane_and_file(hr.str_arg, st.split_open, p_idx, dfile);
                st.active_pane = p_idx;
                st.active_annot_pane = p_idx;
                if (st.active_annot_line == hr.int_arg && st.active_annot_file == dfile) {
                    st.active_annot_line = -1; st.active_annot_file.clear();
                } else {
                    st.active_annot_line = hr.int_arg; st.active_annot_file = dfile;
                }
                st.annot_text.clear();
                st.focus = (st.active_annot_line > 0) ? StudioState::FocusTarget::LineAnnot : StudioState::FocusTarget::Composer;
                return;
            }
            case HitKind::AnnotSubmit: {
                int p_idx = 0; std::string dfile;
                split_pane_and_file(hr.str_arg, st.split_open, p_idx, dfile);
                std::string txt = wide_to_utf8(st.annot_text);
                if (txt.empty()) txt = "请核对此行实现并补齐边界校验";
                st.pending_annotations[p_idx].push_back({ hr.int_arg, txt, dfile });
                st.active_annot_line = -1;
                st.active_annot_file.clear();
                st.annot_text.clear();
                st.active_pane = p_idx;
                st.focus = StudioState::FocusTarget::Composer;
                show_toast(st, "已将 " + (dfile.empty() ? "" : (dfile + " ")) + "L" + std::to_string(hr.int_arg) + " 批注打包附入底缘对话流");
                return;
            }
            case HitKind::RemoveAnnot: {
                int p_idx = (hr.str_arg == "1" && st.split_open) ? 1 : 0;
                auto& v = st.pending_annotations[p_idx];
                if (hr.int_arg >= 0 && hr.int_arg < static_cast<int>(v.size())) v.erase(v.begin() + hr.int_arg);
                return;
            }
            case HitKind::RevertToggle: toggle_revert(st, ""); return;
            case HitKind::DecisionRevert: toggle_revert(st, hr.str_arg); return;
            case HitKind::CutChoice: choose_cut(st, hr.str_arg); return;
            case HitKind::AskOption: {
                auto pos = hr.str_arg.find('|');
                if (pos != std::string::npos && pipe_call_) {
                    Json p = Json::object();
                    p["thread_id"] = hr.str_arg.substr(0, pos);
                    p["choice"] = hr.str_arg.substr(pos + 1);
                    p["exec_mode"] = st.exec_mode;
                    Json resp;
                    if (pipe_call_("answer_ask", p, resp)) {
                        apply_daemon_snapshot(st, resp);
                        show_toast(st, "已提交总监裁决：" + hr.str_arg.substr(pos + 1));
                    }
                }
                return;
            }
            case HitKind::HandoffBand: st.handoff_expanded = !st.handoff_expanded; return;
            case HitKind::ExecProgressToggle: st.exec_card_expanded = !st.exec_card_expanded; return;
            case HitKind::ComposerFloor:
                st.active_pane = (hr.int_arg == 1 && st.split_open) ? 1 : 0;
                st.focus = StudioState::FocusTarget::Composer;
                return;
            case HitKind::ComposerSend:
                st.active_pane = (hr.int_arg == 1 && st.split_open) ? 1 : 0;
                send_composer_message(st, st.active_pane);
                return;
            case HitKind::MinimapTick: {
                int p_idx = (hr.str_arg == "1" && st.split_open) ? 1 : 0;
                const auto& ancs = st.turn_anchors[p_idx];
                if (hr.int_arg >= 0 && hr.int_arg < static_cast<int>(ancs.size())) {
                    float target_y = std::max(0.0f, ancs[static_cast<size_t>(hr.int_arg)].y - 16.0f);
                    if (p_idx == 1) st.split_scroll_target = std::clamp(target_y, 0.0f, st.split_max_scroll);
                    else st.msg_scroll_target = std::clamp(target_y, 0.0f, st.msg_max_scroll);
                }
                return;
            }
            case HitKind::OpenCli: {
                std::wstring dir = hr.str_arg.empty() ? resolve_dsh_root().wstring() : utf8_to_wide(hr.str_arg);
                std::wstring arg = L"-d \"" + dir + L"\"";
                HINSTANCE r = ShellExecuteW(nullptr, L"open", L"wt.exe", arg.c_str(), dir.c_str(), SW_SHOWNORMAL);
                if (reinterpret_cast<intptr_t>(r) <= 32) {
                    ShellExecuteW(nullptr, L"open", L"powershell.exe", L"-NoExit", dir.c_str(), SW_SHOWNORMAL);
                }
                show_toast(st, "已在当前工作区目录拉起原生终端");
                return;
            }
            case HitKind::OpenRepoDir: open_in_explorer(st, hr.str_arg.empty() ? wide_to_utf8(resolve_dsh_root().wstring()) : hr.str_arg); return;
            case HitKind::ToggleRightLens: st.right_open = !st.right_open; return;
            case HitKind::MsgExpandToggle:
                if (st.expanded_msg_ids.count(hr.str_arg)) st.expanded_msg_ids.erase(hr.str_arg);
                else st.expanded_msg_ids.insert(hr.str_arg);
                return;
            case HitKind::DiffExpandToggle:
                if (st.expanded_diff_ids.count(hr.str_arg)) st.expanded_diff_ids.erase(hr.str_arg);
                else { st.expanded_diff_ids.insert(hr.str_arg); hydrate_seat_diff_on_demand(st, hr.str_arg); }
                return;
            case HitKind::ComposerAttach: {
                wchar_t buf[MAX_PATH] = {};
                OPENFILENAMEW ofn{};
                ofn.lStructSize = sizeof(ofn);
                ofn.lpstrFile = buf;
                ofn.nMaxFile = MAX_PATH;
                ofn.lpstrFilter = L"所有文件 (*.*)\0*.*\0图片与视频\0*.png;*.jpg;*.jpeg;*.mp4\0";
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
                if (GetOpenFileNameW(&ofn) && buf[0]) {
                    st.composer_attachments.push_back(wide_to_utf8(buf));
                    show_toast(st, "已附加文件至发令框");
                }
                return;
            }
            case HitKind::ComposerModelCycle:
                st.left_open = true;
                show_toast(st, "可在左侧星脉切席位，或输入 @ 唤起全量已绑席位扇出");
                return;
            case HitKind::ComposerModeCycle:
                if (st.exec_mode == "Auto") st.exec_mode = "Review";
                else if (st.exec_mode == "Review") st.exec_mode = "Plan";
                else st.exec_mode = "Auto";
                show_toast(st, "执行模式已切换为：" + st.exec_mode + "（将在下发指令时注入内核约束）");
                return;
            case HitKind::CopyMsg: {
                auto tit = st.threads.find(hr.str_arg);
                if (tit != st.threads.end() && hr.int_arg >= 0 && hr.int_arg < static_cast<int>(tit->second.messages.size())) {
                    std::string all;
                    for (const auto& p : tit->second.messages[static_cast<size_t>(hr.int_arg)].paragraphs) {
                        if (!all.empty()) all += "\r\n";
                        all += p;
                    }
                    std::wstring wtxt = utf8_to_wide(all);
                    if (OpenClipboard(nullptr)) {
                        EmptyClipboard();
                        HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (wtxt.size() + 1) * sizeof(wchar_t));
                        if (hg) {
                            if (void* ptr = GlobalLock(hg)) { std::memcpy(ptr, wtxt.c_str(), (wtxt.size() + 1) * sizeof(wchar_t)); GlobalUnlock(hg); }
                            SetClipboardData(CF_UNICODETEXT, hg);
                        }
                        CloseClipboard();
                    }
                    show_toast(st, "已复制本轮回复到剪贴板");
                }
                return;
            }
            case HitKind::QuoteMsg: {
                auto tit = st.threads.find(hr.str_arg);
                if (tit != st.threads.end() && hr.int_arg >= 0 && hr.int_arg < static_cast<int>(tit->second.messages.size())) {
                    const auto& ps = tit->second.messages[static_cast<size_t>(hr.int_arg)].paragraphs;
                    std::string q = ps.empty() ? tit->second.seat : ps[0];
                    if (q.size() > 64) q = q.substr(0, 64) + "...";
                    int p_idx = st.split_open ? st.active_pane : 0;
                    st.composer_text[p_idx] = L"@[Quote] " + utf8_w(q) + L"  " + st.composer_text[p_idx];
                    st.focus = StudioState::FocusTarget::Composer;
                    show_toast(st, "已引用该轮内容至发令框");
                }
                return;
            }
            case HitKind::PluginToggle: toggle_plugin(st, hr.str_arg, hr.int_arg != 0); return;
            case HitKind::PluginSyncAll: sync_all_plugin_mirrors(st); return;
            case HitKind::IntentItem: {
                int p_idx = (st.intent_pane == 1 && st.split_open) ? 1 : 0;
                st.intent_menu_open = false;
                if (hr.int_arg == 1) {
                    if (!st.composer_text[p_idx].empty()) st.composer_text[p_idx].pop_back();
                    st.composer_text[p_idx] += utf8_w(hr.str_arg);
                    st.active_pane = p_idx;
                    st.focus = StudioState::FocusTarget::Composer;
                } else {
                    st.composer_text[p_idx].clear();
                    if (hr.str_arg == "relay") trigger_handoff(st);
                    else if (hr.str_arg == "split") st.split_open = !st.split_open;
                    else if (hr.str_arg == "settings") open_settings_modal(st, 2);
                    else if (hr.str_arg == "conpty") { st.lens_tab = 4; st.lens_scroll = 0.0f; st.right_open = true; }
                    else if (hr.str_arg == "gallery") open_lightbox(st, "", "", "");
                }
                return;
            }
            case HitKind::PureCanvasBg:
                st.target_stream = 0.88f;
                if (y > h * 0.45f) {
                    st.ripple_u = std::clamp(x / std::max(1.0f, w), 0.0f, 1.0f);
                    st.ripple_v = std::clamp(1.0f - y / std::max(1.0f, h), 0.0f, 1.0f);
                    st.ripple_age = 0.0f;
                    st.ripple_active = true;
                }
                return;
            default:
                if (handle_v12_mouse_down(st, hr, x, y)) return;
                break;
        }
    }
}

} // namespace shuji
