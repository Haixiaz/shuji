// Module A-2: Lower Glowing Blue Planet Frameless Concentric Star-Rails (Cleanroom, <= 295L, UTF-8 LF)
// ZERO rectangular chips, ZERO dark plastic bricks blocking the planet, ZERO neon green/purple.
#include "ui_chrome.hpp"
#include "ui_celestial_mandate.hpp"
#include "ui_draw_util.hpp"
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

std::vector<std::string> split_execs(const std::string& raw) {
    std::vector<std::string> out;
    std::string cur;
    auto push = [&]() {
        while (!cur.empty() && (cur.front() == ' ' || cur.front() == '\t')) cur.erase(cur.begin());
        while (!cur.empty() && (cur.back() == ' ' || cur.back() == '\t')) cur.pop_back();
        if (!cur.empty() && std::find(out.begin(), out.end(), cur) == out.end()) out.push_back(cur);
        cur.clear();
    };
    for (char c : raw) {
        if (c == '+' || c == '/' || c == ',') { push(); continue; }
        cur.push_back(c);
    }
    push();
    if (out.empty()) out.push_back("待接单");
    if (out.size() > 2) out.resize(2);
    return out;
}

std::string short_actor(const std::string& raw) {
    std::string s = mandate::alias_seat_zh(raw.empty() ? "待派发" : raw);
    auto cut = s.find_first_of("/(");
    if (cut != std::string::npos && cut >= 3) s = s.substr(0, cut);
    return clip_utf8(s, 8);
}

void draw_text_glare_veil(ID2D1DeviceContext2* dc, float cx, float cy, float rx, float ry, float strength = 0.42f) {
    D2D1_GRADIENT_STOP gs[3] = {
        { 0.00f, rgba(2, 8, 20, strength) },
        { 0.55f, rgba(2, 8, 20, strength * 0.45f) },
        { 1.00f, rgba(2, 8, 20, 0.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({ cx, cy }, { 0, 0 }, rx, ry), sc.Get(), &br))) {
        dc->FillEllipse(D2D1::Ellipse({ cx, cy }, rx, ry), br.Get());
    }
}

void draw_concentric_guide_arc(ID2D1Factory3* fac, ID2D1DeviceContext2* dc,
                               float x0, float x1, float cx, float y_apex, float drop,
                               D2D1_COLOR_F mid_col, float stroke_w) {
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(fac->CreatePathGeometry(&geo)) || FAILED(geo->Open(&sink))) return;
    sink->BeginFigure({ x0, y_apex + drop }, D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment({ cx, y_apex - drop }, { x1, y_apex + drop }));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();

    D2D1_GRADIENT_STOP gs[3] = {
        { 0.0f, D2D1::ColorF(mid_col.r, mid_col.g, mid_col.b, 0.0f) },
        { 0.5f, mid_col },
        { 1.0f, D2D1::ColorF(mid_col.r, mid_col.g, mid_col.b, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ x0, y_apex }, { x1, y_apex }), sc.Get(), &br))) {
        dc->DrawGeometry(geo.Get(), br.Get(), stroke_w);
    }
}

} // namespace

void StudioChrome::render_orbit_planet_holo(
    GpuRenderer& gpu, StudioState& st, D2D1_RECT_F bounds,
    const mandate::MandateTask& task, float t) {
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();
    if (!dc || !fac) return;

    const float W = bounds.right - bounds.left;
    const float H = bounds.bottom - bounds.top;
    if (W < 340.0f || H < 150.0f) return;

    auto& u = st.ov.ultra;
    u.holo_hits.clear();
    dc->PushAxisAlignedClip(bounds, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);

    const float cx = (bounds.left + bounds.right) * 0.5f;
    const float pulse = 0.76f + 0.24f * std::sin(t * 2.6f);

    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dash_st;
    float dp[2] = { 2.6f, 4.4f };
    fac->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                           D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f), dp, 2, &dash_st);

    const float y_pipe_apex = bounds.top + std::max(34.0f, H * 0.115f);
    const float y_route_apex = bounds.top + std::max(178.0f, H * 0.560f);
    const float drop_pipe = std::min(34.0f, H * 0.095f);
    const float drop_route = std::min(38.0f, H * 0.105f);

    draw_concentric_guide_arc(fac, dc, bounds.left + 8.0f, bounds.right - 8.0f, cx, y_pipe_apex, drop_pipe,
                              rgba(244, 214, 174, 0.15f), 0.75f);
    draw_concentric_guide_arc(fac, dc, bounds.left + 8.0f, bounds.right - 8.0f, cx, y_route_apex, drop_route,
                              rgba(182, 210, 238, 0.17f), 0.75f);

    // 1. Upper Limb Star-Rail: Task Pipeline (0 boxes!)
    std::vector<std::string> stages = task.stages;
    if (stages.empty()) stages = { "需求拆卡", "编码实装", "异席核验", "封签归档" };
    const int n_st = static_cast<int>(stages.size());
    const bool done_all = !task.checkbox_locked || task.route_health == "completed_verified";
    const int cur_idx = mandate::resolve_pipeline_stage_index(stages, task.pipeline_stage, task.overall_pct, done_all);

    std::string pipe_lbl = "任务流水线 · " + (task.profile_zh.empty() ? mandate::profile_label_zh(task.profile_id) : task.profile_zh);
    gpu.draw_tracked_text(utf8_w(pipe_lbl), f.serif_micro.Get(),
                          D2D1::RectF(bounds.left + 20.0f, y_pipe_apex - 30.0f, bounds.right - 20.0f, y_pipe_apex - 13.0f),
                          solid(dc, rgba(196, 218, 240, 0.54f)).Get(), 0.12f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);

    const float st_lbl_w = std::clamp((W - 28.0f) / static_cast<float>(std::max(n_st, 1)) - 8.0f, 80.0f, 152.0f);
    const float pipe_pad = std::max(st_lbl_w * 0.5f + 6.0f, W * 0.072f);
    const float pipe_x0 = bounds.left + pipe_pad;
    const float pipe_x1 = bounds.right - pipe_pad;
    const float pipe_span = std::max(140.0f, pipe_x1 - pipe_x0);
    std::vector<D2D1_POINT_2F> st_pts(static_cast<size_t>(n_st));
    for (int i = 0; i < n_st; ++i) {
        float frac = (n_st > 1) ? (static_cast<float>(i) / static_cast<float>(n_st - 1)) : 0.5f;
        float su = frac * 2.0f - 1.0f;
        st_pts[static_cast<size_t>(i)] = D2D1::Point2F(pipe_x0 + frac * pipe_span, y_pipe_apex + drop_pipe * (su * su));
    }

    for (int i = 0; i + 1 < n_st; ++i) {
        bool reached = done_all || (cur_idx > i);
        bool active_leg = !done_all && (i == cur_idx - 1 || i == cur_idx);
        D2D1_POINT_2F pa = st_pts[static_cast<size_t>(i)], pb = st_pts[static_cast<size_t>(i + 1)];
        D2D1_POINT_2F pc{ (pa.x + pb.x) * 0.5f, (pa.y + pb.y) * 0.5f - 6.0f };
        float photon = (reached || active_leg) ? std::fmod(t * 0.24f + static_cast<float>(i) * 0.21f, 1.0f) : -1.0f;
        draw_bezier_star_filament(fac, dc, pa, pc, pb, reached || active_leg, false,
                                  reached ? 0.92f : (active_leg ? 0.85f : 0.42f),
                                  reached ? 0.95f : 0.75f, (!reached && !active_leg) ? dash_st.Get() : nullptr, photon);
    }

    for (int i = 0; i < n_st; ++i) {
        const auto pt = st_pts[static_cast<size_t>(i)];
        const bool reached = done_all || (cur_idx >= 0 && i < cur_idx);
        const bool current = !done_all && (i == cur_idx);
        const std::string hid = "HOLO-STAGE-" + std::to_string(i + 1);
        const bool hov = (u.hovered_holo_id == hid);

        if (current || hov) {
            draw_tilted_orbit_ring(dc, pt.x, pt.y, 13.0f, 5.0f, kChampagne(0.56f * pulse), 0.75f);
        }
        float r_star = current ? (5.4f * pulse) : (hov ? 5.2f : (reached ? 4.2f : 3.1f));
        draw_cross_star(dc, pt.x, pt.y, r_star, reached || current, false, (reached || current || hov) ? 0.96f : 0.54f);

        draw_text_glare_veil(dc, pt.x, pt.y + 26.0f, st_lbl_w * 0.50f, 22.0f, 0.58f);
        char l1[48]{};
        std::snprintf(l1, sizeof(l1), "%02d · %s", i + 1, reached ? "已完成" : (current ? "进行中" : "待推进"));
        std::wstring wl1 = utf8_w(l1);
        std::wstring wl2 = utf8_w(clip_utf8(stages[static_cast<size_t>(i)], 10));
        D2D1_RECT_F r1 = D2D1::RectF(pt.x - st_lbl_w * 0.5f, pt.y + 11.0f, pt.x + st_lbl_w * 0.5f, pt.y + 25.0f);
        D2D1_RECT_F r2 = D2D1::RectF(pt.x - st_lbl_w * 0.5f, pt.y + 25.0f, pt.x + st_lbl_w * 0.5f, pt.y + 42.0f);
        gpu.draw_tracked_text(wl1, f.mono_xs.Get(), D2D1::RectF(r1.left, r1.top + 1.0f, r1.right, r1.bottom + 1.0f),
                              solid(dc, rgba(2, 8, 20, 0.72f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
        gpu.draw_tracked_text(wl1, f.mono_xs.Get(), r1,
                              solid(dc, current ? kChampagneBright(0.98f) : (reached ? kChampagne(0.84f) : kMist(0.66f))).Get(),
                              0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
        gpu.draw_tracked_text(wl2, f.serif_micro.Get(), D2D1::RectF(r2.left, r2.top + 1.0f, r2.right, r2.bottom + 1.0f),
                              solid(dc, rgba(2, 8, 20, 0.78f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
        gpu.draw_tracked_text(wl2, f.serif_micro.Get(), r2,
                              solid(dc, (current || reached || hov) ? kPearl(0.98f) : kGlacier(0.76f)).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);

        D2D1_RECT_F hrc = D2D1::RectF(pt.x - st_lbl_w * 0.48f, pt.y - 12.0f, pt.x + st_lbl_w * 0.48f, pt.y + 44.0f);
        u.holo_hits.push_back({ hrc, hid, "pipe_stage",
                                std::string(l1) + " · " + stages[static_cast<size_t>(i)] + "（点击定位执行席）",
                                task.actual_executor.empty() ? task.dispatched_to : task.actual_executor, task.mandate_id });
    }

    // 2. Lower Ocean Star-Rail: Causal Routing (0 boxes!)
    gpu.draw_tracked_text(L"因果路由 · 席位航迹", f.serif_micro.Get(),
                          D2D1::RectF(bounds.left + 20.0f, y_route_apex - 30.0f, bounds.right - 20.0f, y_route_apex - 13.0f),
                          solid(dc, rgba(196, 218, 240, 0.50f)).Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);

    const bool is_stall = (task.route_health == "stalled_timeout" || task.route_health == "paused_network");
    const bool is_rework = (task.route_health == "reopened_kickback" && task.rework_active);
    const bool is_err = (task.route_health == "blocked_gate" || (task.route_health == "reopened_kickback" && !task.rework_active));
    const bool is_prod = (task.route_health == "awaiting_producer_signoff");

    auto execs = split_execs(task.actual_executor);
    std::string exec_short = short_actor(execs[0]);
    if (execs.size() > 1) exec_short += " / " + short_actor(execs[1]);

    struct RailNode { const char* id; std::string top_l; std::string bot_l; std::string actor; bool warm; bool alert; bool focus; };
    std::string dcode = task.parent_d_id.empty() ? task.mandate_id : task.parent_d_id;
    RailNode rnodes[6] = {
        { "HOLO-R0", "指令源 · " + dcode, "主理人指令", "主理人", true, false, false },
        { "HOLO-R1", "流程编译", task.profile_zh.empty() ? mandate::profile_label_zh(task.profile_id) : task.profile_zh, "架构主控席", false, false, false },
        { "HOLO-R2", "派发席位", short_actor(task.dispatched_to), task.dispatched_to, false, false, false },
        { "HOLO-R3", execs.size() > 1 ? "并行实执" : "实执分支", clip_utf8(exec_short, 10), execs[0], !is_stall && !is_err, is_stall || is_err, !done_all && !is_prod },
        { "HOLO-R4", "异席核验", is_prod ? "须主理人拍板" : "五问硬校验", "独立复核席", is_prod || done_all, is_err, is_prod },
        { "HOLO-R5", "落盘目标", task.final_destination.empty() ? "真源锚定" : task.final_destination, task.actual_executor, done_all, false, done_all }
    };

    const float r_lbl_w = std::clamp((W - 28.0f) / 6.0f - 6.0f, 82.0f, 156.0f);
    const float r_pad = std::max(r_lbl_w * 0.5f + 6.0f, W * 0.072f);
    const float r_x0 = bounds.left + r_pad;
    const float r_x1 = bounds.right - r_pad;
    const float r_span = std::max(200.0f, r_x1 - r_x0);
    D2D1_POINT_2F rpts[6]{};
    for (int i = 0; i < 6; ++i) {
        float frac = static_cast<float>(i) / 5.0f;
        float su = frac * 2.0f - 1.0f;
        rpts[i] = D2D1::Point2F(r_x0 + frac * r_span, y_route_apex + drop_route * (su * su));
    }

    for (int i = 0; i < 5; ++i) {
        bool dashed = (i == 4 && !done_all) || (i == 3 && is_stall);
        D2D1_POINT_2F pc{ (rpts[i].x + rpts[i + 1].x) * 0.5f, (rpts[i].y + rpts[i + 1].y) * 0.5f - 7.0f };
        bool warm_seg = (i == 0) || (i >= 3 && (is_prod || done_all));
        bool alert_seg = (i >= 3) && (is_err || is_stall);
        float photon = (!is_stall && !dashed) ? std::fmod(t * 0.18f + static_cast<float>(i) * 0.19f, 1.0f) : -1.0f;
        draw_bezier_star_filament(fac, dc, rpts[i], pc, rpts[i + 1], warm_seg, alert_seg,
                                  dashed ? 0.50f : 0.84f, dashed ? 0.70f : 0.88f,
                                  dashed ? dash_st.Get() : nullptr, photon);
    }

    if (is_rework || is_err) {
        D2D1_POINT_2F p_from{ rpts[4].x, rpts[4].y + 46.0f };
        D2D1_POINT_2F p_to{ rpts[3].x, rpts[3].y + 46.0f };
        D2D1_POINT_2F p_mid{ (p_from.x + p_to.x) * 0.5f, p_from.y + 16.0f };
        draw_bezier_star_filament(fac, dc, p_from, p_mid, p_to, is_rework, !is_rework, 0.82f, 0.80f, dash_st.Get(), std::fmod(t * 0.35f, 1.0f));
        gpu.draw_tracked_text(is_rework ? L"↩ 返修回流" : L"↩ 退回重铸", f.serif_micro.Get(),
                              D2D1::RectF(p_to.x - 10.0f, p_mid.y - 2.0f, p_from.x + 10.0f, p_mid.y + 14.0f),
                              solid(dc, is_rework ? kChampagne(0.86f) : kCoralAlert(0.90f)).Get(),
                              0.06f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
    }

    for (int i = 0; i < 6; ++i) {
        const auto& rn = rnodes[i];
        const auto pt = rpts[i];
        const bool hov = (u.hovered_holo_id == rn.id);

        if (rn.focus || hov) {
            draw_tilted_orbit_ring(dc, pt.x, pt.y, 13.0f, 5.0f, rn.alert ? kCoralAlert(0.56f) : kChampagne(0.54f * pulse), 0.75f);
        }
        draw_cross_star(dc, pt.x, pt.y, (rn.focus || hov) ? 5.0f : 3.8f, rn.warm || rn.focus, rn.alert, 0.94f);

        draw_text_glare_veil(dc, pt.x, pt.y + 26.0f, r_lbl_w * 0.48f, 20.0f, 0.42f);
        gpu.draw_tracked_text(utf8_w(rn.top_l), f.mono_xs.Get(),
                              D2D1::RectF(pt.x - r_lbl_w * 0.5f, pt.y + 11.0f, pt.x + r_lbl_w * 0.5f, pt.y + 25.0f),
                              solid(dc, rn.alert ? kCoralAlert(0.92f) : (rn.warm || rn.focus ? kChampagne(0.88f) : kGlacier(0.74f))).Get(),
                              0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
        gpu.draw_tracked_text(utf8_w(rn.bot_l), f.serif_micro.Get(),
                              D2D1::RectF(pt.x - r_lbl_w * 0.5f, pt.y + 25.0f, pt.x + r_lbl_w * 0.5f, pt.y + 42.0f),
                              solid(dc, (rn.focus || hov) ? kChampagneBright(0.98f) : kPearl(0.88f)).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);

        D2D1_RECT_F hrc = D2D1::RectF(pt.x - r_lbl_w * 0.48f, pt.y - 12.0f, pt.x + r_lbl_w * 0.48f, pt.y + 44.0f);
        u.holo_hits.push_back({ hrc, rn.id, "route_node",
                                rn.top_l + " · " + rn.bot_l + "（点击定位对话）", rn.actor, task.mandate_id });
    }

    dc->PopAxisAlignedClip();
}

#else
void StudioChrome::render_orbit_planet_holo(GpuRenderer&, StudioState&, D2D1_RECT_F, const mandate::MandateTask&, float) {}
#endif

} // namespace shuji
