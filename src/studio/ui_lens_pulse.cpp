// ShuJi v1.3.0 — Right Observatory Tab 5: Built-In Pulse Sync Timeline (全员脉搏 + 公共契约速查)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include <algorithm>
#include <cstdio>

namespace shuji {

using namespace uidraw;

void StudioChrome::render_lens_pulse_timeline(GpuRenderer& gpu, StudioState& st, float pad_l, float pad_r, float& y, float /*t*/) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();

    gpu.draw_tracked_text(L"全员脉搏 · Pulse Sync", f.serif_sec.Get(),
                          D2D1::RectF(pad_l, y, pad_r - 92, y + 22), solid(dc, rgba(224, 240, 255, 0.92f)).Get(), 0.14f);
    D2D1_RECT_F rf_rc = D2D1::RectF(pad_r - 86, y - 2, pad_r, y + 24);
    bool rh = pt_in_rect(st.cursor_x, st.cursor_y, rf_rc);
    gpu.draw_tracked_text(L"↻ 刷新脉搏", f.serif_small.Get(), D2D1::RectF(rf_rc.left, rf_rc.top + 3, rf_rc.right, rf_rc.bottom),
                          solid(dc, rh ? rgba(255, 246, 235) : rgba(146, 218, 255, 0.88f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    add_hit(st, rf_rc, HitKind::PulseRefresh);
    y += 26.0f;

    wchar_t meta[96];
    std::swprintf(meta, 96, L"独立游标无感同步 · seq #%lld · 公共契约 %d 项",
                  st.ov.collab.pulse_latest_seq, st.ov.collab.shared_contracts_count);
    gpu.draw_tracked_text(meta, f.mono_xs.Get(), D2D1::RectF(pad_l, y, pad_r, y + 18),
                          solid(dc, rgba(146, 194, 232, 0.74f)).Get());
    y += 22.0f;

    // Seat filter chips
    struct FChip { const wchar_t* lbl; const char* key; };
    const FChip chips[5] = {
        { L"全部", "" }, { L"主控", "pm" }, { L"核心", "core" }, { L"3D", "art3d" }, { L"Codex", "core" }
    };
    float fx = pad_l;
    for (int i = 0; i < 5; ++i) {
        float cw = 54.0f;
        D2D1_RECT_F crc = D2D1::RectF(fx, y, fx + cw, y + 22.0f);
        bool act = (st.ov.collab.pulse_filter_seat == chips[i].key);
        dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 6.0f, 6.0f),
                                 solid(dc, act ? rgba(132, 206, 255, 0.22f) : rgba(132, 206, 255, 0.06f)).Get());
        gpu.draw_tracked_text(chips[i].lbl, f.serif_micro.Get(), D2D1::RectF(crc.left, crc.top + 3, crc.right, crc.bottom),
                              solid(dc, act ? rgba(255, 255, 255) : rgba(172, 206, 236, 0.74f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_CENTER);
        add_hit(st, crc, HitKind::PulseFilterSeat, chips[i].key);
        fx += cw + 6.0f;
    }
    y += 30.0f;
    draw_horiz_fade_line(dc, pad_l, pad_r, y, rgba(162, 214, 255, 0.16f), 1.0f);
    y += 12.0f;

    if (st.ov.collab.pulse_events.empty()) {
        D2D1_RECT_F erc = D2D1::RectF(pad_l, y, pad_r, y + 76.0f);
        gpu.draw_frosted_block(erc, 0.62f, 0.46f);
        gpu.draw_tracked_text(L"暂无团队脉搏事件", f.serif_small.Get(),
                              D2D1::RectF(pad_l + 14, y + 16, pad_r - 14, y + 36), solid(dc, rgba(218, 236, 252, 0.88f)).Get());
        gpu.draw_tracked_text(L"房间共识、看板推进、门禁通过及 Codex 看板动态将自动按 seq 实时汇聚于此。", f.body_micro.Get(),
                              D2D1::RectF(pad_l + 14, y + 40, pad_r - 14, y + 70), solid(dc, rgba(146, 182, 214, 0.68f)).Get());
        y += 88.0f;
        return;
    }

    for (const auto& ev : st.ov.collab.pulse_events) {
        bool is_blk = (ev.stage.find("阻碍") != std::string::npos);
        bool is_con = (ev.stage.find("共识") != std::string::npos || ev.stage.find("通过") != std::string::npos);
        float ch = ev.next_step.empty() ? 58.0f : 74.0f;
        D2D1_RECT_F crc = D2D1::RectF(pad_l - 2, y, pad_r + 2, y + ch);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, crc);
        dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 8.0f, 8.0f),
                                 solid(dc, hov ? rgba(146, 206, 252, 0.10f) : rgba(8, 22, 44, 0.42f)).Get());
        D2D1_COLOR_F dot_c = is_blk ? rgba(246, 134, 120, 0.96f) : (is_con ? rgba(248, 214, 152, 0.94f) : rgba(126, 212, 255, 0.90f));
        dc->FillEllipse(D2D1::Ellipse({ pad_l + 9.0f, y + 15.0f }, 3.0f, 3.0f), solid(dc, dot_c).Get());

        std::string hdr = "[" + ev.stage + "] " + ev.actor_seat +
            (!ev.task_code.empty() ? (" · " + ev.task_code) : (!ev.room_id.empty() ? (" · " + ev.room_id) : ""));
        gpu.draw_tracked_text(utf8_w(hdr), f.serif_small.Get(),
                              D2D1::RectF(pad_l + 18, y + 6, pad_r - 56, y + 24),
                              solid(dc, is_blk ? rgba(255, 204, 194) : rgba(232, 244, 255, 0.94f)).Get(),
                              0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(L"#" + std::to_wstring(ev.seq), f.mono_xs.Get(),
                              D2D1::RectF(pad_r - 54, y + 8, pad_r - 8, y + 22),
                              solid(dc, rgba(138, 174, 206, 0.62f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);

        gpu.draw_tracked_text(utf8_w(ev.summary), f.body_micro.Get(),
                              D2D1::RectF(pad_l + 18, y + 27, pad_r - 8, y + 52),
                              solid(dc, rgba(196, 222, 246, 0.86f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        if (!ev.next_step.empty()) {
            gpu.draw_tracked_text(L"下一步: " + utf8_w(ev.next_step), f.mono_xs.Get(),
                                  D2D1::RectF(pad_l + 18, y + 53, pad_r - 8, y + 69),
                                  solid(dc, rgba(132, 206, 248, 0.72f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        }
        if (!ev.room_id.empty()) add_hit(st, crc, HitKind::BlockerJumpRoom, ev.room_id);
        else if (!ev.actor_seat.empty()) add_hit(st, crc, HitKind::SeatRow, ev.actor_seat);
        y += ch + 8.0f;
    }
}

} // namespace shuji
