// ShuJi v1.2.0 Lightweight Native 「新建角色席位 / New Seat」 Modal & Empty Isolated Stage Prompt
// 100% Pure Direct2D 1.3 / DirectWrite Optical Smoked-Sapphire Glass, Zero WebView2, Zero Plastic Borders.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_vector_icons.hpp"
#include "vendor_icons.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>

namespace shuji {

using namespace uidraw;
using uivec::UiIcon;

void StudioChrome::open_new_seat_modal(StudioState& st, const std::string& ws_id) {
    st.conv_picker_open = false;
    st.ov.account_popover_open = false;
    st.ov.settings_open = false;
    st.ov.new_seat_open = true;
    st.ov.new_seat_busy = false;
    st.ov.new_seat_ws_id = ws_id.empty()
        ? (st.workspaces.empty() ? (st.ov.workspace_only_active ? "ws_isolated" : "ws_core") : st.workspaces.front().id)
        : ws_id;
    if (st.ov.new_seat_name.empty()) {
        st.ov.new_seat_name = L"Lead";
        st.ov.cur_new_seat_name.move_to_end(st.ov.new_seat_name);
    }
    st.ov.cur_new_seat_prompt.move_to_end(st.ov.new_seat_prompt);
    st.focus = StudioState::FocusTarget::NewSeatName;
}

void StudioChrome::submit_create_role_seat(StudioState& st) {
    if (st.ov.new_seat_busy) return;
    if (!pipe_call_) {
        show_toast(st, "无法创建席位：shujid 守护进程未连接");
        return;
    }
    static constexpr const char* kPlats[3] = { "AGY", "Codex", "DSH" };
    std::string plat = kPlats[std::clamp(st.ov.new_seat_plat_idx, 0, 2)];
    std::string rname = wide_to_utf8(st.ov.new_seat_name);
    std::string rprompt = wide_to_utf8(st.ov.new_seat_prompt);
    while (!rname.empty() && rname.front() == ' ') rname.erase(rname.begin());
    while (!rname.empty() && rname.back() == ' ') rname.pop_back();
    if (rname.empty()) rname = ui_platform_full_name(plat) + " Seat";

    st.ov.new_seat_busy = true;
    Json p = Json::object();
    p["platform"] = plat;
    p["role_name"] = rname;
    p["ws_id"] = st.ov.new_seat_ws_id;
    if (!rprompt.empty()) p["initial_prompt"] = rprompt;

    Json resp;
    bool called = pipe_call_("create_role_seat", p, resp);
    st.ov.new_seat_busy = false;
    if (!called || !resp.get_bool("ok", false)) {
        show_toast(st, "创建席位未完成：" + resp.get_str("error", "目标引擎暂不可用"));
        return;
    }
    st.ov.new_seat_open = false;
    st.ov.new_seat_name.clear();
    st.ov.new_seat_prompt.clear();
    st.ov.cur_new_seat_name.move_to_end(st.ov.new_seat_name);
    st.ov.cur_new_seat_prompt.move_to_end(st.ov.new_seat_prompt);
    st.focus = StudioState::FocusTarget::Composer;

    refresh_snapshot_now(st);
    std::string tid = resp.get_str("thread_id");
    if (!tid.empty()) {
        set_view_mode(st, kViewStage);
        select_thread(st, tid);
    }
    show_toast(st, "已创建并接入 " + ui_platform_full_name(plat) + " 实时席位「" + rname + "」");
}

void StudioChrome::render_empty_workspace_stage(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F stage_rc) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float cx = (stage_rc.left + stage_rc.right) * 0.5f;
    const float cy = (stage_rc.top + stage_rc.bottom) * 0.46f;
    const float cw = std::min(560.0f, (stage_rc.right - stage_rc.left) - 64.0f);
    D2D1_RECT_F card = D2D1::RectF(cx - cw * 0.5f, cy - 118.0f, cx + cw * 0.5f, cy + 118.0f);

    gpu.draw_optical_glass_card(card, 18.0f, 0.74f, 0.64f, 0.28f, false, true);
    draw_horiz_fade_line(dc, card.left + 32.0f, card.right - 32.0f, card.top + 0.6f, rgba(196, 232, 255, 0.42f), 0.9f);
    draw_brand_emblem(dc, cx, card.top + 42.0f, 13.0f, kViewStage, 0.96f);

    std::wstring title = st.ov.workspace_only_active
        ? (L"纯净隔离工作区已就绪 · " + utf8_w(st.ov.workspace_only_name))
        : L"当前工作区暂无活跃角色席位";
    auto pearl = make_vgrad(dc, card.top + 66.0f, card.top + 96.0f, rgba(255, 255, 255), rgba(226, 242, 255), rgba(176, 212, 244));
    gpu.draw_tracked_text(title, f.serif_drawer.Get(),
                          D2D1::RectF(card.left + 20.0f, card.top + 68.0f, card.right - 20.0f, card.top + 96.0f),
                          pearl.Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);

    std::wstring desc = st.ov.workspace_only_active
        ? L"底层已直连 Antigravity / Codex / DeepSeek 真引擎，宿主机其余历史会话 0 暴露。点击下方快速创建角色席位。"
        : L"可在当前工作区新建实时角色会话，或从本地三端接入已有顶层会话。";
    gpu.draw_tracked_text(desc, f.body_sub.Get(),
                          D2D1::RectF(card.left + 34.0f, card.top + 104.0f, card.right - 34.0f, card.top + 150.0f),
                          solid(dc, rgba(168, 204, 236, 0.80f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);

    D2D1_RECT_F b1 = D2D1::RectF(cx - 178.0f, card.bottom - 58.0f, cx - 8.0f, card.bottom - 22.0f);
    D2D1_RECT_F b2 = D2D1::RectF(cx + 8.0f, card.bottom - 58.0f, cx + 178.0f, card.bottom - 22.0f);
    bool h1 = pt_in_rect(st.cursor_x, st.cursor_y, b1);
    bool h2 = pt_in_rect(st.cursor_x, st.cursor_y, b2);

    dc->FillRoundedRectangle(D2D1::RoundedRect(b1, 9.0f, 9.0f), solid(dc, h1 ? rgba(132, 206, 255, 0.22f) : rgba(132, 206, 255, 0.13f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(b1, 9.0f, 9.0f), solid(dc, rgba(176, 224, 255, h1 ? 0.56f : 0.34f)).Get(), 0.75f);
    gpu.draw_tracked_text(L"✦ 新建角色席位", f.serif_small.Get(),
                          D2D1::RectF(b1.left, b1.top + 8.0f, b1.right, b1.bottom),
                          solid(dc, rgba(248, 252, 255, 0.98f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_CENTER);
    add_hit(st, b1, HitKind::NewSeatOpen, st.workspaces.empty() ? "ws_isolated" : st.workspaces.front().id);

    dc->FillRoundedRectangle(D2D1::RoundedRect(b2, 9.0f, 9.0f), solid(dc, h2 ? rgba(244, 214, 182, 0.16f) : rgba(244, 214, 182, 0.07f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(b2, 9.0f, 9.0f), solid(dc, rgba(244, 214, 182, h2 ? 0.44f : 0.22f)).Get(), 0.75f);
    gpu.draw_tracked_text(L"+ 接入工作区对话", f.serif_small.Get(),
                          D2D1::RectF(b2.left, b2.top + 8.0f, b2.right, b2.bottom),
                          solid(dc, rgba(246, 222, 190, 0.92f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_CENTER);
    add_hit(st, b2, HitKind::WsAttachConv, st.workspaces.empty() ? "ws_isolated" : st.workspaces.front().id);
}

void StudioChrome::render_new_seat_modal(GpuRenderer& gpu, StudioState& st, float W, float H, float t) {
    if (!st.ov.new_seat_open) return;
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();

    dc->FillRectangle(D2D1::RectF(0.0f, 0.0f, W, H), solid(dc, rgba(2, 6, 14, 0.72f)).Get());
    add_hit(st, D2D1::RectF(0.0f, 0.0f, W, H), HitKind::NewSeatBackdrop);

    const float mw = std::min(568.0f, W - 64.0f);
    const float mh = 408.0f;
    D2D1_RECT_F mrc = D2D1::RectF((W - mw) * 0.5f, (H - mh) * 0.5f, (W + mw) * 0.5f, (H + mh) * 0.5f);
    add_hit(st, mrc, HitKind::NewSeatBody);

    gpu.draw_optical_glass_card(mrc, 18.0f, 0.90f, 0.84f, 0.34f, false, true);
    draw_horiz_fade_line(dc, mrc.left + 28.0f, mrc.right - 28.0f, mrc.top + 0.7f, rgba(206, 236, 255, 0.46f), 0.9f);

    float y = mrc.top + 20.0f;
    const float pad_l = mrc.left + 26.0f;
    const float pad_r = mrc.right - 26.0f;
    const float cw = pad_r - pad_l;

    draw_mini_star(dc, pad_l + 6.0f, y + 12.0f, 4.8f, true, 0.95f);
    auto pearl = make_vgrad(dc, y, y + 26.0f, rgba(255, 255, 255), rgba(228, 242, 255), rgba(178, 214, 244));
    gpu.draw_tracked_text(L"新建角色席位", f.serif_drawer.Get(),
                          D2D1::RectF(pad_l + 20.0f, y - 2.0f, pad_r - 48.0f, y + 26.0f), pearl.Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_LEADING, true);

    D2D1_RECT_F cl_rc = D2D1::RectF(pad_r - 30.0f, y - 2.0f, pad_r, y + 26.0f);
    bool clh = pt_in_rect(st.cursor_x, st.cursor_y, cl_rc);
    uivec::draw_icon(dc, fac, UiIcon::Close, (cl_rc.left + cl_rc.right) * 0.5f, (cl_rc.top + cl_rc.bottom) * 0.5f,
                     13.0f, clh ? rgba(255, 248, 238) : rgba(162, 198, 232, 0.72f), 1.2f);
    add_hit(st, cl_rc, HitKind::NewSeatClose);

    y += 28.0f;
    std::wstring sub = st.ov.workspace_only_active
        ? (L"绑定纯净工作区：" + utf8_w(st.ov.workspace_only_name) + L" · 自动调用本地真实引擎创建独立会话")
        : L"选择底层引擎与角色名称，立即创建真实会话并挂载至当前星域";
    gpu.draw_tracked_text(sub, f.body_micro.Get(), D2D1::RectF(pad_l, y, pad_r, y + 18.0f),
                          solid(dc, rgba(154, 192, 226, 0.74f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    y += 26.0f;
    draw_horiz_fade_line(dc, pad_l, pad_r, y, rgba(164, 212, 248, 0.16f), 0.75f);
    y += 14.0f;

    // 1. Platform Selector (Antigravity | Codex | DeepSeek)
    gpu.draw_tracked_text(L"底层真实引擎", f.serif_micro.Get(), D2D1::RectF(pad_l, y, pad_r, y + 18.0f),
                          solid(dc, rgba(164, 202, 236, 0.76f)).Get(), 0.10f);
    y += 22.0f;
    const wchar_t* pnames[3] = { L"Antigravity", L"Codex", L"DeepSeek" };
    const icons::VendorKind pvks[3] = { icons::VendorKind::Agy, icons::VendorKind::Codex, icons::VendorKind::Dsh };
    float pw_btn = (cw - 16.0f) / 3.0f;
    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F prc = D2D1::RectF(pad_l + i * (pw_btn + 8.0f), y, pad_l + i * (pw_btn + 8.0f) + pw_btn, y + 38.0f);
        bool act = (st.ov.new_seat_plat_idx == i);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, prc);
        D2D1_COLOR_F bg = act ? (i == 1 ? rgba(244, 210, 168, 0.14f) : (i == 2 ? rgba(102, 226, 194, 0.13f) : rgba(126, 200, 255, 0.15f)))
                              : (hov ? rgba(132, 206, 255, 0.07f) : rgba(4, 12, 26, 0.42f));
        D2D1_COLOR_F rim = act ? (i == 1 ? rgba(246, 218, 178, 0.54f) : (i == 2 ? rgba(124, 236, 204, 0.52f) : rgba(164, 224, 255, 0.56f)))
                               : rgba(154, 198, 236, hov ? 0.28f : 0.14f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(prc, 9.0f, 9.0f), solid(dc, bg).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(prc, 9.0f, 9.0f), solid(dc, rim).Get(), act ? 0.9f : 0.68f);
        icons::draw_vendor_astrolabe(dc, pvks[i], prc.left + 20.0f, (prc.top + prc.bottom) * 0.5f, 15.0f, i == 1 && act, false, act || hov ? 0.98f : 0.72f);
        gpu.draw_tracked_text(pnames[i], act ? f.serif_ws.Get() : f.serif_small.Get(),
                              D2D1::RectF(prc.left + 32.0f, prc.top + 9.0f, prc.right - 8.0f, prc.bottom),
                              solid(dc, act ? rgba(248, 252, 255) : rgba(186, 214, 240, 0.80f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        add_hit(st, prc, HitKind::NewSeatPlatform, "", i);
    }
    y += 50.0f;

    // 2. Role Name Input + Quick Role Presets
    gpu.draw_tracked_text(L"角色名称（快捷预填）", f.serif_micro.Get(), D2D1::RectF(pad_l, y, pad_l + 150.0f, y + 18.0f),
                          solid(dc, rgba(164, 202, 236, 0.76f)).Get(), 0.08f);
    const wchar_t* presets[4] = { L"Lead", L"Game Logic", L"Visual & UI", L"QA & Build" };
    const char* preset_u8[4] = { "Lead", "Game Logic", "Visual & UI", "QA & Build" };
    float cx_p = pad_r;
    for (int pi = 3; pi >= 0; --pi) {
        float w_p = gpu.measure_tracked_width(presets[pi], f.mono_xs.Get()) + 16.0f;
        D2D1_RECT_F ch_rc = D2D1::RectF(cx_p - w_p, y - 2.0f, cx_p, y + 18.0f);
        bool chh = pt_in_rect(st.cursor_x, st.cursor_y, ch_rc);
        dc->FillRoundedRectangle(D2D1::RoundedRect(ch_rc, 5.0f, 5.0f), solid(dc, rgba(244, 214, 182, chh ? 0.22f : 0.09f)).Get());
        gpu.draw_tracked_text(presets[pi], f.mono_xs.Get(), D2D1::RectF(ch_rc.left, ch_rc.top + 2.0f, ch_rc.right, ch_rc.bottom),
                              solid(dc, chh ? rgba(255, 248, 238) : rgba(244, 218, 184, 0.88f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
        add_hit(st, ch_rc, HitKind::NewSeatPreset, preset_u8[pi]);
        cx_p -= w_p + 6.0f;
    }
    y += 24.0f;

    auto draw_field = [&](D2D1_RECT_F& out_rect, const std::wstring& val, textedit::CursorState& cur,
                          const wchar_t* ph, bool focused, HitKind hk, float h_box) {
        out_rect = D2D1::RectF(pad_l, y, pad_r, y + h_box);
        dc->FillRoundedRectangle(D2D1::RoundedRect(out_rect, 8.0f, 8.0f), solid(dc, rgba(2, 7, 16, 0.78f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(out_rect, 8.0f, 8.0f),
                                 solid(dc, focused ? rgba(168, 224, 255, 0.56f) : rgba(154, 198, 236, 0.18f)).Get(), focused ? 0.9f : 0.7f);
        cur.clamp(val);
        std::wstring disp = val;
        if (focused && !st.ime_comp.empty()) disp.insert(cur.caret, st.ime_comp);
        D2D1_RECT_F tr = D2D1::RectF(out_rect.left + 12.0f, out_rect.top + 9.0f, out_rect.right - 12.0f, out_rect.bottom - 6.0f);
        gpu.draw_tracked_text(disp.empty() ? ph : disp, f.body_sub.Get(), tr,
                              solid(dc, disp.empty() ? rgba(138, 174, 208, 0.46f) : rgba(246, 250, 255, 0.96f)).Get(),
                              0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        if (focused && std::fmod(t, 1.05f) < 0.58f) {
            size_t cpos = std::min(disp.size(), cur.caret + st.ime_comp.size());
            float cw_c = gpu.measure_tracked_width(disp.substr(0, cpos), f.body_sub.Get());
            float cx_c = std::min(tr.right - 2.0f, tr.left + cw_c + 1.0f);
            dc->DrawLine({ cx_c, tr.top + 1.0f }, { cx_c, tr.top + 17.0f }, solid(dc, rgba(246, 218, 182, 0.94f)).Get(), 1.2f);
        }
        add_hit(st, out_rect, hk, "", 0, true);
        y += h_box + 14.0f;
    };

    draw_field(st.ov.new_seat_name_rect, st.ov.new_seat_name, st.ov.cur_new_seat_name,
               L"例如：Lead / Game Logic / Visual & UI / QA & Build",
               st.focus == StudioState::FocusTarget::NewSeatName, HitKind::NewSeatNameInput, 36.0f);

    gpu.draw_tracked_text(L"初始角色职责（可选，留空自动发送标准待命握手）", f.serif_micro.Get(),
                          D2D1::RectF(pad_l, y, pad_r, y + 18.0f), solid(dc, rgba(164, 202, 236, 0.72f)).Get(), 0.06f);
    y += 22.0f;
    draw_field(st.ov.new_seat_prompt_rect, st.ov.new_seat_prompt, st.ov.cur_new_seat_prompt,
               L"可选：输入给该新席位的首条角色背景或待命要求…",
               st.focus == StudioState::FocusTarget::NewSeatPrompt, HitKind::NewSeatPromptInput, 36.0f);

    // 3. Footer Buttons
    float fy = mrc.bottom - 52.0f;
    draw_horiz_fade_line(dc, pad_l, pad_r, fy - 10.0f, rgba(164, 212, 248, 0.16f), 0.75f);
    D2D1_RECT_F cancel_rc = D2D1::RectF(pad_r - 278.0f, fy, pad_r - 196.0f, fy + 34.0f);
    D2D1_RECT_F submit_rc = D2D1::RectF(pad_r - 186.0f, fy, pad_r, fy + 34.0f);
    bool cah = pt_in_rect(st.cursor_x, st.cursor_y, cancel_rc);
    bool suh = !st.ov.new_seat_busy && pt_in_rect(st.cursor_x, st.cursor_y, submit_rc);

    gpu.draw_tracked_text(L"取消", f.serif_small.Get(), D2D1::RectF(cancel_rc.left, cancel_rc.top + 7.0f, cancel_rc.right, cancel_rc.bottom),
                          solid(dc, cah ? rgba(255, 255, 255) : rgba(164, 202, 234, 0.76f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_CENTER);
    add_hit(st, cancel_rc, HitKind::NewSeatClose);

    dc->FillRoundedRectangle(D2D1::RoundedRect(submit_rc, 9.0f, 9.0f),
                             solid(dc, suh ? rgba(132, 212, 255, 0.26f) : rgba(118, 198, 255, 0.16f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(submit_rc, 9.0f, 9.0f),
                             solid(dc, rgba(176, 228, 255, suh ? 0.64f : 0.38f)).Get(), 0.85f);
    gpu.draw_tracked_text(st.ov.new_seat_busy ? L"正在创建实时会话…" : L"✦ 创建并接入席位", f.serif_small.Get(),
                          D2D1::RectF(submit_rc.left, submit_rc.top + 7.0f, submit_rc.right, submit_rc.bottom),
                          solid(dc, rgba(250, 253, 255, 0.98f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_CENTER);
    if (!st.ov.new_seat_busy) add_hit(st, submit_rc, HitKind::NewSeatSubmit);
}

} // namespace shuji
