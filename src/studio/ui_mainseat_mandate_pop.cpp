// Module C: ShuJi Mainseat Topbar Frameless Overview Icon + Obsidian-Gold Horizontal Strip (Cleanroom, <= 290L, UTF-8 LF)
// Pure ShuJi native optical primitives; 0.96+ deep obsidian non-bleed surface + antique-gold hairlines + unified progress filament.
#include "ui_chrome.hpp"
#include "ui_celestial_mandate.hpp"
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

mandate::MandatePartition part_from_idx(int idx) {
    switch (idx) {
    case 1: return mandate::MandatePartition::EngineCore;
    case 2: return mandate::MandatePartition::NativeUi;
    case 3: return mandate::MandatePartition::Toolchain;
    case 4: return mandate::MandatePartition::DocsRelease;
    default: return mandate::MandatePartition::All;
    }
}

void draw_frameless_mandate_glyph(ID2D1DeviceContext2* dc, float cx, float cy, D2D1_COLOR_F col) {
    auto br = solid(dc, col);
    D2D1_RECT_F outer = D2D1::RectF(cx - 5.8f, cy - 5.2f, cx + 5.8f, cy + 5.2f);
    dc->DrawRoundedRectangle(D2D1::RoundedRect(outer, 1.8f, 1.8f), br.Get(), 1.0f);
    dc->DrawLine({ cx - 3.4f, cy - 1.9f }, { cx + 3.4f, cy - 1.9f }, br.Get(), 0.95f);
    dc->DrawLine({ cx - 3.4f, cy + 0.9f }, { cx + 1.4f, cy + 0.9f }, br.Get(), 0.95f);
    dc->DrawLine({ cx - 3.4f, cy + 3.2f }, { cx + 2.6f, cy + 3.2f }, br.Get(), 0.85f);
}

} // namespace

void StudioChrome::render_mainseat_mandate_icon(
    GpuRenderer& gpu, StudioState& st, float& rx, float bar_top, bool interactive, float t) {
    if (!mandate_view_) return;
    auto* dc = gpu.d2d();
    if (!dc) return;

    const float w_btn = 28.0f;
    D2D1_RECT_F rc = D2D1::RectF(rx - w_btn, bar_top + 8.0f, rx, bar_top + 30.0f);
    st.ov.ultra.mainseat_icon_rect = rc;
    const bool open = st.ov.ultra.mainseat_pop_open;
    const bool hov = interactive && pt_in_rect(st.cursor_x, st.cursor_y, rc);
    if (open || hov) {
        draw_fade_hline(dc, rc.left + 4.0f, rc.right - 4.0f, rc.bottom - 1.0f, kChampagne(open ? 0.84f : 0.48f), 0.9f);
    }
    const float cx = (rc.left + rc.right) * 0.5f;
    const float cy = (rc.top + rc.bottom) * 0.5f;
    draw_frameless_mandate_glyph(dc, cx, cy, open ? kChampagneBright(0.98f) : (hov ? kPearl(0.96f) : kGlacier(0.78f)));

    const auto& sum = mandate_view_->snapshot().summary;
    if (sum.true_alerts > 0 || sum.awaiting_producer > 0) {
        const float pulse = 0.70f + 0.30f * std::sin(t * 2.8f);
        draw_cross_star(dc, rc.right - 4.5f, rc.top + 5.0f, 2.5f, sum.true_alerts == 0, sum.true_alerts > 0, 0.92f * pulse);
    }
    if (interactive) add_hit(st, rc, HitKind::MainseatMandateToggle);
    rx -= w_btn + 6.0f;
}

void StudioChrome::render_mainseat_mandate_popover(
    GpuRenderer& gpu, StudioState& st, float W, float H, float t) {
    if (!mandate_view_) return;
    auto& u = st.ov.ultra;
    if (u.mainseat_pop_anim <= 0.01f || st.view_mode != kViewStage) return;
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    if (!dc) return;

    const float a = u.mainseat_pop_anim;
    const float left_pad = st.rail_pinned ? (312.0f * st.left_anim) : 0.0f;
    const float right_pad = st.right_anim * 378.0f;
    const float px0 = left_pad + 18.0f;
    const float px1 = std::max(px0 + 460.0f, W - right_pad - 18.0f);
    const float py0 = 96.0f - (1.0f - a) * 10.0f;
    const float pop_h = 196.0f;
    D2D1_RECT_F pop_rc = D2D1::RectF(px0, py0, px1, py0 + pop_h);
    u.mainseat_pop_rect = pop_rc;

    add_hit(st, D2D1::RectF(0.0f, 52.0f, W, H), HitKind::MainseatMandateBackdrop);
    add_hit(st, pop_rc, HitKind::MainseatMandateBody);

    const auto& snap = mandate_view_->snapshot();
    auto& uis = mandate_view_->ui_state_mut();

    auto bg = make_vgrad(dc, pop_rc.top, pop_rc.bottom, rgba(4, 9, 18, 0.97f * a), rgba(3, 8, 16, 0.96f * a), rgba(4, 10, 20, 0.97f * a));
    dc->FillRectangle(pop_rc, bg.Get());
    dc->FillRectangle(D2D1::RectF(pop_rc.left, pop_rc.top, pop_rc.right, pop_rc.top + 36.0f), solid(dc, rgba(4, 9, 18, 0.96f * a)).Get());
    draw_fade_hline(dc, pop_rc.left + 8.0f, pop_rc.right - 8.0f, pop_rc.top + 0.5f, kChampagne(0.42f * a), 0.85f);
    draw_fade_hline(dc, pop_rc.left + 8.0f, pop_rc.right - 8.0f, pop_rc.bottom - 0.5f, kChampagne(0.28f * a), 0.75f);
    draw_fade_hline(dc, pop_rc.left + 12.0f, pop_rc.right - 12.0f, pop_rc.top + 36.0f, rgba(186, 224, 252, 0.12f * a), 0.65f);

    const float hy = pop_rc.top + 6.0f;
    draw_cross_star(dc, pop_rc.left + 18.0f, hy + 13.0f, 4.0f, true, false, 0.94f * a);
    gpu.draw_tracked_text(L"星 轨 快 览", f.serif_sec.Get(), D2D1::RectF(pop_rc.left + 28.0f, hy + 2.5f, pop_rc.left + 138.0f, hy + 24.0f),
                          solid(dc, kPearl(0.96f * a)).Get(), 0.14f);
    wchar_t rev_b[32]{}; swprintf_s(rev_b, L"r%lld", static_cast<long long>(snap.revision));
    gpu.draw_tracked_text(rev_b, f.mono_xs.Get(), D2D1::RectF(pop_rc.left + 126.0f, hy + 6.0f, pop_rc.left + 170.0f, hy + 22.0f),
                          solid(dc, kMist(0.72f * a)).Get());

    const wchar_t* pnames[5] = { L"全部", L"引擎", L"界面", L"工具", L"文档" };
    float fx = pop_rc.left + 176.0f;
    for (int i = 0; i < 5; ++i) {
        int cnt = count_non_archived(snap, part_from_idx(i));
        wchar_t lbuf[32]{}; swprintf_s(lbuf, L"%s %d", pnames[i], cnt);
        float tw = gpu.measure_tracked_width(lbuf, f.serif_micro.Get(), 0.06f) + 12.0f;
        D2D1_RECT_F frc = D2D1::RectF(fx, hy + 2.0f, fx + tw, hy + 25.0f);
        bool act = (u.mainseat_part_idx == i);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, frc);
        gpu.draw_tracked_text(lbuf, f.serif_micro.Get(), D2D1::RectF(frc.left, frc.top + 3.0f, frc.right, frc.bottom - 2.0f),
                              solid(dc, act ? kChampagneBright(0.98f * a) : (hov ? kPearl(0.90f * a) : kMist(0.64f * a))).Get(),
                              0.06f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        if (act || hov) draw_fade_hline(dc, frc.left + 4.0f, frc.right - 4.0f, frc.bottom - 1.0f, kChampagne(act ? 0.86f * a : 0.44f * a), 0.85f);
        add_hit(st, frc, HitKind::MainseatMandatePart, "", i);
        fx += tw + 8.0f;
    }

    D2D1_RECT_F cls_rc = D2D1::RectF(pop_rc.right - 30.0f, hy + 2.0f, pop_rc.right - 10.0f, hy + 25.0f);
    gpu.draw_tracked_text(L"✕", f.serif_small.Get(), cls_rc,
                          solid(dc, pt_in_rect(st.cursor_x, st.cursor_y, cls_rc) ? kPearl(0.98f * a) : kMist(0.62f * a)).Get(),
                          0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    add_hit(st, cls_rc, HitKind::MainseatMandateBackdrop);

    D2D1_RECT_F orb_rc = D2D1::RectF(cls_rc.left - 120.0f, hy + 2.0f, cls_rc.left - 10.0f, hy + 25.0f);
    bool ohov = pt_in_rect(st.cursor_x, st.cursor_y, orb_rc);
    gpu.draw_tracked_text(L"进入星轨全景 ↗", f.serif_micro.Get(), D2D1::RectF(orb_rc.left, orb_rc.top + 3.0f, orb_rc.right, orb_rc.bottom - 2.0f),
                          solid(dc, ohov ? kChampagneBright(1.0f * a) : kChampagne(0.86f * a)).Get(),
                          0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
    if (ohov) draw_fade_hline(dc, orb_rc.left + 8.0f, orb_rc.right, orb_rc.bottom - 1.0f, kChampagne(0.68f * a), 0.75f);
    add_hit(st, orb_rc, HitKind::MainseatMandateOpenOrbit, uis.selected_mandate_id);

    mandate_ui::UiFilterState flt{};
    flt.partition = part_from_idx(u.mainseat_part_idx);
    auto all_vis = filter_tasks(snap, flt);
    std::vector<const mandate::MandateTask*> ordered;
    for (const auto* tp : all_vis) if (tp->route_health != "deferred_backlog") ordered.push_back(tp);
    for (const auto* tp : all_vis) if (tp->route_health == "deferred_backlog") ordered.push_back(tp);

    const float col_w = 290.0f;
    const float total_w = static_cast<float>(ordered.size()) * col_w;
    const bool scrollable = (total_w > (pop_rc.right - pop_rc.left - 24.0f) + 4.0f);
    const float side_inset = scrollable ? 26.0f : 12.0f;
    D2D1_RECT_F strip_rc = D2D1::RectF(pop_rc.left + side_inset, pop_rc.top + 42.0f, pop_rc.right - side_inset, pop_rc.bottom - 8.0f);
    u.mainseat_max_scroll_x = std::max(0.0f, total_w - (strip_rc.right - strip_rc.left));
    u.mainseat_scroll_x = std::clamp(u.mainseat_scroll_x, 0.0f, u.mainseat_max_scroll_x);

    dc->PushAxisAlignedClip(strip_rc, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    float cx = strip_rc.left - u.mainseat_scroll_x;
    for (size_t idx = 0; idx < ordered.size(); ++idx) {
        const auto& tk = *ordered[idx];
        D2D1_RECT_F crc = D2D1::RectF(cx, strip_rc.top, cx + col_w, strip_rc.bottom);
        if (crc.right < strip_rc.left - 8.0f || crc.left > strip_rc.right + 8.0f) { cx += col_w; continue; }

        bool is_sel = (uis.selected_mandate_id == tk.mandate_id);
        bool chov = pt_in_rect(st.cursor_x, st.cursor_y, crc);

        if (is_sel) {
            dc->FillRectangle(crc, solid(dc, rgba(244, 214, 174, 0.048f * a)).Get());
            draw_fade_hline(dc, crc.left + 10.0f, crc.right - 10.0f, crc.top + 0.8f, kChampagne(0.76f * a), 1.3f);
        } else if (chov) {
            dc->FillRectangle(crc, solid(dc, rgba(182, 210, 238, 0.036f * a)).Get());
        }
        if (idx + 1 < ordered.size()) {
            draw_fade_vline(dc, crc.right - 0.5f, crc.top + 10.0f, crc.bottom - 10.0f, rgba(186, 224, 252, 0.11f * a), 0.65f);
        }

        float ix0 = crc.left + 14.0f, ix1 = crc.right - 14.0f, cy = crc.top + 8.0f;
        float lx = ix0;
        if (mandate::requires_lead_signoff(tk.signoff_tier) && !tk.is_archived) {
            draw_lock_glyph(dc, lx, cy + 3.0f, kChampagne(0.84f * a));
            lx += 11.0f;
        }
        std::wstring dcode = L"[" + utf8_w(tk.parent_d_id.empty() ? tk.mandate_id : tk.parent_d_id) + L"]";
        float dcode_w = gpu.measure_tracked_width(dcode, f.mono_xs.Get(), 0.01f);
        gpu.draw_tracked_text(dcode, f.mono_xs.Get(), D2D1::RectF(lx, cy + 1.0f, lx + dcode_w + 4.0f, cy + 16.0f),
                              solid(dc, kGlacier(0.86f * a)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

        std::wstring st_w = utf8_w(compact_health_zh(tk));
        float st_px = gpu.measure_tracked_width(st_w, f.serif_micro.Get(), 0.02f);
        float part_x0 = lx + dcode_w + 7.0f;
        float part_x1 = std::max(part_x0 + 2.0f, ix1 - st_px - 8.0f);
        std::wstring part_w = utf8_w(short_partition_zh(tk.partition, false));
        if (gpu.measure_tracked_width(part_w, f.body_micro.Get(), 0.0f) > (part_x1 - part_x0)) {
            part_w = utf8_w(short_partition_zh(tk.partition, true));
        }
        gpu.draw_tracked_text(part_w, f.body_micro.Get(), D2D1::RectF(part_x0, cy, part_x1, cy + 16.0f),
                              solid(dc, kMist(0.62f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(st_w, f.serif_micro.Get(), D2D1::RectF(ix1 - st_px - 4.0f, cy, ix1, cy + 16.0f),
                              solid(dc, health_tint(tk, 0.90f * a)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
        cy += 21.0f;

        std::wstring title_w = utf8_w(clean_title_zh(tk.title.empty() ? tk.mandate_id : tk.title));
        gpu.draw_tracked_text(title_w, f.serif_small.Get(), D2D1::RectF(ix0, cy, ix1, cy + 42.0f),
                              solid(dc, is_sel ? kChampagneBright(0.98f * a) : kPearl(0.92f * a)).Get(),
                              0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, false, true);
        cy += 44.0f;

        std::string route_s = "派发 " + mandate::alias_seat_zh(tk.dispatched_to.empty() ? "待派发" : tk.dispatched_to)
                            + " → " + mandate::alias_seat_zh(tk.actual_executor.empty() ? "待接单" : tk.actual_executor);
        gpu.draw_tracked_text(utf8_w(route_s), f.body_micro.Get(), D2D1::RectF(ix0, cy, ix1, cy + 15.0f),
                              solid(dc, kMist(0.64f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        cy += 20.0f;

        cy += draw_shuji_celestial_progress_filament(gpu, tk, ix0, ix1, cy, false, false, st.cursor_x, st.cursor_y, t);

        float fy = crc.bottom - 22.0f;
        if (tk.live_steps.present) {
            wchar_t sb[32]{}; swprintf_s(sb, L"工序 %d/%d", tk.live_steps.done, tk.live_steps.total);
            gpu.draw_tracked_text(sb, f.serif_micro.Get(), D2D1::RectF(ix0, fy + 1.0f, ix0 + 82.0f, crc.bottom - 4.0f),
                                  solid(dc, kMist(0.62f * a)).Get(), 0.03f);
        }
        D2D1_RECT_F jbtn = D2D1::RectF(ix1 - 144.0f, fy, ix1 - 78.0f, crc.bottom - 4.0f);
        D2D1_RECT_F dbtn = D2D1::RectF(ix1 - 74.0f, fy, ix1, crc.bottom - 4.0f);
        gpu.draw_tracked_text(L"定位对话", f.serif_micro.Get(), jbtn,
                              solid(dc, pt_in_rect(st.cursor_x, st.cursor_y, jbtn) ? kPearl(0.96f * a) : kMist(0.64f * a)).Get(),
                              0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        gpu.draw_tracked_text(L"星轨详情 ↗", f.serif_micro.Get(), dbtn,
                              solid(dc, pt_in_rect(st.cursor_x, st.cursor_y, dbtn) ? kChampagneBright(0.98f * a) : kChampagne(0.86f * a)).Get(),
                              0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);

        auto clip_hit = [&](D2D1_RECT_F r, HitKind hk, const std::string& arg) {
            D2D1_RECT_F cl = D2D1::RectF(std::max(r.left, strip_rc.left), std::max(r.top, strip_rc.top), std::min(r.right, strip_rc.right), std::min(r.bottom, strip_rc.bottom));
            if (cl.right > cl.left + 1.0f && cl.bottom > cl.top + 1.0f) add_hit(st, cl, hk, arg);
        };
        clip_hit(crc, HitKind::MainseatMandateOpenOrbit, tk.mandate_id);
        clip_hit(jbtn, HitKind::MainseatMandateJumpConv, tk.mandate_id + "|" + (tk.actual_executor.empty() ? tk.dispatched_to : tk.actual_executor));
        clip_hit(dbtn, HitKind::MainseatMandateOpenOrbit, tk.mandate_id);

        cx += col_w;
    }
    dc->PopAxisAlignedClip();

    auto fill_edge_mask = [&](float x0, float x1, bool left_solid) {
        D2D1_GRADIENT_STOP ms[3] = {
            { 0.00f, rgba(4, 9, 18, left_solid ? 0.97f * a : 0.00f) },
            { 0.56f, rgba(4, 9, 18, 0.88f * a) },
            { 1.00f, rgba(4, 9, 18, left_solid ? 0.00f : 0.97f * a) }
        };
        if (!left_solid) ms[1].position = 0.44f;
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> msc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> mbr;
        if (SUCCEEDED(dc->CreateGradientStopCollection(ms, 3, &msc)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ x0, pop_rc.top + 38.0f }, { x1, pop_rc.top + 38.0f }), msc.Get(), &mbr))) {
            dc->FillRectangle(D2D1::RectF(x0, pop_rc.top + 38.0f, x1, pop_rc.bottom - 2.0f), mbr.Get());
        }
    };
    if (u.mainseat_max_scroll_x > 4.0f) {
        if (u.mainseat_scroll_x > 2.0f) {
            fill_edge_mask(pop_rc.left, pop_rc.left + 38.0f, true);
            D2D1_RECT_F larr = D2D1::RectF(pop_rc.left + 2.0f, pop_rc.top + 88.0f, pop_rc.left + 24.0f, pop_rc.top + 136.0f);
            gpu.draw_tracked_text(L"◂", f.serif_sec.Get(), D2D1::RectF(larr.left, larr.top + 12.0f, larr.right, larr.bottom),
                                  solid(dc, kChampagne(0.88f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
            add_hit(st, larr, HitKind::MainseatMandateScroll, "", -1);
        }
        if (u.mainseat_scroll_x < u.mainseat_max_scroll_x - 2.0f) {
            fill_edge_mask(pop_rc.right - 38.0f, pop_rc.right, false);
            D2D1_RECT_F rarr = D2D1::RectF(pop_rc.right - 24.0f, pop_rc.top + 88.0f, pop_rc.right - 2.0f, pop_rc.top + 136.0f);
            gpu.draw_tracked_text(L"▸", f.serif_sec.Get(), D2D1::RectF(rarr.left, rarr.top + 12.0f, rarr.right, rarr.bottom),
                                  solid(dc, kChampagne(0.88f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
            add_hit(st, rarr, HitKind::MainseatMandateScroll, "", +1);
        }
    }
}

#else
void StudioChrome::render_mainseat_mandate_icon(GpuRenderer&, StudioState&, float&, float, bool, float) {}
void StudioChrome::render_mainseat_mandate_popover(GpuRenderer&, StudioState&, float, float, float) {}
#endif

} // namespace shuji
