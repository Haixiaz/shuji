// Module A-1: ShuJi Star-Arc Orbit Main View Native Renderer (Cleanroom, <= 345L, UTF-8 LF)
// Pure ShuJi native optical primitives only; 100% frameless Star-Arc Hailan grammar.
#include "ui_chrome.hpp"
#include "ui_celestial_mandate.hpp"
#include "ui_orbit_hdr_layout.hpp"
#include "ui_draw_util.hpp"
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "../mandate_core/mandate_db.hpp"
#include "../mandate_ui/mandate_board_view.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

#ifdef SHUJI_ENABLE_MANDATE_TAB
using namespace uidraw;
using namespace celestial;

namespace {

void draw_edge_breath_filament(ID2D1DeviceContext2* dc, float x, float H, float t, bool hov) {
    const float breath = 0.62f + 0.38f * std::sin(t * 2.2f);
    const float y0 = H * 0.34f, y1 = H * 0.64f;
    draw_fade_vline(dc, x, y0, y1, hov ? kChampagneBright(0.72f) : kChampagne(0.30f * breath), hov ? 1.4f : 1.0f);
}

void draw_frameless_bottom_bar(GpuRenderer& gpu, StudioState& st, float W, float H,
                               float left_inset, float right_inset,
                               const mandate::MandateSnapshot& snap, mandate_ui::MandateUiState& uis) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float by0 = H - 40.0f, by1 = H - 14.0f;

    const mandate::MandatePartition parts[5] = {
        mandate::MandatePartition::All, mandate::MandatePartition::EngineCore,
        mandate::MandatePartition::NativeUi, mandate::MandatePartition::Toolchain,
        mandate::MandatePartition::DocsRelease
    };
    const wchar_t* labels[5] = { L"全部", L"核心引擎", L"原生界面", L"插件工具链", L"文档发布" };
    float lx = (left_inset > 1.0f) ? (left_inset + 26.0f) : std::max(42.0f, W * 0.14f);
    for (int i = 0; i < 5; ++i) {
        int cnt = count_non_archived(snap, parts[i]);
        wchar_t buf[48]{}; swprintf_s(buf, L"%s %d", labels[i], cnt);
        float tw = gpu.measure_tracked_width(buf, f.serif_micro.Get(), 0.08f) + 12.0f;
        D2D1_RECT_F trc = D2D1::RectF(lx, by0, lx + tw, by1);
        bool act = (!uis.filter.only_archived && uis.filter.partition == parts[i]);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, trc);
        gpu.draw_tracked_text(buf, f.serif_micro.Get(), D2D1::RectF(trc.left, by0 + 4.0f, trc.right, by1),
                              solid(dc, act ? kChampagneBright(0.96f) : (hov ? kPearl(0.90f) : rgba(182, 208, 234, 0.62f))).Get(),
                              0.08f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
        if (act || hov) {
            draw_fade_hline(dc, trc.left + 4.0f, trc.right - 4.0f, by1 - 2.0f, kChampagne(act ? 0.82f : 0.45f), 0.8f);
        }
        uis.hits.push_back({ trc, mandate_ui::UiHitKind::PartitionTab, "", static_cast<int>(parts[i]), false });
        lx += tw + ((left_inset > 1.0f || right_inset > 1.0f) ? 10.0f : 18.0f);
    }

    float rx = (right_inset > 1.0f) ? (W - right_inset - 24.0f) : (W - 36.0f);
    D2D1_RECT_F sync_rc = D2D1::RectF(rx - 22.0f, by0, rx, by1);
    bool shov = pt_in_rect(st.cursor_x, st.cursor_y, sync_rc);
    gpu.draw_tracked_text(L"↻", f.serif_small.Get(), D2D1::RectF(sync_rc.left, by0 + 2.0f, sync_rc.right, by1),
                          solid(dc, shov ? kChampagneBright(0.98f) : kMist(0.66f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER, true);
    uis.hits.push_back({ sync_rc, mandate_ui::UiHitKind::SyncNow, "", 0, false });
    rx -= 28.0f;

    wchar_t rbuf[40]{}; swprintf_s(rbuf, L"r%lld 同步", static_cast<long long>(snap.revision));
    float rw = gpu.measure_tracked_width(rbuf, f.serif_micro.Get(), 0.06f) + 6.0f;
    gpu.draw_tracked_text(rbuf, f.serif_micro.Get(), D2D1::RectF(rx - rw, by0 + 4.0f, rx, by1),
                          solid(dc, kMist(0.56f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING, true, true);
    rx -= rw + 14.0f;

    const int arch_cnt = count_archived(snap);
    struct QuietStat { const char* key; const wchar_t* lbl; int val; bool act; bool alert; };
    QuietStat stats[3] = {
        { "archive",  L"归档",   arch_cnt,                       uis.filter.only_archived, false },
        { "alert",    L"告警",   snap.summary.true_alerts,       uis.filter.only_alerts,   snap.summary.true_alerts > 0 },
        { "producer", L"待拍板", snap.summary.awaiting_producer, uis.filter.only_producer, false }
    };
    for (int i = 0; i < 3; ++i) {
        const auto& gs = stats[i];
        wchar_t gbuf[40]{}; swprintf_s(gbuf, L"%s %d", gs.lbl, gs.val);
        float gw = gpu.measure_tracked_width(gbuf, f.serif_micro.Get(), 0.06f) + 8.0f;
        if (rx - gw < lx + 24.0f) break;
        D2D1_RECT_F grc = D2D1::RectF(rx - gw, by0, rx, by1);
        bool ghov = pt_in_rect(st.cursor_x, st.cursor_y, grc);
        D2D1_COLOR_F col = gs.alert ? kCoralAlert(0.90f)
                         : (gs.act || ghov ? kChampagneBright(0.96f)
                         : (gs.val > 0 && i == 2 ? kChampagne(0.82f) : kMist(0.60f)));
        gpu.draw_tracked_text(gbuf, f.serif_micro.Get(), D2D1::RectF(grc.left, by0 + 4.0f, grc.right, by1),
                              solid(dc, col).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
        if (gs.act) draw_fade_hline(dc, grc.left + 2.0f, grc.right - 2.0f, by1 - 2.0f, kChampagne(0.80f), 0.75f);
        uis.hits.push_back({ grc, mandate_ui::UiHitKind::GaugeFilter, gs.key, 0, false });
        rx -= gw + 14.0f;
    }
}

void draw_left_starvein_mandate_veil(
    GpuRenderer& gpu, StudioState& st, float H, float lw,
    const std::vector<const mandate::MandateTask*>& filtered,
    mandate_ui::MandateUiState& uis, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    auto& u = st.ov.ultra;
    const float xoff = -lw * (1.0f - u.left_anim);
    const float a = u.left_anim;

    gpu.draw_feathered_left_veil(lw, H, xoff);
    u.left_drawer_rect = D2D1::RectF(std::max(0.0f, xoff), 0.0f, std::max(0.0f, xoff + lw), H);

    dc->PushAxisAlignedClip(D2D1::RectF(0.0f, 0.0f, std::max(0.0f, xoff + lw), H), D2D1_ANTIALIAS_MODE_ALIASED);

    float y = 58.0f;
    auto pearl = make_vgrad(dc, y, y + 26.0f, rgba(255, 255, 255, a), rgba(244, 236, 222, a), rgba(212, 186, 148, a));
    gpu.draw_tracked_text(L"星 轨 脉 络", f.serif_drawer.Get(), D2D1::RectF(xoff + 22.0f, y, xoff + lw - 76.0f, y + 28.0f),
                          pearl.Get(), 0.28f, DWRITE_TEXT_ALIGNMENT_LEADING, true);

    D2D1_RECT_F pin_rc = D2D1::RectF(xoff + lw - 74.0f, y + 4.0f, xoff + lw - 18.0f, y + 26.0f);
    bool phov = pt_in_rect(st.cursor_x, st.cursor_y, pin_rc);
    gpu.draw_tracked_text(u.left_pinned ? L"已钉住" : L"钉住", f.serif_micro.Get(),
                          D2D1::RectF(pin_rc.left, pin_rc.top + 2.0f, pin_rc.right, pin_rc.bottom),
                          solid(dc, (u.left_pinned || phov) ? kChampagneBright(0.96f * a) : kMist(0.66f * a)).Get(),
                          0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
    if (u.left_pinned || phov) draw_fade_hline(dc, pin_rc.left + 8.0f, pin_rc.right, pin_rc.bottom - 1.0f, kChampagne(0.64f * a), 0.75f);
    st.hits.push_back({ pin_rc, HitKind::OrbitPinLeft, "", 0, false, false });
    y += 34.0f;

    D2D1_RECT_F s_rc = D2D1::RectF(xoff + 22.0f, y, xoff + lw - 20.0f, y + 26.0f);
    bool s_act = (uis.active_field == "search");
    bool caret_on = (std::fmod(t, 1.0f) < 0.55f);
    bool placeholder = (uis.filter.query_w.empty() && !s_act);
    std::wstring q;
    if (placeholder) {
        q = L"搜索 REQ 编号或任务标题…";
    } else if (uis.filter.query_w.empty()) {
        q = uis.ime_comp.empty() ? (caret_on ? L"|" : L"") : (uis.ime_comp + L"|");
    } else {
        q = uis.filter.query_w + (s_act ? (uis.ime_comp + (caret_on ? L"|" : L"")) : L"");
    }
    gpu.draw_tracked_text(q, f.body_micro.Get(), D2D1::RectF(s_rc.left + 2.0f, s_rc.top + 5.0f, s_rc.right - 2.0f, s_rc.bottom - 2.0f),
                          solid(dc, placeholder ? kMist(0.50f * a) : kPearl(0.96f * a)).Get(),
                          0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    draw_fade_hline(dc, s_rc.left, s_rc.right, s_rc.bottom, s_act ? kChampagne(0.84f * a) : kChampagne(0.32f * a), 0.8f);
    uis.hits.push_back({ s_rc, mandate_ui::UiHitKind::SearchBox, "search", 0, true });
    y += 32.0f;

    D2D1_RECT_F scroll_rc = D2D1::RectF(xoff + 8.0f, y, xoff + lw - 8.0f, H - 48.0f);
    dc->PushAxisAlignedClip(scroll_rc, D2D1_ANTIALIAS_MODE_ALIASED);

    std::vector<const mandate::MandateTask*> active_rows, deferred_rows;
    if (uis.filter.only_archived || uis.filter.only_deferred) {
        active_rows = filtered;
    } else {
        for (const auto* tp : filtered) {
            if (tp->route_health == "deferred_backlog") deferred_rows.push_back(tp);
            else active_rows.push_back(tp);
        }
    }

    float cy = scroll_rc.top - uis.cards_scroll;
    const float cy0 = cy;
    auto draw_row = [&](const mandate::MandateTask& tk) {
        bool sel = (uis.selected_mandate_id == tk.mandate_id);
        bool sexp = uis.expanded_steps.count(tk.mandate_id) > 0;
        float est_h = measure_shuji_native_mandate_row(gpu, tk, (scroll_rc.right - scroll_rc.left) - 22.0f, sexp, false);
        D2D1_RECT_F pre_rc = D2D1::RectF(scroll_rc.left, cy, scroll_rc.right, cy + est_h);
        if (pre_rc.bottom < scroll_rc.top - 24.0f || pre_rc.top > scroll_rc.bottom + 24.0f) {
            cy += est_h;
            return;
        }
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, pre_rc);
        auto r = render_shuji_native_mandate_row(gpu, tk, scroll_rc.left, scroll_rc.right, cy, sel, hov, sexp, false, st.cursor_x, st.cursor_y, t);
        auto clip_u = [&](D2D1_RECT_F rc, mandate_ui::UiHitKind kind, const std::string& arg) {
            D2D1_RECT_F cl = D2D1::RectF(std::max(rc.left, scroll_rc.left), std::max(rc.top, scroll_rc.top),
                                         std::min(rc.right, scroll_rc.right), std::min(rc.bottom, scroll_rc.bottom));
            if (cl.right > cl.left + 1.0f && cl.bottom > cl.top + 1.0f) uis.hits.push_back({ cl, kind, arg, 0, false });
        };
        clip_u(r.row_rc, mandate_ui::UiHitKind::TaskCard, tk.mandate_id);
        if (r.steps_toggle_rc.right > r.steps_toggle_rc.left) clip_u(r.steps_toggle_rc, mandate_ui::UiHitKind::ToggleSteps, tk.mandate_id);
        cy += r.height;
    };

    for (const auto* tp : active_rows) draw_row(*tp);
    if (!deferred_rows.empty()) {
        D2D1_RECT_F drc = D2D1::RectF(scroll_rc.left + 10.0f, cy + 4.0f, scroll_rc.right - 10.0f, cy + 28.0f);
        bool dh = pt_in_rect(st.cursor_x, st.cursor_y, drc);
        wchar_t dbuf[48]{}; swprintf_s(dbuf, L"%s 远期挂起（%zu）", uis.deferred_expanded ? L"▾" : L"▸", deferred_rows.size());
        gpu.draw_tracked_text(dbuf, f.serif_micro.Get(), drc,
                              solid(dc, dh ? kChampagneBright(0.95f) : kMist(0.66f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        if (drc.bottom >= scroll_rc.top && drc.top <= scroll_rc.bottom) {
            uis.hits.push_back({ drc, mandate_ui::UiHitKind::ToggleDeferredGroup, "", 0, false });
        }
        cy += 32.0f;
        if (uis.deferred_expanded) for (const auto* tp : deferred_rows) draw_row(*tp);
    }

    uis.cards_max_scroll = std::max(0.0f, (cy - cy0 + 20.0f) - (scroll_rc.bottom - scroll_rc.top));
    uis.cards_scroll = std::clamp(uis.cards_scroll, 0.0f, uis.cards_max_scroll);
    dc->PopAxisAlignedClip();
    dc->PopAxisAlignedClip();
    st.hits.push_back({ D2D1::RectF(xoff + lw - 5.0f, 56.0f, xoff + lw + 5.0f, H - 48.0f), HitKind::OrbitSplitLeft, "", 0, false, true });
}

} // namespace

void StudioChrome::render_orbit_ultra(GpuRenderer& gpu, StudioState& st, float W, float H, float t) {
    if (!mandate_view_) return;
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    if (!dc) return;

    auto& u = st.ov.ultra;
    auto& uis = mandate_view_->ui_state_mut();
    const auto& snap = mandate_view_->snapshot();

    uis.hits.clear();
    uis.viz_hits.clear();
    uis.cursor_x = st.cursor_x;
    uis.cursor_y = st.cursor_y;

    auto filtered = filter_tasks(snap, uis.filter);
    const mandate::MandateTask* cur = nullptr;
    for (const auto* tk : filtered) if (tk->mandate_id == uis.selected_mandate_id) { cur = tk; break; }
    if (!cur && !filtered.empty()) {
        cur = filtered[0];
        mandate_view_->select_task(cur->mandate_id);
    }

    const float lw = std::clamp(u.left_w, 280.0f, std::min(460.0f, W * 0.32f));
    const float rw = std::clamp(u.right_w, 330.0f, std::min(520.0f, W * 0.36f));
    const float left_inset = lw * u.left_anim;
    const float right_inset = rw * u.right_anim;
    const float safe_left = 28.0f + left_inset;
    const float safe_right = std::max(safe_left + 180.0f, W - 30.0f - right_inset);

    const float top_y = 58.0f;
    const float bot_y = H - 46.0f;
    const float split_y = std::clamp(top_y + (bot_y - top_y) * 0.565f, top_y + 230.0f, bot_y - 210.0f);

    u.sky_rect = D2D1::RectF(safe_left - 8.0f, top_y, safe_right + 8.0f, split_y);
    u.planet_rect = D2D1::RectF(safe_left, split_y - 4.0f, safe_right, bot_y);
    u.dock_bar_rect = D2D1::RectF(0.0f, H - 42.0f, W, H - 10.0f);

    {
        const float hx = (left_inset > 1.0f) ? (safe_left + 6.0f) : 42.0f;
        auto pearl = make_vgrad(dc, 66.0f, 94.0f, rgba(255, 255, 255, 0.98f), rgba(244, 236, 222, 0.96f), rgba(212, 186, 148, 0.92f));
        gpu.draw_tracked_text(L"星 轨 天 穹", f.serif_drawer.Get(), D2D1::RectF(hx, 64.0f, hx + 280.0f, 92.0f),
                              pearl.Get(), 0.30f, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        if (cur) {
            std::string dtag = cur->parent_d_id.empty() ? cur->mandate_id : cur->parent_d_id;
            std::string sub = "[" + dtag + "] · " + clean_title_zh(cur->title.empty() ? cur->mandate_id : cur->title);
            float sub_r = std::max(hx + 160.0f, safe_right - 310.0f);
            gpu.draw_tracked_text(utf8_w(sub), f.serif_micro.Get(), D2D1::RectF(hx, 94.0f, sub_r, 112.0f),
                                  solid(dc, rgba(196, 214, 234, 0.62f)).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);
        }

        float ctrl_r = (right_inset > 1.0f) ? (safe_right - 4.0f) : (W - 44.0f);
        auto draw_ctrl = [&](const wchar_t* lbl, bool act, mandate_ui::UiHitKind hk, const char* sarg) {
            float tw = gpu.measure_tracked_width(lbl, f.serif_micro.Get(), 0.10f) + 6.0f;
            D2D1_RECT_F rc = D2D1::RectF(ctrl_r - tw, 68.0f, ctrl_r, 92.0f);
            bool hov = pt_in_rect(st.cursor_x, st.cursor_y, rc);
            gpu.draw_tracked_text(lbl, f.serif_micro.Get(), rc,
                                  solid(dc, (act || hov) ? rgba(248, 224, 186, 0.96f) : rgba(182, 210, 238, 0.68f)).Get(),
                                  0.10f, DWRITE_TEXT_ALIGNMENT_TRAILING, true, true);
            if (act || hov) draw_fade_hline(dc, rc.left, rc.right, 90.0f, kChampagne(act ? 0.78f : 0.48f), 0.75f);
            uis.hits.push_back({ rc, hk, sarg, 0, false });
            ctrl_r -= tw + 22.0f;
        };
        draw_ctrl(L"复位视角", false, mandate_ui::UiHitKind::ResetMesh, "");
        draw_ctrl(L"时序透视", uis.mesh_cam.timeline_mode, mandate_ui::UiHitKind::PresetToggle, "timeline");
        draw_ctrl(L"三维网状", !uis.mesh_cam.timeline_mode, mandate_ui::UiHitKind::PresetToggle, "mesh");

        const size_t cap_stars = (left_inset > 40.0f || right_inset > 40.0f) ? 9u : 11u;
        wchar_t cbuf[48]{}; swprintf_s(cbuf, L"%zu 主星 · %zu 因果", std::min<size_t>(filtered.size(), cap_stars), snap.active_events.size());
        float cw_t = gpu.measure_tracked_width(cbuf, f.serif_micro.Get(), 0.08f) + 8.0f;
        if (ctrl_r - cw_t > hx + 240.0f) {
            gpu.draw_tracked_text(cbuf, f.serif_micro.Get(), D2D1::RectF(ctrl_r - cw_t, 68.0f, ctrl_r, 92.0f),
                                  solid(dc, kMist(0.54f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_TRAILING, true, true);
        }
    }

    D2D1_RECT_F mesh_rc = D2D1::RectF(u.sky_rect.left, u.sky_rect.top + 48.0f, u.sky_rect.right, u.sky_rect.bottom);
    render_orbit_3d_constellation(gpu, st, mesh_rc, snap, cur, uis, t);

    if (cur) render_orbit_planet_holo(gpu, st, u.planet_rect, *cur, t);

    if (u.left_anim > 0.01f) {
        draw_left_starvein_mandate_veil(gpu, st, H, lw, filtered, uis, t);
    } else {
        u.left_drawer_rect = D2D1::RectF(0, 0, 0, 0);
        D2D1_RECT_F hz_l = D2D1::RectF(0.0f, H * 0.30f, 18.0f, H * 0.68f);
        draw_edge_breath_filament(dc, 2.0f, H, t, pt_in_rect(st.cursor_x, st.cursor_y, hz_l));
        add_hit(st, hz_l, HitKind::OrbitEdgeRevealLeft);
    }

    if (u.right_anim > 0.01f) {
        render_orbit_right_scroll(gpu, st, W, H, rw, snap, cur, uis, t);
    } else {
        u.right_drawer_rect = D2D1::RectF(0, 0, 0, 0);
        D2D1_RECT_F hz_r = D2D1::RectF(W - 18.0f, H * 0.30f, W, H * 0.68f);
        draw_edge_breath_filament(dc, W - 2.0f, H, t, pt_in_rect(st.cursor_x, st.cursor_y, hz_r));
        add_hit(st, hz_r, HitKind::OrbitEdgeRevealRight);
    }

    draw_frameless_bottom_bar(gpu, st, W, H, left_inset, right_inset, snap, uis);

    std::string tip = !u.hovered_holo_tip.empty() ? u.hovered_holo_tip : uis.hovered_viz_tooltip;
    if (!tip.empty() && !u.dragging_sky_mesh && u.dragging_splitter == 0) {
        gpu.draw_tracked_text(utf8_w(tip), f.serif_micro.Get(),
                              D2D1::RectF(safe_left + 12.0f, H - 62.0f, safe_right - 12.0f, H - 44.0f),
                              solid(dc, kChampagneBright(0.90f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
    }
}

#else
void StudioChrome::render_orbit_ultra(GpuRenderer&, StudioState&, float, float, float) {}
#endif

} // namespace shuji
