// ShuJi v1.3.0 — Dual-Section Star Vein Switcher (单独对话 vs 任务协同) & Collab Rooms List + Modal
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "vendor_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;

namespace {

void draw_room_chevron(ID2D1DeviceContext2* dc, float cx, float cy, bool collapsed, D2D1_COLOR_F col) {
    auto br = solid(dc, col);
    if (collapsed) {
        dc->DrawLine({ cx - 2.2f, cy - 3.6f }, { cx + 2.4f, cy }, br.Get(), 1.25f);
        dc->DrawLine({ cx + 2.4f, cy }, { cx - 2.2f, cy + 3.6f }, br.Get(), 1.25f);
    } else {
        dc->DrawLine({ cx - 3.6f, cy - 1.8f }, { cx, cy + 2.4f }, br.Get(), 1.25f);
        dc->DrawLine({ cx, cy + 2.4f }, { cx + 3.6f, cy - 1.8f }, br.Get(), 1.25f);
    }
}

std::wstring room_status_badge(const CollabRoomUiItem& r, D2D1_COLOR_F& out_col) {
    if (r.status == "BLOCKED_ALERT") {
        out_col = rgba(246, 138, 126, 0.96f);
        return L"⚠ 重大阻碍";
    }
    if (r.status == "CONCLUDED_UNREAD") {
        out_col = rgba(248, 214, 152, 0.96f);
        return L"已定方案·待阅";
    }
    if (r.status == "ARCHIVED") {
        out_col = rgba(142, 178, 212, 0.64f);
        return L"已阅归档";
    }
    out_col = rgba(128, 220, 255, 0.90f);
    wchar_t buf[32];
    std::swprintf(buf, 32, L"讨论中 %d/%d", r.auto_turn_count, r.max_auto_turns);
    return buf;
}

} // namespace

float StudioChrome::render_left_section_switcher(GpuRenderer& gpu, StudioState& st, float xoff, float dw, float y) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();

    int unread_or_blk = 0;
    bool has_blk = false;
    for (const auto& r : st.ov.collab.collab_rooms) {
        if (r.status == "BLOCKED_ALERT") { has_blk = true; ++unread_or_blk; }
        else if (r.status == "CONCLUDED_UNREAD" && r.director_read == 0) ++unread_or_blk;
    }

    D2D1_RECT_F pill = D2D1::RectF(xoff + 16.0f, y, xoff + dw - 16.0f, y + 32.0f);
    dc->FillRoundedRectangle(D2D1::RoundedRect(pill, 9.0f, 9.0f), solid(dc, rgba(8, 20, 40, 0.56f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(pill, 9.0f, 9.0f), solid(dc, rgba(164, 214, 250, 0.16f)).Get(), 0.75f);

    float half_w = (pill.right - pill.left) * 0.5f;
    D2D1_RECT_F solo_rc = D2D1::RectF(pill.left + 2.0f, pill.top + 2.0f, pill.left + half_w - 1.0f, pill.bottom - 2.0f);
    D2D1_RECT_F room_rc = D2D1::RectF(pill.left + half_w + 1.0f, pill.top + 2.0f, pill.right - 2.0f, pill.bottom - 2.0f);
    bool s_act = (st.ov.collab.left_section == 0);
    bool r_act = (st.ov.collab.left_section == 1);
    bool s_hov = pt_in_rect(st.cursor_x, st.cursor_y, solo_rc);
    bool r_hov = pt_in_rect(st.cursor_x, st.cursor_y, room_rc);

    auto draw_seg = [&](D2D1_RECT_F rc, bool act, bool hov, bool warm, const std::wstring& lbl) {
        if (act) {
            D2D1_COLOR_F c0 = warm ? rgba(244, 208, 164, 0.18f) : rgba(132, 206, 255, 0.18f);
            D2D1_COLOR_F c1 = warm ? rgba(244, 208, 164, 0.08f) : rgba(132, 206, 255, 0.07f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(rc, 7.0f, 7.0f), make_vgrad(dc, rc.top, rc.bottom, c0, c1, c1).Get());
            draw_horiz_fade_line(dc, rc.left + 10.0f, rc.right - 10.0f, rc.top + 0.6f,
                                 warm ? rgba(248, 220, 182, 0.44f) : rgba(186, 230, 255, 0.40f), 0.75f);
        } else if (hov) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(rc, 7.0f, 7.0f), solid(dc, rgba(164, 214, 250, 0.07f)).Get());
        }
        gpu.draw_tracked_text(lbl, f.serif_small.Get(),
                              D2D1::RectF(rc.left, rc.top + 5.0f, rc.right, rc.bottom),
                              solid(dc, act ? rgba(248, 252, 255) : rgba(176, 208, 236, 0.74f)).Get(),
                              0.08f, DWRITE_TEXT_ALIGNMENT_CENTER);
    };

    draw_seg(solo_rc, s_act, s_hov, false, L"单独对话");
    std::wstring rlbl = L"任务协同";
    if (unread_or_blk > 0) rlbl += L" · " + std::to_wstring(unread_or_blk);
    draw_seg(room_rc, r_act, r_hov, has_blk || unread_or_blk > 0, rlbl);

    if (unread_or_blk > 0 && !r_act) {
        dc->FillEllipse(D2D1::Ellipse({ room_rc.right - 11.0f, room_rc.top + 8.0f }, 3.0f, 3.0f),
                        solid(dc, has_blk ? rgba(246, 128, 116, 0.96f) : rgba(248, 214, 152, 0.94f)).Get());
    }

    add_hit(st, solo_rc, HitKind::LeftSectionSwitch, "solo", 0);
    add_hit(st, room_rc, HitKind::LeftSectionSwitch, "rooms", 1);
    return y + 38.0f;
}

void StudioChrome::render_left_collab_rooms_body(GpuRenderer& gpu, StudioState& st, float xoff, float dw, D2D1_RECT_F scroll_rc) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const bool cursor_in_scroll = pt_in_rect(st.cursor_x, st.cursor_y, scroll_rc);

    auto add_rail_hit = [&](D2D1_RECT_F r, HitKind kind, const std::string& sarg = "", int iarg = 0) {
        D2D1_RECT_F cr = D2D1::RectF(
            std::max(r.left, scroll_rc.left), std::max(r.top, scroll_rc.top),
            std::min(r.right, scroll_rc.right), std::min(r.bottom, scroll_rc.bottom));
        if (cr.right > cr.left && cr.bottom > cr.top) add_hit(st, cr, kind, sarg, iarg);
    };

    struct RoomBucket { std::string key; std::wstring title; std::vector<const CollabRoomUiItem*> items; };
    RoomBucket buckets[3] = {
        { "task_long",    L"长任务对话",     {} },
        { "temp_discuss", L"内部临时讨论室", {} },
        { "archived",     L"已阅归档",       {} }
    };
    for (const auto& r : st.ov.collab.collab_rooms) {
        if (r.status == "ARCHIVED") buckets[2].items.push_back(&r);
        else if (r.room_kind == "task_long") buckets[0].items.push_back(&r);
        else buckets[1].items.push_back(&r);
    }

    float cy = 0.0f;
    const float origin_y = scroll_rc.top + 8.0f;
    const float kHdrH = 34.0f;
    const float kCardH = 66.0f;

    for (const auto& b : buckets) {
        bool collapsed = (st.ov.collab.collapsed_room_groups.count(b.key) > 0);
        float hy = origin_y + cy - st.rail_scroll;
        D2D1_RECT_F hrc = D2D1::RectF(xoff + 14.0f, hy + 2.0f, xoff + dw - 14.0f, hy + kHdrH - 2.0f);
        bool hhov = cursor_in_scroll && pt_in_rect(st.cursor_x, st.cursor_y, hrc);
        if (hhov || collapsed) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(hrc, 7.0f, 7.0f),
                                     solid(dc, hhov ? rgba(154, 210, 252, 0.09f) : rgba(132, 192, 240, 0.04f)).Get());
        }
        draw_room_chevron(dc, hrc.left + 10.0f, (hrc.top + hrc.bottom) * 0.5f, collapsed, rgba(176, 214, 246, 0.84f));
        gpu.draw_tracked_text(b.title, f.serif_ws.Get(), D2D1::RectF(hrc.left + 21.0f, hrc.top + 5.0f, hrc.right - 36.0f, hrc.bottom),
                              solid(dc, rgba(226, 240, 252, 0.90f)).Get(), 0.04f);
        gpu.draw_tracked_text(std::to_wstring(b.items.size()), f.mono_xs.Get(),
                              D2D1::RectF(hrc.right - 34.0f, hrc.top + 7.0f, hrc.right - 8.0f, hrc.bottom),
                              solid(dc, rgba(154, 194, 230, 0.72f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        add_rail_hit(hrc, HitKind::RoomGroupToggle, b.key);
        cy += kHdrH;

        if (!collapsed) {
            if (b.items.empty()) {
                float ey = origin_y + cy - st.rail_scroll;
                gpu.draw_tracked_text(b.key == "archived" ? L"暂无已阅归档记录" : L"暂无进行中的协同房间",
                                      f.body_micro.Get(), D2D1::RectF(xoff + 28.0f, ey + 4.0f, xoff + dw - 18.0f, ey + 24.0f),
                                      solid(dc, rgba(136, 168, 198, 0.50f)).Get());
                cy += 28.0f;
            } else {
                for (const CollabRoomUiItem* rp : b.items) {
                    float dy = origin_y + cy - st.rail_scroll;
                    D2D1_RECT_F crc = D2D1::RectF(xoff + 12.0f, dy + 2.0f, xoff + dw - 12.0f, dy + kCardH - 2.0f);
                    bool act = (st.ov.collab.active_room_id == rp->room_id);
                    bool hov = cursor_in_scroll && pt_in_rect(st.cursor_x, st.cursor_y, crc);
                    bool is_blk = (rp->status == "BLOCKED_ALERT");
                    bool is_unr = (rp->status == "CONCLUDED_UNREAD" && rp->director_read == 0);

                    if (act) {
                        D2D1_COLOR_F c0 = is_blk ? rgba(240, 124, 114, 0.18f) : (is_unr ? rgba(244, 210, 162, 0.16f) : rgba(136, 206, 255, 0.15f));
                        D2D1_COLOR_F c1 = rgba(10, 24, 48, 0.14f);
                        dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 9.0f, 9.0f), make_vgrad(dc, crc.top, crc.bottom, c0, c1, c1).Get());
                        D2D1_COLOR_F bar_c = is_blk ? rgba(246, 132, 120, 0.96f) : (is_unr ? rgba(248, 214, 152, 0.96f) : rgba(154, 220, 255, 0.94f));
                        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(crc.left + 1.2f, crc.top + 12.0f, crc.left + 3.4f, crc.bottom - 12.0f), 1.1f, 1.1f),
                                                 solid(dc, bar_c).Get());
                    } else if (hov) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 9.0f, 9.0f), solid(dc, rgba(164, 214, 250, 0.075f)).Get());
                    }

                    // Multi-vendor participant icon cluster (up to 3 overlapping mini astrolabes)
                    float ix = crc.left + 18.0f;
                    int drawn_m = 0;
                    for (const auto& mb : rp->members) {
                        if (drawn_m >= 3) break;
                        icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(mb.platform, mb.platform),
                                                     ix + static_cast<float>(drawn_m) * 11.0f, crc.top + 19.0f, 13.0f, is_blk, false, 0.96f);
                        ++drawn_m;
                    }
                    if (drawn_m == 0) draw_mini_star(dc, ix, crc.top + 19.0f, 4.5f, is_blk || is_unr, 0.92f);

                    D2D1_COLOR_F bcol{};
                    std::wstring badge = room_status_badge(*rp, bcol);
                    gpu.draw_tracked_text(badge, f.mono_xs.Get(),
                                          D2D1::RectF(crc.right - 98.0f, crc.top + 9.0f, crc.right - 10.0f, crc.top + 25.0f),
                                          solid(dc, bcol).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);

                    float title_x = crc.left + 18.0f + std::max(1, drawn_m) * 11.0f + 8.0f;
                    gpu.draw_tracked_text(utf8_w(rp->title), f.serif_seat.Get(),
                                          D2D1::RectF(title_x, crc.top + 7.0f, crc.right - 96.0f, crc.top + 26.0f),
                                          solid(dc, rgba(238, 246, 255, 0.95f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

                    std::string sub = !rp->blocker_summary.empty() ? rp->blocker_summary
                                    : (!rp->preview.empty() ? rp->preview : (rp->room_id + " · " + std::to_string(rp->message_count) + " 条消息"));
                    gpu.draw_tracked_text(utf8_w(sub), f.body_micro.Get(),
                                          D2D1::RectF(crc.left + 12.0f, crc.top + 32.0f, crc.right - 10.0f, crc.bottom - 6.0f),
                                          solid(dc, rgba(154, 188, 220, 0.68f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

                    add_rail_hit(crc, HitKind::CollabRoomRow, rp->room_id);
                    cy += kCardH;
                }
            }
        }
        cy += 6.0f;
    }

    float by = origin_y + cy - st.rail_scroll;
    D2D1_RECT_F nr_rc = D2D1::RectF(xoff + 18.0f, by + 4.0f, xoff + dw - 18.0f, by + 34.0f);
    bool nhov = cursor_in_scroll && pt_in_rect(st.cursor_x, st.cursor_y, nr_rc);
    dc->FillRoundedRectangle(D2D1::RoundedRect(nr_rc, 8.0f, 8.0f),
                             solid(dc, nhov ? rgba(244, 214, 182, 0.18f) : rgba(244, 214, 182, 0.09f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(nr_rc, 8.0f, 8.0f),
                             solid(dc, rgba(246, 218, 185, nhov ? 0.44f : 0.22f)).Get(), 0.75f);
    gpu.draw_tracked_text(L"✦ 新建协同讨论室", f.serif_small.Get(),
                          D2D1::RectF(nr_rc.left, nr_rc.top + 6.0f, nr_rc.right, nr_rc.bottom),
                          solid(dc, rgba(255, 244, 228, 0.95f)).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_CENTER);
    add_rail_hit(nr_rc, HitKind::NewRoomOpen);
    cy += 48.0f;

    float view_h = std::max(1.0f, scroll_rc.bottom - scroll_rc.top);
    st.rail_max_scroll = std::max(0.0f, cy + 12.0f - view_h);
    st.rail_scroll = std::clamp(st.rail_scroll, 0.0f, st.rail_max_scroll);
}

void StudioChrome::render_new_room_modal(GpuRenderer& gpu, StudioState& st, float W, float H, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    dc->FillRectangle(D2D1::RectF(0, 0, W, H), solid(dc, rgba(1, 4, 12, 0.64f)).Get());
    add_hit(st, D2D1::RectF(0, 0, W, H), HitKind::NewRoomClose);

    const float mw = 520.0f, mh = 420.0f;
    const float mx0 = (W - mw) * 0.5f, my0 = (H - mh) * 0.5f;
    D2D1_RECT_F mrc = D2D1::RectF(mx0, my0, mx0 + mw, my0 + mh);
    gpu.draw_optical_glass_card(mrc, 16.0f, 0.94f, 0.88f, 0.34f, true, true);
    add_hit(st, mrc, HitKind::NewRoomBody);

    gpu.draw_tracked_text(L"拉起多 Agent 内部协同讨论室", f.serif_h1.Get(),
                          D2D1::RectF(mx0 + 24, my0 + 18, mx0 + mw - 54, my0 + 48),
                          solid(dc, rgba(246, 250, 255)).Get(), 0.06f);
    D2D1_RECT_F xrc = D2D1::RectF(mx0 + mw - 46, my0 + 16, mx0 + mw - 18, my0 + 42);
    gpu.draw_tracked_text(L"×", f.serif_brand.Get(), xrc, solid(dc, rgba(186, 214, 240, 0.80f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    add_hit(st, xrc, HitKind::NewRoomClose);

    float y = my0 + 62.0f;
    const wchar_t* klabels[2] = { L"内部临时讨论室 (4 轮限额)", L"长任务对话 (跨阶段常驻)" };
    for (int i = 0; i < 2; ++i) {
        D2D1_RECT_F krc = D2D1::RectF(mx0 + 24.0f + i * 240.0f, y, mx0 + 254.0f + i * 240.0f, y + 32.0f);
        bool act = (st.ov.collab.new_room_kind == i);
        dc->FillRoundedRectangle(D2D1::RoundedRect(krc, 8.0f, 8.0f),
                                 solid(dc, act ? rgba(132, 206, 255, 0.20f) : rgba(132, 206, 255, 0.06f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(krc, 8.0f, 8.0f),
                                 solid(dc, act ? rgba(176, 226, 255, 0.56f) : rgba(164, 210, 244, 0.16f)).Get(), 0.8f);
        gpu.draw_tracked_text(klabels[i], f.serif_small.Get(), D2D1::RectF(krc.left, krc.top + 6, krc.right, krc.bottom),
                              solid(dc, act ? rgba(255, 255, 255) : rgba(176, 208, 236, 0.78f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_CENTER);
        add_hit(st, krc, HitKind::NewRoomKindToggle, "", i);
    }
    y += 46.0f;

    auto draw_input = [&](const wchar_t* lbl, const std::wstring& val, D2D1_RECT_F& out_rc, bool foc, HitKind hk, float hbox) {
        gpu.draw_tracked_text(lbl, f.serif_micro.Get(), D2D1::RectF(mx0 + 24, y, mx0 + mw - 24, y + 18),
                              solid(dc, rgba(164, 204, 236, 0.82f)).Get(), 0.06f);
        y += 20.0f;
        out_rc = D2D1::RectF(mx0 + 24, y, mx0 + mw - 24, y + hbox);
        dc->FillRoundedRectangle(D2D1::RoundedRect(out_rc, 8.0f, 8.0f), solid(dc, rgba(4, 12, 28, 0.72f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(out_rc, 8.0f, 8.0f),
                                 solid(dc, foc ? rgba(244, 214, 182, 0.68f) : rgba(154, 206, 244, 0.22f)).Get(), 0.85f);
        std::wstring show = val + ((foc && std::fmod(t, 1.0f) < 0.55f) ? L"|" : L"");
        gpu.draw_tracked_text(show.empty() ? L"输入内容…" : show, f.body_sub.Get(),
                              D2D1::RectF(out_rc.left + 10, out_rc.top + 7, out_rc.right - 10, out_rc.bottom - 6),
                              solid(dc, show.empty() ? rgba(132, 168, 202, 0.45f) : rgba(242, 248, 255, 0.95f)).Get(), 0.0f);
        add_hit(st, out_rc, hk, "", 0, true);
        y += hbox + 14.0f;
    };

    draw_input(L"房间议题标题", st.ov.collab.new_room_title, st.ov.collab.new_room_title_rc,
               st.focus == StudioState::FocusTarget::NewRoomTitle, HitKind::NewRoomTitleInput, 34.0f);
    draw_input(L"首轮议题背景与上下文约束", st.ov.collab.new_room_topic, st.ov.collab.new_room_topic_rc,
               st.focus == StudioState::FocusTarget::NewRoomTopic, HitKind::NewRoomTopicInput, 64.0f);

    gpu.draw_tracked_text(L"邀请参与席位（点击多选）", f.serif_micro.Get(),
                          D2D1::RectF(mx0 + 24, y, mx0 + mw - 24, y + 18), solid(dc, rgba(164, 204, 236, 0.82f)).Get(), 0.06f);
    y += 22.0f;
    float px = mx0 + 24.0f;
    for (const auto& tid : st.thread_order) {
        auto it = st.threads.find(tid);
        if (it == st.threads.end()) continue;
        std::wstring sname = utf8_w(it->second.seat);
        float cw = std::min(148.0f, gpu.measure_tracked_width(sname, f.serif_micro.Get()) + 24.0f);
        if (px + cw > mx0 + mw - 24.0f) { px = mx0 + 24.0f; y += 30.0f; }
        D2D1_RECT_F crc = D2D1::RectF(px, y, px + cw, y + 24.0f);
        bool sel = (st.ov.collab.new_room_members.count(tid) > 0);
        dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 6.0f, 6.0f),
                                 solid(dc, sel ? rgba(132, 206, 255, 0.24f) : rgba(132, 206, 255, 0.06f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(crc, 6.0f, 6.0f),
                                 solid(dc, sel ? rgba(186, 232, 255, 0.62f) : rgba(154, 204, 240, 0.16f)).Get(), 0.75f);
        gpu.draw_tracked_text(sname, f.serif_micro.Get(), D2D1::RectF(crc.left + 6, crc.top + 3, crc.right - 6, crc.bottom),
                              solid(dc, sel ? rgba(255, 255, 255) : rgba(176, 208, 236, 0.76f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        add_hit(st, crc, HitKind::NewRoomMemberToggle, tid);
        px += cw + 8.0f;
    }

    D2D1_RECT_F sub_rc = D2D1::RectF(mx0 + mw - 166.0f, my0 + mh - 50.0f, mx0 + mw - 24.0f, my0 + mh - 18.0f);
    bool shov = pt_in_rect(st.cursor_x, st.cursor_y, sub_rc);
    dc->FillRoundedRectangle(D2D1::RoundedRect(sub_rc, 8.0f, 8.0f),
                             solid(dc, shov ? rgba(132, 214, 255, 0.94f) : rgba(92, 182, 246, 0.82f)).Get());
    gpu.draw_tracked_text(L"开启协同讨论室", f.serif_small.Get(), D2D1::RectF(sub_rc.left, sub_rc.top + 5, sub_rc.right, sub_rc.bottom),
                          solid(dc, rgba(4, 12, 26, 0.98f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_CENTER);
    add_hit(st, sub_rc, HitKind::NewRoomSubmit);
}

} // namespace shuji
