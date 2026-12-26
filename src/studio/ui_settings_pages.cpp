// ShuJi v1.1.0 Flagship Settings Pages 0..2 (Accounts/Quota, Director Profile & Viewport Layout)
// Unified Smoked-Crystal Ledger Slabs + Indented Zero-End Feathered Hairlines + Haute-Horlogerie Jewel Controls.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_vector_icons.hpp"
#include "vendor_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;
using uivec::UiIcon;
void draw_settings_layout_wireframe_card(
    GpuRenderer& gpu, D2D1_RECT_F rc, int mode_idx, bool active, bool hov,
    const wchar_t* title, const wchar_t* desc);

namespace settings_ui {

bool match_q(const std::wstring& query, const wchar_t* text) {
    if (query.empty()) return true;
    std::string q = to_lower_ascii(wide_to_utf8(query));
    std::string s = to_lower_ascii(wide_to_utf8(text ? text : L""));
    return s.find(q) != std::string::npos;
}

void draw_slab(ID2D1DeviceContext2* dc, float x0, float y0, float x1, float y1) {
    if (y1 <= y0 + 8.0f) return;
    D2D1_RECT_F rc = D2D1::RectF(x0, y0, x1, y1);
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rc, 12.0f, 12.0f);
    auto fill = make_vgrad(dc, y0, y1, rgba(6, 15, 30, 0.44f), rgba(4, 11, 22, 0.34f), rgba(2, 7, 16, 0.30f));
    dc->FillRoundedRectangle(rr, fill.Get());

    D2D1_GRADIENT_STOP rgs[2] = { { 0.0f, rgba(176, 224, 255, 0.22f) }, { 1.0f, rgba(112, 164, 214, 0.06f) } };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> rsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> rbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(rgs, 2, &rsc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ x0, y0 }, { x0, y1 }), rsc.Get(), &rbr))) {
        dc->DrawRoundedRectangle(rr, rbr.Get(), 0.68f);
    }

    D2D1_GRADIENT_STOP sp[3] = {
        { 0.0f, rgba(214, 240, 255, 0.0f) },
        { 0.5f, rgba(214, 240, 255, 0.28f) },
        { 1.0f, rgba(214, 240, 255, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> spsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> spbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(sp, 3, &spsc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ x0 + 24.0f, y0 }, { x1 - 24.0f, y0 }), spsc.Get(), &spbr))) {
        dc->DrawLine({ x0 + 24.0f, y0 + 0.5f }, { x1 - 24.0f, y0 + 0.5f }, spbr.Get(), 0.75f);
    }
}

void draw_switch(ID2D1DeviceContext2* dc, D2D1_RECT_F rc, bool on, bool hov) {
    float rad = (rc.bottom - rc.top) * 0.5f;
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rc, rad, rad);
    if (on) {
        D2D1_GRADIENT_STOP gs[2] = {
            { 0.0f, hov ? rgba(72, 162, 238, 0.48f) : rgba(52, 138, 216, 0.38f) },
            { 1.0f, hov ? rgba(132, 214, 255, 0.64f) : rgba(108, 198, 252, 0.52f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 2, &sc)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ rc.left, rc.top }, { rc.right, rc.top }), sc.Get(), &br))) {
            dc->FillRoundedRectangle(rr, br.Get());
        }
        dc->DrawRoundedRectangle(rr, solid(dc, rgba(182, 230, 255, 0.60f)).Get(), 0.75f);
    } else {
        dc->FillRoundedRectangle(rr, solid(dc, hov ? rgba(10, 22, 42, 0.76f) : rgba(3, 9, 20, 0.72f)).Get());
        dc->DrawRoundedRectangle(rr, solid(dc, rgba(154, 196, 234, hov ? 0.30f : 0.18f)).Get(), 0.68f);
    }
    float kr = rad - 2.7f;
    float kx = on ? (rc.right - rad) : (rc.left + rad);
    float ky = (rc.top + rc.bottom) * 0.5f;
    if (on) {
        dc->FillEllipse(D2D1::Ellipse({ kx, ky }, kr + 2.2f, kr + 2.2f), solid(dc, rgba(148, 222, 255, 0.22f)).Get());
    }
    dc->FillEllipse(D2D1::Ellipse({ kx, ky }, kr, kr),
                    solid(dc, on ? rgba(248, 252, 255, 0.98f) : rgba(158, 188, 218, 0.78f)).Get());
}

void draw_action_btn(GpuRenderer& gpu, D2D1_RECT_F rc, UiIcon ic, const wchar_t* label, bool warm, bool hov) {
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rc, 8.0f, 8.0f);
    D2D1_COLOR_F ftop = warm ? rgba(244, 208, 162, hov ? 0.16f : 0.095f) : rgba(118, 196, 255, hov ? 0.16f : 0.095f);
    dc->FillRoundedRectangle(rr, make_vgrad(dc, rc.top, rc.bottom, ftop,
                                            D2D1::ColorF(ftop.r, ftop.g, ftop.b, ftop.a * 0.38f),
                                            D2D1::ColorF(ftop.r, ftop.g, ftop.b, ftop.a * 0.25f)).Get());
    dc->DrawRoundedRectangle(rr, solid(dc, warm ? rgba(246, 218, 180, hov ? 0.46f : 0.28f)
                                                : rgba(168, 222, 255, hov ? 0.44f : 0.26f)).Get(), 0.68f);
    D2D1_COLOR_F fg = warm ? rgba(250, 230, 200, 0.96f) : rgba(226, 242, 255, 0.96f);
    float tw = gpu.measure_tracked_width(label, f.serif_small.Get(), 0.03f);
    float sx = (rc.left + rc.right - (tw + 19.0f)) * 0.5f;
    uivec::draw_icon(dc, fac, ic, sx + 6.5f, (rc.top + rc.bottom) * 0.5f, 12.5f, fg, 1.18f);
    gpu.draw_tracked_text(label, f.serif_small.Get(),
                          D2D1::RectF(sx + 18.0f, rc.top + 6.5f, rc.right - 6.0f, rc.bottom), solid(dc, fg).Get(), 0.03f);
}

} // namespace settings_ui

void StudioChrome::render_settings_page_content(
    GpuRenderer& gpu, StudioState& st, D2D1_RECT_F body_rc, float& y, float t)
{
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();
    const float x0 = body_rc.left;
    const float x1 = body_rc.right - 8.0f;
    const float cw = x1 - x0;
    const std::wstring& q = st.ov.settings_search;
    const bool searching = !q.empty();
    const int tab = st.ov.settings_tab;

    auto page_header = [&](const wchar_t* title, const wchar_t* sub) {
        auto pbr = make_vgrad(dc, y, y + 28.0f, rgba(255, 255, 255), rgba(230, 244, 255), rgba(182, 216, 244));
        gpu.draw_tracked_text(title, f.serif_h1.Get(), D2D1::RectF(x0, y, x1 - 44.0f, y + 32.0f),
                              pbr.Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        y += 33.0f;
        gpu.draw_tracked_text(sub, f.body_sub.Get(), D2D1::RectF(x0, y, x1, y + 20.0f),
                              solid(dc, rgba(146, 182, 216, 0.76f)).Get());
        y += 28.0f;
    };

    auto sec_title = [&](const wchar_t* label) {
        y += 6.0f;
        gpu.draw_tracked_text(label, f.serif_nav.Get(), D2D1::RectF(x0 + 2.0f, y, x1, y + 22.0f),
                              solid(dc, rgba(226, 240, 255, 0.92f)).Get(), 0.08f);
        y += 27.0f;
    };

    auto row_divider = [&](float ry) {
        draw_horiz_fade_line(dc, x0 + 18.0f, x1 - 18.0f, ry, rgba(164, 210, 248, 0.12f), 0.68f);
    };

    auto toggle_row = [&](const wchar_t* title, const wchar_t* desc, bool val, const char* key, bool has_next) {
        D2D1_RECT_F rrc = D2D1::RectF(x0, y, x1, y + 58.0f);
        if (pt_in_rect(st.cursor_x, st.cursor_y, rrc)) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 + 4.0f, y + 2.0f, x1 - 4.0f, y + 56.0f), 8.0f, 8.0f),
                                     solid(dc, rgba(132, 204, 255, 0.035f)).Get());
        }
        gpu.draw_tracked_text(title, f.serif_act.Get(), D2D1::RectF(x0 + 18.0f, y + 9.0f, x1 - 78.0f, y + 29.0f),
                              solid(dc, rgba(242, 248, 255, 0.96f)).Get(), 0.01f);
        gpu.draw_tracked_text(desc, f.body_micro.Get(), D2D1::RectF(x0 + 18.0f, y + 31.5f, x1 - 78.0f, y + 50.0f),
                              solid(dc, rgba(140, 176, 210, 0.68f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        D2D1_RECT_F sw = D2D1::RectF(x1 - 56.0f, y + 19.5f, x1 - 18.0f, y + 38.5f);
        settings_ui::draw_switch(dc, sw, val, pt_in_rect(st.cursor_x, st.cursor_y, rrc));
        add_hit(st, rrc, HitKind::SettingsToggleBool, key);
        y += 58.0f;
        if (has_next) row_divider(y);
    };

    struct SegOpt { const wchar_t* label; const char* val; };
    auto segment_row = [&](const wchar_t* title, const wchar_t* desc, const char* key,
                           const std::string& cur_val, const std::vector<SegOpt>& opts, bool has_next) {
        float pill_total_w = static_cast<float>(opts.size()) * 76.0f + 5.0f;
        gpu.draw_tracked_text(title, f.serif_act.Get(), D2D1::RectF(x0 + 18.0f, y + 9.5f, x1 - pill_total_w - 24.0f, y + 29.5f),
                              solid(dc, rgba(242, 248, 255, 0.96f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(desc, f.body_micro.Get(), D2D1::RectF(x0 + 18.0f, y + 32.0f, x1 - pill_total_w - 24.0f, y + 51.0f),
                              solid(dc, rgba(140, 176, 210, 0.68f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

        D2D1_RECT_F grp = D2D1::RectF(x1 - 16.0f - pill_total_w, y + 16.0f, x1 - 16.0f, y + 44.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(grp, 7.0f, 7.0f), solid(dc, rgba(2, 6, 15, 0.68f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(grp, 7.0f, 7.0f), solid(dc, rgba(154, 198, 236, 0.15f)).Get(), 0.68f);
        float ow = (pill_total_w - 5.0f) / std::max<size_t>(1, opts.size());
        for (size_t i = 0; i < opts.size(); ++i) {
            D2D1_RECT_F orc = D2D1::RectF(grp.left + 2.5f + ow * i, grp.top + 2.5f, grp.left + 2.5f + ow * (i + 1), grp.bottom - 2.5f);
            bool act = (cur_val == opts[i].val);
            bool hov = pt_in_rect(st.cursor_x, st.cursor_y, orc);
            if (act || hov) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(orc, 5.2f, 5.2f),
                                         solid(dc, act ? rgba(118, 196, 255, 0.18f) : rgba(118, 196, 255, 0.07f)).Get());
                if (act) dc->DrawRoundedRectangle(D2D1::RoundedRect(orc, 5.2f, 5.2f), solid(dc, rgba(182, 228, 255, 0.38f)).Get(), 0.68f);
            }
            gpu.draw_tracked_text(opts[i].label, act ? f.serif_ws.Get() : f.serif_micro.Get(),
                                  D2D1::RectF(orc.left, orc.top + 3.5f, orc.right, orc.bottom),
                                  solid(dc, act ? rgba(248, 252, 255) : rgba(154, 190, 224, 0.72f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_CENTER);
            add_hit(st, orc, HitKind::SettingsSetSegment, std::string(key) + "|" + opts[i].val);
        }
        y += 60.0f;
        if (has_next) row_divider(y);
    };

    if (searching) {
        page_header(L"全局设置检索结果", L"跨全部 7 大星枢分区实时过滤匹配项");
    }

    // ---------------- PAGE 0: 三端账号与额度 ----------------
    if (searching || tab == 0) {
        if (!searching) page_header(L"三端账号与额度总账", L"按平台真实计费模型自适应：Antigravity 全套餐 5H+7D · Codex Pro 仅7D / Plus 双池 · DeepSeek 纯余额");
        if (settings_ui::match_q(q, L"账号 Antigravity AGY Codex DeepSeek DSH 额度 余额 Plus Pro Ultra")) {
            sec_title(L"本地在籍三端星籍（物理隔离仅限 Antigravity / Codex / DeepSeek）");
            const float row_h = 68.0f;
            float slab_h = std::max(1.0f, static_cast<float>(st.ov.accounts.size())) * row_h;
            settings_ui::draw_slab(dc, x0, y, x1, y + slab_h);

            for (size_t idx = 0; idx < st.ov.accounts.size(); ++idx) {
                const auto& ac = st.ov.accounts[idx];
                D2D1_RECT_F arc = D2D1::RectF(x0, y, x1, y + row_h);
                ID2D1Bitmap1* av = !ac.avatar_path.empty() ? load_wic_bitmap(ac.avatar_path, dc) : nullptr;
                uivec::draw_account_avatar(gpu, av, ac.name, ac.platform,
                                           arc.left + 30.0f, arc.top + 34.0f, 16.0f, ac.online && !ac.disabled, true);

                float tx = arc.left + 58.0f;
                float nw = std::min(120.0f, gpu.measure_tracked_width(utf8_w(ac.name), f.serif_seat.Get()) + 4.0f);
                gpu.draw_tracked_text(utf8_w(ac.name), f.serif_seat.Get(),
                                      D2D1::RectF(tx, arc.top + 11.0f, tx + nw, arc.top + 31.0f),
                                      solid(dc, rgba(246, 251, 255, 0.98f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                uivec::draw_etched_tag(gpu, tx + nw + 6.0f, arc.top + 20.5f,
                                       ui_platform_tier_label(ac.platform, ac.plan_tier), ac.platform, 218.0f);

                char sub[180];
                if (ac.quota_mode == "balance_only" || ac.platform == "DSH") {
                    std::snprintf(sub, sizeof(sub), "%s   ·   实时余额 ¥%.2f   ·   今日消耗 ¥%.2f",
                                  ac.email.c_str(), ac.balance_cny, ac.today_used_cny);
                } else if (ac.quota_mode == "single_7d") {
                    int v7 = st.ov.show_remaining_pct ? ac.rem_7d_pct : ac.used_7d_pct;
                    std::snprintf(sub, sizeof(sub), "%s   ·   Pro 单周池：7 天%s %d%%（无 5H 短窗）",
                                  ac.email.c_str(), st.ov.show_remaining_pct ? "余量" : "已用", v7);
                } else {
                    int v5 = st.ov.show_remaining_pct ? ac.rem_5h_pct : ac.used_5h_pct;
                    int v7 = st.ov.show_remaining_pct ? ac.rem_7d_pct : ac.used_7d_pct;
                    std::snprintf(sub, sizeof(sub), "%s   ·   双池%s：5H %d%%  /  7D %d%%%s",
                                  ac.email.c_str(), st.ov.show_remaining_pct ? "余量" : "已用",
                                  v5, v7, ac.pacing_7d_fast ? "  ·  7D 偏快" : "");
                }
                gpu.draw_tracked_text(utf8_w(sub), f.mono_xs.Get(),
                                      D2D1::RectF(tx, arc.top + 37.0f, arc.right - 122.0f, arc.bottom - 8.0f),
                                      solid(dc, ac.pacing_7d_fast ? rgba(246, 208, 152, 0.92f) : rgba(146, 184, 218, 0.76f)).Get(),
                                      0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

                D2D1_RECT_F act_btn = D2D1::RectF(arc.right - 134.0f, arc.top + 20.0f, arc.right - 18.0f, arc.bottom - 20.0f);
                bool ah = pt_in_rect(st.cursor_x, st.cursor_y, act_btn);
                bool is_ro_agy = (ac.readonly_host_managed || ac.platform == "AGY");
                dc->FillRoundedRectangle(D2D1::RoundedRect(act_btn, 6.5f, 6.5f),
                                         solid(dc, is_ro_agy ? rgba(132, 198, 255, ah ? 0.16f : 0.08f)
                                                             : (ac.active ? rgba(92, 224, 186, 0.09f) : rgba(126, 200, 255, ah ? 0.16f : 0.08f))).Get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(act_btn, 6.5f, 6.5f),
                                         solid(dc, is_ro_agy ? rgba(168, 220, 255, 0.28f)
                                                             : (ac.active ? rgba(132, 236, 204, 0.30f) : rgba(168, 220, 255, 0.24f))).Get(), 0.68f);
                if (is_ro_agy) {
                    gpu.draw_tracked_text(L"宿主只读 · 聚焦切号", f.serif_micro.Get(),
                                          D2D1::RectF(act_btn.left, act_btn.top + 5.5f, act_btn.right, act_btn.bottom),
                                          solid(dc, rgba(196, 230, 255, 0.94f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_CENTER);
                    add_hit(st, act_btn, HitKind::AccountFocusAgyHost, ac.id);
                } else if (ac.active) {
                    uivec::draw_icon(dc, fac, UiIcon::Check, act_btn.left + 26.0f, (act_btn.top + act_btn.bottom) * 0.5f,
                                     10.2f, rgba(142, 238, 208, 0.94f), 1.25f);
                    gpu.draw_tracked_text(L"当前在用", f.serif_micro.Get(),
                                          D2D1::RectF(act_btn.left + 38.0f, act_btn.top + 5.5f, act_btn.right - 5.0f, act_btn.bottom),
                                          solid(dc, rgba(152, 240, 212, 0.94f)).Get(), 0.02f);
                    add_hit(st, act_btn, HitKind::AccountSwitchCard, ac.id + "|" + ac.platform);
                } else {
                    gpu.draw_tracked_text(L"真实切换", f.serif_micro.Get(),
                                          D2D1::RectF(act_btn.left, act_btn.top + 5.5f, act_btn.right, act_btn.bottom),
                                          solid(dc, rgba(224, 240, 255)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);
                    add_hit(st, act_btn, HitKind::AccountSwitchCard, ac.id + "|" + ac.platform);
                }
                y += row_h;
                if (idx + 1 < st.ov.accounts.size()) row_divider(y);
            }
            y += 12.0f;

            D2D1_RECT_F b1 = D2D1::RectF(x0, y, x0 + 178.0f, y + 32.0f);
            D2D1_RECT_F b2 = D2D1::RectF(x0 + 188.0f, y, x0 + 368.0f, y + 32.0f);
            settings_ui::draw_action_btn(gpu, b1, UiIcon::Plus, st.ov.add_account_form_open ? L"收起账号登记栏" : L"登记本地备用账号",
                                         false, pt_in_rect(st.cursor_x, st.cursor_y, b1));
            add_hit(st, b1, HitKind::SettingsActionBtn, "toggle_add_account");
            settings_ui::draw_action_btn(gpu, b2, UiIcon::Refresh, L"刷新三端实时配额",
                                         false, pt_in_rect(st.cursor_x, st.cursor_y, b2));
            add_hit(st, b2, HitKind::AccountRefreshNow);
            y += 42.0f;

            if (st.ov.add_account_form_open) {
                settings_ui::draw_slab(dc, x0, y, x1, y + 88.0f);
                // Plan A : Only Codex & DeepSeek support real local credential snapshots; Antigravity is host-managed read-only!
                const wchar_t* plats[2] = { L"Codex", L"DeepSeek" };
                for (int pi = 0; pi < 2; ++pi) {
                    D2D1_RECT_F pr = D2D1::RectF(x0 + 16.0f + pi * 102.0f, y + 10.0f, x0 + 112.0f + pi * 102.0f, y + 32.0f);
                    bool pa = (st.ov.add_account_plat_idx == pi);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(pr, 5.5f, 5.5f), solid(dc, pa ? rgba(118, 200, 255, 0.18f) : rgba(132, 188, 236, 0.06f)).Get());
                    if (pa) dc->DrawRoundedRectangle(D2D1::RoundedRect(pr, 5.5f, 5.5f), solid(dc, rgba(176, 224, 255, 0.36f)).Get(), 0.68f);
                    gpu.draw_tracked_text(plats[pi], f.serif_micro.Get(), D2D1::RectF(pr.left, pr.top + 3.5f, pr.right, pr.bottom),
                                          solid(dc, pa ? rgba(250, 253, 255) : rgba(154, 190, 224)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);
                    add_hit(st, pr, HitKind::SettingsAddAccountPlatform, "", pi);
                }
                gpu.draw_tracked_text(L"Antigravity 由宿主只读托管，仅支持快照 Codex / DeepSeek", f.mono_xs.Get(),
                                      D2D1::RectF(x0 + 226.0f, y + 14.0f, x1 - 16.0f, y + 32.0f),
                                      solid(dc, rgba(146, 182, 216, 0.62f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
                const wchar_t* phs[3] = { L"备注名 (如 主力号)", L"邮箱或 DeepSeek 配置目录", L"套餐 (Ultra/Pro/Plus)" };
                std::wstring* vals[3] = { &st.ov.add_acc_name, &st.ov.add_acc_email, &st.ov.add_acc_tier };
                StudioState::FocusTarget fts[3] = {
                    StudioState::FocusTarget::SettingsAddAccName,
                    StudioState::FocusTarget::SettingsAddAccEmail,
                    StudioState::FocusTarget::SettingsAddAccTier
                };
                float iw = (cw - 136.0f) / 3.0f;
                for (int fi = 0; fi < 3; ++fi) {
                    D2D1_RECT_F ir = D2D1::RectF(x0 + 16.0f + fi * (iw + 8.0f), y + 44.0f, x0 + 16.0f + fi * (iw + 8.0f) + iw, y + 74.0f);
                    st.ov.add_acc_rects[fi] = ir;
                    bool fc = (st.focus == fts[fi]);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(ir, 6.5f, 6.5f), solid(dc, rgba(2, 6, 15, 0.72f)).Get());
                    dc->DrawRoundedRectangle(D2D1::RoundedRect(ir, 6.5f, 6.5f), solid(dc, fc ? rgba(168, 222, 255, 0.52f) : rgba(154, 198, 236, 0.16f)).Get(), 0.68f);
                    std::wstring dv = *vals[fi] + (fc ? st.ime_comp : L"");
                    gpu.draw_tracked_text(dv.empty() ? phs[fi] : dv, f.body_micro.Get(),
                                          D2D1::RectF(ir.left + 8.0f, ir.top + 7.0f, ir.right - 8.0f, ir.bottom),
                                          solid(dc, dv.empty() ? rgba(138, 172, 204, 0.48f) : rgba(246, 250, 255)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                    add_hit(st, ir, HitKind::SettingsAddAccountInput, "", fi, true);
                }
                D2D1_RECT_F sv = D2D1::RectF(x1 - 96.0f, y + 44.0f, x1 - 16.0f, y + 74.0f);
                dc->FillRoundedRectangle(D2D1::RoundedRect(sv, 6.5f, 6.5f), solid(dc, rgba(82, 168, 244, 0.28f)).Get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(sv, 6.5f, 6.5f), solid(dc, rgba(176, 226, 255, 0.46f)).Get(), 0.68f);
                gpu.draw_tracked_text(L"快照入籍", f.serif_small.Get(), D2D1::RectF(sv.left, sv.top + 6.0f, sv.right, sv.bottom),
                                      solid(dc, rgba(246, 251, 255)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);
                add_hit(st, sv, HitKind::SettingsAddAccountSubmit);
                y += 98.0f;
            }
        }

        if (settings_ui::match_q(q, L"口径 百分比 Codex Pro Plus DSH 余额 预警")) {
            sec_title(L"平台差异化配额与余额校准");
            settings_ui::draw_slab(dc, x0, y, x1, y + 180.0f);
            segment_row(L"额度百分比显示口径", L"切换显示「剩余可用余量 %」（对齐原生顶栏）或「已消耗占比 %」。",
                        "quota_display_mode", st.ov.show_remaining_pct ? "remaining" : "used",
                        { { L"剩余余量 %", "remaining" }, { L"已消耗 %", "used" } }, true);
            segment_row(L"Codex (GPT) 套餐窗口模型", L"Pro 套餐仅启用 7D 周额度池；Plus 套餐启用 5H + 7D 双窗口。",
                        "codex_plan_override", st.ov.codex_plan_override,
                        { { L"自动识别", "auto" }, { L"Pro (仅7D)", "pro" }, { L"Plus (双池)", "plus" } }, true);
            char dsh_cur[16]; std::snprintf(dsh_cur, sizeof(dsh_cur), "%.0f", st.ov.dsh_low_balance_cny);
            segment_row(L"DeepSeek 账户低余额预警线", L"DeepSeek 无 5H/7D 额度概念，仅当人民币余额低于该阈值时点亮预警。",
                        "dsh_low_balance_cny", dsh_cur,
                        { { L"¥ 10", "10" }, { L"¥ 15", "15" }, { L"¥ 30", "30" }, { L"¥ 50", "50" } }, false);
            y += 10.0f;
        }
    }

    // ---------------- PAGE 1: 个人星籍名片 ----------------
    if (searching || tab == 1) {
        if (!searching) page_header(L"个人星籍名片", L"管理枢机主理人身份、跨端回执署名与主控权杖印鉴");
        if (settings_ui::match_q(q, L"主理人 姓名 Handle 邮箱 头衔 套餐 三端隔离")) {
            sec_title(L"主理人身份档案（点击右侧编辑图标原地修订并按回车保存）");
            struct ProfRow { const wchar_t* title; const wchar_t* desc; const char* key; std::string val; bool editable; };
            ProfRow prows[6] = {
                { L"主理人姓名",     L"枢机指令流、拍板裁决与交接宪章显示的署名。", "director_name",   st.ov.director_name,   true  },
                { L"专属标识 Handle", L"跨端协同总线与本地账号库绑定的唯一句柄。",   "director_handle", st.ov.director_handle, true  },
                { L"主绑定电子邮箱", L"与本地 Antigravity / Codex 主账号关联的电子邮箱。", "director_email", st.ov.director_email, true },
                { L"指挥席职权头衔", L"主控席 HMAC-SHA256 权杖绑定的角色印鉴。",     "director_title",  st.ov.director_title,  true  },
                { L"当前激活套餐组", L"由微内核实时探测本机三端订阅与余额汇总。",     "",
                  "Antigravity [" + st.ov.agy_plan_tier + "] · Codex [" + st.ov.codex_plan_tier + "] · DeepSeek [¥" +
                  std::to_string(static_cast<int>(st.ov.dsh_balance_cny)) + "]", false },
                { L"纯净三端硬隔离", L"内核防火墙已物理锁死仅支持 Antigravity / Codex / DeepSeek。", "", "ARMED · 非三端引擎 0 准入", false }
            };
            settings_ui::draw_slab(dc, x0, y, x1, y + 6.0f * 58.0f);
            for (int i = 0; i < 6; ++i) {
                const auto& pr = prows[i];
                gpu.draw_tracked_text(pr.title, f.serif_act.Get(), D2D1::RectF(x0 + 18.0f, y + 9.0f, x0 + 240.0f, y + 29.0f),
                                      solid(dc, rgba(242, 248, 255, 0.96f)).Get(), 0.01f);
                gpu.draw_tracked_text(pr.desc, f.body_micro.Get(), D2D1::RectF(x0 + 18.0f, y + 31.0f, x1 - 266.0f, y + 50.0f),
                                      solid(dc, rgba(140, 176, 210, 0.68f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

                if (pr.editable && st.ov.editing_profile_key == pr.key) {
                    D2D1_RECT_F erc = D2D1::RectF(x1 - 256.0f, y + 14.0f, x1 - 64.0f, y + 44.0f);
                    st.ov.settings_profile_rect = erc;
                    dc->FillRoundedRectangle(D2D1::RoundedRect(erc, 6.5f, 6.5f), solid(dc, rgba(2, 6, 15, 0.84f)).Get());
                    dc->DrawRoundedRectangle(D2D1::RoundedRect(erc, 6.5f, 6.5f), solid(dc, rgba(172, 224, 255, 0.56f)).Get(), 0.75f);
                    std::wstring ed = st.ov.editing_profile_val + st.ime_comp + L"|";
                    gpu.draw_tracked_text(ed, f.body_sub.Get(), D2D1::RectF(erc.left + 8.0f, erc.top + 6.0f, erc.right - 8.0f, erc.bottom),
                                          solid(dc, rgba(255, 250, 242)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                    D2D1_RECT_F okb = D2D1::RectF(x1 - 58.0f, y + 15.0f, x1 - 14.0f, y + 43.0f);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(okb, 6.5f, 6.5f), solid(dc, rgba(82, 168, 244, 0.28f)).Get());
                    dc->DrawRoundedRectangle(D2D1::RoundedRect(okb, 6.5f, 6.5f), solid(dc, rgba(176, 226, 255, 0.44f)).Get(), 0.68f);
                    gpu.draw_tracked_text(L"保存", f.serif_micro.Get(), D2D1::RectF(okb.left, okb.top + 6.0f, okb.right, okb.bottom),
                                          solid(dc, rgba(248, 252, 255)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
                    add_hit(st, okb, HitKind::SettingsCommitProfileField);
                } else {
                    gpu.draw_tracked_text(utf8_w(pr.val), f.body_sub.Get(),
                                          D2D1::RectF(x1 - 396.0f, y + 19.0f, x1 - (pr.editable ? 38.0f : 18.0f), y + 40.0f),
                                          solid(dc, pr.editable ? rgba(232, 244, 255, 0.92f) : rgba(142, 232, 204, 0.90f)).Get(),
                                          0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
                    if (pr.editable) {
                        D2D1_RECT_F hit_e = D2D1::RectF(x1 - 250.0f, y + 8.0f, x1 - 10.0f, y + 50.0f);
                        bool eh = pt_in_rect(st.cursor_x, st.cursor_y, hit_e);
                        uivec::draw_icon(dc, fac, UiIcon::Edit, x1 - 23.0f, y + 29.0f, 12.0f,
                                         eh ? rgba(248, 224, 190, 0.96f) : rgba(164, 204, 238, 0.64f), 1.12f);
                        add_hit(st, hit_e, HitKind::SettingsEditProfileField, pr.key);
                    }
                }
                y += 58.0f;
                if (i < 5) row_divider(y);
            }
            y += 10.0f;
        }
    }

    // ---------------- PAGE 2: 通用与视界布局 ----------------
    if (searching || tab == 2) {
        if (!searching) page_header(L"通用与视界布局", L"定制枢机三维光学视界、界面语言与原生字体栈及系统级电源守护");
        if (settings_ui::match_q(q, L"界面布局 视界 司天主座 星海观澜 星轨穹顶 layout viewport stage sea orbit")) {
            sec_title(L"主工作台视界布局");
            const float gal_h = 144.0f;
            settings_ui::draw_slab(dc, x0, y, x1, y + gal_h);
            float card_w = cw / 3.0f;
            struct ModeCard { int mode; const wchar_t* title; const wchar_t* desc; };
            ModeCard mcs[3] = {
                { kViewStage, L"司天主座 · Stage", L"双席并排对话、多文件 Diff 与高危审批实操主阵地。" },
                { kViewSea,   L"星海观澜 · Sea",   L"HLSL 深海焦散光学画布与多席位呼吸星群全景监看。" },
                { kViewOrbit, L"星轨穹顶 · Orbit", L"跨端 DAG 任务拓扑因果链与全方位审阅天球仪。" }
            };
            for (int i = 0; i < 3; ++i) {
                D2D1_RECT_F crc = D2D1::RectF(x0 + i * card_w, y, x0 + (i + 1) * card_w, y + gal_h);
                draw_settings_layout_wireframe_card(gpu, crc, mcs[i].mode, st.view_mode == mcs[i].mode,
                                                    pt_in_rect(st.cursor_x, st.cursor_y, crc), mcs[i].title, mcs[i].desc);
                if (i < 2) {
                    auto vsep = make_vgrad(dc, y + 16.0f, y + gal_h - 16.0f,
                                           rgba(164, 212, 250, 0.0f), rgba(176, 222, 255, 0.16f), rgba(164, 212, 250, 0.0f));
                    dc->DrawLine({ crc.right, y + 16.0f }, { crc.right, y + gal_h - 16.0f }, vsep.Get(), 0.72f);
                }
                add_hit(st, crc, HitKind::SettingsSetSegment, "view_mode|" + std::to_string(mcs[i].mode));
            }
            y += gal_h + 14.0f;
        }
        if (settings_ui::match_q(q, L"语言 字体 中文 English language font 星脉 抽屉 休眠 托盘 开场 动画 sidebar sleep tray intro")) {
            sec_title(L"星脉左轨与应用系统设置");
            settings_ui::draw_slab(dc, x0, y, x1, y + 2.0f * 60.0f + 3.0f * 58.0f);
            segment_row(L"界面语言与原生字体栈 (Language)", L"实时切换中/英文界面文案及 DirectWrite 西文/中文高端字体（无需重启）。",
                        "ui_language", st.ov.ui_language,
                        { { L"简体中文", "zh-CN" }, { L"English", "en-US" } }, true);
            segment_row(L"星脉抽屉常驻方式", L"选择鼠标贴近左缘自动滑出，或常驻钉住在主窗口左侧。",
                        "rail_pinned", st.rail_pinned ? "1" : "0",
                        { { L"边缘感应", "0" }, { L"常驻钉住", "1" } }, true);
            toggle_row(L"阻止系统自动休眠 (SetThreadExecutionState)", L"在枢机运行期间阻止计算机进入睡眠，保障夜间长任务与渲染不断联。",
                       st.ov.prevent_sleep, "prevent_sleep", true);
            toggle_row(L"关闭窗口时驻留系统托盘", L"点击右上角关闭按钮后保持微内核与主窗在托盘秒级待命，零白闪唤醒。",
                       st.ov.close_to_tray, "close_to_tray", true);
            toggle_row(L"启动播放星弧海澜开场礼序", L"冷启动时演绎 2.4 秒三主题无白闪光学聚星动画。",
                       st.ov.play_intro_on_launch, "play_intro_on_launch", false);
            y += 10.0f;
        }
    }

    render_settings_guard_pages(gpu, st, body_rc, y, t);
}

} // namespace shuji
