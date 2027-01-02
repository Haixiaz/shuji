// Left 「星脉」 Feathered Smoked-Glass Veil v1.2.0:
// Collapsible Workspace Groups, Vendor-Adaptive Quota/Balance Badges & Bottom-Left Docked Account Capsule.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "vendor_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;

namespace {
bool is_builtin_ws(const std::string& ws_id) {
    return ws_id == "ws_core" || ws_id == "ws_art" || ws_id == "ws_reel" || ws_id == "ws_isolated";
}

void draw_disclosure_chevron(ID2D1DeviceContext2* dc, float cx, float cy, bool collapsed, D2D1_COLOR_F col) {
    auto br = solid(dc, col);
    if (collapsed) {
        dc->DrawLine({ cx - 2.2f, cy - 3.6f }, { cx + 2.4f, cy }, br.Get(), 1.25f);
        dc->DrawLine({ cx + 2.4f, cy }, { cx - 2.2f, cy + 3.6f }, br.Get(), 1.25f);
    } else {
        dc->DrawLine({ cx - 3.6f, cy - 1.8f }, { cx, cy + 2.4f }, br.Get(), 1.25f);
        dc->DrawLine({ cx, cy + 2.4f }, { cx + 3.6f, cy - 1.8f }, br.Get(), 1.25f);
    }
}
} // namespace

void StudioChrome::render_left_veil(GpuRenderer& gpu, StudioState& st, float /*W*/, float H) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float dw = 312.0f;
    const float xoff = -dw * (1.0f - st.left_anim);

    gpu.draw_feathered_left_veil(dw, H, xoff);

    D2D1_RECT_F drawer_rc = D2D1::RectF(xoff, 0.0f, xoff + dw, H);
    dc->PushAxisAlignedClip(D2D1::RectF(0.0f, 0.0f, std::max(0.0f, drawer_rc.right), H), D2D1_ANTIALIAS_MODE_ALIASED);

    float y = 58.0f;
    auto pearl = make_vgrad(dc, y, y + 24.0f, rgba(255, 255, 255), rgba(232, 244, 255), rgba(182, 214, 240));
    gpu.draw_tracked_text(L"星 脉", f.serif_drawer.Get(), D2D1::RectF(xoff + 22, y, xoff + 124, y + 28), pearl.Get(), 0.32f, DWRITE_TEXT_ALIGNMENT_LEADING, true);
    if (!st.moving_thread_id.empty()) {
        gpu.draw_tracked_text(L"选择分类 · ESC", f.serif_micro.Get(), D2D1::RectF(xoff + 132, y + 8, xoff + dw - 18, y + 24),
                              solid(dc, rgba(244, 214, 182, 0.90f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    } else {
        bool all_folded = !st.workspaces.empty() && (st.ov.collapsed_ws_ids.size() >= st.workspaces.size());
        D2D1_RECT_F fold_all_rc = D2D1::RectF(xoff + dw - 92.0f, y + 4.0f, xoff + dw - 18.0f, y + 26.0f);
        bool fah = pt_in_rect(st.cursor_x, st.cursor_y, fold_all_rc);
        if (fah) dc->FillRoundedRectangle(D2D1::RoundedRect(fold_all_rc, 5.0f, 5.0f), solid(dc, rgba(132, 206, 255, 0.12f)).Get());
        gpu.draw_tracked_text(all_folded ? L"▸ 展开全部" : L"▾ 折叠全部", f.serif_micro.Get(),
                              D2D1::RectF(fold_all_rc.left, fold_all_rc.top + 3.0f, fold_all_rc.right, fold_all_rc.bottom),
                              solid(dc, fah ? rgba(255, 248, 238) : rgba(164, 202, 234, 0.66f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        add_hit(st, fold_all_rc, HitKind::WsCollapseAll, "", all_folded ? 0 : 1);
    }
    y += 34.0f;
    y = render_left_section_switcher(gpu, st, xoff, dw, y);
    draw_horiz_fade_line(dc, xoff + 20, xoff + dw - 20, y, rgba(186, 224, 252, 0.16f), 0.85f);

    const float foot_h = 68.0f;
    const float kRowH = 56.0f;
    const float kWsHdrH = 38.0f;
    D2D1_RECT_F scroll_rc = D2D1::RectF(xoff, y + 4.0f, xoff + dw - 4.0f, H - foot_h);
    dc->PushAxisAlignedClip(scroll_rc, D2D1_ANTIALIAS_MODE_ALIASED);

    if (st.ov.collab.left_section == 1) {
        render_left_collab_rooms_body(gpu, st, xoff, dw, scroll_rc);
        dc->PopAxisAlignedClip();
        render_left_account_footer(gpu, st, xoff, dw, H - foot_h, foot_h);
        dc->PopAxisAlignedClip();
        return;
    }

    const float list_origin_y = scroll_rc.top + 8.0f;
    st.rail_list_origin_y = list_origin_y;
    const bool cursor_in_scroll = pt_in_rect(st.cursor_x, st.cursor_y, scroll_rc);
    auto add_rail_hit = [&](D2D1_RECT_F r, HitKind kind, const std::string& sarg = "", int iarg = 0, bool ibeam = false) {
        D2D1_RECT_F cr = D2D1::RectF(
            std::max(r.left, scroll_rc.left), std::max(r.top, scroll_rc.top),
            std::min(r.right, scroll_rc.right), std::min(r.bottom, scroll_rc.bottom));
        if (cr.right > cr.left && cr.bottom > cr.top) {
            add_hit(st, cr, kind, sarg, iarg, ibeam);
        }
    };

    float cy = 0.0f;
    st.ws_drop_zones.clear();

    for (const auto& grp : st.workspaces) {
        const float ws_sec_top_cy = cy;
        const float ws_sec_top_screen = list_origin_y + ws_sec_top_cy - st.rail_scroll;
        const bool is_drag_target = (!st.dragging_thread_id.empty() && st.drag_hover_ws_id == grp.id);
        const bool is_collapsed = (st.ov.collapsed_ws_ids.count(grp.id) > 0);
        std::vector<std::string> grp_tids;
        int grp_count = 0;
        bool grp_has_running = false;
        bool grp_has_unread = false;
        bool grp_has_active = false;
        for (const auto& tid : st.thread_order) {
            auto it = st.threads.find(tid);
            if (it == st.threads.end() || it->second.ws_id != grp.id) continue;
            ++grp_count;
            if (tid == st.active_thread_id || (st.split_open && tid == st.split_thread_id)) grp_has_active = true;
            if (it->second.has_unread) grp_has_unread = true;
            auto ep_it = st.exec_progress.find(tid);
            if (ep_it != st.exec_progress.end() && ep_it->second.running) grp_has_running = true;
            if (st.dragging_thread_id != tid) grp_tids.push_back(tid);
        }

        st.ws_target_y[grp.id] = cy;
        if (!st.ws_anim_y.count(grp.id)) st.ws_anim_y[grp.id] = cy;
        const float hdr_y = list_origin_y + st.ws_anim_y[grp.id] - st.rail_scroll;

        int live_slot_idx = -1;
        float list_start_y = list_origin_y + (cy + kWsHdrH) - st.rail_scroll;
        if (is_drag_target && !is_collapsed) {
            float drag_mid_y = st.drag_card_y + kRowH * 0.5f;
            float rel_y = drag_mid_y - list_start_y;
            live_slot_idx = std::clamp(static_cast<int>(std::floor(rel_y / kRowH)), 0, static_cast<int>(grp_tids.size()));
            st.drag_insert_idx = live_slot_idx;

            float total_sec_h = kWsHdrH + static_cast<float>(grp_tids.size() + 1) * kRowH;
            auto guide = make_vgrad(dc, hdr_y + 6.0f, hdr_y + total_sec_h - 6.0f,
                                    rgba(164, 218, 255, 0.0f), rgba(164, 220, 255, 0.56f), rgba(164, 218, 255, 0.0f));
            dc->FillRectangle(D2D1::RectF(xoff + 6.0f, hdr_y + 6.0f, xoff + 8.0f, hdr_y + total_sec_h - 6.0f), guide.Get());
        } else if (is_drag_target && is_collapsed) {
            st.drag_insert_idx = static_cast<int>(grp_tids.size());
        }

        D2D1_RECT_F wrc = D2D1::RectF(xoff + 14.0f, hdr_y + 4.0f, xoff + dw - 14.0f, hdr_y + kWsHdrH - 3.0f);
        bool can_del = !is_builtin_ws(grp.id);
        float right_btns_w = !st.moving_thread_id.empty() ? 80.0f : (can_del ? 88.0f : 68.0f);
        bool hdr_hov = cursor_in_scroll && st.dragging_thread_id.empty() && pt_in_rect(st.cursor_x, st.cursor_y, D2D1::RectF(xoff, hdr_y, xoff + dw, hdr_y + kWsHdrH));

        if (is_collapsed || hdr_hov || is_drag_target) {
            D2D1_COLOR_F hbg = is_drag_target ? rgba(244, 214, 182, 0.12f)
                             : (hdr_hov ? rgba(154, 210, 252, 0.085f) : rgba(132, 192, 240, 0.038f));
            dc->FillRoundedRectangle(D2D1::RoundedRect(wrc, 7.0f, 7.0f), solid(dc, hbg).Get());
            if (is_collapsed && grp_has_active) {
                D2D1_ROUNDED_RECT bar = D2D1::RoundedRect(D2D1::RectF(wrc.left + 1.5f, wrc.top + 7.0f, wrc.left + 3.4f, wrc.bottom - 7.0f), 1.0f, 1.0f);
                dc->FillRoundedRectangle(bar, solid(dc, rgba(164, 224, 255, 0.90f)).Get());
            }
        }

        if (st.editing_ws_id == grp.id) {
            D2D1_RECT_F erc = D2D1::RectF(wrc.left + 4.0f, wrc.top + 2.0f, wrc.right - 4.0f, wrc.bottom - 2.0f);
            st.ws_edit_rect = erc;
            dc->FillRoundedRectangle(D2D1::RoundedRect(erc, 6.0f, 6.0f), solid(dc, rgba(115, 204, 255, 0.14f)).Get());
            dc->DrawLine({ erc.left + 4, erc.bottom }, { erc.right - 4, erc.bottom }, solid(dc, rgba(244, 214, 182, 0.80f)).Get(), 1.0f);
            std::wstring ed = st.ws_edit_text + st.ime_comp + L"|";
            gpu.draw_tracked_text(ed, f.serif_ws.Get(), D2D1::RectF(erc.left + 6, erc.top + 4, erc.right - 6, erc.bottom),
                                  solid(dc, rgba(255, 248, 238)).Get(), 0.04f);
        } else {
            D2D1_RECT_F toggle_hit = D2D1::RectF(wrc.left, wrc.top, wrc.right - (hdr_hov || !st.moving_thread_id.empty() ? right_btns_w : 38.0f), wrc.bottom);
            bool thov = cursor_in_scroll && pt_in_rect(st.cursor_x, st.cursor_y, toggle_hit);
            float mid_y = (wrc.top + wrc.bottom) * 0.5f;

            draw_disclosure_chevron(dc, wrc.left + 10.0f, mid_y, is_collapsed,
                                    (thov || is_drag_target) ? rgba(246, 232, 210, 0.96f) : rgba(164, 206, 240, 0.78f));

            gpu.draw_tracked_text(utf8_w(grp.name), f.serif_ws.Get(),
                                  D2D1::RectF(wrc.left + 21.0f, wrc.top + 6.0f, toggle_hit.right, wrc.bottom),
                                  solid(dc, is_drag_target ? rgba(255, 242, 222, 0.98f)
                                                           : ((thov || !is_collapsed) ? rgba(226, 240, 252, 0.90f) : rgba(178, 208, 236, 0.78f))).Get(),
                                  0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            add_rail_hit(toggle_hit, HitKind::WsToggleCollapse, grp.id);

            // Collapsed activity indicator + Seat Count Pill (always visible!)
            if (!st.moving_thread_id.empty()) {
                D2D1_RECT_F drop_rc = D2D1::RectF(wrc.right - 78.0f, wrc.top + 3.0f, wrc.right - 4.0f, wrc.bottom - 3.0f);
                bool dh = cursor_in_scroll && pt_in_rect(st.cursor_x, st.cursor_y, drop_rc);
                dc->FillRoundedRectangle(D2D1::RoundedRect(drop_rc, 5.0f, 5.0f), solid(dc, dh ? rgba(244, 214, 182, 0.22f) : rgba(244, 214, 182, 0.10f)).Get());
                gpu.draw_tracked_text(L"移入此处", f.serif_micro.Get(),
                                      D2D1::RectF(drop_rc.left, drop_rc.top + 3, drop_rc.right, drop_rc.bottom),
                                      solid(dc, rgba(255, 242, 224)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_CENTER);
                add_rail_hit(drop_rc, HitKind::WsDropTarget, grp.id);
            } else {
                wchar_t cnt_buf[16];
                std::swprintf(cnt_buf, 16, L"%d", grp_count);
                D2D1_RECT_F cnt_rc = D2D1::RectF(wrc.right - 28.0f, wrc.top + 5.0f, wrc.right - 6.0f, wrc.bottom - 5.0f);
                if (is_collapsed) {
                    dc->FillRoundedRectangle(D2D1::RoundedRect(cnt_rc, 7.0f, 7.0f), solid(dc, rgba(132, 200, 248, 0.12f)).Get());
                }
                gpu.draw_tracked_text(cnt_buf, f.mono_xs.Get(),
                                      D2D1::RectF(cnt_rc.left, cnt_rc.top + 2.5f, cnt_rc.right, cnt_rc.bottom),
                                      solid(dc, is_collapsed ? rgba(196, 228, 255, 0.88f) : rgba(132, 170, 206, 0.52f)).Get(),
                                      0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);

                if (is_collapsed && (grp_has_running || grp_has_unread) && !hdr_hov) {
                    D2D1_COLOR_F dc_col = grp_has_running ? rgba(124, 224, 255, 0.94f) : rgba(248, 218, 178, 0.92f);
                    dc->FillEllipse(D2D1::Ellipse({ cnt_rc.left - 8.0f, mid_y }, 2.3f, 2.3f), solid(dc, dc_col).Get());
                }

                if (hdr_hov) {
                    float bx = cnt_rc.left - 4.0f;
                    if (can_del) {
                        D2D1_RECT_F del_rc = D2D1::RectF(bx - 18.0f, wrc.top + 3.0f, bx, wrc.bottom - 3.0f);
                        bool dh = pt_in_rect(st.cursor_x, st.cursor_y, del_rc);
                        gpu.draw_tracked_text(L"×", f.serif_small.Get(), D2D1::RectF(del_rc.left, del_rc.top + 2, del_rc.right, del_rc.bottom),
                                              solid(dc, dh ? rgba(240, 166, 152) : rgba(164, 198, 230, 0.62f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
                        add_rail_hit(del_rc, HitKind::WsDelete, grp.id);
                        bx -= 19.0f;
                    }
                    D2D1_RECT_F att_rc = D2D1::RectF(bx - 19.0f, wrc.top + 3.0f, bx, wrc.bottom - 3.0f);
                    bool ah = pt_in_rect(st.cursor_x, st.cursor_y, att_rc);
                    gpu.draw_tracked_text(L"+", f.serif_act.Get(), D2D1::RectF(att_rc.left, att_rc.top + 1, att_rc.right, att_rc.bottom),
                                          solid(dc, ah ? rgba(255, 246, 235) : rgba(176, 220, 252, 0.82f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
                    add_rail_hit(att_rc, HitKind::WsAttachConv, grp.id);
                    bx -= 20.0f;

                    D2D1_RECT_F ed_rc = D2D1::RectF(bx - 19.0f, wrc.top + 3.0f, bx, wrc.bottom - 3.0f);
                    bool eh = pt_in_rect(st.cursor_x, st.cursor_y, ed_rc);
                    gpu.draw_tracked_text(L"✎", f.serif_micro.Get(), D2D1::RectF(ed_rc.left, ed_rc.top + 4, ed_rc.right, ed_rc.bottom),
                                          solid(dc, eh ? rgba(244, 214, 182, 0.98f) : rgba(244, 214, 182, 0.58f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
                    add_rail_hit(ed_rc, HitKind::WsTitle, grp.id, 0, true);
                }
            }
        }
        cy += kWsHdrH;

        if (!is_collapsed) {
            for (size_t k = 0; k <= grp_tids.size(); ++k) {
                if (is_drag_target && static_cast<int>(k) == live_slot_idx) {
                    float slot_y = list_origin_y + cy - st.rail_scroll;
                    D2D1_RECT_F slot_rc = D2D1::RectF(xoff + 14.0f, slot_y + 3.0f, xoff + dw - 14.0f, slot_y + kRowH - 3.0f);
                    D2D1_ROUNDED_RECT srr = D2D1::RoundedRect(slot_rc, 9.0f, 9.0f);
                    dc->FillRoundedRectangle(srr, solid(dc, rgba(128, 206, 255, 0.042f)).Get());
                    dc->DrawRoundedRectangle(srr, solid(dc, rgba(164, 218, 255, 0.15f)).Get(), 0.75f);
                    cy += kRowH;
                }
                if (k >= grp_tids.size()) break;
                const auto& tid = grp_tids[k];
                auto it = st.threads.find(tid);
                if (it == st.threads.end()) continue;
                const auto& th = it->second;

                st.row_target_y[tid] = cy;
                if (!st.row_anim_y.count(tid)) st.row_anim_y[tid] = cy;
                float dy = list_origin_y + st.row_anim_y[tid] - st.rail_scroll;

                D2D1_RECT_F hit_rc = D2D1::RectF(xoff + 10.0f, dy + 2.0f, xoff + dw - 10.0f, dy + kRowH - 2.0f);
                bool active_l = (st.active_thread_id == th.id);
                bool active_r = (st.split_open && st.split_thread_id == th.id);
                bool active = active_l || active_r;
                bool hov = cursor_in_scroll && st.dragging_thread_id.empty() && pt_in_rect(st.cursor_x, st.cursor_y, hit_rc);

                if (active) {
                    D2D1_ROUNDED_RECT arr = D2D1::RoundedRect(hit_rc, 9.0f, 9.0f);
                    D2D1_COLOR_F t_col = th.warn ? rgba(244, 214, 182, 0.13f) : rgba(142, 206, 255, 0.12f);
                    D2D1_COLOR_F b_col = th.warn ? rgba(244, 214, 182, 0.05f) : rgba(142, 206, 255, 0.045f);
                    dc->FillRoundedRectangle(arr, make_vgrad(dc, hit_rc.top, hit_rc.bottom, t_col, b_col, b_col).Get());
                    draw_horiz_fade_line(dc, hit_rc.left + 12.0f, hit_rc.right - 12.0f, hit_rc.top + 0.5f,
                                         th.warn ? rgba(246, 220, 188, 0.28f) : rgba(196, 232, 255, 0.24f), 0.75f);
                    D2D1_ROUNDED_RECT bar = D2D1::RoundedRect(
                        D2D1::RectF(hit_rc.left + 1.0f, dy + 14.0f, hit_rc.left + 3.2f, dy + kRowH - 14.0f), 1.1f, 1.1f);
                    dc->FillRoundedRectangle(bar, solid(dc, (th.warn || active_r) ? rgba(246, 218, 185, 0.94f) : rgba(164, 224, 255, 0.94f)).Get());
                } else if (hov) {
                    dc->FillRoundedRectangle(D2D1::RoundedRect(hit_rc, 9.0f, 9.0f), solid(dc, rgba(168, 218, 252, 0.068f)).Get());
                }

                icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(th.platform, th.short_eng),
                                             xoff + 31.0f, dy + kRowH * 0.5f, 19.0f,
                                             th.warn || th.dot == "warm", !th.online || th.dot == "idle", 0.98f);

                auto ep_it = st.exec_progress.find(th.id);
                bool row_running = (ep_it != st.exec_progress.end() && ep_it->second.running);
                if (th.has_unread || row_running) {
                    float bp = 0.36f + 0.64f * (0.5f + 0.5f * std::sin(st.elapsed_s * 2.5f + static_cast<float>(k) * 1.1f));
                    D2D1_COLOR_F bc = row_running ? rgba(132, 224, 255, bp) : rgba(248, 220, 182, bp);
                    dc->FillEllipse(D2D1::Ellipse({ xoff + 16.0f, dy + kRowH * 0.5f }, 4.2f, 4.2f),
                                    solid(dc, D2D1::ColorF(bc.r, bc.g, bc.b, 0.20f * bp)).Get());
                    dc->FillEllipse(D2D1::Ellipse({ xoff + 16.0f, dy + kRowH * 0.5f }, 1.9f, 1.9f), solid(dc, bc).Get());
                }

                float tx = xoff + 48.0f, tr = xoff + dw - 18.0f;
                auto nm_br = solid(dc, active ? (th.warn ? rgba(255, 236, 208) : rgba(248, 252, 255)) : rgba(224, 238, 252, 0.90f));
                gpu.draw_tracked_text(utf8_w(th.seat), f.serif_seat.Get(), D2D1::RectF(tx, dy + 9.0f, tr - 94.0f, dy + 28.0f),
                                      nm_br.Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

                std::string eb = format_vendor_seat_badge(st, th.platform, th.quota, th.quota_7d, active_r && !active_l);
                bool dsh_bal = (th.platform == "DSH");
                D2D1_COLOR_F badge_col = th.warn ? rgba(248, 206, 162, 0.92f)
                    : (dsh_bal ? rgba(124, 230, 196, active ? 0.92f : 0.70f)
                               : (active ? rgba(164, 220, 255, 0.92f) : rgba(142, 178, 212, 0.62f)));
                gpu.draw_tracked_text(utf8_w(eb), f.mono_xs.Get(), D2D1::RectF(tr - 96.0f, dy + 11.0f, tr, dy + 26.0f),
                                      solid(dc, badge_col).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);

                float prev_right = hov ? (th.is_custom ? tr - 44.0f : tr - 22.0f) : tr;
                std::string sub_txt = th.preview.empty() ? th.title : th.preview;
                gpu.draw_tracked_text(utf8_w(sub_txt), f.body_micro.Get(), D2D1::RectF(tx, dy + 31.0f, prev_right, dy + 48.0f),
                                      solid(dc, rgba(148, 182, 214, active ? 0.72f : 0.52f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

                add_rail_hit(hit_rc, HitKind::SeatRow, th.id);
                if (hov) {
                    float act_x = tr;
                    if (th.is_custom) {
                        D2D1_RECT_F urc = D2D1::RectF(act_x - 18.0f, dy + 29.0f, act_x, dy + 47.0f);
                        bool uh = pt_in_rect(st.cursor_x, st.cursor_y, urc);
                        gpu.draw_tracked_text(L"×", f.serif_small.Get(), urc,
                                              solid(dc, uh ? rgba(240, 166, 152) : rgba(176, 206, 236, 0.56f)).Get(),
                                              0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
                        add_rail_hit(urc, HitKind::ThreadUnlink, th.id);
                        act_x -= 20.0f;
                    }
                    D2D1_RECT_F mrc = D2D1::RectF(act_x - 20.0f, dy + 29.0f, act_x, dy + 47.0f);
                    bool mh = pt_in_rect(st.cursor_x, st.cursor_y, mrc);
                    gpu.draw_tracked_text(L"⇄", f.mono_sm.Get(), mrc,
                                          solid(dc, (mh || st.moving_thread_id == th.id) ? rgba(244, 214, 182) : rgba(176, 206, 236, 0.56f)).Get(),
                                          0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
                    add_rail_hit(mrc, HitKind::ThreadMove, th.id);
                }
                cy += kRowH;
            }
        }
        cy += is_collapsed ? 4.0f : 8.0f;
        float ws_sec_bot_screen = list_origin_y + cy - st.rail_scroll;
        st.ws_drop_zones.push_back({ grp.id, D2D1::RectF(xoff, ws_sec_top_screen, xoff + dw, std::max(ws_sec_bot_screen, ws_sec_top_screen + kWsHdrH + 4.0f)) });
    }

    st.ws_target_y["__actions__"] = cy;
    if (!st.ws_anim_y.count("__actions__")) st.ws_anim_y["__actions__"] = cy;
    const float act_y = list_origin_y + st.ws_anim_y["__actions__"] - st.rail_scroll;
    std::string target_ws = st.workspaces.empty() ? (st.ov.workspace_only_active ? "ws_isolated" : "ws_core") : st.workspaces.front().id;
    if (const auto* ath = st.active_thread()) target_ws = ath->ws_id;

    D2D1_RECT_F ns_rc = D2D1::RectF(xoff + 18.0f, act_y + 4.0f, xoff + dw - 18.0f, act_y + 34.0f);
    bool ns_hov = cursor_in_scroll && pt_in_rect(st.cursor_x, st.cursor_y, ns_rc);
    dc->FillRoundedRectangle(D2D1::RoundedRect(ns_rc, 8.0f, 8.0f),
                             solid(dc, ns_hov ? rgba(132, 206, 255, 0.16f) : rgba(132, 206, 255, 0.08f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(ns_rc, 8.0f, 8.0f),
                             solid(dc, rgba(168, 220, 255, ns_hov ? 0.42f : 0.20f)).Get(), 0.7f);
    gpu.draw_tracked_text(L"✦ 新建角色席位", f.serif_small.Get(),
                          D2D1::RectF(ns_rc.left, ns_rc.top + 6.0f, ns_rc.right, ns_rc.bottom),
                          solid(dc, ns_hov ? rgba(255, 252, 246) : rgba(206, 234, 255, 0.92f)).Get(),
                          0.10f, DWRITE_TEXT_ALIGNMENT_CENTER);
    add_rail_hit(ns_rc, HitKind::NewSeatOpen, target_ws);

    D2D1_RECT_F add_rc = D2D1::RectF(xoff + 22.0f, act_y + 40.0f, xoff + 144.0f, act_y + 68.0f);
    D2D1_RECT_F bnd_rc = D2D1::RectF(xoff + 148.0f, act_y + 40.0f, xoff + dw - 18.0f, act_y + 68.0f);
    bool add_hov = cursor_in_scroll && pt_in_rect(st.cursor_x, st.cursor_y, add_rc);
    bool bnd_hov = cursor_in_scroll && pt_in_rect(st.cursor_x, st.cursor_y, bnd_rc);
    gpu.draw_tracked_text(L"+ 新建星域", f.serif_small.Get(), D2D1::RectF(add_rc.left, add_rc.top + 4, add_rc.right, add_rc.bottom),
                          solid(dc, add_hov ? rgba(255, 246, 235) : rgba(164, 206, 240, 0.72f)).Get(), 0.12f);
    std::wstring bnd_label = L"+ 接入对话";
    if (st.unbound_conv_count > 0) bnd_label += L" · " + std::to_wstring(st.unbound_conv_count) + L" 未接入";
    gpu.draw_tracked_text(bnd_label, f.serif_small.Get(), D2D1::RectF(bnd_rc.left, bnd_rc.top + 4, bnd_rc.right, bnd_rc.bottom),
                          solid(dc, bnd_hov ? rgba(255, 246, 235) : rgba(244, 214, 182, 0.78f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
    add_rail_hit(add_rc, HitKind::WsAdd);
    add_rail_hit(bnd_rc, HitKind::WsAttachConv, target_ws);
    cy += 76.0f;

    const float view_h = std::max(1.0f, scroll_rc.bottom - scroll_rc.top);
    const float content_h = cy + 12.0f;
    st.rail_max_scroll = std::max(0.0f, content_h - view_h);
    st.rail_scroll = std::clamp(st.rail_scroll, 0.0f, st.rail_max_scroll);

    if (st.rail_scroll > 2.0f) {
        auto tf = make_vgrad(dc, scroll_rc.top, scroll_rc.top + 18.0f, rgba(2, 7, 18, 0.88f), rgba(2, 7, 18, 0.42f), rgba(2, 7, 18, 0.00f));
        dc->FillRectangle(D2D1::RectF(scroll_rc.left, scroll_rc.top, scroll_rc.right, scroll_rc.top + 18.0f), tf.Get());
    }
    if (st.rail_max_scroll > 4.0f && st.rail_scroll < st.rail_max_scroll - 2.0f) {
        auto bf = make_vgrad(dc, scroll_rc.bottom - 20.0f, scroll_rc.bottom, rgba(2, 7, 18, 0.00f), rgba(2, 7, 18, 0.46f), rgba(2, 7, 18, 0.90f));
        dc->FillRectangle(D2D1::RectF(scroll_rc.left, scroll_rc.bottom - 20.0f, scroll_rc.right, scroll_rc.bottom), bf.Get());
    }
    if (st.rail_max_scroll > 4.0f) {
        float track_h = std::max(24.0f, view_h - 16.0f);
        float thumb_h = std::max(30.0f, track_h * (view_h / std::max(view_h, content_h)));
        float thumb_y = scroll_rc.top + 8.0f + (st.rail_scroll / st.rail_max_scroll) * (track_h - thumb_h);
        D2D1_ROUNDED_RECT trr = D2D1::RoundedRect(
            D2D1::RectF(xoff + dw - 7.5f, thumb_y, xoff + dw - 5.0f, thumb_y + thumb_h), 1.25f, 1.25f);
        dc->FillRoundedRectangle(trr, solid(dc, rgba(168, 218, 255, cursor_in_scroll ? 0.36f : 0.16f)).Get());
    }

    dc->PopAxisAlignedClip();

    // Bottom-Left Docked Account Capsule + Pin & Settings triggers (Images 3, 4, 6)
    render_left_account_footer(gpu, st, xoff, dw, H - foot_h, foot_h);

    dc->PopAxisAlignedClip();

    if (!st.dragging_thread_id.empty()) {
        auto dit = st.threads.find(st.dragging_thread_id);
        if (dit != st.threads.end()) {
            const auto& dth = dit->second;
            float lift = std::max(0.25f, st.drag_lift_anim);
            float gy = std::clamp(st.drag_card_y, 56.0f, H - 74.0f);
            float pad_x = 10.0f - 2.0f * lift;
            D2D1_RECT_F grc = D2D1::RectF(xoff + pad_x, gy + 1.0f, xoff + dw - pad_x, gy + 55.0f);
            gpu.draw_optical_glass_card(grc, 10.0f, 0.86f, 0.76f, 0.34f, dth.warn, true);

            icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(dth.platform, dth.short_eng),
                                         grc.left + 21.0f, gy + 28.0f, 19.0f, dth.warn || dth.dot == "warm", false, 0.99f);
            gpu.draw_tracked_text(utf8_w(dth.seat), f.serif_seat.Get(),
                                  D2D1::RectF(grc.left + 38.0f, gy + 9.0f, grc.right - 92.0f, gy + 28.0f),
                                  solid(dc, rgba(252, 254, 255, 0.99f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            std::string deb = format_vendor_seat_badge(st, dth.platform, dth.quota, dth.quota_7d, false);
            gpu.draw_tracked_text(utf8_w(deb), f.mono_xs.Get(),
                                  D2D1::RectF(grc.right - 94.0f, gy + 11.0f, grc.right - 10.0f, gy + 26.0f),
                                  solid(dc, rgba(168, 220, 255, 0.92f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
            std::string dsub = dth.preview.empty() ? dth.title : dth.preview;
            gpu.draw_tracked_text(utf8_w(dsub), f.body_micro.Get(),
                                  D2D1::RectF(grc.left + 38.0f, gy + 31.0f, grc.right - 12.0f, gy + 48.0f),
                                  solid(dc, rgba(168, 202, 232, 0.74f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        }
    }
}

} // namespace shuji
