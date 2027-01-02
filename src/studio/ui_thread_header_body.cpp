// Editorial Dialogue Pane Header, Message Stream & Floating Vernier Minimap Rail (shuji-studio.exe v1.3.0)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_markdown.hpp"
#include "vendor_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;

namespace {

void draw_radial_ring_gauge(ID2D1DeviceContext2* dc, ID2D1Factory3* fac, float cx, float cy, float r, int pct, D2D1_COLOR_F accent, float stroke_w = 1.65f) {
    dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, r, r), solid(dc, rgba(164, 206, 240, 0.18f)).Get(), stroke_w);
    float frac = std::clamp(static_cast<float>(pct) / 100.0f, 0.0f, 1.0f);
    if (frac <= 0.01f) return;
    if (frac >= 0.995f) {
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, r, r), solid(dc, accent).Get(), stroke_w);
        return;
    }
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    if (!fac || FAILED(fac->CreatePathGeometry(&geo))) return;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(&sink))) return;
    float a0 = -3.14159265f * 0.5f;
    float a1 = a0 + frac * 6.2831853f;
    D2D1_POINT_2F p0{ cx + r * std::cos(a0), cy + r * std::sin(a0) };
    D2D1_POINT_2F p1{ cx + r * std::cos(a1), cy + r * std::sin(a1) };
    sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddArc(D2D1::ArcSegment(p1, D2D1::SizeF(r, r), 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE,
                                  (frac > 0.5f) ? D2D1_ARC_SIZE_LARGE : D2D1_ARC_SIZE_SMALL));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();
    dc->DrawGeometry(geo.Get(), solid(dc, accent).Get(), stroke_w);
}

} // namespace

void StudioChrome::render_thread_pane(GpuRenderer& gpu, MediaScrubber& media, StudioState& st,
                                      const ThreadState& th, D2D1_RECT_F pane_rc, int pane_idx, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float pw = pane_rc.right - pane_rc.left;
    const bool is_split_right = (pane_idx == 1);
    const bool interactive = (!st.pure_canvas && !st.xray_on() && !st.lightbox_open && !st.conv_picker_open && !st.ov.settings_open && !st.ov.new_seat_open);
    const ExecutionProgressState* ep = resolve_pane_exec_progress(st, th.id, pane_idx);
    const float exec_h = measure_exec_progress_height(st, ep);
    const float side_margin = st.split_open ? 54.0f : 136.0f;
    const float col_w = std::min(752.0f, std::max(300.0f, pw - side_margin));
    const PendingApprovalUiItem* appr = active_pane_approval(st, pane_idx);
    const float appr_h = appr ? (measure_risk_approval_height(gpu, st, pane_idx, col_w) + 6.0f) : 0.0f;
    const float top_bar_h = 38.0f;
    const float floor_h = std::max(128.0f, st.ov.collab.composer_box_h[pane_idx] + 48.0f);
    D2D1_RECT_F msg_area = D2D1::RectF(pane_rc.left, pane_rc.top + top_bar_h, pane_rc.right,
                                       std::max(pane_rc.top + top_bar_h + 110.0f, pane_rc.bottom - floor_h - exec_h - appr_h));

    const float col_x0 = pane_rc.left + (pw - col_w) * 0.5f;
    const float col_x1 = col_x0 + col_w;
    float& scroll = is_split_right ? st.split_scroll : st.msg_scroll;
    float& max_scroll = is_split_right ? st.split_max_scroll : st.msg_max_scroll;

    {
        float veil_l = std::max(pane_rc.left, col_x0 - 88.0f);
        float veil_r = std::min(pane_rc.right, col_x1 + 96.0f);
        D2D1_GRADIENT_STOP hstops[4] = {
            { 0.00f, rgba(2, 6, 15, 0.00f) },
            { 0.11f, rgba(2, 6, 16, 0.74f) },
            { 0.89f, rgba(2, 6, 16, 0.74f) },
            { 1.00f, rgba(2, 6, 15, 0.00f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> hsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> hbr;
        dc->CreateGradientStopCollection(hstops, 4, &hsc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ veil_l, pane_rc.top }, { veil_r, pane_rc.top }), hsc.Get(), &hbr);
        dc->FillRectangle(D2D1::RectF(veil_l, pane_rc.top + top_bar_h, veil_r, pane_rc.bottom), hbr.Get());
    }

    // 0. Pinned Top Telemetry & Utility Header (reserve st.right_anim * 378 on pane 0 & clip pane_rc)
    {
        float lens_inset = is_split_right ? 0.0f : (st.right_anim * 378.0f);
        D2D1_RECT_F hbar = D2D1::RectF(pane_rc.left, pane_rc.top, std::max(pane_rc.left + 120.0f, pane_rc.right - lens_inset), pane_rc.top + top_bar_h);
        dc->PushAxisAlignedClip(pane_rc, D2D1_ANTIALIAS_MODE_ALIASED);
        dc->FillRectangle(D2D1::RectF(pane_rc.left, pane_rc.top, pane_rc.right, pane_rc.top + top_bar_h), solid(dc, rgba(2, 7, 17, 0.56f)).Get());
        draw_horiz_fade_line(dc, hbar.left + 12.0f, hbar.right - 12.0f, hbar.bottom - 0.5f, rgba(164, 214, 250, 0.20f), 0.85f);

        const WorkspaceGroup* grp = st.find_ws(th.ws_id);
        float lx = pane_rc.left + (st.split_open ? 16.0f : 28.0f);
        float crumb_vis = (!is_split_right && !st.rail_pinned) ? std::clamp(1.0f - st.left_anim * 1.45f, 0.0f, 1.0f) : 1.0f;
        if (crumb_vis > 0.02f) {
            icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(th.platform, th.short_eng),
                                         lx + 9.0f, hbar.top + 19.0f, 17.0f, th.warn, !th.online, 0.96f * crumb_vis);
            lx += 24.0f;

            std::string crumb = (grp ? grp->name : "星域") + " / " + (th.title.empty() ? th.seat : th.title);
            if (!th.active_worker_session_id.empty()) crumb += " [小时工接棒中]";
            float right_reserved = is_split_right ? 176.0f : 386.0f;
            float title_r = std::max(lx + 90.0f, hbar.right - right_reserved);
            gpu.draw_tracked_text(utf8_w(crumb), f.serif_small.Get(),
                                  D2D1::RectF(lx, hbar.top + 11.0f, title_r, hbar.top + 29.0f),
                                  solid(dc, rgba(232, 244, 255, 0.92f * crumb_vis)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

            if (!st.composer_text[pane_idx].empty() && title_r + 48.0f < hbar.right - right_reserved + 40.0f) {
                D2D1_ROUNDED_RECT dr = D2D1::RoundedRect(D2D1::RectF(title_r + 6.0f, hbar.top + 10.0f, title_r + 48.0f, hbar.top + 28.0f), 9.0f, 9.0f);
                dc->FillRoundedRectangle(dr, solid(dc, rgba(92, 224, 184, 0.14f * crumb_vis)).Get());
                gpu.draw_tracked_text(L"草稿", f.serif_micro.Get(), D2D1::RectF(dr.rect.left, dr.rect.top + 2, dr.rect.right, dr.rect.bottom),
                                      solid(dc, rgba(132, 238, 206, 0.92f * crumb_vis)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
        }

        if (is_split_right) {
            D2D1_RECT_F sw_rc = D2D1::RectF(hbar.right - 166.0f, hbar.top + 8.0f, hbar.right - 82.0f, hbar.top + 30.0f);
            D2D1_RECT_F cl_rc = D2D1::RectF(hbar.right - 78.0f, hbar.top + 8.0f, hbar.right - 16.0f, hbar.top + 30.0f);
            bool swh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, sw_rc);
            bool clh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, cl_rc);
            gpu.draw_tracked_text(L"切换席位 ▾", f.serif_micro.Get(), D2D1::RectF(sw_rc.left, sw_rc.top + 3, sw_rc.right, sw_rc.bottom),
                                  solid(dc, swh ? rgba(255, 246, 235) : rgba(182, 218, 248, 0.84f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            gpu.draw_tracked_text(L"收起 ×", f.serif_micro.Get(), D2D1::RectF(cl_rc.left, cl_rc.top + 3, cl_rc.right, cl_rc.bottom),
                                  solid(dc, clh ? rgba(244, 196, 182) : rgba(154, 192, 224, 0.72f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            if (interactive) {
                add_hit(st, sw_rc, HitKind::SplitThreadSwitch);
                add_hit(st, cl_rc, HitKind::SplitClose);
            }
        } else {
            float rx = hbar.right - 18.0f;
            auto draw_top_btn = [&](float w_btn, const wchar_t* lbl, HitKind hk, const std::string& arg = "") {
                D2D1_RECT_F rc = D2D1::RectF(rx - w_btn, hbar.top + 8.0f, rx, hbar.top + 30.0f);
                bool h = interactive && pt_in_rect(st.cursor_x, st.cursor_y, rc);
                if (h) dc->FillRoundedRectangle(D2D1::RoundedRect(rc, 6.0f, 6.0f), solid(dc, rgba(132, 206, 255, 0.12f)).Get());
                gpu.draw_tracked_text(lbl, f.mono_xs.Get(), D2D1::RectF(rc.left, rc.top + 4.0f, rc.right, rc.bottom),
                                      solid(dc, h ? rgba(255, 248, 238) : rgba(176, 212, 242, 0.78f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);
                if (interactive) add_hit(st, rc, hk, arg);
                rx -= w_btn + 6.0f;
            };
            draw_top_btn(28.0f, L"◫", HitKind::ToggleRightLens);
            render_mainseat_mandate_icon(gpu, st, rx, hbar.top, interactive, t);
            draw_top_btn(62.0f, L"打开目录", HitKind::OpenRepoDir, th.repo_path);
            draw_top_btn(48.0f, L">_ CLI", HitKind::OpenCli, th.repo_path);

            dc->DrawLine({ rx - 2.0f, hbar.top + 11.0f }, { rx - 2.0f, hbar.top + 27.0f }, solid(dc, rgba(164, 210, 244, 0.18f)).Get(), 0.8f);
            rx -= 10.0f;

            std::wstring kv_s = L"KV " + utf8_w(st.kv_hit_pct);
            gpu.draw_tracked_text(kv_s, f.mono_xs.Get(), D2D1::RectF(rx - 68.0f, hbar.top + 12.0f, rx, hbar.top + 27.0f),
                                  solid(dc, rgba(146, 212, 248, 0.82f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            rx -= 76.0f;

            if (th.platform == "DSH") {
                wchar_t bal_s[64];
                std::swprintf(bal_s, 64, L"余额 ¥%.2f · 今日 ¥%.2f", st.ov.dsh_balance_cny, st.ov.dsh_today_cny);
                float wb = gpu.measure_tracked_width(bal_s, f.mono_xs.Get());
                gpu.draw_tracked_text(bal_s, f.mono_xs.Get(), D2D1::RectF(rx - wb - 6.0f, hbar.top + 12.0f, rx, hbar.top + 27.0f),
                                      solid(dc, st.ov.dsh_low_warn ? rgba(244, 194, 128) : rgba(118, 232, 194)).Get(),
                                      0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            } else {
                const bool rem = st.ov.show_remaining_pct;
                int u7 = (th.platform == "Codex") ? st.codex_7d_pct : th.quota_7d;
                int disp7 = rem ? std::clamp(100 - u7, 0, 100) : u7;
                D2D1_COLOR_F c7 = (u7 >= 90) ? rgba(242, 146, 134) : ((u7 >= 70) ? rgba(244, 204, 142) : rgba(132, 214, 255));
                wchar_t b7[32]; std::swprintf(b7, 32, L"%d%% 7D", disp7);
                float w7 = gpu.measure_tracked_width(b7, f.mono_xs.Get());
                gpu.draw_tracked_text(b7, f.mono_xs.Get(), D2D1::RectF(rx - w7 - 4.0f, hbar.top + 12.0f, rx, hbar.top + 27.0f),
                                      solid(dc, c7).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                draw_radial_ring_gauge(dc, gpu.d2d_factory(), rx - w7 - 14.0f, hbar.top + 19.0f, 6.0f, disp7, c7, 1.55f);
                rx -= w7 + 30.0f;

                bool show_5h = (th.platform != "Codex") || st.ov.codex_has_5h;
                if (show_5h) {
                    int u5 = (th.platform == "Codex") ? st.codex_pct : th.quota;
                    int disp5 = rem ? std::clamp(100 - u5, 0, 100) : u5;
                    D2D1_COLOR_F c5 = (u5 >= 90) ? rgba(242, 146, 134) : ((u5 >= 70) ? rgba(244, 204, 142) : rgba(92, 224, 184));
                    wchar_t b5[32]; std::swprintf(b5, 32, L"%d%% 5H", disp5);
                    float w5 = gpu.measure_tracked_width(b5, f.mono_xs.Get());
                    gpu.draw_tracked_text(b5, f.mono_xs.Get(), D2D1::RectF(rx - w5 - 4.0f, hbar.top + 12.0f, rx, hbar.top + 27.0f),
                                          solid(dc, c5).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                    draw_radial_ring_gauge(dc, gpu.d2d_factory(), rx - w5 - 14.0f, hbar.top + 19.0f, 6.0f, disp5, c5, 1.55f);
                }
            }
        }
        dc->PopAxisAlignedClip();
    }

    dc->PushAxisAlignedClip(msg_area, D2D1_ANTIALIAS_MODE_ALIASED);

    float y = msg_area.top + 18.0f - scroll;
    const float y_start = y;
    auto& anchors = st.turn_anchors[pane_idx];
    anchors.clear();
    anchors.reserve(th.messages.size());

    // 1. Thread Hero Opener (Clean Folder Workspace & Git summary without git fatal!)
    {
        auto pearl_br = make_vgrad(dc, y, y + 28.0f, rgba(255, 255, 255), rgba(230, 242, 252), rgba(180, 212, 238));
        gpu.draw_tracked_text(utf8_w(th.title), f.serif_h1.Get(), D2D1::RectF(col_x0, y, col_x1, y + 34.0f), pearl_br.Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);
        y += 36.0f;
        std::string meta_sub = th.seat + " · " + ui_platform_full_name(th.platform) + (th.session_id.empty() ? "" : (" #" + short_sid_display(th.session_id))) +
                               (th.vault_ref.empty() ? "" : (" · " + th.vault_ref)) +
                               (th.role_spec.empty() ? "" : (" · " + th.role_spec));
        gpu.draw_tracked_text(utf8_w(meta_sub), f.mono_xs.Get(), D2D1::RectF(col_x0, y, col_x1, y + 18.0f),
                              solid(dc, rgba(154, 192, 224, 0.62f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        y += 22.0f;
        draw_curved_star_arc(dc, col_x0, col_x1, y + 4.0f, 3.8f, 0.75f, true, 0.64f);
        y += 22.0f;
    }

    // 2. Conversation Messages
    for (size_t mi = 0; mi < th.messages.size(); ++mi) {
        const auto& m = th.messages[mi];
        const float turn_y_scroll = y - y_start;
        const bool is_user = (m.role == "user");
        const bool is_sys = (m.role == "system");
        std::string msg_key = th.id + ":" + std::to_string(mi);

        std::string preview_line = m.paragraphs.empty() ? (m.diff_file.empty() ? m.author : m.diff_file) : m.paragraphs[0];
        if (preview_line.size() > 72) preview_line = preview_line.substr(0, 72) + "...";

        if (m.kind == "handoff") {
            float bh = st.handoff_expanded ? 104.0f : 52.0f;
            D2D1_RECT_F hrc = D2D1::RectF(col_x0, y, col_x1, y + bh);
            D2D1_GRADIENT_STOP hgs[3] = {
                { 0.00f, rgba(64, 46, 28, 0.34f) },
                { 0.52f, rgba(14, 46, 82, 0.40f) },
                { 1.00f, rgba(4, 18, 36, 0.16f) }
            };
            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> hsc;
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> hbr;
            dc->CreateGradientStopCollection(hgs, 3, &hsc);
            dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(hrc.left, y), D2D1::Point2F(hrc.right, y)), hsc.Get(), &hbr);
            dc->FillRectangle(hrc, hbr.Get());

            D2D1_GRADIENT_STOP tgs[4] = {
                { 0.00f, rgba(244, 214, 182, 0.0f) },
                { 0.26f, rgba(244, 214, 182, 0.92f) },
                { 0.74f, rgba(115, 204, 255, 0.92f) },
                { 1.00f, rgba(115, 204, 255, 0.0f) }
            };
            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> tsc;
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> tbr;
            dc->CreateGradientStopCollection(tgs, 4, &tsc);
            dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(hrc.left, y), D2D1::Point2F(hrc.right, y)), tsc.Get(), &tbr);
            dc->FillRectangle(D2D1::RectF(hrc.left, y, hrc.right, y + 1.5f), tbr.Get());

            draw_mini_star(dc, col_x0 + 22.0f, y + 25.0f, 5.0f, true, 0.95f);
            draw_mini_star(dc, col_x0 + 36.0f, y + 23.0f, 4.2f, false, 0.92f);
            auto gold_br = make_vgrad(dc, y + 14.0f, y + 34.0f, rgba(255, 253, 249), rgba(245, 222, 194), rgba(207, 168, 126));
            std::wstring htitle = m.paragraphs.empty() ? L"海澜潮汐流内接棒 · 独立 Worktree 续接" : utf8_w(m.paragraphs[0]);
            gpu.draw_tracked_text(htitle, f.serif_act.Get(), D2D1::RectF(col_x0 + 50.0f, y + 16.0f, col_x1 - 140.0f, y + 38.0f), gold_br.Get(), 0.06f);
            gpu.draw_tracked_text(st.handoff_expanded ? L"0 切窗 · 收起" : L"0 切窗 · 展开",
                                  f.mono_sm.Get(), D2D1::RectF(col_x1 - 140.0f, y + 18.0f, col_x1 - 14.0f, y + 36.0f),
                                  solid(dc, rgba(160, 214, 250, 0.85f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);

            if (st.handoff_expanded) {
                dc->DrawLine(D2D1::Point2F(col_x0 + 18, y + 48), D2D1::Point2F(col_x1 - 18, y + 48), solid(dc, rgba(165, 212, 248, 0.11f)).Get(), 1.0f);
                float cw = (col_w - 36.0f) / 3.0f;
                const wchar_t* keys[3] = { L"WORKTREE", L"SHA-256", L"CTX_VAULT" };
                std::string vals[3] = { m.worktree, m.sha, m.vault };
                for (int i = 0; i < 3; ++i) {
                    float cx = col_x0 + 18.0f + cw * i;
                    gpu.draw_tracked_text(keys[i], f.engrave_sm.Get(), D2D1::RectF(cx, y + 58, cx + cw - 8, y + 72), solid(dc, rgba(168, 202, 232, 0.50f)).Get(), 0.22f);
                    gpu.draw_tracked_text(utf8_w(vals[i]), f.mono_sm.Get(), D2D1::RectF(cx, y + 74, cx + cw - 8, y + 94), solid(dc, rgba(196, 224, 248, 0.92f)).Get());
                }
            }
            if (interactive) add_hit(st, hrc, HitKind::HandoffBand);
            anchors.push_back({ turn_y_scroll, bh, false, "流内接棒", m.time });
            y += bh + 20.0f;
            continue;
        }

        if (is_user) {
            std::string combined;
            for (size_t pi = 0; pi < m.paragraphs.size(); ++pi) {
                if (pi > 0) combined += "\n";
                combined += m.paragraphs[pi];
            }
            float max_bw = std::min(col_w * 0.74f, 540.0f);
            float est_line_w = gpu.measure_tracked_width(utf8_w(combined.size() > 120 ? combined.substr(0, 120) : combined), f.body_prose.Get());
            float inner_w = std::clamp(est_line_w + 18.0f, 120.0f, max_bw - 32.0f);
            D2D1_COLOR_F ucol = rgba(245, 248, 255, 0.96f);
            float full_h = md::measure_markdown_height(gpu, dc, combined, inner_w, ucol);
            bool collapsible = (full_h > 220.0f);
            bool expanded = st.expanded_msg_ids.count(msg_key) > 0;
            float shown_h = (collapsible && !expanded) ? 186.0f : full_h;
            float bub_w = inner_w + 32.0f;
            float bub_h = shown_h + 22.0f + (collapsible ? 22.0f : 0.0f);
            float bx0 = col_x1 - bub_w;
            D2D1_RECT_F brc = D2D1::RectF(bx0, y, col_x1, y + bub_h);

            if (brc.bottom >= msg_area.top - 32.0f && brc.top <= msg_area.bottom + 32.0f) {
                gpu.draw_optical_glass_card(brc, 14.0f, 0.72f, 0.58f, 0.24f, false, false);
                D2D1_RECT_F clip_r = D2D1::RectF(bx0 + 16.0f, y + 11.0f, col_x1 - 16.0f, y + 11.0f + shown_h);
                dc->PushAxisAlignedClip(clip_r, D2D1_ANTIALIAS_MODE_ALIASED);
                md::render_markdown_block(gpu, dc, combined, bx0 + 16.0f, col_x1 - 16.0f, y + 11.0f, ucol, msg_area.top, msg_area.bottom);
                dc->PopAxisAlignedClip();

                if (collapsible) {
                    D2D1_RECT_F trc = D2D1::RectF(bx0 + 16.0f, brc.bottom - 24.0f, bx0 + 108.0f, brc.bottom - 4.0f);
                    bool thov = interactive && pt_in_rect(st.cursor_x, st.cursor_y, trc);
                    gpu.draw_tracked_text(expanded ? L"收起 ⌃" : L"显示更多 ⌄", f.serif_micro.Get(), trc,
                                          solid(dc, thov ? rgba(255, 246, 235) : rgba(164, 212, 248, 0.78f)).Get(), 0.06f);
                    if (interactive) add_hit(st, trc, HitKind::MsgExpandToggle, msg_key);
                }
                D2D1_RECT_F tm_rc = D2D1::RectF(col_x1 - 110.0f, brc.bottom + 3.0f, col_x1 - 4.0f, brc.bottom + 18.0f);
                gpu.draw_tracked_text(utf8_w(m.time), f.mono_xs.Get(), tm_rc,
                                      solid(dc, rgba(132, 168, 202, 0.48f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            }
            anchors.push_back({ turn_y_scroll, bub_h + 24.0f, true, preview_line, m.time });
            y = brc.bottom + 28.0f;
            continue;
        }

        const float turn_top_y = y;
        if (y + 26.0f >= msg_area.top - 24.0f && y <= msg_area.bottom + 24.0f) {
            if (is_sys) draw_mini_star(dc, col_x0 + 6.5f, y + 10.0f, 4.2f, true, 0.72f);
            else icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(th.platform, th.short_eng),
                                              col_x0 + 8.0f, y + 10.0f, 16.0f, m.is_relay || th.warn, false, 0.96f);
            std::wstring work_lbl = utf8_w(m.author.empty() ? th.seat : m.author);
            gpu.draw_tracked_text(work_lbl, f.serif_seat.Get(), D2D1::RectF(col_x0 + 22.0f, y, col_x0 + 280.0f, y + 21.0f),
                                  solid(dc, is_sys ? rgba(244, 214, 182, 0.88f) : rgba(238, 246, 255, 0.96f)).Get(), 0.06f);
            float nw = gpu.measure_tracked_width(work_lbl, f.serif_seat.Get(), 0.06f);
            std::string sub_meta = expand_tag_vendor(m.engine_tag);
            if (!m.edited_files.empty()) {
                sub_meta += (sub_meta.empty() ? "" : "  ·  ") + std::string("Worked · ") + std::to_string(m.edited_files.size()) + " files ›";
            }
            if (!sub_meta.empty()) {
                gpu.draw_tracked_text(utf8_w(sub_meta), f.mono_xs.Get(),
                                      D2D1::RectF(col_x0 + 32.0f + nw, y + 4.0f, col_x1 - 64.0f, y + 20.0f),
                                      solid(dc, (m.is_relay || is_sys) ? rgba(244, 214, 182, 0.84f) : rgba(142, 178, 212, 0.62f)).Get(),
                                      0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            }
            gpu.draw_tracked_text(utf8_w(m.time), f.mono_xs.Get(), D2D1::RectF(col_x1 - 64.0f, y + 4.0f, col_x1, y + 20.0f),
                                  solid(dc, rgba(132, 168, 202, 0.50f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
        y += 26.0f;

        D2D1_COLOR_F prose_col = is_sys ? rgba(214, 224, 236, 0.84f) : rgba(228, 238, 248, 0.94f);
        for (const auto& para : m.paragraphs) {
            y = md::render_markdown_block(gpu, dc, para, col_x0, col_x1, y, prose_col, msg_area.top, msg_area.bottom);
            y += 3.0f;
        }

        render_message_attachments(gpu, media, st, th, m, mi, msg_area, col_x0, col_x1, pane_idx, interactive, y);

        if (!is_sys && y + 22.0f >= msg_area.top - 24.0f && y <= msg_area.bottom + 24.0f) {
            std::string ft = "本轮汇总 · " + (m.engine_tag.empty() ? ui_platform_full_name(th.platform) : expand_tag_vendor(m.engine_tag)) + " · 缓存 " + st.kv_hit_pct;
            gpu.draw_tracked_text(utf8_w(ft), f.mono_xs.Get(),
                                  D2D1::RectF(col_x0, y + 3.0f, col_x1 - 188.0f, y + 18.0f),
                                  solid(dc, rgba(132, 168, 202, 0.50f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

            D2D1_RECT_F vt_rc = D2D1::RectF(col_x1 - 184.0f, y + 1.0f, col_x1 - 108.0f, y + 20.0f);
            D2D1_RECT_F cp_rc = D2D1::RectF(col_x1 - 102.0f, y + 1.0f, col_x1 - 54.0f, y + 20.0f);
            D2D1_RECT_F qt_rc = D2D1::RectF(col_x1 - 48.0f, y + 1.0f, col_x1, y + 20.0f);
            bool vth = interactive && pt_in_rect(st.cursor_x, st.cursor_y, vt_rc);
            bool cph = interactive && pt_in_rect(st.cursor_x, st.cursor_y, cp_rc);
            bool qth = interactive && pt_in_rect(st.cursor_x, st.cursor_y, qt_rc);
            gpu.draw_tracked_text(L"存入Vault", f.serif_micro.Get(), vt_rc, solid(dc, vth ? rgba(132, 224, 255) : rgba(146, 184, 218, 0.54f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            gpu.draw_tracked_text(L"复制", f.serif_micro.Get(), cp_rc, solid(dc, cph ? rgba(255, 248, 238) : rgba(146, 184, 218, 0.56f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            gpu.draw_tracked_text(L"引用", f.serif_micro.Get(), qt_rc, solid(dc, qth ? rgba(244, 214, 182) : rgba(146, 184, 218, 0.56f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            if (interactive) { add_hit(st, vt_rc, HitKind::SaveVaultAnchor, th.id, static_cast<int>(mi)); add_hit(st, cp_rc, HitKind::CopyMsg, th.id, static_cast<int>(mi)); add_hit(st, qt_rc, HitKind::QuoteMsg, th.id, static_cast<int>(mi)); }
        }
        anchors.push_back({ turn_y_scroll, std::max(28.0f, y - turn_top_y + 22.0f), false, preview_line, m.time });
        y += 28.0f;
    }

    float content_h = (y - y_start) + 32.0f;
    float view_h = std::max(1.0f, msg_area.bottom - msg_area.top);
    st.pane_content_h[pane_idx] = content_h;
    st.pane_view_h[pane_idx] = view_h;
    max_scroll = std::max(0.0f, content_h - view_h);
    scroll = std::clamp(scroll, 0.0f, max_scroll);

    if (max_scroll > 4.0f) {
        D2D1_RECT_F track_rc = D2D1::RectF(pane_rc.right - 14.0f, msg_area.top + 8.0f, pane_rc.right - 1.0f, msg_area.bottom - 8.0f);
        st.scrollbar_track[pane_idx] = track_rc;
        float th_len = track_rc.bottom - track_rc.top;
        float sb_h = std::max(38.0f, th_len * (view_h / std::max(view_h, content_h)));
        float sb_y = track_rc.top + (scroll / max_scroll) * (th_len - sb_h);
        bool sb_hov = (st.dragging_scrollbar_pane == pane_idx) || (interactive && pt_in_rect(st.cursor_x, st.cursor_y, track_rc));
        dc->FillRectangle(D2D1::RectF(pane_rc.right - (sb_hov ? 6.0f : 4.5f), sb_y, pane_rc.right - 1.5f, sb_y + sb_h),
                          solid(dc, sb_hov ? rgba(186, 228, 255, 0.62f) : rgba(154, 210, 255, 0.28f)).Get());
        if (interactive) add_hit(st, track_rc, HitKind::ScrollbarTrack, "", pane_idx);
    }

    const float rail_vis = (!st.rail_pinned && !is_split_right) ? std::clamp(1.0f - st.left_anim * 1.5f, 0.0f, 1.0f) : 1.0f;
    if (anchors.size() >= 2 && (!st.split_open || pane_idx == 0) && rail_vis > 0.02f) {
        const float min_safe_x = pane_rc.left + (st.rail_pinned ? 20.0f : 66.0f);
        const float rail_x = std::max(min_safe_x, col_x0 - 34.0f);
        const size_t total = anchors.size();
        const size_t max_ticks = 34;
        const size_t step = (total > max_ticks) ? ((total + max_ticks - 1) / max_ticks) : 1;
        std::vector<size_t> shown_idx;
        for (size_t i = 0; i < total; i += step) shown_idx.push_back(i);
        if (shown_idx.back() != total - 1) shown_idx.push_back(total - 1);

        float v_mid = scroll + view_h * 0.42f;
        size_t active_k = 0;
        float best_d = 1e9f;
        for (size_t k = 0; k < shown_idx.size(); ++k) {
            float d = std::abs(anchors[shown_idx[k]].y - v_mid);
            if (d < best_d) { best_d = d; active_k = k; }
        }
        st.minimap_active_anim += (static_cast<float>(active_k) - st.minimap_active_anim) * 0.24f;
        if (std::abs(st.minimap_active_anim - static_cast<float>(active_k)) < 0.02f) {
            st.minimap_active_anim = static_cast<float>(active_k);
        }

        float total_rail_h = 0.0f;
        std::vector<float> tick_h(shown_idx.size(), 4.0f);
        for (size_t k = 0; k < shown_idx.size(); ++k) {
            float dist = std::abs(static_cast<float>(k) - st.minimap_active_anim);
            tick_h[k] = 3.8f + 13.5f * std::exp(-dist * dist * 0.42f);
            total_rail_h += tick_h[k] + 6.0f;
        }
        float ry = std::max(msg_area.top + 20.0f, msg_area.top + (view_h - total_rail_h) * 0.44f);
        int hov_k = -1;
        float hov_y = 0.0f;

        for (size_t k = 0; k < shown_idx.size(); ++k) {
            size_t ai = shown_idx[k];
            const auto& an = anchors[ai];
            float h_k = tick_h[k];
            D2D1_RECT_F hit_rc = D2D1::RectF(rail_x - 14.0f, ry - 3.0f, rail_x + 14.0f, ry + h_k + 3.0f);
            bool h = interactive && (rail_vis > 0.6f) && pt_in_rect(st.cursor_x, st.cursor_y, hit_rc);
            if (h) { hov_k = static_cast<int>(ai); hov_y = ry + h_k * 0.5f; }

            float dist = std::abs(static_cast<float>(k) - st.minimap_active_anim);
            bool is_act = (dist < 0.45f);
            float w_k = (is_act || h) ? 3.2f : (an.is_user ? 2.6f : 2.1f);
            float op = (h ? 0.96f : (0.20f + 0.78f * std::exp(-dist * 0.65f))) * rail_vis;
            D2D1_COLOR_F tc = an.is_user ? rgba(246, 220, 186, op) : rgba(206, 234, 255, op);
            if (is_act || h) {
                dc->FillEllipse(D2D1::Ellipse({ rail_x, ry + h_k * 0.5f }, 6.5f, h_k * 0.68f),
                                solid(dc, D2D1::ColorF(tc.r, tc.g, tc.b, 0.14f * rail_vis)).Get());
            }
            D2D1_ROUNDED_RECT pill = D2D1::RoundedRect(
                D2D1::RectF(rail_x - w_k * 0.5f, ry, rail_x + w_k * 0.5f, ry + h_k), w_k * 0.5f, w_k * 0.5f);
            dc->FillRoundedRectangle(pill, solid(dc, tc).Get());

            if (interactive && rail_vis > 0.6f) add_hit(st, hit_rc, HitKind::MinimapTick, std::to_string(pane_idx), static_cast<int>(ai));
            ry += h_k + 6.0f;
            if (ry > msg_area.bottom - 20.0f) break;
        }

        if (hov_k >= 0 && hov_k < static_cast<int>(anchors.size())) {
            const auto& ha = anchors[static_cast<size_t>(hov_k)];
            float ty = std::clamp(hov_y - 17.0f, msg_area.top + 8.0f, msg_area.bottom - 42.0f);
            D2D1_RECT_F tip_rc = D2D1::RectF(rail_x + 16.0f, ty, std::min(col_x1 - 12.0f, rail_x + 264.0f), ty + 34.0f);
            gpu.draw_optical_glass_card(tip_rc, 9.0f, 0.88f, 0.78f, 0.28f, ha.is_user, true);
            std::string tstr = (ha.is_user ? "用户 · " : "回复 · ") + ha.preview;
            gpu.draw_tracked_text(utf8_w(tstr), f.body_micro.Get(),
                                  D2D1::RectF(tip_rc.left + 12.0f, tip_rc.top + 8.0f, tip_rc.right - 12.0f, tip_rc.bottom - 4.0f),
                                  solid(dc, rgba(236, 246, 255, 0.96f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        }
    }

    dc->PopAxisAlignedClip();

    if (is_split_right && st.split_picker_open && interactive) {
        float item_h = 34.0f;
        int n = std::min<int>(static_cast<int>(st.thread_order.size()), 12);
        float mh = static_cast<float>(n) * item_h + 10.0f;
        D2D1_RECT_F prc = D2D1::RectF(col_x1 - 248.0f, msg_area.top + 42.0f, col_x1, msg_area.top + 42.0f + mh);
        gpu.draw_frosted_block(prc, 0.94f, 0.90f);
        float py = prc.top + 5.0f;
        for (int i = 0; i < n; ++i) {
            const auto& tid = st.thread_order[static_cast<size_t>(i)];
            auto it = st.threads.find(tid);
            if (it == st.threads.end()) continue;
            D2D1_RECT_F irc = D2D1::RectF(prc.left + 1, py, prc.right - 1, py + item_h);
            bool h = pt_in_rect(st.cursor_x, st.cursor_y, irc);
            if (h || tid == st.split_thread_id) {
                dc->FillRectangle(irc, solid(dc, rgba(115, 204, 255, h ? 0.16f : 0.08f)).Get());
            }
            gpu.draw_tracked_text(utf8_w(it->second.seat), f.serif_small.Get(),
                                  D2D1::RectF(irc.left + 14, irc.top + 8, irc.right - 68, irc.bottom - 4),
                                  solid(dc, rgba(236, 246, 255)).Get(), 0.06f);
            gpu.draw_tracked_text(utf8_w(ui_platform_full_name(it->second.platform)), f.mono_xs.Get(),
                                  D2D1::RectF(irc.right - 92, irc.top + 10, irc.right - 12, irc.bottom - 4),
                                  solid(dc, rgba(154, 200, 238, 0.78f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            add_hit(st, irc, HitKind::SplitThreadPick, tid);
            py += item_h;
        }
    }

    if (ep && exec_h > 0.0f) {
        render_execution_progress(gpu, st, *ep, col_x0, col_x1, pane_rc.bottom - floor_h - appr_h - 4.0f, t);
    }
    if (appr) {
        render_risk_approval_card(gpu, st, *appr, col_x0, col_x1, pane_rc.bottom - floor_h + 2.0f, pane_idx, t);
    }

    render_composer_floor(gpu, st, pane_rc, pane_idx, t);
}

} // namespace shuji
