// Mouse Release/Wheel, Inline Keyboard, DirectWrite IME Composition & Cursor Dispatcher (shuji-studio.exe v1.3.0)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include <algorithm>

namespace shuji {

void StudioChrome::on_mouse_up(StudioState& st) {
    if (handle_ultra_mouse_up(st)) return;
    if (!st.dragging_thread_id.empty()) {
        std::string tid = st.dragging_thread_id;
        std::string target_ws = st.drag_hover_ws_id;
        int target_idx = st.drag_insert_idx;
        float drop_content_y = (st.drag_card_y - st.rail_list_origin_y) + st.rail_scroll;
        st.dragging_thread_id.clear();
        st.drag_press_tid.clear();
        st.drag_hover_ws_id.clear();
        st.drag_insert_idx = -1;
        if (!target_ws.empty()) {
            st.row_anim_y[tid] = drop_content_y;
            reorder_thread_to_slot(st, tid, target_ws, target_idx);
        }
    } else if (!st.drag_press_tid.empty()) {
        std::string tid = st.drag_press_tid;
        st.drag_press_tid.clear();
        select_thread(st, tid);
    }
    st.scrubbing = false;
    st.dragging_scrollbar_pane = -1;
    st.lightbox_dragging = false;
}

void StudioChrome::on_double_click(StudioState& st, float x, float y, float /*w*/, float /*h*/) {
    if (handle_ultra_double_click(st, x, y)) return;
    if (st.pure_canvas) {
        st.ripple_active = false;
        st.ripple_age = 0.0f;
        st.handoff_wave = 0.005f;
        st.handoff_active = true;
        st.target_stream = 0.90f;
        show_toast(st, "已激发「星弧海澜」双星交接潮汐光波");
        return;
    }
    for (int i = static_cast<int>(st.hits.size()) - 1; i >= 0; --i) {
        const auto& hr = st.hits[i];
        if (hr.kind == HitKind::WsToggleCollapse && uidraw::pt_in_rect(x, y, hr.rect)) {
            st.editing_ws_id = hr.str_arg;
            if (auto* g = st.find_ws(hr.str_arg)) st.ws_edit_text = uidraw::utf8_w(g->name);
            st.focus = StudioState::FocusTarget::WsRename;
            return;
        }
    }
}

void StudioChrome::on_mouse_wheel(StudioState& st, float x, float y, float delta, float w, float h) {
    if (handle_ultra_mouse_wheel(st, x, y, delta, w, h)) return;
    if (st.ov.new_seat_open) return;
    if (st.ov.settings_open) {
        st.ov.settings_scroll_target = std::clamp(st.ov.settings_scroll_target - delta * 86.0f, 0.0f, st.ov.settings_max_scroll);
        return;
    }
    if (st.ov.account_popover_open && x < 360.0f && y > 180.0f) {
        st.ov.account_popover_scroll = std::clamp(st.ov.account_popover_scroll - delta * 64.0f, 0.0f, st.ov.account_popover_max_scroll);
        return;
    }
    if (st.lightbox_open) {
        if (st.lightbox_kind != "video") st.lightbox_zoom = std::clamp(st.lightbox_zoom * (delta > 0.0f ? 1.16f : 0.86f), 0.25f, 6.0f);
        return;
    }
    if (st.conv_picker_open) {
        st.conv_picker_scroll_target = std::clamp(st.conv_picker_scroll_target - delta * 82.0f, 0.0f, st.conv_picker_max_scroll);
        return;
    }
    if (st.pure_canvas || st.xray_on()) return;

    float step = -delta * 86.0f;
    float left_pad = st.rail_pinned ? (312.0f * st.left_anim) : 0.0f;
    float split_mid = left_pad + (w - left_pad) * 0.5f;

    if (st.left_anim > 0.5f && x < 312.0f) st.rail_scroll_target = std::clamp(st.rail_scroll_target + step, 0.0f, st.rail_max_scroll);
    else if (st.right_anim > 0.5f && x > w - 378.0f) st.lens_scroll_target = std::clamp(st.lens_scroll_target + step, 0.0f, st.lens_max_scroll);
    else if (st.ov.collab.left_section == 1 && !st.ov.collab.active_room_id.empty()) st.ov.collab.room_scroll_target = std::clamp(st.ov.collab.room_scroll_target + step, 0.0f, st.ov.collab.room_max_scroll);
    else if (st.split_open && x >= split_mid) st.split_scroll_target = std::clamp(st.split_scroll_target + step, 0.0f, st.split_max_scroll);
    else st.msg_scroll_target = std::clamp(st.msg_scroll_target + step, 0.0f, st.msg_max_scroll);
}

void StudioChrome::on_char(StudioState& st, wchar_t ch) {
    if (ch < 32 || st.lightbox_open || st.conv_picker_open) return;
    if (handle_ultra_char(st, ch) || handle_workspace_char(st, ch)) return;
    int p_idx = (st.split_open && st.active_pane == 1) ? 1 : 0;
    if (st.focus == StudioState::FocusTarget::WsRename && !st.editing_ws_id.empty()) {
        textedit::insert_char(st.ws_edit_text, st.ov.cur_ws_edit, ch, 28);
    } else if (st.focus == StudioState::FocusTarget::LineAnnot && st.active_annot_line > 0) {
        textedit::insert_char(st.annot_text, st.ov.cur_annot, ch, 512);
    } else if (!st.pure_canvas && !st.xray_on() && st.view_mode == kViewStage) {
        st.focus = StudioState::FocusTarget::Composer;
        textedit::insert_char(st.composer_text[p_idx], st.ov.cur_composer[p_idx], ch, 4096);
        persist_active_composer_draft(st, p_idx);
        update_intent_menu(st, p_idx);
        if (ch == L'@') refresh_workspace_files_cache(st);
    }
}

void StudioChrome::on_ime_composition(StudioState& st, const std::wstring& comp, bool finalized) {
    if (st.lightbox_open || st.conv_picker_open) {
        st.ime_comp.clear();
        return;
    }
    if (handle_ultra_ime(st, comp, finalized) || handle_workspace_ime(st, comp, finalized)) return;
    int p_idx = (st.split_open && st.active_pane == 1) ? 1 : 0;
    if (finalized) {
        st.ime_comp.clear();
        if (st.focus == StudioState::FocusTarget::WsRename && !st.editing_ws_id.empty()) {
            textedit::insert_text(st.ws_edit_text, st.ov.cur_ws_edit, comp, 28);
        } else if (st.focus == StudioState::FocusTarget::LineAnnot && st.active_annot_line > 0) {
            textedit::insert_text(st.annot_text, st.ov.cur_annot, comp, 512);
        } else if (!st.pure_canvas && !st.xray_on()) {
            textedit::insert_text(st.composer_text[p_idx], st.ov.cur_composer[p_idx], comp, 4096);
            persist_active_composer_draft(st, p_idx);
            update_intent_menu(st, p_idx);
        }
    } else {
        st.ime_comp = comp;
    }
}

void StudioChrome::on_key_down(StudioState& st, WPARAM vk, bool shift, bool ctrl) {
    if (st.intro_active && (vk == VK_ESCAPE || vk == VK_SPACE || vk == VK_RETURN)) {
        st.intro_speed = 5.5f;
        return;
    }
    if (handle_ultra_key_down(st, vk, shift, ctrl) || handle_workspace_key_down(st, vk, shift, ctrl)) return;
    if (vk == VK_MENU) { st.xray_alt_held = true; return; }
    if (vk == VK_ESCAPE) {
        if (st.lightbox_open) { st.lightbox_open = false; st.shot_playing = false; return; }
        if (st.conv_picker_open) { close_conv_picker(st); return; }
        if (st.split_picker_open) { st.split_picker_open = false; return; }
        if (!st.moving_thread_id.empty()) { st.moving_thread_id.clear(); return; }
        if (!st.editing_ws_id.empty()) { commit_ws_rename(st, true); return; }
        if (st.active_annot_line > 0) {
            st.active_annot_line = -1;
            st.active_annot_file.clear();
            st.focus = StudioState::FocusTarget::Composer;
            return;
        }
        if (st.intent_menu_open) { st.intent_menu_open = false; return; }
        if (st.pure_canvas) { st.pure_canvas = false; return; }
        if (st.xray_pinned) { st.xray_pinned = false; return; }
        return;
    }
    if (st.lightbox_open) {
        if (vk == VK_LEFT) { step_lightbox_media(st, -1); return; }
        if (vk == VK_RIGHT) { step_lightbox_media(st, +1); return; }
        if (vk == VK_SPACE && st.lightbox_kind == "video") { st.shot_playing = !st.shot_playing; return; }
        return;
    }
    if (st.conv_picker_open) return;

    if (ctrl && vk >= '1' && vk <= '3') {
        set_view_mode(st, static_cast<int>(vk - '1'));
        return;
    }

    int p_idx = (st.split_open && st.active_pane == 1) ? 1 : 0;
    std::wstring* active_buf = &st.composer_text[p_idx];
    textedit::CursorState* active_cur = &st.ov.cur_composer[p_idx];
    bool allow_nl = true;
    size_t max_l = 4096;
    if (st.focus == StudioState::FocusTarget::WsRename) {
        active_buf = &st.ws_edit_text; active_cur = &st.ov.cur_ws_edit; allow_nl = false; max_l = 28;
    } else if (st.focus == StudioState::FocusTarget::LineAnnot) {
        active_buf = &st.annot_text; active_cur = &st.ov.cur_annot; allow_nl = false; max_l = 512;
    }
    if (textedit::handle_edit_key(*active_buf, *active_cur, vk, shift, ctrl, allow_nl, max_l)) {
        if (st.focus == StudioState::FocusTarget::Composer) {
            persist_active_composer_draft(st, p_idx);
            update_intent_menu(st, p_idx);
        }
        return;
    }
    if (vk == VK_RETURN && !shift) {
        if (st.focus == StudioState::FocusTarget::WsRename) { commit_ws_rename(st, false); return; }
        if (st.focus == StudioState::FocusTarget::LineAnnot && st.active_annot_line > 0) {
            int ap = (st.active_annot_pane == 1 && st.split_open) ? 1 : 0;
            std::string txt = wide_to_utf8(st.annot_text);
            if (txt.empty()) txt = "请核对此行实现并补齐边界校验";
            st.pending_annotations[ap].push_back({ st.active_annot_line, txt, st.active_annot_file });
            show_toast(st, "已将 " + (st.active_annot_file.empty() ? "" : (st.active_annot_file + " ")) +
                       "L" + std::to_string(st.active_annot_line) + " 批注附入底缘对话流");
            st.active_annot_line = -1;
            st.active_annot_file.clear();
            st.annot_text.clear();
            st.ov.cur_annot.move_to_end(st.annot_text);
            st.active_pane = ap;
            st.focus = StudioState::FocusTarget::Composer;
            return;
        }
        send_composer_message(st, p_idx);
        st.ov.cur_composer[p_idx].move_to_end(st.composer_text[p_idx]);
        return;
    }
}

void StudioChrome::on_key_up(StudioState& st, WPARAM vk) {
    if (vk == VK_MENU) st.xray_alt_held = false;
}

HCURSOR StudioChrome::get_cursor(const StudioState& st) const {
    if (HCURSOR uc = get_ultra_cursor(st)) return uc;
    if (!st.dragging_thread_id.empty()) return LoadCursorW(nullptr, IDC_SIZEALL);
    if (st.scrubbing) return LoadCursorW(nullptr, IDC_SIZEWE);
    if (st.dragging_scrollbar_pane >= 0) return LoadCursorW(nullptr, IDC_SIZENS);
    if (st.lightbox_dragging) return LoadCursorW(nullptr, IDC_SIZEALL);
    if (st.hovered_hit_idx >= 0 && st.hovered_hit_idx < static_cast<int>(st.hits.size())) {
        const auto& h = st.hits[st.hovered_hit_idx];
        if (h.is_ew) return LoadCursorW(nullptr, IDC_SIZEWE);
        if (h.is_ibeam) return LoadCursorW(nullptr, IDC_IBEAM);
        if (h.kind != HitKind::None && h.kind != HitKind::PureCanvasBg) return LoadCursorW(nullptr, IDC_HAND);
    }
    return LoadCursorW(nullptr, IDC_ARROW);
}

} // namespace shuji
