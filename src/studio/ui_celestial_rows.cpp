// Shared ShuJi Dual-Track Celestial Progress Filament & Native Frameless Mandate Row (Cleanroom, <= 290L, UTF-8 LF)
// Track 1: continuous glacier->champagne progress filament + percentage.
// Track 2: N-stage segmented celestial station nodes (done solid silk + micro-star, active warm/coral star + 6px breath ring, pending dashed silk + hollow star ring).
#include "ui_celestial_mandate.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji::celestial {

#ifdef SHUJI_ENABLE_MANDATE_TAB
using namespace uidraw;

namespace {

int dual_track_node_count(const mandate::MandateTask& tk) {
    if (tk.live_steps.present && tk.live_steps.total >= 2) return std::clamp(tk.live_steps.total, 2, 10);
    if (tk.stages.size() >= 2) return std::clamp(static_cast<int>(tk.stages.size()), 2, 10);
    return 0;
}

} // namespace

float measure_progress_filament_height(const mandate::MandateTask& tk, bool steps_expanded, bool show_steps_line) {
    float h = 18.0f;
    if (show_steps_line && dual_track_node_count(tk) >= 2) h += 16.0f;
    if (show_steps_line && tk.live_steps.present) {
        h += 18.0f;
        if (steps_expanded && !tk.live_steps.steps.empty()) {
            h += static_cast<float>(std::min<size_t>(tk.live_steps.steps.size(), 6)) * 16.0f + 4.0f;
        }
    }
    return h;
}

float draw_shuji_celestial_progress_filament(
    GpuRenderer& gpu, const mandate::MandateTask& tk,
    float x0, float x1, float y,
    bool steps_expanded, bool show_steps_line, float cursor_x, float cursor_y, float t,
    D2D1_RECT_F* out_steps_toggle_rc) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    if (!dc) return 0.0f;

    const bool alert = mandate::is_true_alert_task(tk);
    const bool rework = tk.rework_active || tk.route_health == "reopened_kickback";
    const int pct = std::clamp(tk.overall_pct, 0, 100);
    const float pct_w = 34.0f;
    const float bar_x0 = x0;
    const float bar_x1 = std::max(bar_x0 + 40.0f, x1 - pct_w - 6.0f);
    const float line_y = y + 8.5f;

    // Track 1: Continuous luminous filament (0.9px base + 1.2px glacier->champagne + leading micro-star + percentage)
    dc->DrawLine({ bar_x0, line_y }, { bar_x1, line_y }, solid(dc, rgba(182, 210, 238, 0.16f)).Get(), 0.9f);
    const float frac = std::clamp(static_cast<float>(pct) / 100.0f, 0.02f, 1.0f);
    const float fx = bar_x0 + (bar_x1 - bar_x0) * frac;
    D2D1_GRADIENT_STOP gs[2] = {
        { 0.0f, alert ? rgba(232, 138, 132, 0.36f) : rgba(182, 210, 238, 0.50f) },
        { 1.0f, alert ? rgba(238, 154, 146, 0.94f) : rgba(244, 214, 174, 0.96f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 2, &sc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ bar_x0, line_y }, { fx, line_y }), sc.Get(), &br))) {
        dc->DrawLine({ bar_x0, line_y }, { fx, line_y }, br.Get(), 1.2f);
    }
    const float shimmer = 0.84f + 0.16f * std::sin(t * 2.6f);
    draw_cross_star(dc, fx, line_y, 2.75f, !alert, alert, 0.94f * shimmer);

    wchar_t pbuf[16]{}; swprintf_s(pbuf, L"%d%%", pct);
    gpu.draw_tracked_text(pbuf, f.mono_xs.Get(), D2D1::RectF(bar_x1 + 4.0f, y + 1.5f, x1, y + 16.0f),
                          solid(dc, alert ? kCoralAlert(0.92f) : kPearl(0.88f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);

    float cy = y + 18.0f;

    // Track 2: N-Stage Segmented Celestial Station Filament
    const int n_nodes = show_steps_line ? dual_track_node_count(tk) : 0;
    if (n_nodes >= 2) {
        const float y2 = cy + 6.5f;
        const float span = std::max(28.0f, bar_x1 - bar_x0);
        std::vector<int> nst(static_cast<size_t>(n_nodes), 0);
        if (tk.live_steps.present && tk.live_steps.total >= 2) {
            int active_idx = -1;
            for (int i = 0; i < n_nodes; ++i) {
                if (i < static_cast<int>(tk.live_steps.steps.size())) {
                    const auto& st_s = tk.live_steps.steps[static_cast<size_t>(i)].status;
                    if (st_s == "done") nst[static_cast<size_t>(i)] = 1;
                    else if (st_s == "failed") { nst[static_cast<size_t>(i)] = 3; active_idx = i; }
                    else if (st_s == "in_progress") { nst[static_cast<size_t>(i)] = (rework || alert) ? 3 : 2; active_idx = i; }
                } else if (i < tk.live_steps.done) {
                    nst[static_cast<size_t>(i)] = 1;
                }
            }
            if (active_idx < 0 && !tk.is_archived && tk.route_health != "completed_verified") {
                int ai = std::clamp(tk.live_steps.done, 0, n_nodes - 1);
                nst[static_cast<size_t>(ai)] = (rework || alert) ? 3 : 2;
            }
        } else {
            int cur_idx = mandate::resolve_pipeline_stage_index(tk.stages, tk.pipeline_stage, pct, tk.is_archived || tk.route_health == "completed_verified");
            for (int i = 0; i < n_nodes; ++i) {
                if (tk.is_archived || tk.route_health == "completed_verified" || i < cur_idx) nst[static_cast<size_t>(i)] = 1;
                else if (i == cur_idx) nst[static_cast<size_t>(i)] = (rework || alert) ? 3 : 2;
            }
        }
        Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dash_seg;
        float dp[2] = { 2.2f, 3.0f };
        gpu.d2d_factory()->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                             D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f), dp, 2, &dash_seg);
        auto nx_of = [&](int i) { return bar_x0 + span * (static_cast<float>(i) / static_cast<float>(n_nodes - 1)); };
        for (int i = 0; i + 1 < n_nodes; ++i) {
            float xa = nx_of(i) + 3.2f, xb = nx_of(i + 1) - 3.2f;
            if (xb <= xa) continue;
            bool seg_lit = (nst[static_cast<size_t>(i)] == 1) && (nst[static_cast<size_t>(i + 1)] >= 1);
            if (seg_lit) {
                D2D1_COLOR_F sc2 = (nst[static_cast<size_t>(i + 1)] >= 2) ? rgba(248, 220, 178, 0.88f) : rgba(176, 224, 255, 0.82f);
                dc->DrawLine({ xa, y2 }, { xb, y2 }, solid(dc, sc2).Get(), 1.15f);
            } else {
                dc->DrawLine({ xa, y2 }, { xb, y2 }, solid(dc, rgba(168, 206, 240, 0.22f)).Get(), 0.80f, dash_seg.Get());
            }
        }
        const float ring_p = 0.90f + 0.10f * std::sin(t * 2.8f);
        for (int i = 0; i < n_nodes; ++i) {
            float nx = nx_of(i);
            int stv = nst[static_cast<size_t>(i)];
            if (stv == 1) {
                draw_cross_star(dc, nx, y2, 2.75f, false, false, 0.94f);
            } else if (stv >= 2) {
                bool is_al = (stv == 3);
                draw_radial_halo(dc, nx, y2, 8.5f, is_al ? rgba(238, 162, 134, 0.28f) : rgba(246, 218, 176, 0.30f), 0.32f);
                D2D1_COLOR_F rc = is_al ? rgba(242, 168, 138, 0.86f * ring_p) : rgba(248, 220, 178, 0.88f * ring_p);
                dc->DrawEllipse(D2D1::Ellipse({ nx, y2 }, 6.0f * ring_p, 6.0f * ring_p), solid(dc, rc).Get(), 0.90f);
                draw_cross_star(dc, nx, y2, 3.3f, !is_al, is_al, 1.0f);
            } else {
                dc->DrawEllipse(D2D1::Ellipse({ nx, y2 }, 2.1f, 2.1f), solid(dc, rgba(176, 212, 244, 0.42f)).Get(), 0.90f);
            }
        }
        cy += 16.0f;
    }

    if (show_steps_line && tk.live_steps.present) {
        D2D1_RECT_F trc = D2D1::RectF(x0, cy, x1, cy + 17.0f);
        bool hov = pt_in_rect(cursor_x, cursor_y, trc);
        wchar_t sbuf[64]{};
        if (tk.live_steps.elapsed_sec >= 60) {
            swprintf_s(sbuf, L"工序 %d/%d · %d分 · %s", tk.live_steps.done, tk.live_steps.total,
                       tk.live_steps.elapsed_sec / 60, steps_expanded ? L"收起 ▴" : L"展开 ▾");
        } else {
            swprintf_s(sbuf, L"工序 %d/%d · %s", tk.live_steps.done, tk.live_steps.total,
                       steps_expanded ? L"收起 ▴" : L"展开 ▾");
        }
        gpu.draw_tracked_text(sbuf, f.serif_micro.Get(), trc,
                              solid(dc, hov ? kChampagneBright(0.96f) : kMist(0.72f)).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        if (out_steps_toggle_rc) *out_steps_toggle_rc = trc;
        cy += 18.0f;

        if (steps_expanded && !tk.live_steps.steps.empty()) {
            const size_t lim = std::min<size_t>(tk.live_steps.steps.size(), 6);
            for (size_t i = 0; i < lim; ++i) {
                const auto& stp = tk.live_steps.steps[i];
                bool sdone = (stp.status == "done");
                bool srun = (stp.status == "in_progress");
                bool sfail = (stp.status == "failed");
                const wchar_t* glyph = sdone ? L"✦" : (srun ? L"◈" : (sfail ? L"✕" : L"◇"));
                D2D1_COLOR_F gc = sfail ? kCoralAlert(0.90f) : (srun ? kChampagneBright(0.95f) : (sdone ? kGlacier(0.78f) : kMist(0.56f)));
                gpu.draw_tracked_text(glyph, f.mono_xs.Get(), D2D1::RectF(x0 + 4.0f, cy + 1.0f, x0 + 18.0f, cy + 15.0f), solid(dc, gc).Get());
                gpu.draw_tracked_text(utf8_w(stp.title), f.body_micro.Get(), D2D1::RectF(x0 + 18.0f, cy, x1, cy + 15.5f),
                                      solid(dc, srun ? kPearl(0.92f) : (sdone ? kGlacier(0.74f) : kMist(0.60f))).Get(),
                                      0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                cy += 16.0f;
            }
            cy += 4.0f;
        }
    }
    return cy - y;
}

float measure_shuji_native_mandate_row(
    GpuRenderer& gpu, const mandate::MandateTask& tk,
    float inner_w, bool steps_expanded, bool show_footer_actions) {
    std::wstring wt = utf8_w(clean_title_zh(tk.title.empty() ? tk.mandate_id : tk.title));
    float th = std::clamp(gpu.measure_wrapped_height(wt, gpu.fonts().serif_small.Get(), std::max(120.0f, inner_w), 0.02f), 18.0f, 42.0f);
    float ph = measure_progress_filament_height(tk, steps_expanded, true);
    return 10.0f + 17.0f + 4.0f + th + 5.0f + 15.0f + 5.0f + ph + (show_footer_actions ? 20.0f : 6.0f);
}

NativeMandateRowResult render_shuji_native_mandate_row(
    GpuRenderer& gpu, const mandate::MandateTask& tk,
    float x0, float x1, float y,
    bool selected, bool hovered, bool steps_expanded, bool show_footer_actions,
    float cursor_x, float cursor_y, float t) {
    NativeMandateRowResult res{};
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    if (!dc) return res;

    const float ix0 = x0 + 12.0f;
    const float ix1 = x1 - 10.0f;
    const float inner_w = std::max(120.0f, ix1 - ix0);
    const std::wstring wt = utf8_w(clean_title_zh(tk.title.empty() ? tk.mandate_id : tk.title));
    const float th = std::clamp(gpu.measure_wrapped_height(wt, f.serif_small.Get(), inner_w, 0.02f), 18.0f, 42.0f);
    const float ph = measure_progress_filament_height(tk, steps_expanded, true);
    const float row_h = 10.0f + 17.0f + 4.0f + th + 5.0f + 15.0f + 5.0f + ph + (show_footer_actions ? 20.0f : 6.0f);

    res.height = row_h;
    res.row_rc = D2D1::RectF(x0, y, x1, y + row_h);

    if (selected) {
        dc->FillRectangle(res.row_rc, solid(dc, rgba(244, 214, 174, 0.048f)).Get());
        draw_fade_vline(dc, x0 + 1.5f, y + 6.0f, y + row_h - 6.0f, kChampagne(0.92f), 1.5f);
    } else if (hovered) {
        dc->FillRectangle(res.row_rc, solid(dc, rgba(182, 210, 238, 0.036f)).Get());
    }

    float cy = y + 9.0f;
    float lx = ix0;
    if (mandate::requires_lead_signoff(tk.signoff_tier) && !tk.is_archived) {
        draw_lock_glyph(dc, lx, cy + 3.0f, kChampagne(0.84f));
        lx += 11.0f;
    }
    std::wstring dcode = L"[" + utf8_w(tk.parent_d_id.empty() ? tk.mandate_id : tk.parent_d_id) + L"]";
    float dcode_w = gpu.measure_tracked_width(dcode, f.mono_xs.Get(), 0.01f);
    gpu.draw_tracked_text(dcode, f.mono_xs.Get(), D2D1::RectF(lx, cy + 1.0f, lx + dcode_w + 4.0f, cy + 16.0f),
                          solid(dc, kGlacier(0.86f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

    std::wstring st_w = utf8_w(compact_health_zh(tk));
    float st_w_px = gpu.measure_tracked_width(st_w, f.serif_micro.Get(), 0.02f);
    float part_x0 = lx + dcode_w + 7.0f;
    float part_x1 = std::max(part_x0 + 2.0f, ix1 - st_w_px - 8.0f);
    std::wstring part_w = utf8_w(short_partition_zh(tk.partition, false));
    if (gpu.measure_tracked_width(part_w, f.body_micro.Get(), 0.0f) > (part_x1 - part_x0)) {
        part_w = utf8_w(short_partition_zh(tk.partition, true));
    }
    gpu.draw_tracked_text(part_w, f.body_micro.Get(), D2D1::RectF(part_x0, cy, part_x1, cy + 16.0f),
                          solid(dc, kMist(0.62f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    gpu.draw_tracked_text(st_w, f.serif_micro.Get(), D2D1::RectF(ix1 - st_w_px - 4.0f, cy, ix1, cy + 16.0f),
                          solid(dc, health_tint(tk, 0.90f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
    cy += 21.0f;

    gpu.draw_tracked_text(wt, f.serif_small.Get(), D2D1::RectF(ix0, cy, ix1, cy + th + 1.0f),
                          solid(dc, selected ? kChampagneBright(0.98f) : kPearl(0.92f)).Get(),
                          0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, false, true);
    cy += th + 5.0f;

    std::string route = "派发 " + mandate::alias_seat_zh(tk.dispatched_to.empty() ? "待派发" : tk.dispatched_to)
                      + " → 实执 " + mandate::alias_seat_zh(tk.actual_executor.empty() ? "待接单" : tk.actual_executor);
    gpu.draw_tracked_text(utf8_w(route), f.body_micro.Get(), D2D1::RectF(ix0, cy, ix1, cy + 15.0f),
                          solid(dc, kMist(0.64f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    cy += 20.0f;

    cy += draw_shuji_celestial_progress_filament(gpu, tk, ix0, ix1, cy, steps_expanded, true, cursor_x, cursor_y, t, &res.steps_toggle_rc);

    if (show_footer_actions) {
        float fy = res.row_rc.bottom - 20.0f;
        res.jump_conv_rc = D2D1::RectF(ix0, fy, ix0 + 82.0f, res.row_rc.bottom - 4.0f);
        res.open_orbit_rc = D2D1::RectF(ix1 - 92.0f, fy, ix1, res.row_rc.bottom - 4.0f);
        gpu.draw_tracked_text(L"定位对话", f.serif_micro.Get(), res.jump_conv_rc,
                              solid(dc, pt_in_rect(cursor_x, cursor_y, res.jump_conv_rc) ? kPearl(0.96f) : kMist(0.62f)).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(L"星轨展开 ↗", f.serif_micro.Get(), res.open_orbit_rc,
                              solid(dc, pt_in_rect(cursor_x, cursor_y, res.open_orbit_rc) ? kChampagneBright(0.98f) : kChampagne(0.84f)).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
    }

    draw_fade_hline(dc, x0 + 10.0f, x1 - 10.0f, y + row_h - 0.5f, rgba(186, 224, 252, 0.09f), 0.65f);
    return res;
}

#endif // SHUJI_ENABLE_MANDATE_TAB

} // namespace shuji::celestial
