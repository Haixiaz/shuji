// 「星弧海澜」Crown View Modes · 星海 (kViewSea) & GPU Star Synchronization (Pure Native Direct2D 1.3)
#include "ui_modes_layout.hpp"
#include "vendor_icons.hpp"
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "ui_orbit_hdr_layout.hpp"
#include "../mandate_ui/mandate_board_view.hpp"
#endif
#include <cstdio>

namespace shuji {

using namespace uidraw;
using namespace modes_detail;

void StudioChrome::set_view_mode(StudioState& st, int mode) {
    mode = std::clamp(mode, 0, 2);
    if (st.view_mode == mode) return;
    st.view_mode = mode;
    st.prefs_dirty = true;
    st.pure_canvas = false;
    st.xray_pinned = false;
    st.xray_alt_held = false;
    st.split_picker_open = false;
    st.intent_menu_open = false;
    if (mode != kViewStage) {
        st.left_open = st.rail_pinned;
        st.right_open = false;
    }
}

void StudioChrome::populate_gpu_stars(const StudioState& st, float W, float H, float t, ShaderParams& out_sp) const {
    out_sp.star_count = 0;
    if (W <= 1.0f || H <= 1.0f || st.pure_canvas) return;
    const float ip = st.intro_active ? std::clamp(st.intro_elapsed / std::max(0.1f, st.intro_duration), 0.0f, 1.0f) : 1.0f;
    auto sstep = [](float e0, float e1, float x) -> float {
        float u = std::clamp((x - e0) / std::max(1e-4f, e1 - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    int idx = 0;

    if (st.sea_anim > 0.01f && (!st.intro_active || ip > 0.52f)) {
        auto stars = compute_sea_layout(st, W, H);
        const float hero_x = W * 0.50f, hero_y = H * 0.432f;
        const float max_r = std::max(120.0f, W * 0.46f);
        for (const auto& s : stars) {
            if (idx >= 16) break;
            float birth_u = 1.0f;
            float birth_flare = 1.0f;
            if (st.intro_active) {
                float dist_h = std::hypot(s.x - hero_x, s.y - hero_y);
                float rd = std::clamp(dist_h / max_r, 0.0f, 1.0f);
                float t0 = 0.53f + 0.25f * rd;
                birth_u = sstep(t0, t0 + 0.16f, ip);
                if (birth_u <= 0.01f) continue;
                birth_flare = 1.0f + 0.58f * std::sin(birth_u * 3.14159265f);
            }
            float dx = st.cursor_x - s.x, dy = st.cursor_y - s.y;
            bool hov = !st.intro_active && (dx * dx + dy * dy < 32.0f * 32.0f);
            bool is_act = (st.active_thread_id == s.th->id);
            bool attn = thread_needs_attention(st, *s.th);
            bool warm = (s.th->dot == "warm") || s.th->warn;

            auto& g = out_sp.stars[idx++];
            g.u = s.x / W;
            g.v = s.y / H;
            g.intensity = (hov ? 1.55f : (is_act ? 1.08f : (attn ? 1.02f : 0.78f * s.size_mul))) * birth_flare;
            g.hue = warm ? 1.0f : (attn ? 2.0f : 0.0f);
            g.breath = attn ? 1.0f : 0.0f;
            g.phase = s.phase * 6.283185f;
            g.binary = 0.0f;
            g.opacity = st.sea_anim * birth_u;
        }
    }

#ifdef SHUJI_ENABLE_MANDATE_TAB
    if (st.orbit_anim > 0.01f && mandate_view_ && (!st.intro_active || ip > 0.52f)) {
        auto lay = celestial::compute_orbit_hdr_constellation(st, mandate_view_->snapshot(), mandate_view_->ui_state(), W, H, t);
        for (size_t gi = 0; gi < lay.gpu_order.size() && idx < 16; ++gi) {
            const auto& s = lay.stars[lay.gpu_order[gi]];
            if (s.sx < lay.safe_left || s.sx > lay.safe_right) continue;
            bool hov = !st.intro_active && pt_in_rect(st.cursor_x, st.cursor_y,
                D2D1::RectF(s.sx - 78.0f, s.sy - 24.0f, s.sx + 78.0f, s.sy + 56.0f));
            float depth_alpha = std::clamp(0.68f + 0.32f * s.depth_norm, 0.55f, 1.0f);
            auto& g = out_sp.stars[idx++];
            g.u = s.sx / W;
            g.v = s.sy / H;
            if (s.is_primary && (s.is_focus || s.awaiting_prod || hov)) {
                g.intensity = (s.is_focus || hov) ? 1.56f : 1.48f;
                g.hue = 1.0f;
                g.breath = 0.65f;
                g.binary = 1.0f;
                g.opacity = st.orbit_anim;
            } else if (s.is_primary && s.running) {
                g.intensity = 1.12f + 0.16f * s.depth_norm;
                g.hue = s.warm ? 1.0f : 0.0f;
                g.breath = 1.0f;
                g.binary = s.binary ? 1.0f : 0.0f;
                g.opacity = st.orbit_anim * depth_alpha;
            } else {
                g.intensity = 0.68f + 0.24f * s.depth_norm;
                g.hue = s.warm ? 1.0f : 0.0f;
                g.breath = s.alert ? 0.80f : 0.35f;
                g.binary = s.binary ? 1.0f : 0.0f;
                g.opacity = st.orbit_anim * depth_alpha;
            }
            g.phase = s.phase;
        }
    }
#endif

    if (st.orbit_anim > 0.01f && !mandate_view_ && !st.dag_nodes.empty() && (!st.intro_active || ip > 0.52f)) {
        auto pos = compute_orbit_layout(st, W, H);
        const float denom = static_cast<float>(std::max<size_t>(1, st.dag_nodes.size() - 1));
        for (size_t i = 0; i < st.dag_nodes.size() && idx < 16; ++i) {
            const auto& nd = st.dag_nodes[i];
            D2D1_POINT_2F p = pos[i];
            float birth_u = 1.0f;
            float birth_flare = 1.0f;
            if (st.intro_active) {
                float frac = std::clamp((p.x - W * 0.10f) / std::max(1.0f, W * 0.80f), 0.0f, 1.0f);
                float t0 = 0.53f + 0.24f * (0.65f * frac + 0.35f * (static_cast<float>(i) / denom));
                birth_u = sstep(t0, t0 + 0.15f, ip);
                if (birth_u <= 0.01f) continue;
                birth_flare = 1.0f + 0.54f * std::sin(birth_u * 3.14159265f);
            }
            bool hov = !st.intro_active && pt_in_rect(st.cursor_x, st.cursor_y, D2D1::RectF(p.x - 86.0f, p.y - 26.0f, p.x + 86.0f, p.y + 56.0f));
            bool running = (nd.status == "in_progress" || nd.status == "running");
            bool review = (nd.status == "review" || nd.status == "blocked");
            bool locked = (nd.mode == "locked" || nd.status == "locked");
            bool warm = orbit_status_warm(nd.status) || nd.mode == "warm";

            auto& g = out_sp.stars[idx++];
            g.u = p.x / W;
            g.v = p.y / H;
            g.intensity = (hov ? 1.55f : (running ? 1.24f : (locked ? 0.56f : 0.96f))) * birth_flare;
            g.hue = running ? 0.0f : (warm ? 1.0f : 0.0f);
            g.breath = running ? 1.0f : (review ? 0.65f : 0.0f);
            g.phase = static_cast<float>(i) * 1.15f;
            g.binary = nd.binary ? 1.0f : 0.0f;
            g.opacity = st.orbit_anim * birth_u;
        }
    }

    out_sp.star_count = idx;
}

void StudioChrome::render_mode_switcher(GpuRenderer& gpu, StudioState& st, float W, float alpha) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    if (alpha < 0.02f) return;

    const wchar_t* labels[3] = { L"星海", L"主座", L"星轨" };
    const float cell = 64.0f;
    const float gap = 18.0f;
    const float total = cell * 3.0f + gap * 2.0f;
    const float cx = W * 0.5f;
    float x = cx - total * 0.5f;

    float wing_a = alpha * (1.0f - st.top_anim);
    if (wing_a > 0.02f) {
        draw_horiz_fade_line(dc, x - 56.0f, x - 12.0f, 25.5f, rgba(162, 214, 255, 0.30f * wing_a), 1.0f);
        draw_horiz_fade_line(dc, x + total + 12.0f, x + total + 56.0f, 25.5f, rgba(162, 214, 255, 0.30f * wing_a), 1.0f);
    }

    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F rc = D2D1::RectF(x, 6.0f, x + cell, 46.0f);
        bool act = (st.view_mode == i);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, rc);
        D2D1_COLOR_F col = act ? rgba(255, 255, 255, 0.96f * alpha)
                         : (hov ? rgba(236, 246, 255, 0.90f * alpha) : rgba(160, 200, 236, 0.50f * alpha));
        gpu.draw_tracked_text(labels[i], f.serif_nav.Get(), D2D1::RectF(rc.left, 15.0f, rc.right, 37.0f),
                              solid(dc, col).Get(), 0.42f, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (act) {
            draw_horiz_fade_line(dc, rc.left + 12.0f, rc.right - 12.0f, 40.5f, rgba(246, 220, 188, 0.90f * alpha), 1.0f);
            draw_mini_star(dc, (rc.left + rc.right) * 0.5f, 40.5f, 2.6f, true, 0.92f * alpha);
        } else if (hov) {
            draw_horiz_fade_line(dc, rc.left + 18.0f, rc.right - 18.0f, 40.5f, rgba(150, 220, 255, 0.55f * alpha), 1.0f);
        }
        add_hit(st, rc, HitKind::ViewModeSwitch, "", i);
        if (i < 2) {
            auto dot = solid(dc, rgba(176, 216, 248, 0.32f * alpha));
            float sx = rc.right + gap * 0.5f;
            dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(sx, 26.0f), 1.0f, 1.0f), dot.Get());
        }
        x += cell + gap;
    }
}

void StudioChrome::render_sea_mode(GpuRenderer& gpu, StudioState& st, float W, float H, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float veil_dim = (1.0f - 0.56f * st.left_anim) * (1.0f - 0.45f * st.right_anim);
    const float a = st.sea_anim * veil_dim;
    if (a <= 0.01f) return;

    const float hero_x = W * 0.50f;
    const float hero_y = H * 0.432f;
    auto stars = compute_sea_layout(st, W, H);

    const SeaStarLayout* hovered = nullptr;
    for (const auto& s : stars) {
        float dx = st.cursor_x - s.x, dy = st.cursor_y - s.y;
        if (dx * dx + dy * dy < 32.0f * 32.0f) { hovered = &s; break; }
    }

    if (hovered) {
        D2D1_POINT_2F p0{ hovered->x, hovered->y };
        D2D1_POINT_2F p1{ hero_x, hero_y };
        float mx = (p0.x + p1.x) * 0.5f;
        float my = (p0.y + p1.y) * 0.5f - 28.0f;
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> mgeo;
        if (SUCCEEDED(gpu.d2d_factory()->CreatePathGeometry(&mgeo))) {
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> ms;
            if (SUCCEEDED(mgeo->Open(&ms))) {
                ms->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
                ms->AddQuadraticBezier({ { mx, my }, p1 });
                ms->EndFigure(D2D1_FIGURE_END_OPEN);
                ms->Close();
                D2D1_GRADIENT_STOP mgs[3] = {
                    { 0.0f, rgba(246, 222, 190, 0.36f * a) },
                    { 0.5f, rgba(168, 220, 255, 0.16f * a) },
                    { 1.0f, rgba(168, 220, 255, 0.00f) }
                };
                Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> msc;
                Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> mbr;
                dc->CreateGradientStopCollection(mgs, 3, &msc);
                dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(p0, p1), msc.Get(), &mbr);
                dc->DrawGeometry(mgeo.Get(), mbr.Get(), 0.70f);
            }
        }
    }

    const float ip = st.intro_active ? std::clamp(st.intro_elapsed / std::max(0.1f, st.intro_duration), 0.0f, 1.0f) : 1.0f;
    auto sstep = [](float e0, float e1, float x) -> float {
        float u = std::clamp((x - e0) / std::max(1e-4f, e1 - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    const float max_r = std::max(120.0f, W * 0.46f);

    for (const auto& s : stars) {
        float lbl_u = 1.0f;
        if (st.intro_active) {
            float dist_h = std::hypot(s.x - hero_x, s.y - hero_y);
            float rd = std::clamp(dist_h / max_r, 0.0f, 1.0f);
            float t0 = 0.53f + 0.25f * rd;
            lbl_u = sstep(t0 + 0.07f, t0 + 0.21f, ip);
            if (lbl_u <= 0.01f) continue;
        }

        bool hov = !st.intro_active && (hovered == &s);
        bool is_act = (st.active_thread_id == s.th->id);
        bool attn = thread_needs_attention(st, *s.th);
        float dim_others = (hovered && !hov && !st.intro_active) ? 0.58f : 1.0f;
        float pulse_txt = attn ? (0.62f + 0.34f * (0.5f + 0.5f * std::sin(t * 2.25f + s.phase * 6.283185f))) : 0.40f;

        if (!hov) {
            float edge_clear = 1.0f;
            if (st.left_anim > 0.02f && s.x < 372.0f * st.left_anim + 60.0f) {
                edge_clear *= std::clamp((s.x - 310.0f * st.left_anim) / 96.0f, 0.0f, 1.0f);
            }
            if (st.right_anim > 0.02f && s.x > W - 430.0f * st.right_anim) {
                edge_clear *= std::clamp((W - 372.0f * st.right_anim - s.x) / 96.0f, 0.0f, 1.0f);
            }
            if (edge_clear > 0.04f) {
                std::wstring nm = utf8_w(s.th->seat.empty() ? s.th->title : s.th->seat);
                float lift = (1.0f - lbl_u) * 6.0f;
                float la = dim_others * a * edge_clear * lbl_u;
                D2D1_COLOR_F nc = attn ? rgba(246, 232, 206, pulse_txt * la)
                                       : (is_act ? rgba(232, 246, 255, 0.68f * la)
                                                 : rgba(182, 214, 244, 0.38f * la));
                gpu.draw_tracked_text(nm, f.serif_micro.Get(),
                                      D2D1::RectF(s.x - 86.0f, s.y + 18.0f + lift, s.x + 86.0f, s.y + 34.0f + lift),
                                      solid(dc, nc).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_CENTER, lbl_u > 0.98f, true);
            }
        }

        if (!st.intro_active) {
            add_hit(st, D2D1::RectF(s.x - 30.0f, s.y - 30.0f, s.x + 30.0f, s.y + 30.0f), HitKind::SeaStar, s.th->id);
        }
    }

    if (hovered && !st.intro_active) {
        const auto* th = hovered->th;
        const float hx = hovered->x, hy = hovered->y;
        const float lw = 304.0f;
        bool flip = (hx + 34.0f + lw > W - 28.0f);
        float lx0 = flip ? (hx - 34.0f - lw) : (hx + 34.0f);
        float ly0 = std::clamp(hy - 28.0f, 68.0f, H - 165.0f);

        float px0 = flip ? (hx - 14.0f) : (hx + 14.0f);
        float px1 = flip ? (lx0 + lw + 6.0f) : (lx0 - 6.0f);
        D2D1_GRADIENT_STOP lgs[2] = {
            { 0.0f, rgba(238, 248, 255, 0.60f * a) },
            { 1.0f, rgba(164, 214, 250, 0.14f * a) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> lsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> lbr;
        dc->CreateGradientStopCollection(lgs, 2, &lsc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ px0, hy }, { px1, ly0 + 12.0f }), lsc.Get(), &lbr);
        dc->DrawLine({ px0, hy }, { px1, ly0 + 12.0f }, lbr.Get(), 0.65f);

        DWRITE_TEXT_ALIGNMENT al = flip ? DWRITE_TEXT_ALIGNMENT_TRAILING : DWRITE_TEXT_ALIGNMENT_LEADING;
        float icon_x = flip ? (lx0 + lw - 10.0f) : (lx0 + 10.0f);
        icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(th->platform, th->short_eng),
                                     icon_x, ly0 + 11.0f, 18.0f, th->warn, !th->online, 0.98f * a);

        float tx0 = flip ? lx0 : (lx0 + 26.0f);
        float tx1 = flip ? (lx0 + lw - 26.0f) : (lx0 + lw);
        gpu.draw_tracked_text(utf8_w(th->seat.empty() ? th->title : th->seat), f.serif_seat.Get(),
                              D2D1::RectF(tx0, ly0, tx1, ly0 + 22.0f), solid(dc, rgba(255, 255, 255, a)).Get(), 0.08f, al, true, true);
        wchar_t meta[160];
        std::wstring plat = utf8_w(th->platform.empty() ? th->short_eng : th->platform);
        std::swprintf(meta, 160, L"%ls · 5H %d%% · 7D %d%%", plat.c_str(), th->quota, th->quota_7d);
        gpu.draw_tracked_text(meta, f.mono_xs.Get(), D2D1::RectF(lx0, ly0 + 26.0f, lx0 + lw, ly0 + 40.0f),
                              solid(dc, th->warn ? rgba(244, 214, 182, 0.92f * a) : rgba(154, 214, 252, 0.86f * a)).Get(), 0.02f, al, true, true);
        std::string sub = th->preview.empty() ? th->title : th->preview;
        gpu.draw_tracked_text(utf8_w(sub), f.body_micro.Get(), D2D1::RectF(lx0, ly0 + 43.0f, lx0 + lw, ly0 + 59.0f),
                              solid(dc, rgba(204, 226, 246, 0.84f * a)).Get(), 0.0f, al, true, true);
        gpu.draw_tracked_text(L"轻触星芒潜入对话 →", f.serif_micro.Get(), D2D1::RectF(lx0, ly0 + 62.0f, lx0 + lw, ly0 + 78.0f),
                              solid(dc, rgba(246, 220, 188, 0.90f * a)).Get(), 0.16f, al, true, true);
    }

    float wh_a = st.intro_active ? sstep(0.76f, 0.96f, ip) : 1.0f;
    if (wh_a > 0.01f) {
        wchar_t whisper[96];
        std::swprintf(whisper, 96, L"星海 · %zu 颗对话星辰 · 轻触任一星芒即潜入", stars.size());
        gpu.draw_tracked_text(whisper, f.serif_micro.Get(), D2D1::RectF(0.0f, H - 36.0f, W, H - 18.0f),
                              solid(dc, rgba(206, 230, 252, 0.56f * a * wh_a)).Get(), 0.28f, DWRITE_TEXT_ALIGNMENT_CENTER, wh_a > 0.98f);
    }
}

} // namespace shuji
