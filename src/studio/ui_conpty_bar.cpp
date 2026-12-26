// ShuJi v1.2.0 Interactive Native ConPTY Terminal Command Bar (Right Observatory Tab 4)
// Optical Smoked-Sapphire Single-Line Bar with ui_text_edit.hpp Caret/Selection/IME + GuardHook Routing.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>

namespace shuji {

using namespace uidraw;

void StudioChrome::submit_conpty_command(StudioState& st) {
    std::string raw = wide_to_utf8(st.ov.conpty_cmd_text);
    while (!raw.empty() && (raw.front() == ' ' || raw.front() == '\t')) raw.erase(raw.begin());
    while (!raw.empty() && (raw.back() == ' ' || raw.back() == '\t')) raw.pop_back();
    if (raw.empty()) return;

    if (!pipe_call_) {
        show_toast(st, "无法执行命令：shujid 守护进程未连接");
        return;
    }

    if (st.ov.conpty_cmd_history.empty() || st.ov.conpty_cmd_history.back() != st.ov.conpty_cmd_text) {
        st.ov.conpty_cmd_history.push_back(st.ov.conpty_cmd_text);
        if (st.ov.conpty_cmd_history.size() > 24) st.ov.conpty_cmd_history.erase(st.ov.conpty_cmd_history.begin());
    }
    st.ov.conpty_hist_idx = -1;

    const auto* th = st.focused_thread();
    std::string seat = th ? th->id : "maint";
    std::string cwd = (th && !th->repo_path.empty()) ? th->repo_path : "";

    Json p = Json::object();
    p["cmd"] = raw;
    p["seat_id"] = seat;
    if (!cwd.empty()) p["cwd"] = cwd;
    p["label"] = (raw.size() > 36) ? (raw.substr(0, 36) + "…") : raw;
    p["async"] = true;

    Json resp;
    if (!pipe_call_("conpty_exec", p, resp)) {
        show_toast(st, "ConPTY 执行失败：管道未响应");
        return;
    }

    if (resp.get_bool("approval_required", false)) {
        refresh_snapshot_now(st);
        set_view_mode(st, kViewStage);
        show_toast(st, "[GuardHook] 命中高危规则「" + resp.get_str("rule_label") + "」，已在主座弹出确认卡");
        return;
    }
    if (resp.get_bool("guard_blocked", false) || !resp.get_bool("ok", false)) {
        show_toast(st, resp.get_str("error", "GuardHook 已拦截该命令"));
        return;
    }

    st.ov.conpty_cmd_text.clear();
    st.ov.cur_conpty_cmd.move_to_end(st.ov.conpty_cmd_text);
    st.lens_scroll = 0.0f;
    st.lens_scroll_target = 0.0f;
    refresh_snapshot_now(st);
    show_toast(st, "已在当前工作区 ConPTY 伪终端执行命令");
}

void StudioChrome::render_conpty_command_bar(
    GpuRenderer& gpu, StudioState& st, float pad_l, float pad_r, float bar_top, float bar_bot, float t)
{
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();

    draw_horiz_fade_line(dc, pad_l, pad_r, bar_top, rgba(164, 214, 250, 0.22f), 0.85f);

    D2D1_RECT_F box = D2D1::RectF(pad_l, bar_top + 8.0f, pad_r, bar_bot - 4.0f);
    bool focused = (st.focus == StudioState::FocusTarget::ConPtyInput);
    gpu.draw_optical_glass_card(box, 10.0f, 0.84f, 0.74f, focused ? 0.46f : 0.22f, false, true);

    // Prompt vector chevron (>)
    auto pr_br = solid(dc, focused ? rgba(142, 220, 255, 0.96f) : rgba(142, 194, 234, 0.68f));
    float py_mid = (box.top + box.bottom) * 0.5f;
    dc->DrawLine({ box.left + 11.0f, py_mid - 4.0f }, { box.left + 16.0f, py_mid }, pr_br.Get(), 1.4f);
    dc->DrawLine({ box.left + 16.0f, py_mid }, { box.left + 11.0f, py_mid + 4.0f }, pr_br.Get(), 1.4f);

    D2D1_RECT_F in_rc = D2D1::RectF(box.left + 26.0f, box.top + 10.0f, box.right - 38.0f, box.bottom - 6.0f);
    st.ov.conpty_cmd_rect = in_rc;

    auto& cur = st.ov.cur_conpty_cmd;
    cur.clamp(st.ov.conpty_cmd_text);
    std::wstring disp = st.ov.conpty_cmd_text;
    if (focused && !st.ime_comp.empty()) disp.insert(cur.caret, st.ime_comp);

    if (disp.empty()) {
        gpu.draw_tracked_text(L"输入命令回车在当前工作区执行…", f.mono_xs.Get(),
                              D2D1::RectF(in_rc.left, in_rc.top + 1.5f, in_rc.right, in_rc.bottom),
                              solid(dc, rgba(138, 174, 208, focused ? 0.56f : 0.42f)).Get(),
                              0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    } else {
        if (focused && cur.has_selection()) {
            float sx0 = in_rc.left + gpu.measure_tracked_width(st.ov.conpty_cmd_text.substr(0, cur.sel_start()), f.mono_xs.Get());
            float sx1 = in_rc.left + gpu.measure_tracked_width(st.ov.conpty_cmd_text.substr(0, cur.sel_end()), f.mono_xs.Get());
            dc->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(std::min(sx0, in_rc.right), in_rc.top, std::min(sx1, in_rc.right), in_rc.top + 16.0f), 3.0f, 3.0f),
                solid(dc, rgba(118, 198, 255, 0.26f)).Get());
        }
        gpu.draw_tracked_text(disp, f.mono_xs.Get(),
                              D2D1::RectF(in_rc.left, in_rc.top + 1.5f, in_rc.right, in_rc.bottom),
                              solid(dc, rgba(238, 248, 255, 0.96f)).Get(),
                              0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    }

    if (focused && std::fmod(t, 1.05f) < 0.58f) {
        size_t cpos = std::min(disp.size(), cur.caret + st.ime_comp.size());
        float cw_c = gpu.measure_tracked_width(disp.substr(0, cpos), f.mono_xs.Get());
        float cx = std::min(in_rc.right - 2.0f, in_rc.left + cw_c + 1.0f);
        dc->DrawLine({ cx, in_rc.top + 1.0f }, { cx, in_rc.top + 16.0f }, solid(dc, rgba(246, 218, 182, 0.94f)).Get(), 1.15f);
    }

    D2D1_RECT_F run_rc = D2D1::RectF(box.right - 32.0f, box.top + 5.0f, box.right - 6.0f, box.bottom - 5.0f);
    bool rh = pt_in_rect(st.cursor_x, st.cursor_y, run_rc);
    bool has_cmd = !disp.empty();
    float rcx = (run_rc.left + run_rc.right) * 0.5f, rcy = (run_rc.top + run_rc.bottom) * 0.5f;
    dc->FillEllipse(D2D1::Ellipse({ rcx, rcy }, 11.0f, 11.0f),
                    solid(dc, has_cmd ? (rh ? rgba(132, 214, 255, 0.96f) : rgba(92, 182, 246, 0.80f))
                                      : (rh ? rgba(132, 206, 255, 0.22f) : rgba(132, 206, 255, 0.10f))).Get());
    auto ar_br = solid(dc, has_cmd ? rgba(4, 12, 26, 0.98f) : rgba(196, 228, 252, 0.86f));
    dc->DrawLine({ rcx - 4.5f, rcy }, { rcx + 4.5f, rcy }, ar_br.Get(), 1.5f);
    dc->DrawLine({ rcx + 1.0f, rcy - 3.5f }, { rcx + 4.8f, rcy }, ar_br.Get(), 1.5f);
    dc->DrawLine({ rcx + 1.0f, rcy + 3.5f }, { rcx + 4.8f, rcy }, ar_br.Get(), 1.5f);

    add_hit(st, D2D1::RectF(box.left, box.top, box.right - 34.0f, box.bottom), HitKind::ConPtyInputBox, "", 0, true);
    add_hit(st, run_rc, HitKind::ConPtyExecSubmit);
}

bool StudioChrome::handle_v132_mouse_down(StudioState& st, const HitRect& hr) {
    switch (hr.kind) {
        case HitKind::NewSeatOpen:
            open_new_seat_modal(st, hr.str_arg);
            return true;
        case HitKind::NewSeatClose:
        case HitKind::NewSeatBackdrop:
            st.ov.new_seat_open = false;
            st.ov.new_seat_busy = false;
            st.focus = StudioState::FocusTarget::Composer;
            return true;
        case HitKind::NewSeatBody:
            return true;
        case HitKind::NewSeatPlatform:
            st.ov.new_seat_plat_idx = std::clamp(hr.int_arg, 0, 2);
            return true;
        case HitKind::NewSeatPreset:
            st.ov.new_seat_name = utf8_w(hr.str_arg);
            st.ov.cur_new_seat_name.move_to_end(st.ov.new_seat_name);
            st.focus = StudioState::FocusTarget::NewSeatName;
            return true;
        case HitKind::NewSeatNameInput:
            st.focus = StudioState::FocusTarget::NewSeatName;
            return true;
        case HitKind::NewSeatPromptInput:
            st.focus = StudioState::FocusTarget::NewSeatPrompt;
            return true;
        case HitKind::NewSeatSubmit:
            submit_create_role_seat(st);
            return true;
        case HitKind::ConPtyInputBox:
            st.right_open = true;
            st.lens_tab = 4;
            st.focus = StudioState::FocusTarget::ConPtyInput;
            return true;
        case HitKind::ConPtyExecSubmit:
            submit_conpty_command(st);
            return true;
        default:
            return false;
    }
}

bool StudioChrome::handle_v132_key_down(StudioState& st, WPARAM vk, bool shift, bool ctrl) {
    if (st.ov.new_seat_open) {
        if (vk == VK_ESCAPE) {
            st.ov.new_seat_open = false;
            st.ov.new_seat_busy = false;
            st.focus = StudioState::FocusTarget::Composer;
            return true;
        }
        if (vk == VK_TAB) {
            st.focus = (st.focus == StudioState::FocusTarget::NewSeatName)
                ? StudioState::FocusTarget::NewSeatPrompt
                : StudioState::FocusTarget::NewSeatName;
            return true;
        }
        if (vk == VK_RETURN && !shift) {
            submit_create_role_seat(st);
            return true;
        }
        std::wstring* buf = (st.focus == StudioState::FocusTarget::NewSeatPrompt) ? &st.ov.new_seat_prompt : &st.ov.new_seat_name;
        auto* cur = (st.focus == StudioState::FocusTarget::NewSeatPrompt) ? &st.ov.cur_new_seat_prompt : &st.ov.cur_new_seat_name;
        size_t lim = (st.focus == StudioState::FocusTarget::NewSeatPrompt) ? 320 : 48;
        textedit::handle_edit_key(*buf, *cur, vk, shift, ctrl, false, lim);
        return true;
    }
    if (st.focus == StudioState::FocusTarget::ConPtyInput) {
        if (vk == VK_ESCAPE) {
            st.focus = StudioState::FocusTarget::Composer;
            return true;
        }
        if (vk == VK_RETURN && !shift) {
            submit_conpty_command(st);
            return true;
        }
        if ((vk == VK_UP || vk == VK_DOWN) && !st.ov.conpty_cmd_history.empty()) {
            int n = static_cast<int>(st.ov.conpty_cmd_history.size());
            if (vk == VK_UP) {
                if (st.ov.conpty_hist_idx < 0) st.ov.conpty_hist_idx = n - 1;
                else if (st.ov.conpty_hist_idx > 0) --st.ov.conpty_hist_idx;
            } else {
                if (st.ov.conpty_hist_idx >= 0 && st.ov.conpty_hist_idx < n - 1) ++st.ov.conpty_hist_idx;
                else {
                    st.ov.conpty_hist_idx = -1;
                    st.ov.conpty_cmd_text.clear();
                    st.ov.cur_conpty_cmd.move_to_end(st.ov.conpty_cmd_text);
                    return true;
                }
            }
            if (st.ov.conpty_hist_idx >= 0 && st.ov.conpty_hist_idx < n) {
                st.ov.conpty_cmd_text = st.ov.conpty_cmd_history[static_cast<size_t>(st.ov.conpty_hist_idx)];
                st.ov.cur_conpty_cmd.move_to_end(st.ov.conpty_cmd_text);
            }
            return true;
        }
        return textedit::handle_edit_key(st.ov.conpty_cmd_text, st.ov.cur_conpty_cmd, vk, shift, ctrl, false, 512);
    }
    return false;
}

} // namespace shuji
