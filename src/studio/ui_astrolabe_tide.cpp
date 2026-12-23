// Live Causal DAG Astrolabe & 3-Engine Horizon Gauges (ShuJi v1.0.0 Full Product Names & Anti-Collision Topology)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "vendor_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;

void StudioChrome::render_dag_astrolabe(GpuRenderer& gpu, StudioState& st, float ox, float oy, float w, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float sx = w / 320.0f;
    auto px = [&](float vx) { return ox + vx * sx; };
    auto py = [&](float vy) { return oy + vy; };

    const float cx = px(160.0f), cy = py(120.0f);
    auto draw_lens_ring = [&](float rx, float ry, bool warm, float peak_op) {
        D2D1_GRADIENT_STOP rgs[3] = {
            { 0.0f, warm ? rgba(244, 214, 182, 0.02f) : rgba(142, 210, 255, 0.02f) },
            { 0.5f, warm ? rgba(248, 224, 192, peak_op) : rgba(196, 232, 255, peak_op) },
            { 1.0f, warm ? rgba(244, 214, 182, 0.03f) : rgba(142, 210, 255, 0.03f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> rsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> rbr;
        dc->CreateGradientStopCollection(rgs, 3, &rsc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ cx - rx, cy - ry * 0.4f }, { cx + rx, cy + ry * 0.4f }), rsc.Get(), &rbr);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, rx, ry), rbr.Get(), 0.58f);
    };
    draw_lens_ring(98.0f * sx, 84.0f, false, 0.14f);
    draw_lens_ring(50.0f * sx, 43.0f, true,  0.12f);
    for (int i = 0; i < 24; ++i) {
        float ang = (i / 24.0f) * 6.2831853f;
        bool maj = (i % 6 == 0);
        float r1x = (maj ? 93.5f : 96.0f) * sx, r1y = maj ? 80.0f : 82.2f;
        auto tbr = solid(dc, maj ? rgba(210, 236, 255, 0.18f) : rgba(168, 210, 244, 0.08f));
        dc->DrawLine({ cx + std::cos(ang) * r1x, cy + std::sin(ang) * r1y },
                     { cx + std::cos(ang) * 98.0f * sx, cy + std::sin(ang) * 84.0f }, tbr.Get(), 0.55f);
    }

    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dash_st;
    float dp[2] = { 2.6f, 3.8f };
    gpu.d2d_factory()->CreateStrokeStyle(
        D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                    D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM), dp, 2, &dash_st);

    const std::string foc_code = !st.hovered_dag.empty() ? st.hovered_dag : st.ov.expanded_review_code;

    // 1. Causal Dependency Arcs (solid luminous Bezier) & Master-Control Dispatch Filaments (fine dashed radial)
    for (const auto& e : st.dag_edges) {
        bool lit = (!foc_code.empty()) && (foc_code == e.from || foc_code == e.to);
        float dim = (!foc_code.empty() && !lit) ? 0.42f : 1.0f;

        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
        gpu.d2d_factory()->CreatePathGeometry(&geo);
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
        if (geo && SUCCEEDED(geo->Open(&sink))) {
            sink->BeginFigure({ px(e.x0), py(e.y0) }, D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddQuadraticBezier({ { px(e.cx), py(e.cy) }, { px(e.x1), py(e.y1) } });
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();

            if (e.is_hub_link || e.dashed) {
                D2D1_COLOR_F hc = lit ? rgba(196, 232, 255, 0.62f)
                                      : (e.warm ? rgba(244, 214, 180, 0.24f * dim) : rgba(154, 206, 248, 0.26f * dim));
                dc->DrawGeometry(geo.Get(), solid(dc, hc).Get(), lit ? 1.05f : 0.72f, dash_st.Get());
            } else {
                D2D1_GRADIENT_STOP gs[3] = {
                    { 0.0f, e.warm ? rgba(244, 214, 182, (lit ? 0.70f : 0.38f) * dim) : rgba(148, 214, 255, (lit ? 0.68f : 0.34f) * dim) },
                    { 0.5f, e.warm ? rgba(255, 248, 236, (lit ? 0.96f : 0.74f) * dim) : rgba(236, 248, 255, (lit ? 0.94f : 0.68f) * dim) },
                    { 1.0f, e.warm ? rgba(244, 214, 182, (lit ? 0.68f : 0.36f) * dim) : rgba(148, 214, 255, (lit ? 0.64f : 0.34f) * dim) }
                };
                Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
                Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
                dc->CreateGradientStopCollection(gs, 3, &sc);
                dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ px(e.x0), py(e.y0) }, { px(e.x1), py(e.y1) }), sc.Get(), &br);
                dc->DrawGeometry(geo.Get(), br.Get(), lit ? 1.35f : 0.95f);
            }
        }
        if (e.speed > 0.0f) {
            float u = std::fmod(t * e.speed * (lit ? 1.35f : 1.0f), 1.0f);
            for (int tr = 0; tr < 4; ++tr) {
                float uu = std::max(0.0f, u - tr * 0.018f);
                float inv = 1.0f - uu;
                float qx = inv * inv * px(e.x0) + 2.0f * inv * uu * px(e.cx) + uu * uu * px(e.x1);
                float qy = inv * inv * py(e.y0) + 2.0f * inv * uu * py(e.cy) + uu * uu * py(e.y1);
                if (tr == 0) draw_airy_star(dc, qx, qy, lit ? 2.3f : 1.75f, e.warm, 0.90f * dim);
                else {
                    auto tb = solid(dc, e.warm ? rgba(255, 236, 210, (0.38f - tr * 0.09f) * dim)
                                               : rgba(196, 236, 255, (0.36f - tr * 0.09f) * dim));
                    dc->FillEllipse(D2D1::Ellipse({ qx, qy }, std::max(0.45f, 1.0f - tr * 0.18f), std::max(0.45f, 1.0f - tr * 0.18f)), tb.Get());
                }
            }
        }
    }

    // 2. Sculpted Central Director Core Hub (枢轴 · 主控)
    dc->FillEllipse(D2D1::Ellipse({ cx, cy }, 16.0f, 16.0f), solid(dc, rgba(2, 8, 20, 0.78f)).Get());
    draw_brand_emblem(dc, cx, cy, 8.2f, kViewOrbit, 0.94f);
    gpu.draw_tracked_text(L"主控枢轴", f.mono_xs.Get(),
                          D2D1::RectF(cx - 32.0f, cy + 12.5f, cx + 32.0f, cy + 26.0f),
                          solid(dc, rgba(164, 206, 242, 0.62f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);

    // 3. Outward Anti-Collision Constellation Nodes
    for (size_t idx = 0; idx < st.dag_nodes.size(); ++idx) {
        const auto& n = st.dag_nodes[idx];
        float nx = px(n.x), ny = py(n.y);
        bool is_hov = (foc_code == n.code);
        bool is_run = (n.status == "in_progress" || n.status == "running");
        bool is_rev = (n.status == "review");
        float pulse = 1.0f + 0.05f * std::sin(t * 1.9f + static_cast<float>(idx));
        icons::VendorKind vk = icons::resolve_vendor(n.platform, n.platform);

        float sc = (is_hov ? 4.0f : (is_run ? 3.3f : 2.8f)) * pulse;
        draw_airy_star(dc, nx, ny, sc, is_rev, 0.96f);
        if (is_run) {
            dc->DrawEllipse(D2D1::Ellipse({ nx, ny }, 8.5f * pulse, 8.5f * pulse),
                            solid(dc, rgba(132, 214, 255, is_hov ? 0.44f : 0.24f)).Get(), 0.75f);
        }

        // Smart outward label positioning relative to center (cx, cy) -> zero center/neighbor collisions!
        float dx = nx - cx, dy = ny - cy;
        float lx0 = nx - 34.0f, ly0 = ny + 10.0f;
        if (std::abs(dx) < 28.0f) {
            lx0 = nx - 31.0f;
            ly0 = (dy < 0.0f) ? (ny - 23.0f) : (ny + 10.0f);
        } else if (dx > 0.0f) {
            lx0 = nx + 9.0f;
            ly0 = ny - 7.5f;
        } else {
            lx0 = nx - 72.0f;
            ly0 = ny - 7.5f;
        }
        lx0 = std::clamp(lx0, ox + 2.0f, ox + w - 66.0f);
        ly0 = std::clamp(ly0, oy + 14.0f, oy + 216.0f);

        if (is_hov) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(lx0 - 3.0f, ly0 - 1.5f, lx0 + 65.0f, ly0 + 16.5f), 4.5f, 4.5f),
                                     solid(dc, rgba(126, 200, 255, 0.14f)).Get());
        }
        icons::draw_vendor_astrolabe(dc, vk, lx0 + 5.5f, ly0 + 7.5f, 10.5f, is_rev, false, 0.92f);
        D2D1_COLOR_F lc = is_hov ? rgba(255, 255, 255)
                        : (is_run ? rgba(164, 226, 255, 0.96f)
                                  : (is_rev ? rgba(248, 222, 186, 0.94f) : rgba(186, 214, 240, 0.80f)));
        gpu.draw_tracked_text(utf8_w(n.code), f.mono_xs.Get(),
                              D2D1::RectF(lx0 + 14.0f, ly0, lx0 + 66.0f, ly0 + 15.0f),
                              solid(dc, lc).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);

        add_hit(st, D2D1::RectF(std::min(nx - 14.0f, lx0), std::min(ny - 14.0f, ly0),
                                std::max(nx + 14.0f, lx0 + 64.0f), std::max(ny + 14.0f, ly0 + 16.0f)),
                HitKind::ReviewCardToggle, n.code);
    }

    gpu.draw_tracked_text(L"实线: 前置因果链  ·  虚线: 枢轴派单", f.mono_xs.Get(),
                          D2D1::RectF(ox, oy + 1.0f, ox + 216.0f, oy + 15.0f), solid(dc, rgba(158, 198, 232, 0.52f)).Get());
    gpu.draw_tracked_text(L"点节点展开审阅", f.mono_xs.Get(),
                          D2D1::RectF(ox + w - 110.0f, oy + 1.0f, ox + w, oy + 15.0f),
                          solid(dc, rgba(244, 214, 182, 0.56f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
}

void StudioChrome::render_four_horizon_tide(GpuRenderer& gpu, const StudioState& st, float ox, float oy, float w, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float xStart = ox + 8.0f, xEnd = ox + w - 8.0f, spanX = xEnd - xStart;
    const float H = 184.0f;

    int agy_peak = std::max(st.agy_pct, st.agy_7d_pct);
    int cdx_peak = st.ov.codex_has_5h ? std::max(st.codex_pct, st.codex_7d_pct) : st.codex_7d_pct;
    int dsh_peak = st.ov.dsh_low_warn ? 86 : 24;

    struct Hor { float pct; float yBase; float dip; bool warm; bool off; };
    Hor hs[3] = {
        { std::clamp(agy_peak / 100.0f, 0.03f, 1.0f), 54.0f, 16.0f, agy_peak >= 85, !st.agy_online },
        { st.codex_disabled ? 0.05f : std::clamp(cdx_peak / 100.0f, 0.03f, 1.0f), 86.0f, 15.0f, !st.codex_disabled && cdx_peak >= 80, st.codex_disabled || !st.codex_online },
        { std::clamp(dsh_peak / 100.0f, 0.03f, 1.0f), 118.0f, 14.0f, st.ov.dsh_low_warn, !st.dsh_online }
    };

    auto arc_pt = [&](const Hor& h, float u) -> D2D1_POINT_2F {
        float x = xStart + spanX * u;
        float inv = 1.0f - u;
        float y = oy + inv * inv * h.yBase + 2.0f * inv * u * (h.yBase - h.dip) + u * u * h.yBase;
        return D2D1::Point2F(x, y);
    };

    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dash_st;
    float dp[2] = { 2.0f, 3.5f };
    gpu.d2d_factory()->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_LINE_JOIN_MITER, 10.0f, D2D1_DASH_STYLE_CUSTOM), dp, 2, &dash_st);
    float relayX = xStart + spanX * 0.85f;
    dc->DrawLine({ relayX, oy + 26.0f }, { relayX, oy + 128.0f }, solid(dc, rgba(244, 214, 182, 0.36f)).Get(), 0.7f, dash_st.Get());

    for (int idx = 0; idx < 3; ++idx) {
        const auto& h = hs[idx];
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> guide;
        gpu.d2d_factory()->CreatePathGeometry(&guide);
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
        if (guide && SUCCEEDED(guide->Open(&sink))) {
            sink->BeginFigure({ xStart, oy + h.yBase }, D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddQuadraticBezier({ { ox + w * 0.5f, oy + h.yBase - h.dip }, { xEnd, oy + h.yBase } });
            sink->EndFigure(D2D1_FIGURE_END_OPEN);
            sink->Close();
            dc->DrawGeometry(guide.Get(), solid(dc, h.off ? rgba(227, 140, 122, 0.14f) : rgba(168, 212, 246, 0.12f)).Get(), 0.65f);
        }

        Microsoft::WRL::ComPtr<ID2D1PathGeometry> act_geo;
        gpu.d2d_factory()->CreatePathGeometry(&act_geo);
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> asink;
        if (act_geo && SUCCEEDED(act_geo->Open(&asink))) {
            const int steps = 28;
            asink->BeginFigure(arc_pt(h, 0.0f), D2D1_FIGURE_BEGIN_HOLLOW);
            for (int s = 1; s <= steps; ++s) asink->AddLine(arc_pt(h, (h.pct * s) / steps));
            asink->EndFigure(D2D1_FIGURE_END_OPEN);
            asink->Close();
            D2D1_COLOR_F halo_c = h.off ? rgba(227, 140, 122, 0.14f) : (h.warm ? rgba(244, 214, 182, 0.16f) : rgba(146, 214, 252, 0.14f));
            D2D1_COLOR_F core_c = h.off ? rgba(232, 162, 148, 0.72f) : (h.warm ? rgba(250, 228, 198, 0.90f) : rgba(218, 242, 255, 0.84f));
            dc->DrawGeometry(act_geo.Get(), solid(dc, halo_c).Get(), 2.5f);
            dc->DrawGeometry(act_geo.Get(), solid(dc, core_c).Get(), 1.15f);
        }

        D2D1_POINT_2F tip = arc_pt(h, h.pct);
        float pulse = 1.0f + 0.06f * std::sin(t * 2.0f + idx);
        draw_airy_star(dc, tip.x, tip.y, (h.warm ? 3.0f : 2.5f) * pulse, h.warm, h.off ? 0.45f : 0.95f);
    }

    if (st.codex_disabled) {
        gpu.draw_tracked_text(L"Codex 熔断停用 · Antigravity 接管", f.serif_small.Get(),
                              D2D1::RectF(ox, oy + 2, ox + 240, oy + 20), solid(dc, rgba(236, 166, 148, 0.90f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, true);
    } else {
        gpu.draw_tracked_text(st.daemon_connected ? L"LIVE 三端自适应遥测" : L"离线快照", f.mono_xs.Get(),
                              D2D1::RectF(ox, oy + 4, ox + 170, oy + 18), solid(dc, rgba(154, 204, 242, 0.70f)).Get());
    }
    gpu.draw_tracked_text(L"RELAY 85%/95%", f.mono_xs.Get(), D2D1::RectF(ox + w - 110, oy + 4, ox + w, oy + 18),
                          solid(dc, rgba(244, 214, 182, 0.72f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);

    const bool rem = st.ov.show_remaining_pct;
    const char* pnames[3] = { "Antigravity", "Codex", "DeepSeek" };
    char b7[3][48];
    std::snprintf(b7[0], sizeof(b7[0]), "5H %d%% · 7D %d%%", rem ? st.ov.agy_rem_5h : st.agy_pct, rem ? st.ov.agy_rem_7d : st.agy_7d_pct);
    if (st.codex_disabled) std::snprintf(b7[1], sizeof(b7[1]), "%s · 7D 熔断", st.ov.codex_plan_tier.c_str());
    else if (st.ov.codex_has_5h) std::snprintf(b7[1], sizeof(b7[1]), "5H %d%% · 7D %d%%", rem ? st.ov.codex_rem_5h : st.codex_pct, rem ? st.ov.codex_rem_7d : st.codex_7d_pct);
    else std::snprintf(b7[1], sizeof(b7[1]), "%s · 7D %d%%", st.ov.codex_plan_tier.c_str(), rem ? st.ov.codex_rem_7d : st.codex_7d_pct);
    std::snprintf(b7[2], sizeof(b7[2]), "¥%.2f · 今¥%.2f", st.ov.dsh_balance_cny, st.ov.dsh_today_cny);

    D2D1_COLOR_F cols[3] = {
        rgba(182, 226, 255, 0.90f),
        st.codex_disabled ? rgba(227, 140, 122) : rgba(246, 222, 192),
        rgba(142, 228, 202, 0.88f)
    };
    float cw = w / 3.0f;
    const icons::VendorKind vks[3] = { icons::VendorKind::Agy, icons::VendorKind::Codex, icons::VendorKind::Dsh };
    for (int i = 0; i < 3; ++i) {
        icons::draw_vendor_astrolabe(dc, vks[i], ox + cw * i + 9.0f, oy + H - 24.0f, 14.0f, hs[i].warm, hs[i].off, 0.96f);
        gpu.draw_tracked_text(utf8_w(pnames[i]), f.serif_micro.Get(),
                              D2D1::RectF(ox + cw * i + 20.0f, oy + H - 35.0f, ox + cw * (i + 1), oy + H - 18.0f), solid(dc, cols[i]).Get());
        gpu.draw_tracked_text(utf8_w(b7[i]), f.mono_xs.Get(),
                              D2D1::RectF(ox + cw * i + 20.0f, oy + H - 18.0f, ox + cw * (i + 1), oy + H - 2.0f),
                              solid(dc, rgba(138, 176, 212, 0.68f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    }
}

} // namespace shuji
