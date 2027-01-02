// Module A-1B: GPU-HDR-Synchronized 3D Celestial Constellation Renderer (Cleanroom, <= 340L, UTF-8 LF)
// Consumes the exact same compute_orbit_hdr_constellation() coordinates as D3D11 Linear HDR stars (0.0px lock).
#include "ui_chrome.hpp"
#include "ui_celestial_mandate.hpp"
#include "ui_orbit_hdr_layout.hpp"
#include "ui_draw_util.hpp"
#include "vendor_icons.hpp"
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "../mandate_core/mandate_db.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace shuji {

#ifdef SHUJI_ENABLE_MANDATE_TAB
using namespace uidraw;
using namespace celestial;

namespace {

D2D1_POINT_2F eval_quad(D2D1_POINT_2F a, D2D1_POINT_2F c, D2D1_POINT_2F b, float u) {
    float inv = 1.0f - u;
    return D2D1::Point2F(inv * inv * a.x + 2.0f * inv * u * c.x + u * u * b.x,
                         inv * inv * a.y + 2.0f * inv * u * c.y + u * u * b.y);
}

void draw_subtle_equator_arcs(ID2D1Factory3* fac, ID2D1DeviceContext2* dc, D2D1_RECT_F rc, float yaw, float pitch) {
    if (!fac || !dc) return;
    const float w = rc.right - rc.left;
    const float h = rc.bottom - rc.top;
    const float cx = (rc.left + rc.right) * 0.5f;
    const float shift_x = std::sin(yaw) * w * 0.05f;
    const float bow = std::clamp(pitch * 54.0f, -44.0f, 44.0f);

    struct ArcSpec { float y_frac; float arch; bool warm; float alpha; };
    const ArcSpec specs[2] = {
        { 0.34f, -34.0f + bow * 0.45f, true,  0.052f },
        { 0.68f, -24.0f - bow * 0.35f, false, 0.044f }
    };
    for (const auto& sp : specs) {
        D2D1_POINT_2F pa{ rc.left + w * 0.04f, rc.top + h * sp.y_frac };
        D2D1_POINT_2F pb{ rc.right - w * 0.04f, rc.top + h * sp.y_frac };
        D2D1_POINT_2F pc{ cx + shift_x, rc.top + h * sp.y_frac + sp.arch };
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(fac->CreatePathGeometry(&geo)) || FAILED(geo->Open(&sink))) continue;
        sink->BeginFigure(pa, D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(pc, pb));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();

        D2D1_COLOR_F mid = sp.warm ? rgba(244, 214, 174, sp.alpha) : rgba(182, 210, 238, sp.alpha);
        D2D1_GRADIENT_STOP gs[3] = {
            { 0.0f, D2D1::ColorF(mid.r, mid.g, mid.b, 0.0f) },
            { 0.5f, mid },
            { 1.0f, D2D1::ColorF(mid.r, mid.g, mid.b, 0.0f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pa, pb), sc.Get(), &br))) {
            dc->DrawGeometry(geo.Get(), br.Get(), 0.65f);
        }
    }
}

void draw_selected_star_whisper(GpuRenderer& gpu, D2D1_RECT_F sky_rc, const mandate::MandateSnapshot& snap,
                                mandate_ui::MandateUiState& uis, float cursor_x, float cursor_y) {
    if (uis.selected_event_id.empty()) return;
    const mandate::MandateEvent* ev = nullptr;
    for (const auto& e : snap.active_events) if (e.event_id == uis.selected_event_id) { ev = &e; break; }
    if (!ev) return;
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();

    const float w = std::min(560.0f, std::max(320.0f, (sky_rc.right - sky_rc.left) * 0.62f));
    const float x0 = (sky_rc.left + sky_rc.right - w) * 0.5f;
    const float y1 = sky_rc.bottom - 6.0f;
    const float y0 = y1 - 52.0f;
    D2D1_RECT_F rc = D2D1::RectF(x0, y0, x0 + w, y1);

    D2D1_GRADIENT_STOP gs[3] = {
        { 0.00f, rgba(4, 10, 22, 0.00f) },
        { 0.14f, rgba(4, 10, 22, 0.78f) },
        { 1.00f, rgba(4, 10, 22, 0.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ x0, y0 }, { x0 + w, y0 }), sc.Get(), &br))) {
        dc->FillRectangle(rc, br.Get());
    }
    draw_fade_hline(dc, x0 + 20.0f, x0 + w - 20.0f, y0 + 0.5f, kChampagne(0.32f), 0.75f);
    dc->DrawLine({ x0 + 30.0f, y0 + 10.0f }, { x0 + 30.0f, y1 - 10.0f }, solid(dc, kChampagne(0.56f)).Get(), 1.25f);

    std::string flow = short_event_star_label(*ev) + "  ·  " + mandate::alias_seat_zh(ev->from_actor) + " → " + mandate::alias_seat_zh(ev->to_actor);
    gpu.draw_tracked_text(utf8_w(flow), f.serif_micro.Get(), D2D1::RectF(x0 + 40.0f, y0 + 6.0f, x0 + w - 156.0f, y0 + 23.0f),
                          solid(dc, kChampagneBright(0.96f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);
    gpu.draw_tracked_text(utf8_w(ev->detail_summary), f.body_micro.Get(), D2D1::RectF(x0 + 40.0f, y0 + 25.0f, x0 + w - 34.0f, y1 - 5.0f),
                          solid(dc, kPearl(0.84f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);

    D2D1_RECT_F jrc = D2D1::RectF(x0 + w - 148.0f, y0 + 6.0f, x0 + w - 84.0f, y0 + 23.0f);
    D2D1_RECT_F crc = D2D1::RectF(x0 + w - 80.0f, y0 + 6.0f, x0 + w - 36.0f, y0 + 23.0f);
    D2D1_RECT_F xrc = D2D1::RectF(x0 + w - 32.0f, y0 + 5.0f, x0 + w - 12.0f, y0 + 23.0f);
    gpu.draw_tracked_text(L"定位对话 ↗", f.serif_micro.Get(), jrc,
                          solid(dc, pt_in_rect(cursor_x, cursor_y, jrc) ? kChampagneBright(1.0f) : kChampagne(0.86f)).Get(),
                          0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
    gpu.draw_tracked_text(L"复制编号", f.serif_micro.Get(), crc,
                          solid(dc, pt_in_rect(cursor_x, cursor_y, crc) ? kPearl(0.98f) : kGlacier(0.72f)).Get(),
                          0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
    gpu.draw_tracked_text(L"✕", f.serif_micro.Get(), xrc,
                          solid(dc, pt_in_rect(cursor_x, cursor_y, xrc) ? kPearl(0.98f) : kMist(0.68f)).Get(),
                          0.0f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
    uis.hits.push_back({ jrc, mandate_ui::UiHitKind::NodeHudJump, ev->event_id, 0, false });
    uis.hits.push_back({ crc, mandate_ui::UiHitKind::NodeHudCopy, ev->event_id, 0, false });
    uis.hits.push_back({ xrc, mandate_ui::UiHitKind::NodeHudClose, "", 0, false });
}

void draw_gradient_binary_ring(ID2D1DeviceContext2* dc, D2D1_POINT_2F p, float rx, float ry, bool alert, float alpha) {
    D2D1::Matrix3x2F prev;
    dc->GetTransform(&prev);
    dc->SetTransform(D2D1::Matrix3x2F::Rotation(-22.0f, p) * prev);
    D2D1_GRADIENT_STOP rgs[3] = {
        { 0.0f, alert ? rgba(232, 138, 132, 0.08f * alpha) : rgba(132, 210, 255, 0.08f * alpha) },
        { 0.5f, alert ? rgba(246, 174, 162, 0.56f * alpha) : rgba(246, 224, 196, 0.46f * alpha) },
        { 1.0f, alert ? rgba(232, 138, 132, 0.10f * alpha) : rgba(132, 210, 255, 0.10f * alpha) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> rsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> rbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(rgs, 3, &rsc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ p.x - rx, p.y }, { p.x + rx, p.y }), rsc.Get(), &rbr))) {
        dc->DrawEllipse(D2D1::Ellipse(p, rx, ry), rbr.Get(), 0.72f);
    }
    dc->SetTransform(prev);
}

} // namespace

void StudioChrome::render_orbit_3d_constellation(
    GpuRenderer& gpu, StudioState& st, D2D1_RECT_F sky_rc,
    const mandate::MandateSnapshot& snap, const mandate::MandateTask* /*cur*/,
    mandate_ui::MandateUiState& uis, float t) {
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();
    if (!dc || !fac) return;

    const float win_w = gpu.dip_width();
    const float win_h = gpu.dip_height();
    auto lay = compute_orbit_hdr_constellation(st, snap, uis, win_w, win_h, t);
    if (lay.stars.empty()) return;

    const float a = std::clamp(st.orbit_anim, 0.0f, 1.0f);
    if (a <= 0.01f) return;

    dc->PushAxisAlignedClip(sky_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    draw_subtle_equator_arcs(fac, dc, lay.mesh_rc, lay.yaw, lay.pitch);

    draw_brand_emblem(dc, lay.zenith_pt.x, lay.zenith_pt.y, 11.5f, kViewOrbit, 0.92f * a);
    gpu.draw_tracked_text(L"主控天顶枢轴", f.serif_micro.Get(),
                          D2D1::RectF(lay.zenith_pt.x - 90.0f, lay.zenith_pt.y - 28.0f, lay.zenith_pt.x + 90.0f, lay.zenith_pt.y - 11.0f),
                          solid(dc, rgba(244, 218, 184, 0.82f * a)).Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_CENTER, true);

    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dash_st;
    {
        float dp[2] = { 2.5f, 4.5f };
        fac->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                               D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f), dp, 2, &dash_st);
    }

    for (size_t ei = 0; ei < lay.edges.size(); ++ei) {
        const auto& ed = lay.edges[ei];
        D2D1_POINT_2F pa = ed.from_zenith ? lay.zenith_pt : D2D1::Point2F(lay.stars[ed.a].sx, lay.stars[ed.a].sy);
        D2D1_POINT_2F pb = D2D1::Point2F(lay.stars[ed.b].sx, lay.stars[ed.b].sy);
        bool rel = !uis.hovered_viz_id.empty() &&
                   ((!ed.from_zenith && lay.stars[ed.a].id == uis.hovered_viz_id) || lay.stars[ed.b].id == uis.hovered_viz_id);
        float emul = uis.hovered_viz_id.empty() ? 1.0f : (rel ? 1.55f : 0.42f);
        float lift = ed.from_zenith ? 18.0f : (32.0f + std::abs(pb.x - pa.x) * 0.12f);
        D2D1_POINT_2F pc{ (pa.x + pb.x) * 0.5f, std::min(pa.y, pb.y) - lift };

        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(fac->CreatePathGeometry(&geo)) || FAILED(geo->Open(&sink))) continue;
        sink->BeginFigure(pa, D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(pc, pb));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();

        bool warm_e = ed.warm || rel;
        D2D1_COLOR_F hmid = ed.alert ? rgba(232, 138, 132, 0.10f * emul * a)
                                     : (warm_e ? rgba(248, 222, 188, 0.088f * emul * a) : rgba(154, 218, 255, 0.080f * emul * a));
        D2D1_GRADIENT_STOP hgs[3] = {
            { 0.0f, D2D1::ColorF(hmid.r, hmid.g, hmid.b, 0.0f) },
            { 0.5f, hmid },
            { 1.0f, D2D1::ColorF(hmid.r, hmid.g, hmid.b, 0.0f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> hsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> hbr;
        if (SUCCEEDED(dc->CreateGradientStopCollection(hgs, 3, &hsc)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pa, pb), hsc.Get(), &hbr))) {
            dc->DrawGeometry(geo.Get(), hbr.Get(), rel ? 3.8f : 2.8f, ed.dashed ? dash_st.Get() : nullptr);
        }

        float core_op = ed.from_zenith ? 0.30f : (ed.is_companion ? 0.48f : 0.42f);
        D2D1_COLOR_F cmid = ed.alert ? rgba(238, 152, 144, std::min(1.0f, core_op * emul) * a)
                                     : (warm_e ? rgba(254, 240, 220, std::min(1.0f, core_op * emul) * a)
                                               : rgba(226, 246, 255, std::min(1.0f, core_op * emul) * a));
        D2D1_GRADIENT_STOP gs[3] = {
            { 0.0f, D2D1::ColorF(cmid.r, cmid.g, cmid.b, 0.01f) },
            { 0.5f, cmid },
            { 1.0f, D2D1::ColorF(cmid.r, cmid.g, cmid.b, 0.01f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pa, pb), sc.Get(), &br))) {
            dc->DrawGeometry(geo.Get(), br.Get(), rel ? 0.95f : (ed.from_zenith ? 0.65f : 0.78f), ed.dashed ? dash_st.Get() : nullptr);
        }

        if (!ed.dashed) {
            float u = std::fmod(t * 0.14f + static_cast<float>(ei) * 0.31f, 1.0f);
            for (int tr = 0; tr < 4; ++tr) {
                float uu = std::max(0.0f, u - tr * 0.016f);
                D2D1_POINT_2F ph = eval_quad(pa, pc, pb, uu);
                if (tr == 0) {
                    draw_airy_star(dc, ph.x, ph.y, rel ? 2.5f : 1.9f, warm_e, std::min(1.0f, 0.92f * emul) * a);
                } else {
                    float rr = std::max(0.45f, 0.95f - tr * 0.20f);
                    D2D1_COLOR_F tc = warm_e ? rgba(248, 224, 192, (0.36f - tr * 0.09f) * std::min(1.0f, emul) * a)
                                             : rgba(186, 232, 255, (0.36f - tr * 0.09f) * std::min(1.0f, emul) * a);
                    dc->FillEllipse(D2D1::Ellipse(ph, rr, rr), solid(dc, tc).Get());
                }
            }
        }
    }

    std::vector<size_t> order(lay.stars.size());
    for (size_t i = 0; i < lay.stars.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t l, size_t r) { return lay.stars[l].depth < lay.stars[r].depth; });

    std::vector<D2D1_RECT_F> primary_boxes;
    for (const auto& s : lay.stars) {
        if (s.is_primary) primary_boxes.push_back(D2D1::RectF(s.sx - 92.0f, s.sy + 14.0f, s.sx + 92.0f, s.sy + 56.0f));
    }

    for (size_t idx : order) {
        const auto& s = lay.stars[idx];
        const bool hov = (uis.hovered_viz_id == s.id);
        const float na = (uis.hovered_viz_id.empty() || hov || s.is_focus) ? 1.0f : 0.78f;
        const float alpha = std::clamp((0.76f + 0.24f * s.depth_norm) * na * a, 0.25f, 1.0f);

        if (s.is_primary && (s.is_focus || s.binary || hov)) {
            float rx = (s.is_focus || hov ? 17.5f : 15.0f) * std::clamp(s.persp, 0.86f, 1.18f);
            float ry = (s.is_focus || hov ? 6.8f : 5.8f) * std::clamp(s.persp, 0.86f, 1.18f);
            draw_gradient_binary_ring(dc, { s.sx, s.sy }, rx, ry, s.alert, alpha);
        }

        float core_r = s.is_primary
            ? (s.is_focus || hov ? 5.6f : (s.awaiting_prod ? 4.8f : (3.8f + 1.1f * s.depth_norm)))
            : (s.is_focus || hov ? 4.2f : 3.0f);
        draw_mini_star(dc, s.sx, s.sy, core_r, s.warm || s.is_focus, alpha);

        if (s.is_primary) {
            std::wstring row1 = utf8_w(s.d_code + " · " + s.status_zh);
            float r1w = gpu.measure_tracked_width(row1, f.mono_xs.Get(), 0.03f);
            float r1_total = std::min(r1w + 20.0f, std::max(60.0f, lay.safe_right - lay.safe_left));
            float r1x0 = std::clamp(s.sx - r1_total * 0.5f, lay.safe_left, std::max(lay.safe_left, lay.safe_right - r1_total));
            icons::draw_vendor_astrolabe(dc, s.vendor, r1x0 + 6.5f, s.sy + 23.5f, 14.0f, s.warm && !s.running, false, 0.96f * alpha);
            D2D1_COLOR_F st_col = s.alert ? kCoralAlert(0.95f * alpha)
                                : (s.awaiting_prod || s.warm ? kChampagneBright(0.94f * alpha) : rgba(168, 224, 255, 0.92f * alpha));
            gpu.draw_tracked_text(row1, f.mono_xs.Get(),
                                  D2D1::RectF(r1x0 + 16.0f, s.sy + 17.0f, std::min(lay.safe_right, r1x0 + r1_total + 4.0f), s.sy + 31.0f),
                                  solid(dc, st_col).Get(), 0.03f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);

            float room_half = std::max(44.0f, std::min(s.sx - lay.safe_left, lay.safe_right - s.sx));
            float tw_max = std::min(s.label_half_w, room_half);
            D2D1_COLOR_F tcol = (s.is_focus || hov) ? kPearl(1.0f * a)
                              : (s.warm ? rgba(252, 240, 218, 0.94f * alpha) : rgba(236, 246, 255, 0.88f * alpha));
            gpu.draw_tracked_text(utf8_w(s.title_zh), f.serif_small.Get(),
                                  D2D1::RectF(std::max(lay.safe_left, s.sx - tw_max), s.sy + 33.0f, std::min(lay.safe_right, s.sx + tw_max), s.sy + 52.0f),
                                  solid(dc, tcol).Get(), 0.05f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);

            uis.viz_hits.push_back({ D2D1::RectF(std::max(lay.safe_left, s.sx - tw_max), s.sy - 22.0f, std::min(lay.safe_right, s.sx + tw_max), s.sy + 54.0f),
                                     s.kind, s.id, s.tooltip });
        } else {
            std::wstring wl = utf8_w(s.title_zh);
            float lw = std::clamp(gpu.measure_tracked_width(wl, f.serif_micro.Get(), 0.04f) + 10.0f, 44.0f, 128.0f);
            float lx0 = std::clamp(s.sx - lw * 0.5f, lay.safe_left, std::max(lay.safe_left, lay.safe_right - lw));
            D2D1_RECT_F lrc = D2D1::RectF(lx0, s.sy + 11.0f, std::min(lay.safe_right, lx0 + lw), s.sy + 27.0f);
            bool blocked = false;
            if (!hov && !s.is_focus) {
                for (const auto& pb : primary_boxes) {
                    if (!(lrc.right + 4.0f < pb.left || lrc.left - 4.0f > pb.right || lrc.bottom + 2.0f < pb.top || lrc.top - 2.0f > pb.bottom)) {
                        blocked = true; break;
                    }
                }
            }
            if (!blocked) {
                D2D1_COLOR_F cc = s.alert ? kCoralAlert(0.94f * alpha)
                                : (s.warm ? kChampagne(0.88f * alpha) : kGlacier(0.82f * alpha));
                gpu.draw_tracked_text(wl, f.serif_micro.Get(), lrc, solid(dc, cc).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
            }
            uis.viz_hits.push_back({ D2D1::RectF(s.sx - 20.0f, s.sy - 16.0f, s.sx + 20.0f, s.sy + 28.0f),
                                     s.kind, s.id, s.tooltip });
        }
    }

    draw_selected_star_whisper(gpu, sky_rc, snap, uis, st.cursor_x, st.cursor_y);
    dc->PopAxisAlignedClip();
}

#else
void StudioChrome::render_orbit_3d_constellation(
    GpuRenderer&, StudioState&, D2D1_RECT_F, const mandate::MandateSnapshot&,
    const mandate::MandateTask*, mandate_ui::MandateUiState&, float) {}
#endif

} // namespace shuji
