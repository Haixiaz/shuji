// ShuJi v1.1.0 Star-Arc Ultra Bottom-Left Account Horizon Dock & Floating 3-Vendor Account Switcher
// Pure Direct2D 1.3 Optical Smoked Glass + Bespoke Geometric Vector Icons + Per-Account Real Avatars.
// Strictly supports AGY / Codex / DSH ONLY — ZERO plastic pills, ZERO cartoon emojis, ZERO duplicated avatars.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_vector_icons.hpp"
#include "vendor_icons.hpp"
#include "../kernel/guard_hook.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;
using uivec::UiIcon;

namespace {

void draw_orbital_energy_dial(ID2D1DeviceContext2* dc, ID2D1Factory3* fac,
                              float cx, float cy, float r, int pct_a, int pct_b, bool dual, bool warm) {
    dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, r, r), solid(dc, rgba(164, 206, 240, 0.16f)).Get(), 1.15f);
    auto draw_arc = [&](float rad, float a_deg, float span_deg, D2D1_COLOR_F col) {
        if (span_deg <= 2.5f || !fac) return;
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
        if (FAILED(fac->CreatePathGeometry(&geo))) return;
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(geo->Open(&sink))) return;
        float a0 = a_deg * 0.01745329f;
        float a1 = (a_deg + std::min(357.0f, span_deg)) * 0.01745329f;
        sink->BeginFigure({ cx + rad * std::cos(a0), cy + rad * std::sin(a0) }, D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddArc(D2D1::ArcSegment({ cx + rad * std::cos(a1), cy + rad * std::sin(a1) },
                                      D2D1::SizeF(rad, rad), 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE,
                                      (span_deg > 180.0f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();
        dc->DrawGeometry(geo.Get(), solid(dc, col).Get(), 1.25f);
    };
    if (dual) {
        draw_arc(r, -86.0f, 168.0f * std::clamp(pct_a / 100.0f, 0.03f, 1.0f), rgba(226, 244, 255, 0.90f));
        draw_arc(r,  94.0f, 168.0f * std::clamp(pct_b / 100.0f, 0.03f, 1.0f), rgba(126, 206, 255, 0.86f));
    } else {
        D2D1_COLOR_F ac = warm ? rgba(246, 218, 178, 0.90f) : rgba(132, 234, 202, 0.88f);
        draw_arc(r, -90.0f, 356.0f * std::clamp(pct_a / 100.0f, 0.03f, 1.0f), ac);
    }
    dc->FillEllipse(D2D1::Ellipse({ cx, cy }, 1.25f, 1.25f),
                    solid(dc, warm ? rgba(246, 218, 180, 0.85f) : rgba(196, 232, 255, 0.82f)).Get());
}

void draw_luminous_filament_meter(ID2D1DeviceContext2* dc, float x, float y, float w, float frac,
                                  D2D1_COLOR_F tail_c, D2D1_COLOR_F head_c) {
    frac = std::clamp(frac, 0.0f, 1.0f);
    dc->DrawLine({ x, y }, { x + w, y }, solid(dc, rgba(162, 206, 244, 0.13f)).Get(), 1.35f);
    if (frac <= 0.008f) {
        dc->FillEllipse(D2D1::Ellipse({ x + 1.5f, y }, 1.8f, 1.8f), solid(dc, head_c).Get());
        return;
    }
    float fx = x + std::max(3.5f, w * frac);
    D2D1_GRADIENT_STOP gs[2] = { { 0.0f, tail_c }, { 1.0f, head_c } };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 2, &sc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ x, y }, { fx, y }), sc.Get(), &br))) {
        dc->DrawLine({ x, y }, { fx, y }, br.Get(), 1.45f);
    }
    dc->FillEllipse(D2D1::Ellipse({ fx, y }, 3.2f, 3.2f), solid(dc, D2D1::ColorF(head_c.r, head_c.g, head_c.b, 0.28f)).Get());
    dc->FillEllipse(D2D1::Ellipse({ fx, y }, 1.45f, 1.45f), solid(dc, rgba(255, 255, 255, 0.96f)).Get());
}

} // namespace

void StudioChrome::render_left_account_footer(
    GpuRenderer& gpu, StudioState& st, float xoff, float dw, float fy, float foot_h)
{
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();

    // Zero-end feathered optical horizon divider (replaces boxy plastic capsule outline)
    draw_horiz_fade_line(dc, xoff + 14.0f, xoff + dw - 14.0f, fy, rgba(176, 222, 255, 0.22f), 0.8f);

    const auto* foc = st.focused_thread();
    std::string want_plat = (foc && !foc->platform.empty()) ? foc->platform : "AGY";
    const VendorAccountUiItem* cur_acc = nullptr;
    for (const auto& a : st.ov.accounts) {
        if (a.platform == want_plat && a.active) { cur_acc = &a; break; }
    }
    if (!cur_acc && !st.ov.accounts.empty()) cur_acc = &st.ov.accounts[0];

    std::string uname  = cur_acc ? cur_acc->name      : st.ov.director_name;
    std::string uemail = cur_acc ? cur_acc->email     : st.ov.director_email;
    std::string utier  = cur_acc ? cur_acc->plan_tier : st.ov.agy_plan_tier;
    std::string uplat  = cur_acc ? cur_acc->platform  : want_plat;
    bool uonline       = cur_acc ? (cur_acc->online && !cur_acc->disabled) : st.daemon_connected;
    ID2D1Bitmap1* av_bmp = (cur_acc && !cur_acc->avatar_path.empty()) ? load_wic_bitmap(cur_acc->avatar_path, dc) : nullptr;

    D2D1_RECT_F cap_rc = D2D1::RectF(xoff + 8.0f, fy + 6.0f, xoff + dw - 68.0f, fy + foot_h - 6.0f);
    bool chov = pt_in_rect(st.cursor_x, st.cursor_y, cap_rc) || st.ov.account_popover_open;
    if (chov) {
        D2D1_ROUNDED_RECT crr = D2D1::RoundedRect(cap_rc, 9.5f, 9.5f);
        auto wbr = make_vgrad(dc, cap_rc.top, cap_rc.bottom,
                              rgba(136, 204, 255, st.ov.account_popover_open ? 0.11f : 0.065f),
                              rgba(92, 166, 232, st.ov.account_popover_open ? 0.055f : 0.030f),
                              rgba(32, 86, 152, 0.015f));
        dc->FillRoundedRectangle(crr, wbr.Get());
        draw_horiz_fade_line(dc, cap_rc.left + 14.0f, cap_rc.right - 14.0f, cap_rc.top + 0.5f,
                             rgba(196, 232, 255, st.ov.account_popover_open ? 0.34f : 0.18f), 0.75f);
    }

    float av_cx = cap_rc.left + 21.0f, av_cy = (cap_rc.top + cap_rc.bottom) * 0.5f;
    uivec::draw_account_avatar(gpu, av_bmp, uname, uplat, av_cx, av_cy, 15.0f, uonline, false);

    // Row 1: Crisp Noto Sans SC Name + Etched Smoked-Crystal Plan Tag + Orbital Dial + Vector Chevrons
    float lx = cap_rc.left + 43.0f;
    std::wstring wname = utf8_w(uname);
    float nw = std::min(62.0f, gpu.measure_tracked_width(wname, f.serif_seat.Get()) + 4.0f);
    gpu.draw_tracked_text(wname, f.serif_seat.Get(),
                          D2D1::RectF(lx, cap_rc.top + 6.5f, lx + nw, cap_rc.top + 25.5f),
                          solid(dc, rgba(246, 250, 255, 0.98f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

    float tag_max_w = std::max(44.0f, (cap_rc.right - 34.0f) - (lx + nw + 5.0f));
    float tag_r = uivec::draw_etched_tag(gpu, lx + nw + 5.0f, cap_rc.top + 16.0f, utier, uplat, std::min(104.0f, tag_max_w));

    float ring_cx = tag_r + 10.5f;
    if (ring_cx < cap_rc.right - 18.0f) {
        int p1 = (uplat == "Codex") ? st.ov.codex_rem_7d : ((uplat == "DSH") ? 88 : st.ov.agy_rem_5h);
        int p2 = st.ov.agy_rem_7d;
        draw_orbital_energy_dial(dc, fac, ring_cx, cap_rc.top + 16.0f, 5.6f, p1, p2, uplat == "AGY", uplat == "Codex");
    }

    uivec::draw_icon(dc, fac, UiIcon::ChevronsUpDown, cap_rc.right - 9.0f, (cap_rc.top + cap_rc.bottom) * 0.5f,
                     11.5f, chov ? rgba(232, 244, 255, 0.92f) : rgba(154, 194, 230, 0.62f), 1.12f);

    // Row 2: Subtitle (Email / Codex 7d / DSH live balance) in clean tabular Noto Sans SC
    std::string sub_line = uemail;
    if (uplat == "DSH") {
        char bb[64]; std::snprintf(bb, sizeof(bb), "余额 ¥%.2f · 今日 ¥%.2f", st.ov.dsh_balance_cny, st.ov.dsh_today_cny);
        sub_line = bb;
    } else if (uplat == "Codex" && !st.ov.codex_has_5h) {
        char cb[72]; std::snprintf(cb, sizeof(cb), "余量 7d %d%% · %s", st.ov.codex_rem_7d, uemail.c_str());
        sub_line = cb;
    }
    gpu.draw_tracked_text(utf8_w(sub_line), f.mono_xs.Get(),
                          D2D1::RectF(lx, cap_rc.top + 28.5f, cap_rc.right - 16.0f, cap_rc.bottom - 3.0f),
                          solid(dc, rgba(138, 174, 208, 0.68f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    add_hit(st, cap_rc, HitKind::AccountCapsuleToggle);

    // Right Action Pair: Precision Vector Gear (Ctrl+,) + Precision Vector Pin (Zero Emoji, Zero "浮" character!)
    D2D1_RECT_F gear_rc = D2D1::RectF(xoff + dw - 64.0f, fy + 16.0f, xoff + dw - 36.0f, fy + foot_h - 16.0f);
    bool ghov = pt_in_rect(st.cursor_x, st.cursor_y, gear_rc) || st.ov.settings_open;
    if (ghov) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(gear_rc, 7.0f, 7.0f), solid(dc, rgba(136, 206, 255, 0.10f)).Get());
    }
    uivec::draw_icon(dc, fac, UiIcon::Gear, (gear_rc.left + gear_rc.right) * 0.5f, (gear_rc.top + gear_rc.bottom) * 0.5f,
                     14.5f, ghov ? rgba(246, 250, 255, 0.96f) : rgba(158, 198, 232, 0.68f), 1.18f);
    add_hit(st, gear_rc, HitKind::OpenSettingsModal, "", 2);

    D2D1_RECT_F pin_rc = D2D1::RectF(xoff + dw - 35.0f, fy + 16.0f, xoff + dw - 8.0f, fy + foot_h - 16.0f);
    bool phov = pt_in_rect(st.cursor_x, st.cursor_y, pin_rc);
    if (phov || st.rail_pinned) {
        dc->FillRoundedRectangle(D2D1::RoundedRect(pin_rc, 7.0f, 7.0f),
                                 solid(dc, st.rail_pinned ? rgba(244, 214, 182, 0.12f) : rgba(136, 206, 255, 0.09f)).Get());
    }
    uivec::draw_icon(dc, fac, UiIcon::Pin, (pin_rc.left + pin_rc.right) * 0.5f, (pin_rc.top + pin_rc.bottom) * 0.5f,
                     14.0f, st.rail_pinned ? rgba(248, 222, 186, 0.96f)
                                           : (phov ? rgba(246, 250, 255, 0.94f) : rgba(152, 192, 226, 0.62f)),
                     1.16f, st.rail_pinned);
    add_hit(st, pin_rc, HitKind::PinRail);
}

void StudioChrome::render_account_switcher_popover(GpuRenderer& gpu, StudioState& st, float W, float H) {
    if (st.ov.account_popover_anim <= 0.01f) return;
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();
    const float a = st.ov.account_popover_anim;

    // Dark optical backdrop scrim so background prose never bleeds through the popover!
    dc->FillRectangle(D2D1::RectF(0.0f, 0.0f, W, H), solid(dc, rgba(4, 7, 12, 0.58f * a)).Get());
    if (st.ov.account_popover_open) {
        add_hit(st, D2D1::RectF(0.0f, 0.0f, W, H), HitKind::AccountPopoverBackdrop);
    }

    const char* want_p = (st.ov.account_filter_tab == 1) ? "AGY"
                       : (st.ov.account_filter_tab == 2 ? "Codex"
                       : (st.ov.account_filter_tab == 3 ? "DSH" : ""));
    std::vector<const VendorAccountUiItem*> shown;
    for (const auto& ac : st.ov.accounts) {
        if (!want_p[0] || ac.platform == want_p) shown.push_back(&ac);
    }

    const float pw = 382.0f;
    const float row_h = 74.0f;
    const float cards_vis_h = std::min(232.0f, std::max(1.0f, static_cast<float>(shown.size())) * row_h);
    const float ph = 84.0f + cards_vis_h + 222.0f;
    const float px = 12.0f;
    const float py = std::max(54.0f, H - 74.0f - ph + (1.0f - a) * 14.0f);
    D2D1_RECT_F pop = D2D1::RectF(px, py, px + pw, py + ph);

    D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
        pop, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::Matrix3x2F::Identity(), a);
    dc->PushLayer(lp, nullptr);

    add_hit(st, pop, HitKind::AccountPopoverBody);
    // Translucent smoked-sapphire optical glass (real GPU Kawase blurred star-ocean shines softly through!)
    gpu.draw_optical_glass_card(pop, 16.0f, 0.87f, 0.81f, 0.30f, false, true);
    draw_horiz_fade_line(dc, pop.left + 28.0f, pop.right - 28.0f, pop.top + 0.6f, rgba(206, 236, 255, 0.42f), 0.9f);

    // 1. Ceremonial Header in Noto Serif SC + Engraved Count
    float y = pop.top + 15.0f;
    auto hpearl = make_vgrad(dc, y, y + 22.0f, rgba(255, 255, 255), rgba(232, 244, 255), rgba(186, 218, 246));
    gpu.draw_tracked_text(L"本地三端星籍", f.serif_nav.Get(),
                          D2D1::RectF(pop.left + 18.0f, y, pop.right - 90.0f, y + 22.0f),
                          hpearl.Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_LEADING, true);
    std::wstring cnt_lbl = std::to_wstring(st.ov.accounts.size()) + L" ACCOUNTS";
    gpu.draw_tracked_text(cnt_lbl, f.engrave_sm.Get(),
                          D2D1::RectF(pop.right - 104.0f, y + 3.5f, pop.right - 18.0f, y + 20.0f),
                          solid(dc, rgba(146, 186, 222, 0.56f)).Get(), 0.12f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    y += 28.0f;

    // 2. Frameless Star-Arc Luminous Underline Filter Tabs (全部 | Antigravity | Codex | DeepSeek — full product names!)
    const wchar_t* ftabs[4] = { L"全部", L"Antigravity", L"Codex", L"DeepSeek" };
    const float tab_fracs[4] = { 0.18f, 0.33f, 0.23f, 0.26f };
    float tab_x0 = pop.left + 18.0f, tab_span = pw - 36.0f;
    dc->DrawLine({ tab_x0, y + 26.0f }, { tab_x0 + tab_span, y + 26.0f },
                 solid(dc, rgba(162, 206, 244, 0.14f)).Get(), 0.75f);

    float cur_tx = tab_x0;
    for (int i = 0; i < 4; ++i) {
        float tw_i = tab_span * tab_fracs[i];
        D2D1_RECT_F trc = D2D1::RectF(cur_tx, y, cur_tx + tw_i, y + 26.0f);
        cur_tx += tw_i;
        bool act = (st.ov.account_filter_tab == i);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, trc);
        bool warm_tab = (i == 2);
        gpu.draw_tracked_text(ftabs[i], act ? f.serif_ws.Get() : f.serif_small.Get(),
                              D2D1::RectF(trc.left, trc.top + 3.5f, trc.right, trc.bottom),
                              solid(dc, act ? (warm_tab ? rgba(252, 232, 202) : rgba(248, 252, 255))
                                            : (hov ? rgba(218, 236, 252, 0.90f) : rgba(146, 182, 216, 0.62f))).Get(),
                              0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        if (act) {
            D2D1_COLOR_F fil = warm_tab ? rgba(246, 216, 176, 0.96f)
                                        : ((i == 3) ? rgba(126, 234, 204, 0.96f) : rgba(148, 220, 255, 0.96f));
            draw_horiz_fade_line(dc, trc.left + 6.0f, trc.right - 6.0f, y + 25.8f, fil, 1.65f);
        }
        add_hit(st, trc, HitKind::AccountFilterTab, "", i);
    }
    y += 34.0f;

    // 3. Frameless Architectural Account Ledger Rows (distinct real avatars + etched crystal tags + hairline meters!)
    D2D1_RECT_F list_rc = D2D1::RectF(pop.left + 10.0f, y, pop.right - 10.0f, y + cards_vis_h);
    dc->PushAxisAlignedClip(list_rc, D2D1_ANTIALIAS_MODE_ALIASED);
    float cy = list_rc.top - st.ov.account_popover_scroll;

    for (size_t idx = 0; idx < shown.size(); ++idx) {
        const auto* ac = shown[idx];
        D2D1_RECT_F crc = D2D1::RectF(list_rc.left + 4.0f, cy + 1.0f, list_rc.right - 4.0f, cy + row_h - 1.0f);
        bool chov = pt_in_rect(st.cursor_x, st.cursor_y, crc);
        bool is_cdx = (ac->platform == "Codex");
        bool is_dsh = (ac->platform == "DSH");

        if (ac->active || chov) {
            D2D1_ROUNDED_RECT crr = D2D1::RoundedRect(crc, 10.0f, 10.0f);
            D2D1_COLOR_F top_w = is_cdx ? rgba(244, 210, 168, ac->active ? 0.085f : 0.045f)
                               : (is_dsh ? rgba(102, 226, 194, ac->active ? 0.075f : 0.040f)
                                         : rgba(126, 200, 255, ac->active ? 0.090f : 0.048f));
            D2D1_COLOR_F bot_w = D2D1::ColorF(top_w.r, top_w.g, top_w.b, top_w.a * 0.28f);
            dc->FillRoundedRectangle(crr, make_vgrad(dc, crc.top, crc.bottom, top_w, bot_w, bot_w).Get());
            if (ac->active) {
                draw_horiz_fade_line(dc, crc.left + 14.0f, crc.right - 14.0f, crc.top + 0.5f,
                                     is_cdx ? rgba(248, 220, 182, 0.28f)
                                            : (is_dsh ? rgba(142, 238, 212, 0.26f) : rgba(188, 228, 255, 0.28f)), 0.75f);
                D2D1_COLOR_F bar_c = is_cdx ? rgba(246, 216, 176, 0.92f)
                                   : (is_dsh ? rgba(118, 234, 202, 0.92f) : rgba(154, 222, 255, 0.94f));
                dc->FillRoundedRectangle(
                    D2D1::RoundedRect(D2D1::RectF(crc.left + 1.2f, crc.top + 14.0f, crc.left + 3.1f, crc.bottom - 14.0f), 1.0f, 1.0f),
                    solid(dc, bar_c).Get());
            }
        }
        if (idx + 1 < shown.size()) {
            draw_horiz_fade_line(dc, crc.left + 44.0f, crc.right - 12.0f, cy + row_h, rgba(162, 206, 244, 0.11f), 0.68f);
        }

        ID2D1Bitmap1* av = !ac->avatar_path.empty() ? load_wic_bitmap(ac->avatar_path, dc) : nullptr;
        uivec::draw_account_avatar(gpu, av, ac->name, ac->platform, crc.left + 23.0f, crc.top + 26.0f,
                                   15.0f, ac->online && !ac->disabled, true);

        float tx = crc.left + 47.0f;
        float hnw = std::min(82.0f, gpu.measure_tracked_width(utf8_w(ac->name), f.serif_seat.Get()) + 4.0f);
        gpu.draw_tracked_text(utf8_w(ac->name), f.serif_seat.Get(),
                              D2D1::RectF(tx, crc.top + 7.0f, tx + hnw, crc.top + 25.5f),
                              solid(dc, rgba(246, 250, 255, 0.98f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

        std::string badge_str = ui_platform_tier_label(ac->platform, ac->plan_tier);
        uivec::draw_etched_tag(gpu, tx + hnw + 5.0f, crc.top + 16.0f, badge_str, ac->platform, 204.0f);

        if (ac->active) {
            D2D1_COLOR_F ck_c = is_cdx ? rgba(246, 218, 178, 0.95f)
                              : (is_dsh ? rgba(126, 236, 204, 0.95f) : rgba(146, 218, 255, 0.96f));
            uivec::draw_icon(dc, fac, UiIcon::Check, crc.right - 16.0f, crc.top + 16.5f, 12.0f, ck_c, 1.30f);
        } else if (!ac->builtin_live) {
            D2D1_RECT_F xrc = D2D1::RectF(crc.right - 26.0f, crc.top + 6.0f, crc.right - 6.0f, crc.top + 26.0f);
            bool xh = pt_in_rect(st.cursor_x, st.cursor_y, xrc);
            uivec::draw_icon(dc, fac, UiIcon::Close, (xrc.left + xrc.right) * 0.5f, (xrc.top + xrc.bottom) * 0.5f,
                             10.5f, xh ? rgba(244, 152, 138, 0.96f) : rgba(148, 184, 218, 0.48f), 1.15f);
            add_hit(st, xrc, HitKind::AccountRemoveSlot, ac->id);
        }

        std::string sub_em = (ac->readonly_host_managed || ac->platform == "AGY")
            ? (ac->email + "  ·  宿主当前登录（只读跟随）")
            : ac->email;
        gpu.draw_tracked_text(utf8_w(sub_em), f.mono_xs.Get(),
                              D2D1::RectF(tx, crc.top + 27.0f, crc.right - 12.0f, crc.top + 43.0f),
                              solid(dc, rgba(142, 178, 212, 0.68f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

        // Haute-Horlogerie 1.4px Luminous Filament Meter + Tabular Readout
        float by = crc.top + 55.0f;
        float bar_w = 104.0f;
        char mtxt[96];
        float fill_frac = 0.5f;
        D2D1_COLOR_F tail_c = rgba(96, 176, 246, 0.24f), head_c = rgba(164, 224, 255, 0.92f);

        if (ac->quota_mode == "balance_only" || is_dsh) {
            fill_frac = std::clamp(static_cast<float>(ac->balance_cny / 120.0), 0.05f, 1.0f);
            tail_c = ac->low_balance_warn ? rgba(244, 180, 110, 0.26f) : rgba(82, 214, 180, 0.24f);
            head_c = ac->low_balance_warn ? rgba(248, 202, 138, 0.94f) : rgba(142, 240, 210, 0.92f);
            std::snprintf(mtxt, sizeof(mtxt), "余额 ¥%.2f  ·  今日 ¥%.2f", ac->balance_cny, ac->today_used_cny);
        } else if (ac->quota_mode == "single_7d") {
            int p7 = st.ov.show_remaining_pct ? ac->rem_7d_pct : ac->used_7d_pct;
            fill_frac = std::clamp(p7 / 100.0f, 0.0f, 1.0f);
            tail_c = rgba(236, 186, 128, 0.24f);
            head_c = (ac->rem_7d_pct <= 15 || ac->disabled) ? rgba(244, 166, 118, 0.94f) : rgba(248, 222, 184, 0.94f);
            std::snprintf(mtxt, sizeof(mtxt), "7 天%s %d%%", st.ov.show_remaining_pct ? "余量" : "已用", p7);
        } else {
            int p5 = st.ov.show_remaining_pct ? ac->rem_5h_pct : ac->used_5h_pct;
            int p7 = st.ov.show_remaining_pct ? ac->rem_7d_pct : ac->used_7d_pct;
            fill_frac = std::clamp(p5 / 100.0f, 0.0f, 1.0f);
            if (ac->rem_5h_pct <= 15) { tail_c = rgba(244, 178, 112, 0.24f); head_c = rgba(248, 204, 142, 0.94f); }
            std::snprintf(mtxt, sizeof(mtxt), "5H %d%%  ·  7D %d%%%s", p5, p7, ac->pacing_7d_fast ? "  ·  偏快" : "");
        }
        draw_luminous_filament_meter(dc, tx, by, bar_w, fill_frac, tail_c, head_c);
        gpu.draw_tracked_text(utf8_w(mtxt), f.mono_xs.Get(),
                              D2D1::RectF(tx + bar_w + 10.0f, by - 7.0f, crc.right - 8.0f, by + 10.0f),
                              solid(dc, ac->pacing_7d_fast ? rgba(246, 208, 152, 0.94f) : rgba(196, 224, 248, 0.86f)).Get(),
                              0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

        if (ac->readonly_host_managed || ac->platform == "AGY") {
            add_hit(st, crc, HitKind::AccountFocusAgyHost, ac->id);
        } else {
            add_hit(st, crc, HitKind::AccountSwitchCard, ac->id + "|" + ac->platform);
        }
        cy += row_h;
    }
    st.ov.account_popover_max_scroll = std::max(0.0f, static_cast<float>(shown.size()) * row_h - cards_vis_h);
    dc->PopAxisAlignedClip();

    y += cards_vis_h + 8.0f;
    draw_horiz_fade_line(dc, pop.left + 18.0f, pop.right - 18.0f, y, rgba(176, 220, 255, 0.18f), 0.75f);
    y += 7.0f;

    // 4. Precision Vector Action Menu (ZERO Emoji, ZERO mismatched symbol fonts!)
    const bool is_en = (st.ov.ui_language == "en-US");
    struct MenuRow { UiIcon icon; const wchar_t* label; const wchar_t* right_tag; HitKind hk; std::string sarg; int arg; bool warm; };
    MenuRow rows[6] = {
        { UiIcon::Refresh,     L"刷新当前三端配额与余额",     L"LIVE",     HitKind::AccountRefreshNow,   "", 0, false },
        { UiIcon::Accounts,    L"聚焦 Antigravity 宿主窗口切号", L"只读跟随", HitKind::AccountFocusAgyHost, "", 0, false },
        { UiIcon::Plus,        L"登记 / 快照 Codex·DeepSeek", L"真实切号", HitKind::AccountSnapshotAdd,  "", 0, false },
        { UiIcon::TideHorizon, L"底部 4px 星弧灵汐光丝",      st.ov.tide_companion_enabled ? L"已开启" : L"已关闭", HitKind::AccountToggleTide, "", 0, false },
        { UiIcon::Spark,       L"界面语言 · Language",        is_en ? L"English → 中文" : L"简体中文 → EN", HitKind::SettingsSetSegment, is_en ? "ui_language|zh-CN" : "ui_language|en-US", 0, false },
        { UiIcon::Gear,        L"司天仪枢台 · 全局设置",      L"Ctrl + ,", HitKind::OpenSettingsModal,   "", 2, true  }
    };
    for (const auto& r : rows) {
        D2D1_RECT_F rrc = D2D1::RectF(pop.left + 12.0f, y, pop.right - 12.0f, y + 33.0f);
        bool rh = pt_in_rect(st.cursor_x, st.cursor_y, rrc);
        if (rh) {
            auto hbr = make_vgrad(dc, rrc.top, rrc.bottom,
                                  r.warm ? rgba(244, 214, 180, 0.10f) : rgba(132, 206, 255, 0.10f),
                                  rgba(92, 166, 232, 0.04f), rgba(92, 166, 232, 0.02f));
            dc->FillRoundedRectangle(D2D1::RoundedRect(rrc, 8.0f, 8.0f), hbr.Get());
        }
        D2D1_COLOR_F ic_c = rh ? (r.warm ? rgba(252, 228, 194, 0.98f) : rgba(232, 246, 255, 0.98f))
                               : (r.warm ? rgba(236, 204, 166, 0.78f) : rgba(162, 204, 238, 0.76f));
        uivec::draw_icon(dc, fac, r.icon, rrc.left + 17.0f, (rrc.top + rrc.bottom) * 0.5f, 14.0f, ic_c, 1.18f);

        gpu.draw_tracked_text(r.label, f.serif_small.Get(),
                              D2D1::RectF(rrc.left + 36.0f, rrc.top + 7.5f, rrc.right - 96.0f, rrc.bottom),
                              solid(dc, rh ? rgba(252, 254, 255) : rgba(220, 236, 250, 0.90f)).Get(), 0.02f);
        if (r.right_tag && r.right_tag[0]) {
            gpu.draw_tracked_text(r.right_tag, f.mono_xs.Get(),
                                  D2D1::RectF(rrc.right - 104.0f, rrc.top + 9.0f, rrc.right - 10.0f, rrc.bottom),
                                  solid(dc, rgba(142, 182, 218, 0.62f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
        add_hit(st, rrc, r.hk, r.sarg, r.arg);
        y += 33.5f;
    }

    dc->PopLayer();
}

} // namespace shuji
