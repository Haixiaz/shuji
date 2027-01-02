// Module D: Observatory Orbit Haute-Horlogerie 36-Tick Astrolabe & Dual-Track Stream (Cleanroom, <= 485L, UTF-8 LF)
// Expanded +14% diameter, >=22.5px same-side label vertical relaxation, 0.75px antique-gold bent leaders.
#include "ui_chrome.hpp"
#include "ui_celestial_mandate.hpp"
#include "ui_orbit_hdr_layout.hpp"
#include "ui_draw_util.hpp"
#include "vendor_icons.hpp"
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "../mandate_core/mandate_db.hpp"
#include "../mandate_ui/mandate_board_view.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace shuji {

#ifdef SHUJI_ENABLE_MANDATE_TAB
using namespace uidraw;
using namespace celestial;

namespace {

mandate::MandatePartition obs_part_from_idx(int idx) {
    switch (idx) {
    case 1: return mandate::MandatePartition::EngineCore;
    case 2: return mandate::MandatePartition::NativeUi;
    case 3: return mandate::MandatePartition::Toolchain;
    case 4: return mandate::MandatePartition::DocsRelease;
    default: return mandate::MandatePartition::All;
    }
}

std::string pick_two_char_tag(const mandate::MandateTask& tk) {
    std::string hay = tk.title + " " + tk.mandate_id;
    const std::pair<const char*, const char*> cues[] = {
        { "星座", "星座" }, { "HDR", "光辉" }, { "管道", "管道" }, { "星盘", "星盘" }, { "双语", "双语" },
        { "ConPTY", "终端" }, { "棘轮", "门禁" }, { "视口", "视口" }, { "手册", "手册" }, { "加密", "加密" },
        { "接力", "接力" }, { "浮层", "快览" }, { "便携", "便携" }, { "插件", "插件" }, { "火焰", "性能" },
        { "WAL", "并发" }, { "许可", "许可" }, { "星轨", "星轨" }, { "引擎", "引擎" }, { "界面", "界面" }
    };
    for (const auto& kv : cues) if (hay.find(kv.first) != std::string::npos) return kv.second;
    std::wstring wt = utf8_to_wide(clean_title_zh(tk.title));
    size_t sep = wt.find(L'：'); if (sep == std::wstring::npos) sep = wt.find(L':');
    size_t pos = (sep != std::wstring::npos && sep + 1 < wt.size()) ? (sep + 1) : 0;
    std::wstring picked;
    for (size_t k = pos; k < wt.size() && picked.size() < 2; ++k) {
        if (wt[k] >= 0x4E00 && wt[k] <= 0x9FFF) picked.push_back(wt[k]);
    }
    if (!picked.empty()) return wide_to_utf8(picked);
    return tk.mandate_id.size() > 4 ? tk.mandate_id.substr(tk.mandate_id.size() - 2) : "星";
}

D2D1_POINT_2F quad_eval2(D2D1_POINT_2F a, D2D1_POINT_2F c, D2D1_POINT_2F b, float u) {
    float inv = 1.0f - u;
    return D2D1::Point2F(inv * inv * a.x + 2.0f * inv * u * c.x + u * u * b.x,
                         inv * inv * a.y + 2.0f * inv * u * c.y + u * u * b.y);
}

} // namespace

bool StudioChrome::render_lens_orbit_mandate(
    GpuRenderer& gpu, StudioState& st, float pad_l, float pad_r, float& y, float t) {
    if (!mandate_view_) return false;
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();
    if (!dc || !fac) return false;

    const float cw = pad_r - pad_l;
    const auto& snap = mandate_view_->snapshot();
    auto& uis = mandate_view_->ui_state_mut();
    auto& u = st.ov.ultra;
    const std::string prev_hov_id = u.obs_hovered_mandate_id;
    u.obs_hovered_mandate_id.clear();

    std::vector<const mandate::MandateTask*> ring_tasks;
    for (const auto& tk : snap.tasks) {
        if (!tk.is_archived && tk.route_health != "deferred_backlog") ring_tasks.push_back(&tk);
    }
    std::stable_sort(ring_tasks.begin(), ring_tasks.end(), [](const mandate::MandateTask* a, const mandate::MandateTask* b) {
        auto score = [](const mandate::MandateTask& x) {
            if (x.route_health == "awaiting_producer_signoff") return 0;
            if (x.rework_active || mandate::is_true_alert_task(x)) return 1;
            if (x.route_health == "flowing") return 2;
            return 3;
        };
        int sa = score(*a), sb = score(*b);
        return (sa != sb) ? (sa < sb) : (a->last_heartbeat_ms > b->last_heartbeat_ms);
    });

    wchar_t tag[64]{};
    swprintf_s(tag, L"%zu 在途 · r%lld", ring_tasks.size(), static_cast<long long>(snap.revision));
    gpu.draw_tracked_text(L"在途星轨因果拓扑", f.serif_sec.Get(), D2D1::RectF(pad_l, y, pad_r - 110.0f, y + 22.0f),
                          solid(dc, kPearl(0.94f)).Get(), 0.14f);
    gpu.draw_tracked_text(tag, f.mono_xs.Get(), D2D1::RectF(pad_r - 112.0f, y + 3.0f, pad_r, y + 20.0f),
                          solid(dc, kMist(0.76f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    y += 23.0f;

    gpu.draw_tracked_text(L"实线: 因果流转 · 虚线: 枢轴统辖", f.mono_xs.Get(),
                          D2D1::RectF(pad_l, y, pad_r - 82.0f, y + 14.0f),
                          solid(dc, rgba(158, 198, 232, 0.56f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    gpu.draw_tracked_text(L"点星入轨 ↗", f.mono_xs.Get(),
                          D2D1::RectF(pad_r - 82.0f, y, pad_r, y + 14.0f),
                          solid(dc, rgba(244, 214, 182, 0.64f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
    y += 16.0f;

    {
        const float oy = y;
        const float cx = pad_l + cw * 0.5f;
        const float cy = oy + 128.0f;
        const float rx_out = std::min(115.0f, cw * 0.352f);
        const float ry_out = 88.5f;
        const float rx_in = rx_out * 0.62f;
        const float ry_in = ry_out * 0.62f;

        auto draw_lens_ring = [&](float rx, float ry, bool warm, float peak_op, float sw) {
            D2D1_GRADIENT_STOP rgs[3] = {
                { 0.0f, warm ? rgba(244, 214, 182, 0.045f) : rgba(142, 210, 255, 0.050f) },
                { 0.5f, warm ? rgba(250, 226, 192, peak_op) : rgba(204, 236, 255, peak_op) },
                { 1.0f, warm ? rgba(244, 214, 182, 0.055f) : rgba(142, 210, 255, 0.060f) }
            };
            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> rsc;
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> rbr;
            if (SUCCEEDED(dc->CreateGradientStopCollection(rgs, 3, &rsc)) &&
                SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ cx - rx, cy - ry * 0.4f }, { cx + rx, cy + ry * 0.4f }), rsc.Get(), &rbr))) {
                dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, rx, ry), rbr.Get(), sw);
            }
        };
        draw_lens_ring(rx_out, ry_out, false, 0.34f, 0.82f);
        draw_lens_ring(rx_in, ry_in, true, 0.28f, 0.76f);

        for (int i = 0; i < 36; ++i) {
            float ang = (static_cast<float>(i) / 36.0f) * 6.2831853f;
            bool maj = (i % 9 == 0);
            bool mid = (i % 3 == 0);
            float k = maj ? 0.915f : (mid ? 0.952f : 0.970f);
            D2D1_COLOR_F tc = maj ? rgba(248, 220, 178, 0.62f)
                            : (mid ? rgba(206, 234, 255, 0.32f) : rgba(172, 214, 246, 0.18f));
            dc->DrawLine({ cx + std::cos(ang) * rx_out * k, cy + std::sin(ang) * ry_out * k },
                         { cx + std::cos(ang) * rx_out, cy + std::sin(ang) * ry_out },
                         solid(dc, tc).Get(), maj ? 1.05f : (mid ? 0.65f : 0.52f));
        }

        const size_t n = std::min<size_t>(ring_tasks.size(), 9);
        std::vector<D2D1_POINT_2F> pts(n);
        std::vector<bool> on_inner(n, false);
        std::vector<size_t> inner_idx, outer_idx;
        for (size_t i = 0; i < n; ++i) {
            const auto& tk = *ring_tasks[i];
            bool prio = (tk.route_health == "awaiting_producer_signoff" || tk.rework_active || mandate::is_true_alert_task(tk));
            if (prio && inner_idx.size() < 4 && n >= 5) { on_inner[i] = true; inner_idx.push_back(i); }
            else outer_idx.push_back(i);
        }
        if (inner_idx.empty() && n >= 5) {
            for (size_t k = 0; k < 3; ++k) { on_inner[k] = true; inner_idx.push_back(k); }
            outer_idx.erase(outer_idx.begin(), outer_idx.begin() + 3);
        }
        for (size_t k = 0; k < inner_idx.size(); ++k) {
            float ang = -1.32f + static_cast<float>(k) * (6.2831853f / static_cast<float>(std::max<size_t>(1, inner_idx.size())))
                      + std::sin(static_cast<float>(k) * 2.39996f) * 0.16f;
            pts[inner_idx[k]] = D2D1::Point2F(cx + std::cos(ang) * rx_in, cy + std::sin(ang) * ry_in);
        }
        for (size_t k = 0; k < outer_idx.size(); ++k) {
            float ang = -1.96f + static_cast<float>(k) * (6.2831853f / static_cast<float>(std::max<size_t>(1, outer_idx.size())))
                      + ((k % 2 == 0) ? 0.14f : -0.10f);
            float rm = (k % 2 == 0) ? 0.96f : 0.89f;
            pts[outer_idx[k]] = D2D1::Point2F(cx + std::cos(ang) * rx_out * rm, cy + std::sin(ang) * ry_out * rm);
        }

        Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dash_st;
        float dp[2] = { 2.6f, 3.8f };
        fac->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                               D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f), dp, 2, &dash_st);

        const std::string foc_id = !prev_hov_id.empty() ? prev_hov_id : uis.selected_mandate_id;

        for (size_t i = 0; i < n; ++i) {
            const auto& tk = *ring_tasks[i];
            bool lit = (foc_id == tk.mandate_id);
            float dim = (!foc_id.empty() && !lit) ? 0.56f : 1.0f;
            bool warm = is_warm_task(tk);
            D2D1_POINT_2F p0{ cx, cy }, p1 = pts[i];
            D2D1_POINT_2F pc{ (cx + p1.x) * 0.5f + (p1.y - cy) * 0.15f, (cy + p1.y) * 0.5f - (p1.x - cx) * 0.15f };
            Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(fac->CreatePathGeometry(&geo)) && SUCCEEDED(geo->Open(&sink))) {
                sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddQuadraticBezier({ pc, p1 });
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                D2D1_COLOR_F hc = lit ? rgba(248, 224, 188, 0.66f)
                                      : (warm ? rgba(244, 214, 180, 0.24f * dim) : rgba(154, 206, 248, 0.24f * dim));
                dc->DrawGeometry(geo.Get(), solid(dc, hc).Get(), lit ? 1.05f : 0.70f, dash_st.Get());
            }
        }

        struct AstroArc { size_t a; size_t b; bool warm; float speed; };
        std::vector<AstroArc> arcs;
        std::unordered_map<int, size_t> last_by_part;
        for (size_t i = 0; i < n; ++i) {
            int pk = static_cast<int>(ring_tasks[i]->partition);
            auto it = last_by_part.find(pk);
            if (it != last_by_part.end() && arcs.size() < 6) {
                arcs.push_back({ it->second, i, is_warm_task(*ring_tasks[it->second]) || is_warm_task(*ring_tasks[i]), 0.17f + 0.03f * static_cast<float>(arcs.size()) });
            }
            last_by_part[pk] = i;
        }
        if (arcs.size() < 3 && inner_idx.size() >= 2) {
            for (size_t k = 0; k + 1 < inner_idx.size(); ++k) {
                arcs.push_back({ inner_idx[k], inner_idx[k + 1], true, 0.19f + 0.02f * static_cast<float>(k) });
            }
        }
        for (size_t ai = 0; ai < arcs.size(); ++ai) {
            const auto& ar = arcs[ai];
            D2D1_POINT_2F p0 = pts[ar.a], p1 = pts[ar.b];
            bool lit = (foc_id == ring_tasks[ar.a]->mandate_id || foc_id == ring_tasks[ar.b]->mandate_id);
            float dim = (!foc_id.empty() && !lit) ? 0.52f : 1.0f;
            float mx = (p0.x + p1.x) * 0.5f, my = (p0.y + p1.y) * 0.5f;
            float ox_v = mx - cx, oy_v = my - cy;
            float olen = std::max(1.0f, std::hypot(ox_v, oy_v));
            float bow = (on_inner[ar.a] != on_inner[ar.b]) ? 24.0f : 30.0f;
            D2D1_POINT_2F pc{ mx + (ox_v / olen) * bow, my + (oy_v / olen) * bow };

            Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
            if (SUCCEEDED(fac->CreatePathGeometry(&geo)) && SUCCEEDED(geo->Open(&sink))) {
                sink->BeginFigure(p0, D2D1_FIGURE_BEGIN_HOLLOW);
                sink->AddQuadraticBezier({ pc, p1 });
                sink->EndFigure(D2D1_FIGURE_END_OPEN);
                sink->Close();
                D2D1_GRADIENT_STOP gs[3] = {
                    { 0.0f, ar.warm ? rgba(244, 214, 182, (lit ? 0.72f : 0.40f) * dim) : rgba(148, 214, 255, (lit ? 0.70f : 0.36f) * dim) },
                    { 0.5f, ar.warm ? rgba(255, 248, 236, (lit ? 0.96f : 0.76f) * dim) : rgba(236, 248, 255, (lit ? 0.94f : 0.70f) * dim) },
                    { 1.0f, ar.warm ? rgba(244, 214, 182, (lit ? 0.70f : 0.38f) * dim) : rgba(148, 214, 255, (lit ? 0.68f : 0.36f) * dim) }
                };
                Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
                Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
                if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
                    SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(p0, p1), sc.Get(), &br))) {
                    dc->DrawGeometry(geo.Get(), br.Get(), lit ? 1.35f : 0.95f);
                }
            }
            float u_ph = std::fmod(t * ar.speed * (lit ? 1.35f : 1.0f) + static_cast<float>(ai) * 0.27f, 1.0f);
            for (int tr = 0; tr < 4; ++tr) {
                float uu = std::max(0.0f, u_ph - tr * 0.020f);
                D2D1_POINT_2F qp = quad_eval2(p0, pc, p1, uu);
                if (tr == 0) {
                    draw_airy_star(dc, qp.x, qp.y, lit ? 2.35f : 1.85f, ar.warm, 0.92f * dim);
                } else {
                    float rr = std::max(0.45f, 1.0f - tr * 0.18f);
                    D2D1_COLOR_F tc = ar.warm ? rgba(255, 236, 210, (0.38f - tr * 0.09f) * dim)
                                              : rgba(196, 236, 255, (0.36f - tr * 0.09f) * dim);
                    dc->FillEllipse(D2D1::Ellipse(qp, rr, rr), solid(dc, tc).Get());
                }
            }
        }

        dc->FillEllipse(D2D1::Ellipse({ cx, cy }, 16.5f, 16.5f), solid(dc, rgba(2, 8, 20, 0.82f)).Get());
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, 16.5f, 16.5f), solid(dc, kChampagne(0.30f)).Get(), 0.65f);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, 20.5f, 20.5f), solid(dc, kChampagne(0.14f)).Get(), 0.48f);
        draw_brand_emblem(dc, cx, cy, 8.6f, kViewOrbit, 0.96f);
        gpu.draw_tracked_text(L"主控枢轴", f.mono_xs.Get(), D2D1::RectF(cx - 42.0f, cy + 16.0f, cx + 42.0f, cy + 29.0f),
                              solid(dc, rgba(182, 216, 246, 0.68f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);

        std::unordered_map<std::string, int> code_freq;
        for (size_t i = 0; i < n; ++i) {
            std::string bc = ring_tasks[i]->parent_d_id.empty() ? ring_tasks[i]->mandate_id : ring_tasks[i]->parent_d_id;
            code_freq[bc]++;
        }
        std::unordered_set<std::string> used_labels;
        struct AstroLbl { size_t i; bool right; float w; float lx; float cy; float ty; std::wstring wcode; };
        std::vector<AstroLbl> lbls;
        lbls.reserve(n);
        std::vector<size_t> left_ids, right_ids;

        for (size_t i = 0; i < n; ++i) {
            const auto& tk = *ring_tasks[i];
            const auto p = pts[i];
            const bool warm = is_warm_task(tk);
            const bool alert = mandate::is_true_alert_task(tk);
            const bool is_sel = (uis.selected_mandate_id == tk.mandate_id);
            const bool is_hov = (prev_hov_id == tk.mandate_id);
            const bool is_run = (tk.route_health == "flowing" || tk.rework_active || tk.bg_task_active);
            const float pulse = 1.0f + 0.055f * std::sin(t * 2.1f + static_cast<float>(i));

            draw_radial_halo(dc, p.x, p.y, (is_hov || is_sel) ? 17.0f : 13.0f,
                             alert ? rgba(238, 144, 136, 0.44f) : (warm ? rgba(250, 222, 180, 0.46f) : rgba(172, 224, 255, 0.40f)), 0.34f);
            float sc = ((is_hov || is_sel) ? 4.6f : (warm ? 3.9f : 3.4f)) * pulse;
            draw_airy_star(dc, p.x, p.y, sc, warm || alert, 1.0f);
            if (is_run || warm || is_sel) {
                D2D1_COLOR_F rcol = alert ? kCoralAlert(0.56f)
                                  : (warm || is_sel ? kChampagne(is_hov || is_sel ? 0.68f : 0.42f)
                                                    : rgba(146, 220, 255, is_hov ? 0.56f : 0.34f));
                dc->DrawEllipse(D2D1::Ellipse(p, 9.0f * pulse, 9.0f * pulse), solid(dc, rcol).Get(), 0.80f);
            }

            std::string base_code = tk.parent_d_id.empty() ? tk.mandate_id : tk.parent_d_id;
            std::string disp_code = base_code + "·" + pick_two_char_tag(tk);
            if (code_freq[base_code] > 1) {
                int dup_n = 2;
                while (used_labels.count(disp_code)) disp_code = base_code + "·" + pick_two_char_tag(tk) + std::to_string(dup_n++);
            }
            used_labels.insert(disp_code);
            std::wstring wcode = utf8_w(disp_code);
            float tw = std::min(82.0f, gpu.measure_tracked_width(wcode, f.mono_xs.Get(), 0.01f) + 4.0f);
            float full_w = tw + 15.0f;
            bool right_side = (p.x >= cx);
            float dy = p.y - cy;
            float lx0 = right_side ? std::min(pad_r - full_w - 1.0f, std::max(p.x + 12.0f, cx + 22.0f))
                                   : std::max(pad_l + 1.0f, std::min(p.x - full_w - 12.0f, cx - 22.0f - full_w));
            bool tight_x = right_side ? (lx0 < p.x + 10.0f) : (lx0 + full_w > p.x - 10.0f);
            float ty = (std::abs(p.x - cx) < 24.0f || tight_x) ? (p.y + ((dy >= 0.0f) ? 18.0f : -18.0f)) : p.y;
            size_t lid = lbls.size();
            lbls.push_back({ i, right_side, full_w, lx0, ty, ty, std::move(wcode) });
            (right_side ? right_ids : left_ids).push_back(lid);
        }

        auto relax_side = [&](std::vector<size_t>& ids) {
            if (ids.empty()) return;
            std::sort(ids.begin(), ids.end(), [&](size_t a, size_t b) { return lbls[a].ty < lbls[b].ty; });
            const float min_gap = 22.5f, y_min = oy + 10.0f, y_max = oy + 244.0f;
            for (size_t id : ids) lbls[id].cy = std::clamp(lbls[id].ty, y_min, y_max);
            for (int iter = 0; iter < 16; ++iter) {
                for (size_t id : ids) {
                    const auto& lb = lbls[id];
                    for (size_t si = 0; si < n; ++si) {
                        if (pts[si].x >= lb.lx - 9.0f && pts[si].x <= lb.lx + lb.w + 9.0f) {
                            float dsy = lbls[id].cy - pts[si].y;
                            if (std::abs(dsy) < 13.5f) {
                                float dir = (std::abs(dsy) < 1.0f) ? ((pts[si].y >= cy) ? 1.0f : -1.0f) : ((dsy >= 0.0f) ? 1.0f : -1.0f);
                                lbls[id].cy = pts[si].y + dir * 14.0f;
                            }
                        }
                    }
                }
                for (size_t k = 1; k < ids.size(); ++k) lbls[ids[k]].cy = std::max(lbls[ids[k]].cy, lbls[ids[k - 1]].cy + min_gap);
                if (lbls[ids.back()].cy > y_max) {
                    lbls[ids.back()].cy = y_max;
                    for (size_t k = ids.size() - 1; k > 0; --k) lbls[ids[k - 1]].cy = std::min(lbls[ids[k - 1]].cy, lbls[ids[k]].cy - min_gap);
                }
                if (lbls[ids.front()].cy < y_min) {
                    lbls[ids.front()].cy = y_min;
                    for (size_t k = 1; k < ids.size(); ++k) lbls[ids[k]].cy = std::max(lbls[ids[k]].cy, lbls[ids[k - 1]].cy + min_gap);
                }
                if (iter < 10) for (size_t id : ids) lbls[id].cy += (lbls[id].ty - lbls[id].cy) * 0.12f;
            }
        };
        relax_side(left_ids);
        relax_side(right_ids);

        for (const auto& lb : lbls) {
            const auto& tk = *ring_tasks[lb.i];
            const auto p = pts[lb.i];
            const bool warm = is_warm_task(tk), alert = mandate::is_true_alert_task(tk);
            const bool is_sel = (uis.selected_mandate_id == tk.mandate_id), is_hov = (prev_hov_id == tk.mandate_id);
            const float ly0 = lb.cy - 7.5f;

            if (std::abs(lb.cy - p.y) > 4.0f) {
                bool side_clear = lb.right ? (lb.lx > p.x + 8.0f) : (lb.lx + lb.w < p.x - 8.0f);
                D2D1_POINT_2F p2 = side_clear
                    ? D2D1::Point2F(lb.right ? (lb.lx - 3.0f) : (lb.lx + lb.w + 3.0f), lb.cy)
                    : D2D1::Point2F(std::clamp(p.x, lb.lx + 8.0f, lb.lx + lb.w - 8.0f), lb.cy + ((p.y < lb.cy) ? -8.0f : 8.0f));
                float vdx = p2.x - p.x, vdy = p2.y - p.y, vlen = std::max(1.0f, std::hypot(vdx, vdy));
                D2D1_POINT_2F p0{ p.x + (vdx / vlen) * 6.2f, p.y + (vdy / vlen) * 6.2f };
                D2D1_POINT_2F p1 = side_clear ? D2D1::Point2F(p0.x + (p2.x - p0.x) * 0.48f, p2.y)
                                              : D2D1::Point2F(p0.x, p0.y + (p2.y - p0.y) * 0.52f);
                auto lbr = solid(dc, kChampagne((is_hov || is_sel) ? 0.80f : 0.48f));
                dc->DrawLine(p0, p1, lbr.Get(), 0.75f);
                dc->DrawLine(p1, p2, lbr.Get(), 0.75f);
                dc->FillEllipse(D2D1::Ellipse(p2, 1.15f, 1.15f), lbr.Get());
            }

            draw_radial_halo(dc, lb.lx + lb.w * 0.5f, lb.cy, lb.w * 0.46f, rgba(2, 8, 20, 0.56f), 0.42f);
            if (is_hov || is_sel) draw_radial_halo(dc, lb.lx + lb.w * 0.5f, lb.cy, lb.w * 0.52f, warm ? rgba(244, 214, 174, 0.16f) : rgba(164, 218, 255, 0.16f), 0.35f);
            icons::draw_vendor_astrolabe(dc, resolve_mandate_vendor(tk), lb.lx + 5.5f, lb.cy, 10.5f, warm, false, 0.96f);
            D2D1_COLOR_F lc = (is_hov || is_sel) ? kChampagneBright(1.0f) : (alert ? kCoralAlert(0.95f) : (warm ? kChampagne(0.94f) : kGlacierBright(0.90f)));
            gpu.draw_tracked_text(lb.wcode, f.mono_xs.Get(), D2D1::RectF(lb.lx + 13.5f, ly0, lb.lx + lb.w + 2.0f, ly0 + 15.0f),
                                  solid(dc, lc).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);

            D2D1_RECT_F hrc = D2D1::RectF(std::min(p.x - 12.0f, lb.lx), std::min(p.y - 12.0f, ly0),
                                          std::max(p.x + 12.0f, lb.lx + lb.w), std::max(p.y + 12.0f, ly0 + 16.0f));
            if (pt_in_rect(st.cursor_x, st.cursor_y, hrc)) u.obs_hovered_mandate_id = tk.mandate_id;
            st.hits.push_back({ hrc, HitKind::ObsMandateOpenOrbit, tk.mandate_id, 0, false, false });
        }
    }

    y += 254.0f;
    draw_fade_hline(dc, pad_l, pad_r, y, rgba(186, 224, 252, 0.14f), 0.75f);
    y += 10.0f;

    const wchar_t* pnames[5] = { L"全部", L"引擎", L"界面", L"工具", L"文档" };
    const float arch_w = 54.0f;
    const float tw = (cw - arch_w - 4.0f) / 5.0f;
    dc->DrawLine({ pad_l, y + 24.0f }, { pad_r, y + 24.0f }, solid(dc, rgba(182, 210, 238, 0.10f)).Get(), 0.75f);
    for (int i = 0; i < 5; ++i) {
        D2D1_RECT_F trc = D2D1::RectF(pad_l + tw * i, y, pad_l + tw * (i + 1), y + 24.0f);
        bool act = (!u.obs_show_archived && u.obs_part_idx == i);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, trc);
        gpu.draw_tracked_text(pnames[i], f.serif_micro.Get(), D2D1::RectF(trc.left, trc.top + 3.0f, trc.right, trc.bottom - 2.0f),
                              solid(dc, act ? kChampagneBright(0.98f) : (hov ? kPearl(0.88f) : kMist(0.62f))).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        if (act) draw_fade_hline(dc, trc.left + 4.0f, trc.right - 4.0f, y + 23.8f, kChampagne(0.90f), 1.2f);
        add_hit(st, trc, HitKind::ObsMandatePart, "", i);
    }
    int arch_cnt = count_archived(snap);
    D2D1_RECT_F arc_rc = D2D1::RectF(pad_r - arch_w, y, pad_r, y + 24.0f);
    wchar_t abuf[24]{}; swprintf_s(abuf, L"归档%d", arch_cnt);
    gpu.draw_tracked_text(abuf, f.serif_micro.Get(), D2D1::RectF(arc_rc.left, arc_rc.top + 3.0f, arc_rc.right, arc_rc.bottom - 2.0f),
                          solid(dc, u.obs_show_archived ? kChampagneBright(0.96f) : kMist(0.62f)).Get(),
                          0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
    if (u.obs_show_archived) draw_fade_hline(dc, arc_rc.left + 4.0f, arc_rc.right - 4.0f, y + 23.8f, kChampagne(0.88f), 1.2f);
    add_hit(st, arc_rc, HitKind::ObsMandateArchiveToggle);
    y += 28.0f;

    mandate_ui::UiFilterState flt{};
    flt.partition = obs_part_from_idx(u.obs_part_idx);
    flt.only_archived = u.obs_show_archived;
    auto vis = filter_tasks(snap, flt);
    std::vector<const mandate::MandateTask*> active_rows, deferred_rows;
    if (u.obs_show_archived) {
        active_rows = vis;
    } else {
        for (const auto* tp : vis) {
            if (tp->route_health == "deferred_backlog") deferred_rows.push_back(tp);
            else active_rows.push_back(tp);
        }
    }

    auto emit_row = [&](const mandate::MandateTask& tk) {
        bool sel = (uis.selected_mandate_id == tk.mandate_id);
        bool sexp = uis.expanded_steps.count(tk.mandate_id) > 0;
        float est_h = measure_shuji_native_mandate_row(gpu, tk, cw - 22.0f, sexp, true);
        bool hov = (u.obs_hovered_mandate_id == tk.mandate_id)
                || pt_in_rect(st.cursor_x, st.cursor_y, D2D1::RectF(pad_l - 8.0f, y, pad_r + 6.0f, y + est_h));
        auto r = render_shuji_native_mandate_row(gpu, tk, pad_l - 8.0f, pad_r + 6.0f, y, sel, hov, sexp, true, st.cursor_x, st.cursor_y, t);
        add_hit(st, r.row_rc, HitKind::ObsMandateOpenOrbit, tk.mandate_id);
        if (r.steps_toggle_rc.right > r.steps_toggle_rc.left) add_hit(st, r.steps_toggle_rc, HitKind::ObsMandateToggleSteps, tk.mandate_id);
        add_hit(st, r.jump_conv_rc, HitKind::ObsMandateJumpConv, tk.mandate_id + "|" + (tk.actual_executor.empty() ? tk.dispatched_to : tk.actual_executor));
        add_hit(st, r.open_orbit_rc, HitKind::ObsMandateOpenOrbit, tk.mandate_id);
        y += r.height;
    };

    if (active_rows.empty() && deferred_rows.empty()) {
        gpu.draw_tracked_text(u.obs_show_archived ? L"暂无已归档任务" : L"当前分区暂无在途任务", f.body_micro.Get(),
                              D2D1::RectF(pad_l, y + 8.0f, pad_r, y + 28.0f), solid(dc, kMist(0.58f)).Get(),
                              0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
        y += 36.0f;
    } else {
        for (const auto* tp : active_rows) emit_row(*tp);
        if (!deferred_rows.empty()) {
            D2D1_RECT_F grc = D2D1::RectF(pad_l, y + 4.0f, pad_r, y + 28.0f);
            bool dh = pt_in_rect(st.cursor_x, st.cursor_y, grc);
            wchar_t gb[48]{}; swprintf_s(gb, L"%s 远期挂起（%zu）", u.obs_deferred_expanded ? L"▾" : L"▸", deferred_rows.size());
            gpu.draw_tracked_text(gb, f.serif_micro.Get(), grc,
                                  solid(dc, dh ? kChampagneBright(0.95f) : kMist(0.66f)).Get(),
                                  0.06f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            add_hit(st, grc, HitKind::ObsMandateDeferredToggle);
            y += 32.0f;
            if (u.obs_deferred_expanded) for (const auto* tp : deferred_rows) emit_row(*tp);
        }
    }
    return true;
}

#else
bool StudioChrome::render_lens_orbit_mandate(GpuRenderer&, StudioState&, float, float, float&, float) { return false; }
#endif

} // namespace shuji
