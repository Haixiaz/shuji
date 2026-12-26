// Liquid-Glass Composer Floor, Dynamic All-Seat '@' / '/' Popover & Celestial Crown (shuji-studio.exe v1.1.0)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_vector_icons.hpp"
#include "vendor_icons.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace shuji {

using namespace uidraw;

void StudioChrome::render_composer_floor(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F pane_rc, int pane_idx, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float pw = pane_rc.right - pane_rc.left;
    const float side_margin = st.split_open ? 44.0f : 148.0f;
    const float col_w = std::min(740.0f, std::max(280.0f, pw - side_margin));
    const float col_x0 = pane_rc.left + (pw - col_w) * 0.5f;
    const float col_x1 = col_x0 + col_w;
    const float floor_h = 128.0f;
    D2D1_RECT_F fl = D2D1::RectF(pane_rc.left, pane_rc.bottom - floor_h, pane_rc.right, pane_rc.bottom);

    auto fbg = make_vgrad(dc, fl.top, fl.bottom, rgba(1, 5, 14, 0.0f), rgba(1, 6, 16, 0.78f), rgba(1, 5, 13, 0.96f));
    dc->FillRectangle(fl, fbg.Get());

    bool is_active_pane = (!st.split_open) || (st.active_pane == pane_idx);
    bool focused = (st.focus == StudioState::FocusTarget::Composer && is_active_pane);
    const bool interactive = (!st.pure_canvas && !st.xray_on() && !st.lightbox_open && !st.conv_picker_open && !st.ov.settings_open && !st.ov.new_seat_open);
    const auto* th = st.pane_thread(pane_idx);

    D2D1_RECT_F box = D2D1::RectF(col_x0, fl.top + 8.0f, col_x1, fl.top + 88.0f);
    gpu.draw_optical_glass_card(box, 16.0f, 0.80f, 0.72f, focused ? 0.42f : 0.22f, false, true);

    float iy = box.top + 10.0f;
    auto& annots = st.pending_annotations[pane_idx];
    if (!annots.empty() || !st.composer_attachments.empty()) {
        float ax = box.left + 14.0f;
        for (size_t i = 0; i < annots.size(); ++i) {
            std::string fbn = annots[i].file.empty() ? "" : wide_to_utf8(std::filesystem::path(utf8_to_wide(annots[i].file)).filename().wstring());
            std::wstring prefix = fbn.empty() ? L"↳ L" : (L"↳ " + utf8_w(fbn) + L":L");
            std::wstring s = prefix + std::to_wstring(annots[i].ln) + L"：" + utf8_w(annots[i].text) + L" ×";
            float sw = std::min(col_w * 0.46f, gpu.measure_tracked_width(s, f.mono_xs.Get()) + 10.0f);
            D2D1_RECT_F arc = D2D1::RectF(ax, iy - 2, ax + sw, iy + 14);
            gpu.draw_tracked_text(s, f.mono_xs.Get(), arc, solid(dc, rgba(244, 214, 182, 0.90f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            if (interactive) add_hit(st, arc, HitKind::RemoveAnnot, std::to_string(pane_idx), static_cast<int>(i));
            ax += sw + 10.0f;
            if (ax > box.right - 80.0f) break;
        }
        for (size_t i = 0; i < st.composer_attachments.size() && ax < box.right - 90.0f; ++i) {
            std::string fn = wide_to_utf8(std::filesystem::path(utf8_to_wide(st.composer_attachments[i])).filename().wstring());
            std::wstring lbl = L"📎 " + utf8_w(fn);
            float sw = std::min(140.0f, gpu.measure_tracked_width(lbl, f.mono_xs.Get()) + 12.0f);
            D2D1_RECT_F crc = D2D1::RectF(ax, iy - 2, ax + sw, iy + 14);
            dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 5.0f, 5.0f), solid(dc, rgba(115, 204, 255, 0.14f)).Get());
            gpu.draw_tracked_text(lbl, f.mono_xs.Get(), D2D1::RectF(crc.left + 5, crc.top + 1, crc.right - 4, crc.bottom),
                                  solid(dc, rgba(196, 230, 255, 0.92f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            ax += sw + 8.0f;
        }
        iy += 16.0f;
    }

    auto& cur = st.ov.cur_composer[pane_idx];
    cur.clamp(st.composer_text[pane_idx]);
    std::wstring display = st.composer_text[pane_idx];
    if (focused && !st.ime_comp.empty()) display.insert(cur.caret, st.ime_comp);
    D2D1_RECT_F in_rc = D2D1::RectF(box.left + 14.0f, iy, box.right - 14.0f, box.bottom - 32.0f);
    st.composer_rect[pane_idx] = in_rc;

    if (display.empty()) {
        std::wstring ph_txt = st.split_open && th
            ? (L"向「" + utf8_w(th->seat) + L"」独立发令（" + utf8_w(ui_platform_full_name(th->platform)) + L" · " + utf8_w(st.exec_mode) + L" 模式）…")
            : L"直接在此下发实机指令；输入 @ 唤起全量席位扇出，输入 / 调出主令…";
        gpu.draw_tracked_text(ph_txt, f.body_prose.Get(), in_rc, solid(dc, rgba(146, 180, 212, focused ? 0.56f : 0.38f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    } else {
        if (focused && cur.has_selection()) {
            float sx0 = in_rc.left + gpu.measure_tracked_width(st.composer_text[pane_idx].substr(0, cur.sel_start()), f.body_prose.Get());
            float sx1 = in_rc.left + gpu.measure_tracked_width(st.composer_text[pane_idx].substr(0, cur.sel_end()), f.body_prose.Get());
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(std::min(sx0, in_rc.right), in_rc.top + 2.0f, std::min(sx1, in_rc.right), in_rc.top + 22.0f), 3.0f, 3.0f),
                                     solid(dc, rgba(118, 198, 255, 0.24f)).Get());
        }
        gpu.draw_tracked_text(display, f.body_prose.Get(), in_rc, solid(dc, rgba(243, 249, 255, 0.96f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    }
    if (focused && std::fmod(t, 1.05f) < 0.58f) {
        size_t cpos = std::min(display.size(), cur.caret + st.ime_comp.size());
        std::wstring before = display.substr(0, cpos);
        size_t last_nl = before.rfind(L'\n');
        std::wstring cur_line = (last_nl == std::wstring::npos) ? before : before.substr(last_nl + 1);
        float cw = gpu.measure_tracked_width(cur_line, f.body_prose.Get());
        float cx = std::min(in_rc.right - 2.0f, in_rc.left + cw + 1.0f);
        dc->DrawLine({ cx, in_rc.top + 3.0f }, { cx, in_rc.top + 21.0f }, solid(dc, rgba(244, 214, 182, 0.92f)).Get(), 1.2f);
    }

    float bar_y = box.bottom - 29.0f;
    D2D1_RECT_F plus_rc = D2D1::RectF(box.left + 10.0f, bar_y, box.left + 34.0f, box.bottom - 5.0f);
    bool phov = interactive && pt_in_rect(st.cursor_x, st.cursor_y, plus_rc);
    if (phov) dc->FillRoundedRectangle(D2D1::RoundedRect(plus_rc, 6.0f, 6.0f), solid(dc, rgba(132, 206, 255, 0.14f)).Get());
    gpu.draw_tracked_text(L"+", f.serif_act.Get(), D2D1::RectF(plus_rc.left, plus_rc.top + 2, plus_rc.right, plus_rc.bottom),
                          solid(dc, phov ? rgba(255, 248, 238) : rgba(164, 206, 240, 0.78f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);

    D2D1_RECT_F mod_rc = D2D1::RectF(box.left + 40.0f, bar_y, box.left + 276.0f, box.bottom - 5.0f);
    bool mhov = interactive && pt_in_rect(st.cursor_x, st.cursor_y, mod_rc);
    if (mhov) dc->FillRoundedRectangle(D2D1::RoundedRect(mod_rc, 6.0f, 6.0f), solid(dc, rgba(132, 206, 255, 0.10f)).Get());
    if (th) {
        icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(th->platform, th->short_eng),
                                     mod_rc.left + 10.0f, (mod_rc.top + mod_rc.bottom) * 0.5f, 14.0f, th->warn, !th->online, 0.94f);
        std::string mlbl = ui_platform_full_name(th->platform) + " · " + th->seat + "  ⌄";
        gpu.draw_tracked_text(utf8_w(mlbl), f.serif_micro.Get(),
                              D2D1::RectF(mod_rc.left + 23.0f, mod_rc.top + 5.0f, mod_rc.right - 6.0f, mod_rc.bottom),
                              solid(dc, mhov ? rgba(255, 248, 238) : rgba(196, 224, 248, 0.84f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    }

    D2D1_RECT_F mode_rc = D2D1::RectF(box.right - 108.0f, bar_y, box.right - 44.0f, box.bottom - 5.0f);
    bool mdh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, mode_rc);
    if (mdh) dc->FillRoundedRectangle(D2D1::RoundedRect(mode_rc, 6.0f, 6.0f), solid(dc, rgba(132, 206, 255, 0.10f)).Get());
    D2D1_COLOR_F mode_col = (st.exec_mode != "Auto" || mdh) ? rgba(244, 214, 182, 0.94f) : rgba(164, 206, 240, 0.78f);
    gpu.draw_tracked_text(utf8_w(st.exec_mode + " ⌄"), f.mono_xs.Get(),
                          D2D1::RectF(mode_rc.left, mode_rc.top + 6.0f, mode_rc.right, mode_rc.bottom),
                          solid(dc, mode_col).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);

    D2D1_RECT_F send_rc = D2D1::RectF(box.right - 36.0f, bar_y, box.right - 10.0f, box.bottom - 5.0f);
    bool s_hov = interactive && pt_in_rect(st.cursor_x, st.cursor_y, send_rc);
    bool has_txt = !display.empty() || !annots.empty() || !st.composer_attachments.empty();
    float scx = (send_rc.left + send_rc.right) * 0.5f, scy = (send_rc.top + send_rc.bottom) * 0.5f;
    dc->FillEllipse(D2D1::Ellipse({ scx, scy }, 11.5f, 11.5f),
                    solid(dc, has_txt ? (s_hov ? rgba(132, 214, 255, 0.96f) : rgba(92, 182, 246, 0.84f))
                                      : (s_hov ? rgba(132, 206, 255, 0.24f) : rgba(132, 206, 255, 0.12f))).Get());
    gpu.draw_tracked_text(L"→", f.serif_act.Get(), D2D1::RectF(send_rc.left, send_rc.top + 2.0f, send_rc.right, send_rc.bottom),
                          solid(dc, has_txt ? rgba(4, 12, 26, 0.98f) : rgba(206, 232, 255, 0.86f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);

    if (interactive) {
        add_hit(st, D2D1::RectF(box.left, box.top, box.right, bar_y), HitKind::ComposerFloor, "", pane_idx, true);
        add_hit(st, plus_rc, HitKind::ComposerAttach, "", pane_idx);
        add_hit(st, mod_rc, HitKind::ComposerModelCycle, "", pane_idx);
        add_hit(st, mode_rc, HitKind::ComposerModeCycle, "", pane_idx);
        add_hit(st, send_rc, HitKind::ComposerSend, "", pane_idx);
    }

    {
        float ty1 = box.bottom + 7.0f;
        float ty2 = box.bottom + 22.0f;
        bool is_run = false;
        if (th) {
            auto eit = st.exec_progress.find(th->id);
            if (eit != st.exec_progress.end() && eit->second.running) is_run = true;
        }
        float pulse = is_run ? (0.45f + 0.55f * (0.5f + 0.5f * std::sin(t * 2.8f))) : 0.88f;
        D2D1_COLOR_F st_c = is_run ? rgba(115, 214, 255, pulse) : rgba(92, 224, 184, 0.88f);

        std::string line1 = (is_run ? "运行中" : "就绪");
        if (th) line1 += "  ·  " + std::to_string(th->messages.size()) + " 条消息";
        line1 += "  ·  缓存 " + st.kv_hit_pct;
        bool show_fast_pill = false;
        const bool rem = st.ov.show_remaining_pct;
        if (th) {
            if (th->platform == "DSH") {
                char db[64];
                std::snprintf(db, sizeof(db), "  ·  余额 ¥%.2f  ·  今日 ¥%.2f", st.ov.dsh_balance_cny, st.ov.dsh_today_cny);
                line1 += db;
            } else if (th->platform == "Codex" && !st.ov.codex_has_5h) {
                int v7 = rem ? st.ov.codex_rem_7d : st.codex_7d_pct;
                line1 += "  ·  [" + st.ov.codex_plan_tier + "] 7D " + (rem ? "余 " : "用 ") + std::to_string(v7) + "%";
                show_fast_pill = st.ov.codex_pacing_fast;
            } else {
                int u5 = (th->platform == "Codex") ? st.codex_pct : st.agy_pct;
                int u7 = (th->platform == "Codex") ? st.codex_7d_pct : st.agy_7d_pct;
                int v5 = rem ? std::clamp(100 - u5, 0, 100) : u5;
                int v7 = rem ? std::clamp(100 - u7, 0, 100) : u7;
                line1 += "  ·  5H " + std::to_string(v5) + "%  ·  7D " + std::to_string(v7) + "%";
                show_fast_pill = (th->platform == "Codex") ? st.ov.codex_pacing_fast : st.ov.agy_pacing_fast;
            }
        }
        float pill_w = show_fast_pill ? 48.0f : 0.0f;
        float lw1 = gpu.measure_tracked_width(utf8_w(line1), f.mono_xs.Get(), 0.02f);
        float start_x = (col_x0 + col_x1 - (lw1 + pill_w)) * 0.5f;
        dc->FillEllipse(D2D1::Ellipse({ start_x - 10.0f, ty1 + 6.5f }, 2.7f, 2.7f), solid(dc, st_c).Get());
        gpu.draw_tracked_text(utf8_w(line1), f.mono_xs.Get(),
                              D2D1::RectF(start_x, ty1, start_x + lw1 + 8.0f, ty1 + 15.0f),
                              solid(dc, rgba(176, 212, 240, 0.78f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        if (show_fast_pill) {
            uivec::draw_etched_tag(gpu, start_x + lw1 + 6.0f, ty1 + 7.0f, "7D 偏快", "warm", 58.0f);
        }

        // In single-pane mode draw global 3-vendor status bar here; in split mode render_stage draws it unclipped across full width!
        if (!st.split_open) {
            char line2[232];
            int a5 = rem ? st.ov.agy_rem_5h : st.agy_pct;
            int a7 = rem ? st.ov.agy_rem_7d : st.agy_7d_pct;
            int c7 = rem ? st.ov.codex_rem_7d : st.codex_7d_pct;
            if (st.ov.codex_has_5h) {
                int c5 = rem ? st.ov.codex_rem_5h : st.codex_pct;
                std::snprintf(line2, sizeof(line2), "三端%s  ·  Antigravity 5H %d%%/7D %d%%  ·  Codex [%s] 5H %d%%/7D %d%%  ·  DeepSeek 余额 ¥%.2f (今日 ¥%.2f)",
                              rem ? "余量" : "已用", a5, a7, st.ov.codex_plan_tier.c_str(), c5, c7, st.ov.dsh_balance_cny, st.ov.dsh_today_cny);
            } else {
                std::snprintf(line2, sizeof(line2), "三端%s  ·  Antigravity 5H %d%%/7D %d%%  ·  Codex [%s] 7D %d%%%s  ·  DeepSeek 余额 ¥%.2f (今日 ¥%.2f)",
                              rem ? "余量" : "已用", a5, a7, st.ov.codex_plan_tier.c_str(), c7,
                              st.codex_disabled ? "(熔断)" : "", st.ov.dsh_balance_cny, st.ov.dsh_today_cny);
            }
            gpu.draw_tracked_text(utf8_w(line2), f.mono_xs.Get(),
                                  D2D1::RectF(col_x0, ty2, col_x1, ty2 + 14.0f),
                                  solid(dc, rgba(132, 168, 202, 0.56f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        }
    }

    // Dynamic All-Bound-Seats '@' Fan-Out Menu + '/' Command Popover!
    if (st.intent_menu_open && st.intent_pane == pane_idx && interactive) {
        struct DynItem { std::wstring label; std::wstring sub; std::string arg; icons::VendorKind vk; bool has_icon; };
        std::vector<DynItem> items;
        if (st.intent_mode == 1) {
            for (const auto& tid : st.thread_order) {
                auto it = st.threads.find(tid);
                if (it == st.threads.end()) continue;
                const auto& st_th = it->second;
                std::string sname = st_th.seat.empty() ? st_th.id : st_th.seat;
                std::string stag = format_vendor_seat_badge(st, st_th.platform, st_th.quota, st_th.quota_7d, false);
                items.push_back({
                    L"@" + utf8_w(sname),
                    utf8_w(stag),
                    "@" + st_th.id + " ",
                    icons::resolve_vendor(st_th.platform, st_th.short_eng),
                    true
                });
                if (items.size() >= 10) break;
            }
        } else {
            items = {
                { L"/触发当前席流内接棒", L"为聚焦席拉起独立 Worktree 接力", "relay",    icons::VendorKind::Agy, false },
                { L"/双席并排分屏",       L"同时展开两路独立对话",           "split",    icons::VendorKind::Agy, false },
                { L"/打开司天仪枢台设置", L"账号、配额、防呆与全局设置",     "settings", icons::VendorKind::Agy, false },
                { L"/打开原生终端切面",   L"检视后台 ConPTY 实时输出流",     "conpty",   icons::VendorKind::Agy, false },
                { L"/打开素材直看画廊",   L"查看多工作区最新图片与 MP4",     "gallery",  icons::VendorKind::Agy, false }
            };
        }
        if (!items.empty()) {
            const float item_h = 36.0f;
            float mh = static_cast<float>(items.size()) * item_h + 10.0f;
            D2D1_RECT_F mrc = D2D1::RectF(col_x0, box.top - mh - 6.0f, col_x0 + 368.0f, box.top - 6.0f);
            gpu.draw_frosted_block(mrc, 0.93f, 0.89f);
            for (size_t i = 0; i < items.size(); ++i) {
                float ry = mrc.top + 5.0f + static_cast<float>(i) * item_h;
                D2D1_RECT_F irc = D2D1::RectF(mrc.left + 1, ry, mrc.right - 1, ry + item_h);
                if (pt_in_rect(st.cursor_x, st.cursor_y, irc)) {
                    dc->FillRectangle(irc, solid(dc, rgba(115, 204, 255, 0.14f)).Get());
                }
                float lx = irc.left + 14.0f;
                if (items[i].has_icon) {
                    icons::draw_vendor_astrolabe(dc, items[i].vk, lx + 6.0f, ry + item_h * 0.5f, 13.5f, false, false, 0.95f);
                    lx += 20.0f;
                }
                gpu.draw_tracked_text(items[i].label, f.serif_small.Get(), D2D1::RectF(lx, ry + 8.0f, irc.left + 214.0f, irc.bottom),
                                      solid(dc, rgba(232, 244, 255)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                gpu.draw_tracked_text(items[i].sub, f.mono_xs.Get(), D2D1::RectF(irc.left + 196.0f, ry + 11.0f, irc.right - 14.0f, irc.bottom),
                                      solid(dc, rgba(150, 188, 222, 0.72f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
                add_hit(st, irc, HitKind::IntentItem, items[i].arg, st.intent_mode);
            }
        }
    }
}

void StudioChrome::render_crown_and_corners(GpuRenderer& gpu, StudioState& st, float W, float H) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    if (st.xray_anim > 0.85f || st.lightbox_open) return;
    float vis = 1.0f - st.xray_anim;

    {
        float by = 10.0f, bh = 28.0f;
        D2D1_RECT_F r_close = D2D1::RectF(W - 36.0f, by, W - 8.0f, by + bh);
        D2D1_RECT_F r_max   = D2D1::RectF(W - 66.0f, by, W - 38.0f, by + bh);
        D2D1_RECT_F r_min   = D2D1::RectF(W - 96.0f, by, W - 68.0f, by + bh);
        bool near_win = (st.cursor_x > W - 130.0f && st.cursor_y < 52.0f);
        float base_a = (near_win ? 0.78f : 0.28f) * vis;

        auto draw_win_btn = [&](D2D1_RECT_F r, HitKind hk, bool is_close) {
            bool hov = pt_in_rect(st.cursor_x, st.cursor_y, r);
            D2D1_COLOR_F c = hov ? (is_close ? rgba(244, 174, 160, 0.96f) : rgba(255, 255, 255, 0.96f))
                                 : rgba(186, 218, 244, base_a);
            auto br = solid(dc, c);
            float cx = (r.left + r.right) * 0.5f, cy = (r.top + r.bottom) * 0.5f;
            if (hk == HitKind::WinMin) dc->DrawLine({ cx - 5, cy + 1 }, { cx + 5, cy + 1 }, br.Get(), 1.0f);
            else if (hk == HitKind::WinMax) dc->DrawRectangle(D2D1::RectF(cx - 4.5f, cy - 4.5f, cx + 4.5f, cy + 4.5f), br.Get(), 1.0f);
            else {
                dc->DrawLine({ cx - 4.5f, cy - 4.5f }, { cx + 4.5f, cy + 4.5f }, br.Get(), 1.05f);
                dc->DrawLine({ cx + 4.5f, cy - 4.5f }, { cx - 4.5f, cy + 4.5f }, br.Get(), 1.05f);
            }
            add_hit(st, r, hk);
        };
        draw_win_btn(r_min, HitKind::WinMin, false);
        draw_win_btn(r_max, HitKind::WinMax, false);
        draw_win_btn(r_close, HitKind::WinClose, true);
    }

    if (st.right_anim < 0.65f) {
        float tr_a = (1.0f - st.right_anim) * vis;
        D2D1_RECT_F tr = D2D1::RectF(W - 196.0f, 0.0f, W - 102.0f, 52.0f);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, tr);
        draw_mini_star(dc, tr.left + 16.0f, 25.0f, 5.2f, false, (hov || st.pure_canvas ? 0.96f : 0.72f) * tr_a);
        gpu.draw_tracked_text(st.pure_canvas ? L"返座" : L"观澜", f.serif_nav.Get(),
                              D2D1::RectF(tr.left + 28.0f, 15.5f, tr.right, 38.0f),
                              solid(dc, (hov || st.pure_canvas) ? rgba(255, 255, 255, tr_a) : rgba(206, 232, 252, 0.76f * tr_a)).Get(), 0.28f);
        add_hit(st, tr, HitKind::CornerTR);
    }

    if (st.pure_anim > 0.85f) return;
    float work_a = (1.0f - st.pure_anim) * vis;

    {
        D2D1_RECT_F tl = D2D1::RectF(0.0f, 0.0f, 258.0f, 52.0f);
        draw_brand_emblem(dc, 29.0f, 26.0f, 9.5f, st.view_mode, work_a);
        auto pearl = make_vgrad(dc, 14, 34, rgba(255, 255, 255, work_a), rgba(230, 242, 252, work_a), rgba(180, 212, 238, work_a));
        gpu.draw_tracked_text(L"枢机", f.serif_brand.Get(), D2D1::RectF(49.0f, 15.0f, 108.0f, 38.0f), pearl.Get(), 0.34f, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        auto hair = make_vgrad(dc, 19, 33, rgba(164, 216, 255, 0), rgba(164, 216, 255, 0.45f * work_a), rgba(164, 216, 255, 0));
        dc->DrawLine({ 106.0f, 19.0f }, { 106.0f, 33.0f }, hair.Get(), 1.0f);
        if (auto* th = st.active_thread()) {
            gpu.draw_tracked_text(utf8_w(th->seat), f.serif_sec.Get(), D2D1::RectF(118.0f, 16.5f, 286.0f, 38.0f),
                                  solid(dc, rgba(206, 232, 252, 0.84f * work_a)).Get(), 0.12f);
        }
        add_hit(st, tl, HitKind::CornerTL);
    }

    if (W > 820.0f) render_mode_switcher(gpu, st, W, work_a);
    if (st.top_anim > 0.02f && st.view_mode == kViewStage) {
        float ta = st.top_anim * work_a;
        float cx = W * 0.5f;
        draw_horiz_fade_line(dc, cx - 430.0f, cx - 150.0f, 51.0f, rgba(226, 246, 255, 0.40f * ta), 1.0f);
        draw_horiz_fade_line(dc, cx + 150.0f, cx + 430.0f, 51.0f, rgba(226, 246, 255, 0.40f * ta), 1.0f);

        struct TopCmd { const wchar_t* label; HitKind hk; bool warm; bool active; float x0, x1; };
        TopCmd cmds[5] = {
            { L"触发当前席接棒", HitKind::TopCmdRelay,       true,  st.handoff_triggered, cx - 432.0f, cx - 268.0f },
            { L"双席独立分屏",   HitKind::TopCmdSplit,       false, st.split_open,        cx - 262.0f, cx - 152.0f },
            { L"素材直看画廊",   HitKind::TopCmdGallery,     false, st.lightbox_open,     cx + 152.0f, cx + 258.0f },
            { L"热区透视",       HitKind::TopCmdXray,        false, st.xray_pinned,       cx + 262.0f, cx + 346.0f },
            { L"司天设置",       HitKind::OpenSettingsModal, true,  st.ov.settings_open,  cx + 350.0f, cx + 444.0f }
        };
        for (const auto& c : cmds) {
            D2D1_RECT_F rc = D2D1::RectF(c.x0, 4.0f, c.x1, 48.0f);
            bool hov = pt_in_rect(st.cursor_x, st.cursor_y, rc);
            D2D1_COLOR_F col = c.warm
                ? (hov || c.active ? rgba(255, 246, 235, ta) : rgba(244, 214, 182, 0.88f * ta))
                : (hov || c.active ? rgba(255, 255, 255, ta) : rgba(182, 214, 242, 0.78f * ta));
            gpu.draw_tracked_text(c.label, f.serif_act.Get(), D2D1::RectF(rc.left, 16.0f, rc.right, 38.0f), solid(dc, col).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_CENTER);
            if (hov || c.active) {
                draw_horiz_fade_line(dc, rc.left + 10, rc.right - 10, 43.0f, c.warm ? rgba(246, 218, 185, 0.92f * ta) : rgba(150, 220, 255, 0.92f * ta), 1.0f);
            }
            add_hit(st, rc, c.hk);
        }
    }

    if (st.left_anim < 0.25f) {
        float pa = st.left_prox * work_a * (1.0f - st.left_anim);
        D2D1_GRADIENT_STOP lgs[2] = { { 0.0f, rgba(132, 206, 255, 0.14f * pa) }, { 1.0f, rgba(132, 206, 255, 0.00f) } };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> lsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> lgb;
        dc->CreateGradientStopCollection(lgs, 2, &lsc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ 0.0f, H * 0.5f }, { 44.0f, H * 0.5f }), lsc.Get(), &lgb);
        dc->FillRectangle(D2D1::RectF(0.0f, H * 0.16f, 44.0f, H * 0.84f), lgb.Get());

        auto lbr = make_vgrad(dc, H * 0.22f, H * 0.78f, rgba(166, 226, 255, 0), rgba(186, 232, 255, pa * 0.85f), rgba(166, 226, 255, 0));
        dc->FillRectangle(D2D1::RectF(0.0f, H * 0.22f, 2.0f, H * 0.78f), lbr.Get());
        add_hit(st, D2D1::RectF(0.0f, 52.0f, 46.0f, H - 52.0f), HitKind::EdgeLeft);
    }
    if (st.right_anim < 0.25f) {
        float pa = st.right_prox * work_a * (1.0f - st.right_anim);
        auto rbr = make_vgrad(dc, H * 0.22f, H * 0.78f, rgba(244, 214, 182, 0), rgba(244, 214, 182, pa * 0.85f), rgba(244, 214, 182, 0));
        dc->FillRectangle(D2D1::RectF(W - 2.0f, H * 0.22f, W, H * 0.78f), rbr.Get());
        add_hit(st, D2D1::RectF(W - 34.0f, 52.0f, W, H - 52.0f), HitKind::EdgeRight);
    }

    if (st.left_anim < 0.4f && !st.split_open) {
        float ba = (1.0f - st.left_anim) * work_a;
        D2D1_RECT_F bl = D2D1::RectF(0.0f, H - 46.0f, 196.0f, H);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, bl);
        draw_mini_star(dc, 20.0f, H - 23.0f, 4.5f, hov, (hov ? 0.96f : 0.62f) * ba);
        std::wstring bl_lbl = utf8_w(st.ov.director_name) + L" · 星籍 ⌃";
        gpu.draw_tracked_text(bl_lbl, f.serif_micro.Get(), D2D1::RectF(31.0f, H - 30.0f, 192.0f, H - 10.0f),
                              solid(dc, hov ? rgba(255, 246, 235, ba) : rgba(176, 212, 244, 0.68f * ba)).Get(), 0.10f,
                              DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        add_hit(st, bl, HitKind::AccountCapsuleToggle);
    }
    if (st.right_anim < 0.4f && !st.split_open && st.view_mode == kViewStage) {
        float ba = (1.0f - st.right_anim) * work_a;
        D2D1_RECT_F br = D2D1::RectF(W - 88.0f, H - 46.0f, W, H);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, br);
        gpu.draw_tracked_text(L"分屏", f.serif_micro.Get(), D2D1::RectF(W - 84.0f, H - 30.0f, W - 30.0f, H - 10.0f),
                              solid(dc, hov ? rgba(255, 246, 235, ba) : rgba(162, 200, 234, 0.48f * ba)).Get(), 0.20f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        auto ic_br = solid(dc, hov ? rgba(255, 246, 235, ba) : rgba(162, 200, 234, 0.48f * ba));
        dc->DrawRectangle(D2D1::RectF(W - 24.0f, H - 28.0f, W - 12.0f, H - 18.0f), ic_br.Get(), 0.9f);
        dc->DrawLine({ W - 18.0f, H - 28.0f }, { W - 18.0f, H - 18.0f }, ic_br.Get(), 0.9f);
        add_hit(st, br, HitKind::CornerBR);
    }
}

} // namespace shuji
