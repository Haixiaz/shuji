// 「星弧海澜」Crown View Modes · 星轨 (kViewOrbit) Real DAG Celestial Dome (Pure Native Direct2D 1.3)
#include "ui_modes_layout.hpp"
#include "vendor_icons.hpp"
#include <cstdio>

namespace shuji {

using namespace uidraw;
using namespace modes_detail;

void StudioChrome::render_orbit_mode(GpuRenderer& gpu, StudioState& st, float W, float H, float t) {
#ifdef SHUJI_ENABLE_MANDATE_TAB
    if (mandate_view_) { render_orbit_ultra(gpu, st, W, H, t); return; }
#endif
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float veil_dim = (1.0f - 0.56f * st.left_anim) * (1.0f - 0.45f * st.right_anim);
    const float a = st.orbit_anim * veil_dim;
    if (a <= 0.01f) return;

    const float ip = st.intro_active ? std::clamp(st.intro_elapsed / std::max(0.1f, st.intro_duration), 0.0f, 1.0f) : 1.0f;
    auto sstep = [](float e0, float e1, float x) -> float {
        float u = std::clamp((x - e0) / std::max(1e-4f, e1 - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    const float hdr_a = st.intro_active ? sstep(0.64f, 0.90f, ip) : 1.0f;

    if (hdr_a > 0.01f) {
        float lift = (1.0f - hdr_a) * 8.0f;
        auto pearl = make_vgrad(dc, 66.0f + lift, 94.0f + lift, rgba(255, 255, 255, a * hdr_a), rgba(226, 242, 255, a * hdr_a), rgba(174, 210, 240, a * hdr_a));
        gpu.draw_tracked_text(L"星 轨 天 穹", f.serif_drawer.Get(), D2D1::RectF(42.0f, 66.0f + lift, 360.0f, 94.0f + lift), pearl.Get(), 0.30f, DWRITE_TEXT_ALIGNMENT_LEADING, hdr_a > 0.98f);
        wchar_t sub[128];
        std::swprintf(sub, 128, L"在途 %zu 项实时任务 · 真实前置依赖边 %zu 条 · 轻触星辰潜入", st.dag_nodes.size(), st.dag_edges.size());
        gpu.draw_tracked_text(sub, f.serif_micro.Get(), D2D1::RectF(42.0f, 96.0f + lift, 720.0f, 114.0f + lift),
                              solid(dc, rgba(164, 206, 240, 0.56f * a * hdr_a)).Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_LEADING, hdr_a > 0.98f);
    }

    if (st.dag_nodes.empty()) {
        gpu.draw_tracked_text(L"当前无在途星轨任务（collab-bus 与 shuji.db 均为空）", f.body_sub.Get(),
                              D2D1::RectF(0.0f, H * 0.34f, W, H * 0.34f + 24.0f),
                              solid(dc, rgba(176, 210, 240, 0.66f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }

    const size_t n = st.dag_nodes.size();
    std::unordered_map<std::string, size_t> idx;
    for (size_t i = 0; i < n; ++i) idx[st.dag_nodes[i].code] = i;
    auto pos = compute_orbit_layout(st, W, H);

    int hovered_i = -1;
    if (!st.intro_active) {
        for (size_t i = 0; i < n; ++i) {
            D2D1_POINT_2F p = pos[i];
            if (pt_in_rect(st.cursor_x, st.cursor_y, D2D1::RectF(p.x - 86.0f, p.y - 26.0f, p.x + 86.0f, p.y + 56.0f))) {
                hovered_i = static_cast<int>(i);
                break;
            }
        }
    }

    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dash;
    {
        float dashes[2] = { 2.5f, 4.5f };
        gpu.d2d_factory()->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                             D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f), dashes, 2, &dash);
    }
    const float edge_denom = static_cast<float>(std::max<size_t>(1, st.dag_edges.size()));
    const D2D1_POINT_2F zenith_pt = D2D1::Point2F(W * 0.50f, 126.0f);
    bool has_zenith_hub = false;
    for (const auto& e : st.dag_edges) if (e.is_hub_link) { has_zenith_hub = true; break; }
    if (has_zenith_hub && hdr_a > 0.05f) {
        draw_brand_emblem(dc, zenith_pt.x, zenith_pt.y, 11.5f, kViewOrbit, 0.90f * a * hdr_a);
        gpu.draw_tracked_text(L"主控天顶枢轴", f.serif_micro.Get(),
                              D2D1::RectF(zenith_pt.x - 56.0f, zenith_pt.y - 26.0f, zenith_pt.x + 56.0f, zenith_pt.y - 10.0f),
                              solid(dc, rgba(244, 218, 184, 0.76f * a * hdr_a)).Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_CENTER);
    }

    for (size_t ei = 0; ei < st.dag_edges.size(); ++ei) {
        const auto& e = st.dag_edges[ei];
        auto fb = idx.find(e.to);
        if (fb == idx.end()) continue;
        auto fa = idx.find(e.from);
        if (!e.is_hub_link && fa == idx.end()) continue;

        float trace_u = 1.0f;
        if (st.intro_active) {
            float et0 = 0.60f + 0.18f * (static_cast<float>(ei) / edge_denom);
            trace_u = sstep(et0, et0 + 0.18f, ip);
            if (trace_u <= 0.01f) continue;
        }
        bool related = (hovered_i >= 0) &&
            ((!e.is_hub_link && static_cast<int>(fa->second) == hovered_i) || static_cast<int>(fb->second) == hovered_i);
        float edge_mul = (hovered_i < 0) ? 1.0f : (related ? 1.65f : 0.34f);

        D2D1_POINT_2F pa = e.is_hub_link ? zenith_pt : pos[fa->second];
        D2D1_POINT_2F pb = pos[fb->second];
        float lift = e.is_hub_link ? 18.0f : (34.0f + std::abs(pb.x - pa.x) * 0.12f);
        D2D1_POINT_2F pc = D2D1::Point2F((pa.x + pb.x) * 0.5f, std::min(pa.y, pb.y) - lift);

        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
        if (FAILED(gpu.d2d_factory()->CreatePathGeometry(&geo))) continue;
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(geo->Open(&sink))) continue;
        if (trace_u >= 0.995f) {
            sink->BeginFigure(pa, D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(pc, pb));
        } else {
            D2D1_POINT_2F c_sub{ pa.x + (pc.x - pa.x) * trace_u, pa.y + (pc.y - pa.y) * trace_u };
            D2D1_POINT_2F b_sub = quad_point(pa, pc, pb, trace_u);
            sink->BeginFigure(pa, D2D1_FIGURE_BEGIN_HOLLOW);
            sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(c_sub, b_sub));
        }
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();

        bool warm_e = e.warm || related;
        D2D1_GRADIENT_STOP hgs[3] = {
            { 0.0f, warm_e ? rgba(244, 210, 174, 0.00f) : rgba(132, 206, 255, 0.00f) },
            { 0.5f, warm_e ? rgba(248, 222, 188, std::min(1.0f, 0.085f * edge_mul) * a) : rgba(154, 218, 255, std::min(1.0f, 0.080f * edge_mul) * a) },
            { 1.0f, warm_e ? rgba(244, 210, 174, 0.00f) : rgba(132, 206, 255, 0.00f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> hsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> hbr;
        dc->CreateGradientStopCollection(hgs, 3, &hsc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pa, pb), hsc.Get(), &hbr);
        dc->DrawGeometry(geo.Get(), hbr.Get(), related ? 4.2f : 2.8f, e.dashed ? dash.Get() : nullptr);

        D2D1_GRADIENT_STOP gs[3] = {
            { 0.0f, warm_e ? rgba(244, 214, 182, 0.01f) : rgba(150, 214, 255, 0.01f) },
            { 0.5f, warm_e ? rgba(254, 240, 220, std::min(1.0f, 0.44f * edge_mul) * a) : rgba(226, 246, 255, std::min(1.0f, 0.40f * edge_mul) * a) },
            { 1.0f, warm_e ? rgba(244, 214, 182, 0.01f) : rgba(150, 214, 255, 0.01f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
        dc->CreateGradientStopCollection(gs, 3, &sc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pa, pb), sc.Get(), &br);
        dc->DrawGeometry(geo.Get(), br.Get(), related ? 0.90f : 0.55f, e.dashed ? dash.Get() : nullptr);

        if (st.intro_active && trace_u < 0.99f) {
            D2D1_POINT_2F tip = quad_point(pa, pc, pb, trace_u);
            draw_airy_star(dc, tip.x, tip.y, 3.0f, warm_e, a * 0.96f);
        } else if (!e.dashed) {
            float s = std::fmod(t * 0.14f + static_cast<float>(ei) * 0.37f, 1.0f);
            for (int tr = 0; tr < 4; ++tr) {
                float ss = std::max(0.0f, s - tr * 0.015f);
                D2D1_POINT_2F ph = quad_point(pa, pc, pb, ss);
                if (tr == 0) {
                    draw_radial_glow(dc, ph.x, ph.y, 7.5f, warm_e ? rgba(255, 236, 210, 0.54f * std::min(1.0f, edge_mul) * a) : rgba(206, 240, 255, 0.54f * std::min(1.0f, edge_mul) * a));
                    dc->FillEllipse(D2D1::Ellipse(ph, 1.15f, 1.15f), solid(dc, rgba(255, 255, 255, 0.94f * std::min(1.0f, edge_mul) * a)).Get());
                } else {
                    float rr = std::max(0.45f, 0.95f - tr * 0.20f);
                    dc->FillEllipse(D2D1::Ellipse(ph, rr, rr),
                        solid(dc, warm_e ? rgba(248, 224, 192, (0.36f - tr * 0.09f) * std::min(1.0f, edge_mul) * a) : rgba(186, 232, 255, (0.36f - tr * 0.09f) * std::min(1.0f, edge_mul) * a)).Get());
                }
            }
        }
    }

    const float node_denom = static_cast<float>(std::max<size_t>(1, n - 1));
    for (size_t i = 0; i < n; ++i) {
        const auto& nd = st.dag_nodes[i];
        D2D1_POINT_2F p = pos[i];
        float lbl_u = 1.0f;
        if (st.intro_active) {
            float frac = std::clamp((p.x - W * 0.10f) / std::max(1.0f, W * 0.80f), 0.0f, 1.0f);
            float t0 = 0.53f + 0.24f * (0.65f * frac + 0.35f * (static_cast<float>(i) / node_denom));
            lbl_u = sstep(t0 + 0.06f, t0 + 0.20f, ip);
            if (lbl_u <= 0.01f) continue;
        }
        bool hov = (static_cast<int>(i) == hovered_i);
        bool running = (nd.status == "in_progress" || nd.status == "running");
        bool warm = orbit_status_warm(nd.status) || nd.mode == "warm";
        bool locked = (nd.mode == "locked" || nd.status == "locked");
        float node_a = ((hovered_i < 0 || hov) ? 1.0f : 0.72f) * lbl_u;
        float lift = (1.0f - lbl_u) * 6.0f;

        auto tit = st.threads.find(nd.id);
        icons::VendorKind vk = (tit != st.threads.end())
            ? icons::resolve_vendor(tit->second.platform, tit->second.short_eng)
            : icons::VendorKind::Agy;

        if (nd.binary) {
            D2D1::Matrix3x2F prev;
            dc->GetTransform(&prev);
            dc->SetTransform(D2D1::Matrix3x2F::Rotation(-22.0f, p) * prev);
            D2D1_GRADIENT_STOP rgs[3] = {
                { 0.0f, rgba(132, 210, 255, 0.06f * node_a * a) },
                { 0.5f, rgba(246, 224, 196, 0.34f * node_a * a) },
                { 1.0f, rgba(132, 210, 255, 0.08f * node_a * a) }
            };
            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> rsc;
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> rbr;
            dc->CreateGradientStopCollection(rgs, 3, &rsc);
            dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ p.x - 16.0f, p.y }, { p.x + 16.0f, p.y }), rsc.Get(), &rbr);
            dc->DrawEllipse(D2D1::Ellipse(p, 15.0f, 6.0f), rbr.Get(), 0.60f);
            dc->SetTransform(prev);
        }

        std::wstring tag_line = utf8_w(nd.code) + L" · " + orbit_status_label(nd.status);
        if (nd.binary) tag_line += L" ⇄";
        float tag_w = gpu.measure_tracked_width(tag_line, f.mono_xs.Get(), 0.04f);
        float row1_x0 = p.x - (tag_w + 19.0f) * 0.5f;
        icons::draw_vendor_astrolabe(dc, vk, row1_x0 + 7.0f, p.y + 27.0f + lift, 15.0f, warm && !running, locked, 0.98f * node_a * a);
        gpu.draw_tracked_text(tag_line, f.mono_xs.Get(),
                              D2D1::RectF(row1_x0 + 18.0f, p.y + 20.5f + lift, row1_x0 + 22.0f + tag_w + 8.0f, p.y + 35.0f + lift),
                              solid(dc, running ? rgba(168, 226, 255, 0.94f * node_a * a)
                                                : (warm ? rgba(244, 216, 184, 0.88f * node_a * a)
                                                        : rgba(164, 206, 240, 0.72f * node_a * a))).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, lbl_u > 0.98f, true);

        std::string clean_lbl = clean_orbit_title(nd.full_title.empty() ? nd.label : nd.full_title);
        gpu.draw_tracked_text(utf8_w(clean_lbl), f.serif_small.Get(),
                              D2D1::RectF(p.x - 112.0f, p.y + 38.0f + lift, p.x + 112.0f, p.y + 56.0f + lift),
                              solid(dc, rgba(242, 248, 255, (locked ? 0.56f : (hov ? 1.0f : 0.90f)) * node_a * a)).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_CENTER, !st.intro_active, true);

        if (!st.intro_active) {
            add_hit(st, D2D1::RectF(p.x - 86.0f, p.y - 26.0f, p.x + 86.0f, p.y + 56.0f), HitKind::OrbitNode, nd.id);
        }
    }

    if (hovered_i >= 0) {
        const auto& hd = st.dag_nodes[static_cast<size_t>(hovered_i)];
        float rx1 = W - 44.0f, rx0 = std::max(W * 0.44f, rx1 - 540.0f);
        gpu.draw_tracked_text(utf8_w(hd.code + " · " + (hd.full_title.empty() ? hd.label : hd.full_title)), f.serif_sec.Get(),
                              D2D1::RectF(rx0, 66.0f, rx1, 90.0f),
                              solid(dc, rgba(248, 252, 255, 0.96f * a)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING, true, true);
        draw_horiz_fade_line(dc, rx0 + 80.0f, rx1, 94.0f, rgba(244, 214, 182, 0.56f * a), 0.8f);
        gpu.draw_tracked_text(L"轻触星体即刻潜入对应席位对话 →", f.serif_micro.Get(),
                              D2D1::RectF(rx0, 98.0f, rx1, 116.0f),
                              solid(dc, rgba(244, 214, 182, 0.84f * a)).Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_TRAILING, true);
    }
}

} // namespace shuji
