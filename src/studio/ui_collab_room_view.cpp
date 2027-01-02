// ShuJi v1.3.1 — Native Collab Room Viewport (Multi-Speaker Stream, Consensus Card, Archive Action & Global Blocker Strip)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_markdown.hpp"
#include "vendor_icons.hpp"
#include <algorithm>
#include <cstdio>

namespace shuji {

using namespace uidraw;

void StudioChrome::render_global_blocker_strip(GpuRenderer& gpu, StudioState& st, float W, float left_pad) {
    if (st.pure_canvas || st.xray_on() || st.intro_active) return;
    const CollabRoomUiItem* blocked_room = nullptr;
    for (const auto& r : st.ov.collab.collab_rooms) {
        if (r.status == "BLOCKED_ALERT") { blocked_room = &r; break; }
    }
    if (!blocked_room) return;
    if (st.ov.collab.left_section == 1 && st.ov.collab.active_room_id == blocked_room->room_id && st.view_mode == kViewStage) return;

    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    float safe_l = std::max(left_pad, st.left_anim * 312.0f) + 18.0f;
    float safe_r = W - st.right_anim * 380.0f - 18.0f;
    float avail = std::max(280.0f, safe_r - safe_l);
    float bw = std::min(740.0f, avail);
    float bx0 = safe_l + (avail - bw) * 0.5f;
    D2D1_RECT_F rc = D2D1::RectF(bx0, 54.0f, bx0 + bw, 88.0f);
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rc, 9.0f, 9.0f);
    dc->FillRoundedRectangle(rr, make_vgrad(dc, rc.top, rc.bottom, rgba(72, 22, 20, 0.90f), rgba(44, 14, 16, 0.92f), rgba(32, 10, 14, 0.94f)).Get());
    dc->DrawRoundedRectangle(rr, solid(dc, rgba(246, 138, 122, 0.68f)).Get(), 1.0f);

    std::string txt = "⚠ 枢机阻碍提醒 · " + blocked_room->title + " — " +
        (blocked_room->blocker_summary.empty() ? "已满 4 轮自动协商待裁决" : blocked_room->blocker_summary);
    gpu.draw_tracked_text(utf8_w(txt), f.serif_small.Get(),
                          D2D1::RectF(rc.left + 14.0f, rc.top + 7.0f, rc.right - 148.0f, rc.bottom - 5.0f),
                          solid(dc, rgba(255, 228, 216, 0.96f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

    D2D1_RECT_F btn = D2D1::RectF(rc.right - 140.0f, rc.top + 5.0f, rc.right - 10.0f, rc.bottom - 5.0f);
    bool hov = pt_in_rect(st.cursor_x, st.cursor_y, btn);
    dc->FillRoundedRectangle(D2D1::RoundedRect(btn, 7.0f, 7.0f),
                             solid(dc, hov ? rgba(248, 164, 132, 0.96f) : rgba(240, 136, 114, 0.84f)).Get());
    gpu.draw_tracked_text(L"立即前往房间裁决", f.serif_micro.Get(),
                          D2D1::RectF(btn.left, btn.top + 3.0f, btn.right, btn.bottom),
                          solid(dc, rgba(16, 6, 8, 0.98f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_CENTER);
    add_hit(st, btn, HitKind::BlockerJumpRoom, blocked_room->room_id);
}

void StudioChrome::render_collab_room_stage(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F stage_rc, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const auto& rm = st.ov.collab.active_room_detail;
    const float lens_inset = st.right_anim * 380.0f;
    const float vis_r = std::max(stage_rc.left + 360.0f, stage_rc.right - lens_inset);
    const float pw = vis_r - stage_rc.left;
    const float col_w = std::min(752.0f, std::max(320.0f, pw - 96.0f));
    const float col_x0 = stage_rc.left + (pw - col_w) * 0.5f;
    const float col_x1 = col_x0 + col_w;
    const float top_bar_h = 44.0f;
    const float floor_h = std::max(128.0f, st.ov.collab.composer_box_h[0] + 48.0f);
    const bool interactive = (!st.pure_canvas && !st.xray_on() && !st.lightbox_open && !st.conv_picker_open && !st.ov.settings_open && !st.ov.collab.new_room_open);

    // Smoked readability column veil
    {
        float vl = std::max(stage_rc.left, col_x0 - 88.0f);
        float vr = std::min(vis_r, col_x1 + 96.0f);
        D2D1_GRADIENT_STOP gs[4] = {
            { 0.00f, rgba(2, 6, 15, 0.00f) }, { 0.11f, rgba(2, 6, 16, 0.74f) },
            { 0.89f, rgba(2, 6, 16, 0.74f) }, { 1.00f, rgba(2, 6, 15, 0.00f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
        dc->CreateGradientStopCollection(gs, 4, &sc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ vl, stage_rc.top }, { vr, stage_rc.top }), sc.Get(), &br);
        dc->FillRectangle(D2D1::RectF(vl, stage_rc.top + top_bar_h, vr, stage_rc.bottom), br.Get());
    }

    // 1. Pinned Collab Room Header with participant icons, turn meter & [✓ 已阅归档]
    {
        D2D1_RECT_F hbar = D2D1::RectF(stage_rc.left, stage_rc.top, vis_r, stage_rc.top + top_bar_h);
        dc->FillRectangle(D2D1::RectF(stage_rc.left, stage_rc.top, vis_r, stage_rc.top + top_bar_h), solid(dc, rgba(2, 7, 17, 0.62f)).Get());
        draw_horiz_fade_line(dc, hbar.left + 12.0f, hbar.right - 12.0f, hbar.bottom - 0.5f, rgba(244, 214, 182, 0.24f), 0.85f);

        float lx = hbar.left + 26.0f;
        int mi = 0;
        for (const auto& mb : rm.members) {
            if (mi >= 4) break;
            icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(mb.platform, mb.platform),
                                         lx + static_cast<float>(mi) * 14.0f, hbar.top + 22.0f, 15.0f, rm.status == "BLOCKED_ALERT", false, 0.96f);
            ++mi;
        }
        lx += std::max(1, mi) * 14.0f + 12.0f;
        std::string kind_s = (rm.room_kind == "task_long") ? "长任务协同" : "内部讨论室";
        std::string hdr = kind_s + " · " + rm.title + (rm.linked_task_code.empty() ? "" : (" [" + rm.linked_task_code + "]"));
        gpu.draw_tracked_text(utf8_w(hdr), f.serif_small.Get(),
                              D2D1::RectF(lx, hbar.top + 12.0f, hbar.right - 250.0f, hbar.top + 32.0f),
                              solid(dc, rgba(242, 248, 255, 0.95f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

        wchar_t tbuf[48];
        std::swprintf(tbuf, 48, L"自动轮次 %d/%d", rm.auto_turn_count, rm.max_auto_turns);
        gpu.draw_tracked_text(tbuf, f.mono_xs.Get(),
                              D2D1::RectF(hbar.right - 246.0f, hbar.top + 14.0f, hbar.right - 134.0f, hbar.top + 30.0f),
                              solid(dc, rm.status == "BLOCKED_ALERT" ? rgba(246, 138, 126) : rgba(164, 218, 255, 0.86f)).Get(),
                              0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);

        D2D1_RECT_F arch_rc = D2D1::RectF(hbar.right - 124.0f, hbar.top + 8.0f, hbar.right - 16.0f, hbar.top + 35.0f);
        bool is_arch = (rm.status == "ARCHIVED");
        bool ahov = interactive && !is_arch && pt_in_rect(st.cursor_x, st.cursor_y, arch_rc);
        dc->FillRoundedRectangle(D2D1::RoundedRect(arch_rc, 7.0f, 7.0f),
                                 solid(dc, is_arch ? rgba(132, 174, 210, 0.10f)
                                                   : (ahov ? rgba(246, 216, 162, 0.28f) : rgba(244, 210, 156, 0.15f))).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(arch_rc, 7.0f, 7.0f),
                                 solid(dc, is_arch ? rgba(142, 178, 210, 0.22f) : rgba(246, 216, 162, 0.48f)).Get(), 0.75f);
        gpu.draw_tracked_text(is_arch ? L"✓ 已阅归档" : L"✓ 已阅归档", f.serif_micro.Get(),
                              D2D1::RectF(arch_rc.left, arch_rc.top + 5.0f, arch_rc.right, arch_rc.bottom),
                              solid(dc, is_arch ? rgba(154, 186, 216, 0.64f) : rgba(255, 238, 204, 0.96f)).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (interactive && !is_arch && !rm.room_id.empty()) add_hit(st, arch_rc, HitKind::CollabRoomArchive, rm.room_id);
    }

    D2D1_RECT_F msg_area = D2D1::RectF(stage_rc.left, stage_rc.top + top_bar_h, vis_r,
                                       std::max(stage_rc.top + top_bar_h + 120.0f, stage_rc.bottom - floor_h));
    dc->PushAxisAlignedClip(msg_area, D2D1_ANTIALIAS_MODE_ALIASED);

    float y = msg_area.top + 16.0f - st.ov.collab.room_scroll;
    const float y0 = y;

    // 2. Room Blocker Alert Banner inside room
    if (rm.status == "BLOCKED_ALERT") {
        D2D1_RECT_F brc = D2D1::RectF(col_x0, y, col_x1, y + 66.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(brc, 10.0f, 10.0f), solid(dc, rgba(72, 20, 18, 0.72f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(brc, 10.0f, 10.0f), solid(dc, rgba(246, 134, 120, 0.68f)).Get(), 1.0f);
        gpu.draw_tracked_text(L"⚠ 讨论已触发硬熔断 · 等待总监裁决", f.serif_act.Get(),
                              D2D1::RectF(brc.left + 16, brc.top + 10, brc.right - 16, brc.top + 30),
                              solid(dc, rgba(255, 216, 204, 0.98f)).Get(), 0.04f);
        std::string bsub = (rm.blocker_summary.empty() ? "AI 连续协商未达成一致。" : rm.blocker_summary) + "（总监在下方发令后自动重置轮次 0/4 并解封）";
        gpu.draw_tracked_text(utf8_w(bsub), f.body_micro.Get(),
                              D2D1::RectF(brc.left + 16, brc.top + 34, brc.right - 16, brc.bottom - 8),
                              solid(dc, rgba(246, 194, 182, 0.88f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        y += 80.0f;
    }

    // 3. Room Messages (100% lossless full history)
    for (size_t i = 0; i < st.ov.collab.active_room_msgs.size(); ++i) {
        const auto& m = st.ov.collab.active_room_msgs[i];
        if (m.kind == "consensus_card") {
            const float inner_w = std::max(180.0f, col_w - 32.0f);
            const D2D1_COLOR_F plan_col = rgba(238, 246, 255, 0.94f);
            const D2D1_COLOR_F div_col = rgba(196, 226, 252, 0.88f);
            std::string ptxt = m.plan_summary.empty() ? m.body_md : m.plan_summary;
            float plan_h = std::max(22.0f, md::measure_markdown_height(gpu, dc, ptxt, inner_w, plan_col));
            std::vector<std::pair<std::string, float>> div_rows;
            float div_total_h = 0.0f;
            for (const auto& [seat, task] : m.division) {
                std::string line = "• **" + seat + "**  →  " + task;
                float rh = std::max(20.0f, md::measure_markdown_height(gpu, dc, line, inner_w - 8.0f, div_col));
                div_rows.push_back({ std::move(line), rh });
                div_total_h += rh + 4.0f;
            }
            float ch = 48.0f + plan_h + (div_rows.empty() ? 8.0f : (10.0f + div_total_h));
            D2D1_RECT_F crc = D2D1::RectF(col_x0, y, col_x1, y + ch);
            gpu.draw_optical_glass_card(crc, 12.0f, 0.84f, 0.72f, 0.42f, true, true);
            gpu.draw_tracked_text(L"✦ 《讨论共识：最终实施方案与分工卡》", f.serif_act.Get(),
                                  D2D1::RectF(crc.left + 16, crc.top + 12, crc.right - 140, crc.top + 32),
                                  solid(dc, rgba(252, 224, 172, 0.98f)).Get(), 0.04f);
            gpu.draw_tracked_text(L"免拍板 · 组员已立即执行", f.mono_xs.Get(),
                                  D2D1::RectF(crc.right - 160, crc.top + 14, crc.right - 16, crc.top + 30),
                                  solid(dc, rgba(124, 232, 196, 0.92f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            float dy = md::render_markdown_block(gpu, dc, ptxt, crc.left + 16, crc.right - 16, crc.top + 38, plan_col, msg_area.top, msg_area.bottom);
            dy += 6.0f;
            for (const auto& [line, rh] : div_rows) {
                dy = md::render_markdown_block(gpu, dc, line, crc.left + 20, crc.right - 16, dy, div_col, msg_area.top, msg_area.bottom);
                dy += 4.0f;
            }
            y += ch + 18.0f;
            continue;
        }

        bool is_dir = (m.role == "director" || m.role == "user");
        if (is_dir) {
            float max_bw = std::min(col_w * 0.74f, 520.0f);
            D2D1_COLOR_F ucol = rgba(246, 250, 255, 0.96f);
            float hmd = md::measure_markdown_height(gpu, dc, m.body_md, max_bw - 32.0f, ucol);
            float bub_h = hmd + 32.0f;
            D2D1_RECT_F brc = D2D1::RectF(col_x1 - max_bw, y, col_x1, y + bub_h);
            gpu.draw_optical_glass_card(brc, 14.0f, 0.76f, 0.62f, 0.28f, true, false);
            gpu.draw_tracked_text(L"总监插话 · 轮次归零", f.mono_xs.Get(),
                                  D2D1::RectF(brc.left + 14, brc.top + 6, brc.right - 14, brc.top + 20),
                                  solid(dc, rgba(248, 218, 174, 0.88f)).Get());
            md::render_markdown_block(gpu, dc, m.body_md, brc.left + 14, brc.right - 14, brc.top + 22, ucol, msg_area.top, msg_area.bottom);
            y = brc.bottom + 18.0f;
            continue;
        }

        icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(m.platform, m.platform),
                                     col_x0 + 8.0f, y + 10.0f, 15.0f, m.kind == "blocker_card", false, 0.95f);
        std::string hdr = m.author_seat + "  ·  " + ui_platform_full_name(m.platform);
        gpu.draw_tracked_text(utf8_w(hdr), f.serif_seat.Get(), D2D1::RectF(col_x0 + 24, y, col_x1 - 70, y + 20),
                              solid(dc, rgba(232, 244, 255, 0.94f)).Get(), 0.04f);
        gpu.draw_tracked_text(utf8_w(m.ts_label), f.mono_xs.Get(), D2D1::RectF(col_x1 - 68, y + 3, col_x1, y + 18),
                              solid(dc, rgba(138, 174, 206, 0.56f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        y += 24.0f;
        y = md::render_markdown_block(gpu, dc, m.body_md, col_x0 + 6.0f, col_x1, y, rgba(224, 236, 248, 0.92f), msg_area.top, msg_area.bottom);
        y += 18.0f;
    }

    float view_h = std::max(1.0f, msg_area.bottom - msg_area.top);
    st.ov.collab.room_max_scroll = std::max(0.0f, (y - y0) + 32.0f - view_h);
    st.ov.collab.room_scroll = std::clamp(st.ov.collab.room_scroll, 0.0f, st.ov.collab.room_max_scroll);
    dc->PopAxisAlignedClip();

    render_composer_floor(gpu, st, D2D1::RectF(stage_rc.left, stage_rc.top, vis_r, stage_rc.bottom), 0, t);
}

} // namespace shuji
