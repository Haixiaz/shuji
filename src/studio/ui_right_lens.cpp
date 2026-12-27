// Right 「观测星镜」 Feathered Smoked-Glass Veil (5 Tabs: 星轨 / 席位 / 星历 / 插件 / 原生 ConPTY 终端流)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "vendor_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;

namespace {
std::wstring dag_status_label(const std::string& st) {
    if (st == "in_progress" || st == "running") return L"进行中";
    if (st == "review") return L"待审";
    if (st == "done") return L"完成";
    if (st == "blocked") return L"阻塞";
    return L"排队";
}
} // namespace

void StudioChrome::render_right_lens(GpuRenderer& gpu, StudioState& st, float W, float H, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float lw = 378.0f;
    const float xoff = lw * (1.0f - st.right_anim);
    const float lx = W - lw + xoff;

    gpu.draw_feathered_right_veil(lw, H, W, xoff);
    dc->PushAxisAlignedClip(D2D1::RectF(std::max(0.0f, lx), 0.0f, W, H), D2D1_ANTIALIAS_MODE_ALIASED);

    const float pad_l = lx + 28.0f;
    const float pad_r = lx + lw - 22.0f;
    const float cw = pad_r - pad_l;

    gpu.draw_tracked_text(L"OBSERVATORY", f.engrave_sm.Get(), D2D1::RectF(pad_l, 20.0f, pad_l + 150.0f, 36.0f),
                          solid(dc, rgba(168, 202, 232, 0.54f)).Get(), 0.26f);
    D2D1_RECT_F lp_rc = D2D1::RectF(pad_r - 154.0f, 10.0f, pad_r - 80.0f, 40.0f);
    bool lp_hov = pt_in_rect(st.cursor_x, st.cursor_y, lp_rc);
    draw_mini_star(dc, lp_rc.left + 10.0f, 24.5f, 4.4f, false, lp_hov ? 0.98f : 0.78f);
    gpu.draw_tracked_text(L"观澜", f.serif_sec.Get(), D2D1::RectF(lp_rc.left + 20.0f, 16.0f, lp_rc.right, 36.0f),
                          solid(dc, lp_hov ? rgba(255, 255, 255) : rgba(214, 236, 255, 0.78f)).Get(), 0.26f);
    add_hit(st, lp_rc, HitKind::LensPure);

    // 6 Bare Serif Tabs (星轨 / 席位 / 星历 / 插件 / 终端 / 脉搏)
    const wchar_t* tabs[7] = { L"星轨", L"席位", L"星历", L"插件", L"终端", L"脉搏", L"图谱" };
    float tw = cw / 7.0f;
    float nav_y = 54.0f;
    dc->DrawLine({ pad_l, nav_y + 34.0f }, { pad_r, nav_y + 34.0f }, solid(dc, rgba(168, 210, 244, 0.10f)).Get(), 1.0f);
    for (int i = 0; i < 7; ++i) {
        D2D1_RECT_F trc = D2D1::RectF(pad_l + tw * i, nav_y, pad_l + tw * (i + 1), nav_y + 34.0f);
        bool act = (st.lens_tab == i);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, trc);
        gpu.draw_tracked_text(tabs[i], f.serif_nav.Get(), D2D1::RectF(trc.left, trc.top + 6.0f, trc.right, trc.bottom),
                              solid(dc, (act || hov) ? rgba(255, 255, 255) : rgba(182, 214, 242, 0.72f)).Get(), 0.12f, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (act || hov) {
            draw_horiz_fade_line(dc, trc.left + tw * 0.14f, trc.right - tw * 0.14f, nav_y + 33.5f, rgba(224, 244, 255, 0.88f), 1.0f);
        }
        add_hit(st, trc, HitKind::LensTab, "", i);
    }

    const float conpty_bar_h = (st.lens_tab == 4) ? 58.0f : 0.0f;
    D2D1_RECT_F body_rc = D2D1::RectF(lx + 10.0f, nav_y + 44.0f, lx + lw - 6.0f, H - 14.0f - conpty_bar_h);
    dc->PushAxisAlignedClip(body_rc, D2D1_ANTIALIAS_MODE_ALIASED);

    float y = body_rc.top - st.lens_scroll;
    const float y0 = y;

    auto sec_head = [&](const wchar_t* title, const wchar_t* tag) {
        gpu.draw_tracked_text(title, f.serif_sec.Get(), D2D1::RectF(pad_l, y, pad_r - 96, y + 22), solid(dc, rgba(224, 240, 255, 0.90f)).Get(), 0.18f);
        if (tag && tag[0]) {
            gpu.draw_tracked_text(tag, f.mono_xs.Get(), D2D1::RectF(pad_r - 128, y + 3, pad_r, y + 20), solid(dc, rgba(132, 198, 248, 0.80f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        }
        y += 28.0f;
    };
    auto sec_end = [&]() {
        y += 12.0f;
        draw_horiz_fade_line(dc, pad_l, pad_r, y, rgba(162, 214, 255, 0.18f), 1.0f);
        y += 18.0f;
    };

    if (st.lens_tab == 0) {
        render_lens_orbit_and_reviews(gpu, st, pad_l, pad_r, y, t);

        sec_head(L"内核守卫", L"GUARDHOOK · LIVE");
        std::wstring d406_val = (st.guard_blocked_count > 0)
            ? (L"ARMED · 拦截 " + std::to_wstring(st.guard_blocked_count)) : L"PreToolUse · ARMED";
        std::wstring sl_val = st.top_spend_lock.empty() ? L"待命" : utf8_w(st.top_spend_lock);
        if (st.spend_lock_count > 0) sl_val += L" (" + std::to_wstring(st.spend_lock_count) + L")";
        std::wstring kv_val = utf8_w(st.kv_hit_pct.empty() ? "--" : st.kv_hit_pct);

        struct GuardItem { const wchar_t* label; std::wstring val; bool warm; };
        GuardItem guards[4] = {
            { L"三端纯净引擎硬隔离墙",   L"三端锁定 · ARMED",    true  },
            { L"禁外部浏览器 · [EXT_BROWSER_LOCK]", d406_val,               false },
            { L"SpendLock 防重扣点锁",   sl_val,                 true  },
            { L"绑定席位 KV 前缀缓存",   kv_val,                 false }
        };
        for (int i = 0; i < 4; ++i) {
            draw_mini_star(dc, pad_l + 6.0f, y + 17.0f, 4.2f, guards[i].warm, 0.88f);
            gpu.draw_tracked_text(guards[i].label, f.serif_act.Get(), D2D1::RectF(pad_l + 18.0f, y + 8.0f, pad_r - 138.0f, y + 28.0f),
                                  solid(dc, rgba(226, 240, 252, 0.90f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            gpu.draw_tracked_text(guards[i].val, f.mono_xs.Get(), D2D1::RectF(pad_r - 140.0f, y + 10.0f, pad_r, y + 28.0f),
                                  solid(dc, guards[i].warm ? rgba(244, 214, 182) : rgba(168, 220, 255)).Get(),
                                  0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
            y += 34.0f;
            if (i < 3) dc->DrawLine({ pad_l, y }, { pad_r, y }, solid(dc, rgba(168, 210, 244, 0.07f)).Get(), 1.0f);
        }
        sec_end();

        wchar_t e2ee_tag[48];
        std::swprintf(e2ee_tag, 48, L"E2EE :%d", st.e2ee_port);
        sec_head(L"当前星域焦点", e2ee_tag);
        if (const auto* th = st.focused_thread()) {
            const auto* grp = st.find_ws(th->ws_id);
            std::string foc = (grp ? grp->name + " · " : "") + th->seat;
            gpu.draw_tracked_text(utf8_w(foc), f.serif_ws.Get(), D2D1::RectF(pad_l, y, pad_r - 108, y + 22),
                                  solid(dc, rgba(226, 240, 252, 0.92f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            std::string qb = format_vendor_seat_badge(st, th->platform, th->quota, th->quota_7d, false);
            gpu.draw_tracked_text(utf8_w(qb), f.mono_xs.Get(), D2D1::RectF(pad_r - 110, y + 3, pad_r, y + 20),
                                  solid(dc, th->warn ? rgba(244, 214, 182) : rgba(168, 220, 255)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            y += 24.0f;
            std::string sess_line = ui_platform_full_name(th->platform) + " #" + (th->session_id.empty() ? "未绑" : short_sid_display(th->session_id, 12)) + " · " + th->vault_ref;
            gpu.draw_tracked_text(utf8_w(sess_line), f.mono_xs.Get(), D2D1::RectF(pad_l, y, pad_r, y + 18), solid(dc, rgba(138, 174, 206, 0.70f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            y += 19.0f;
            wchar_t e2_buf[96];
            std::swprintf(e2_buf, 96, L"ShuJi Companion E2EE :%d · 已配对 %d 台局域网设备", st.e2ee_port, st.e2ee_device_count);
            gpu.draw_tracked_text(e2_buf, f.body_micro.Get(), D2D1::RectF(pad_l, y, pad_r, y + 18), solid(dc, rgba(138, 174, 206, 0.58f)).Get());
            y += 26.0f;
        }
    } else if (st.lens_tab == 1) {
        gpu.draw_tracked_text(L"三端 5H / 7D 双池星弧", f.serif_sec.Get(), D2D1::RectF(pad_l, y, pad_r - 92, y + 22), solid(dc, rgba(224, 240, 255, 0.90f)).Get(), 0.16f);
        D2D1_RECT_F cdx_rc = D2D1::RectF(pad_r - 92, y - 2, pad_r, y + 24);
        bool chov = pt_in_rect(st.cursor_x, st.cursor_y, cdx_rc);
        gpu.draw_tracked_text(st.codex_disabled ? L"恢复 Codex" : L"停用 Codex", f.serif_small.Get(),
                              D2D1::RectF(cdx_rc.left, cdx_rc.top + 3, cdx_rc.right, cdx_rc.bottom),
                              solid(dc, chov ? rgba(255, 246, 235) : rgba(244, 214, 182, 0.88f)).Get(), 0.12f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        if (chov) draw_horiz_fade_line(dc, cdx_rc.left + 12, cdx_rc.right, cdx_rc.bottom - 2, rgba(246, 218, 185, 0.90f), 1.0f);
        add_hit(st, cdx_rc, HitKind::ToggleCodex);
        y += 28.0f;

        render_four_horizon_tide(gpu, st, pad_l, y, cw, t);
        y += 186.0f;

        const char* eng_keys[3] = { "AGY", "Codex", "DSH" };
        for (int ei = 0; ei < 3; ++ei) {
            auto eit = st.engine_tel.find(eng_keys[ei]);
            if (eit == st.engine_tel.end()) continue;
            const auto& et = eit->second;
            std::string tline = ui_platform_full_name(et.key) + " · " + (et.detail.empty() ? et.freshness : et.detail);
            gpu.draw_tracked_text(utf8_w(tline), f.mono_xs.Get(), D2D1::RectF(pad_l, y, pad_r, y + 16),
                                  solid(dc, et.disabled ? rgba(232, 154, 138, 0.86f) : rgba(146, 192, 232, 0.78f)).Get(),
                                  0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            y += 18.0f;
        }
        sec_end();

        sec_head(L"星脉实时编排矩阵", L"点击切入当前屏");
        for (const auto& tid : st.thread_order) {
            auto it = st.threads.find(tid);
            if (it == st.threads.end()) continue;
            const auto& th = it->second;
            D2D1_RECT_F mrc = D2D1::RectF(pad_l - 4, y, pad_r + 4, y + 58.0f);
            if (pt_in_rect(st.cursor_x, st.cursor_y, mrc)) dc->FillRectangle(mrc, solid(dc, rgba(164, 214, 250, 0.08f)).Get());
            icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(th.platform, th.short_eng), pad_l + 9.0f, y + 17.0f, 16.5f,
                                         th.warn || th.dot == "warm", !th.online || th.dot == "idle", 0.96f);
            std::string slbl = th.seat + (!th.active_worker_session_id.empty() ? " [接力]" : "");
            gpu.draw_tracked_text(utf8_w(slbl), f.serif_act.Get(), D2D1::RectF(pad_l + 25, y + 6, pad_r - 116, y + 26),
                                  solid(dc, rgba(226, 240, 252, 0.92f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            int show_m = (th.platform == "DSH") ? (st.ov.dsh_low_warn ? 88 : 22)
                       : ((th.quota > 0) ? th.quota : th.quota_7d);
            std::string eb = format_vendor_seat_badge(st, th.platform, th.quota, th.quota_7d, false);
            gpu.draw_tracked_text(utf8_w(eb), f.mono_xs.Get(), D2D1::RectF(pad_r - 118, y + 9, pad_r, y + 24),
                                  solid(dc, th.warn ? rgba(244, 214, 182) : rgba(168, 220, 255)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);

            std::string spec = ui_platform_full_name(th.platform) + " #" + short_sid_display(th.session_id) + " · " + th.role_spec;
            gpu.draw_tracked_text(utf8_w(spec), f.body_micro.Get(), D2D1::RectF(pad_l + 22, y + 27, pad_r, y + 43),
                                  solid(dc, rgba(138, 174, 206, 0.64f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            draw_hair_meter(dc, pad_l + 22, y + 49.0f, cw - 22.0f, show_m, th.warn);
            add_hit(st, mrc, HitKind::SeatRow, th.id);
            y += 60.0f;
        }
    } else if (st.lens_tab == 2) {
        sec_head(L"决定星历 · 真实撤回", L"3-TIER LEDGER");
        draw_curved_star_arc(dc, pad_l + 12, pad_r - 12, y + 24.0f, 10.0f, 0.8f, true, 0.0f);
        float px1 = pad_l + cw * 0.18f, px2 = pad_l + cw * 0.50f, px3 = pad_l + cw * 0.82f;
        draw_mini_star(dc, px1, y + 18.0f, 4.4f, false, 0.90f);
        draw_mini_star(dc, px2, y + 13.5f, 5.2f, false, 0.98f);
        draw_mini_star(dc, px3, y + 18.0f, 4.4f, true,  0.94f);
        gpu.draw_tracked_text(L"一级自动", f.serif_micro.Get(), D2D1::RectF(px1 - 40, y + 28, px1 + 40, y + 44), solid(dc, rgba(182, 222, 252, 0.84f)).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_CENTER);
        gpu.draw_tracked_text(L"二级可撤", f.serif_micro.Get(), D2D1::RectF(px2 - 40, y + 28, px2 + 40, y + 44), solid(dc, rgba(246, 250, 255)).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_CENTER);
        gpu.draw_tracked_text(L"三级人审", f.serif_micro.Get(), D2D1::RectF(px3 - 40, y + 28, px3 + 40, y + 44), solid(dc, rgba(244, 214, 182)).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_CENTER);
        y += 56.0f;

        if (st.decisions.empty()) {
            gpu.draw_tracked_text(L"当前无历史决策记录（hub_adopt 放行后自动载入）", f.body_micro.Get(),
                                  D2D1::RectF(pad_l, y, pad_r, y + 24), solid(dc, rgba(148, 182, 214, 0.62f)).Get());
            y += 30.0f;
        } else {
            float ep_top = y + 8.0f, ep_bot = y + static_cast<float>(st.decisions.size()) * 56.0f - 14.0f;
            dc->DrawLine({ pad_l + 6.5f, ep_top }, { pad_l + 6.5f, std::max(ep_top + 4.0f, ep_bot) },
                         make_vgrad(dc, ep_top, std::max(ep_top + 4.0f, ep_bot), rgba(162, 218, 255, 0.55f), rgba(244, 214, 182, 0.36f), rgba(162, 218, 255, 0.08f)).Get(), 1.0f);

            for (const auto& d : st.decisions) {
                draw_mini_star(dc, pad_l + 6.5f, y + 10.0f, 4.5f, d.tier == 3, 0.94f);
                gpu.draw_tracked_text(utf8_w(d.title), f.serif_ws.Get(), D2D1::RectF(pad_l + 20, y, pad_r - 82, y + 22),
                                      solid(dc, rgba(238, 246, 255)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                bool can_revert = (!d.repo_path.empty() && !d.revert_point.empty());
                if (can_revert) {
                    D2D1_RECT_F rrc = D2D1::RectF(pad_r - 84, y - 2, pad_r, y + 22);
                    bool rhov = pt_in_rect(st.cursor_x, st.cursor_y, rrc);
                    gpu.draw_tracked_text(d.reverted ? L"已撤回" : L"git revert", f.serif_micro.Get(),
                                          D2D1::RectF(rrc.left, rrc.top + 3, rrc.right, rrc.bottom),
                                          solid(dc, rhov ? rgba(255, 255, 255) : (d.reverted ? rgba(244, 214, 182) : rgba(182, 214, 242, 0.86f))).Get(),
                                          0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                    if (rhov) draw_horiz_fade_line(dc, rrc.left + 12, rrc.right, rrc.bottom - 2, rgba(150, 220, 255, 0.88f), 1.0f);
                    add_hit(st, rrc, HitKind::DecisionRevert, d.id);
                } else {
                    gpu.draw_tracked_text(utf8_w(d.status_txt.empty() ? "通过" : d.status_txt), f.mono_xs.Get(),
                                          D2D1::RectF(pad_r - 96, y + 3, pad_r, y + 20),
                                          solid(dc, d.tier == 3 ? rgba(244, 214, 182) : rgba(168, 220, 255)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                }
                gpu.draw_tracked_text(utf8_w(d.meta), f.mono_xs.Get(), D2D1::RectF(pad_l + 20, y + 23, pad_r, y + 40),
                                      solid(dc, rgba(138, 174, 206, 0.64f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                y += 56.0f;
            }
        }
        sec_end();

        wchar_t vtag[48];
        std::swprintf(vtag, 48, L"%zu 条 · LIVE", st.vault_folds.size());
        sec_head(L"无损原文锚点库", vtag);
        if (st.vault_folds.empty()) {
            gpu.draw_tracked_text(L"当前 .cache/context-vault 尚无折叠锚点记录", f.body_micro.Get(),
                                  D2D1::RectF(pad_l, y, pad_r, y + 24), solid(dc, rgba(148, 182, 214, 0.62f)).Get());
            y += 30.0f;
        } else {
            for (const auto& vf : st.vault_folds) {
                draw_mini_star(dc, pad_l + 6.0f, y + 11.0f, 4.0f, false, 0.90f);
                gpu.draw_tracked_text(utf8_w(vf.title.empty() ? vf.id : vf.title), f.serif_ws.Get(), D2D1::RectF(pad_l + 18, y + 1, pad_r - 68, y + 21),
                                      solid(dc, rgba(226, 240, 252, 0.90f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                gpu.draw_tracked_text(utf8_w(vf.step_range.empty() ? vf.cid : vf.step_range), f.mono_xs.Get(), D2D1::RectF(pad_r - 66, y + 3, pad_r, y + 20),
                                      solid(dc, rgba(168, 220, 255, 0.84f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
                gpu.draw_tracked_text(utf8_w(vf.summary), f.body_micro.Get(), D2D1::RectF(pad_l + 18, y + 24, pad_r, y + 42),
                                      solid(dc, rgba(138, 174, 206, 0.64f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                dc->DrawLine({ pad_l, y + 48.0f }, { pad_r, y + 48.0f }, solid(dc, rgba(168, 210, 244, 0.07f)).Get(), 1.0f);
                y += 54.0f;
            }
        }
    } else if (st.lens_tab == 3) {
        gpu.draw_tracked_text(L"本地插件与 MCP 管理", f.serif_sec.Get(), D2D1::RectF(pad_l, y, pad_r - 108, y + 22), solid(dc, rgba(224, 240, 255, 0.90f)).Get(), 0.14f);
        D2D1_RECT_F sync_rc = D2D1::RectF(pad_r - 108, y - 2, pad_r, y + 24);
        bool syh = pt_in_rect(st.cursor_x, st.cursor_y, sync_rc);
        gpu.draw_tracked_text(L"同步三端镜像", f.serif_small.Get(), D2D1::RectF(sync_rc.left, sync_rc.top + 3, sync_rc.right, sync_rc.bottom),
                              solid(dc, syh ? rgba(255, 246, 235) : rgba(244, 214, 182, 0.88f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        if (syh) draw_horiz_fade_line(dc, sync_rc.left + 8, sync_rc.right, sync_rc.bottom - 2, rgba(244, 214, 182, 0.90f), 1.0f);
        add_hit(st, sync_rc, HitKind::PluginSyncAll);
        y += 28.0f;

        int enabled_cnt = 0, synced_cnt = 0, total_tools = 0;
        for (const auto& p : st.plugins) {
            if (!p.disabled) ++enabled_cnt;
            if (p.mirror_synced) ++synced_cnt;
            total_tools += p.tool_count;
        }
        wchar_t sum_buf[128];
        std::swprintf(sum_buf, 128, L"共 %zu 个 · 已启 %d · MCP 工具 %d · 三端一致 %d/%zu",
                      st.plugins.size(), enabled_cnt, total_tools, synced_cnt, st.plugins.size());
        gpu.draw_tracked_text(sum_buf, f.mono_xs.Get(), D2D1::RectF(pad_l, y, pad_r, y + 18), solid(dc, rgba(146, 194, 232, 0.72f)).Get());
        y += 24.0f;
        draw_horiz_fade_line(dc, pad_l, pad_r, y, rgba(162, 214, 255, 0.16f), 1.0f);
        y += 10.0f;

        for (const auto& p : st.plugins) {
            D2D1_RECT_F prc = D2D1::RectF(pad_l - 4, y, pad_r + 4, y + 74.0f);
            if (pt_in_rect(st.cursor_x, st.cursor_y, prc)) dc->FillRectangle(prc, solid(dc, rgba(164, 214, 250, 0.07f)).Get());

            draw_star_sigil(dc, pad_l + 6.0f, y + 15.0f, 12.0f, p.disabled ? "idle" : (p.is_protected ? "warm" : "live"));
            std::string ptitle = p.name + (p.version.empty() ? "" : (" v" + p.version));
            gpu.draw_tracked_text(utf8_w(ptitle), f.serif_act.Get(), D2D1::RectF(pad_l + 20, y + 5, pad_r - 92, y + 25),
                                  solid(dc, p.disabled ? rgba(154, 182, 208, 0.56f) : rgba(232, 244, 255, 0.94f)).Get(),
                                  0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

            D2D1_RECT_F dir_rc = D2D1::RectF(pad_r - 36, y + 4, pad_r, y + 24);
            bool dh = pt_in_rect(st.cursor_x, st.cursor_y, dir_rc);
            gpu.draw_tracked_text(L"目录", f.serif_micro.Get(), D2D1::RectF(dir_rc.left, dir_rc.top + 3, dir_rc.right, dir_rc.bottom),
                                  solid(dc, dh ? rgba(255, 255, 255) : rgba(154, 196, 232, 0.72f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            add_hit(st, dir_rc, HitKind::PluginOpenDir, p.fs_path);

            D2D1_RECT_F tog_rc = D2D1::RectF(pad_r - 88, y + 4, pad_r - 40, y + 24);
            if (p.is_protected) {
                gpu.draw_tracked_text(L"核心锁", f.mono_xs.Get(), D2D1::RectF(tog_rc.left, tog_rc.top + 4, tog_rc.right, tog_rc.bottom),
                                      solid(dc, rgba(244, 214, 182, 0.72f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            } else {
                bool thov = pt_in_rect(st.cursor_x, st.cursor_y, tog_rc);
                gpu.draw_tracked_text(p.disabled ? L"启用" : L"停用", f.serif_micro.Get(),
                                      D2D1::RectF(tog_rc.left, tog_rc.top + 3, tog_rc.right, tog_rc.bottom),
                                      solid(dc, thov ? rgba(255, 246, 235) : (p.disabled ? rgba(148, 218, 255, 0.90f) : rgba(244, 214, 182, 0.86f))).Get(),
                                      0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                add_hit(st, tog_rc, HitKind::PluginToggle, p.dir, p.disabled ? 1 : 0);
            }

            gpu.draw_tracked_text(utf8_w(p.description.empty() ? p.dir : p.description), f.body_micro.Get(),
                                  D2D1::RectF(pad_l + 20, y + 27, pad_r, y + 45),
                                  solid(dc, rgba(146, 180, 212, 0.66f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            std::string meta = (p.has_mcp ? (p.mcp_status + " (" + std::to_string(p.tool_count) + " 工具)") : "纯技能/规则");
            if (p.has_hooks) meta += " · hooks";
            meta += p.mirror_synced ? " · 三端一致" : " · 镜像待同步";
            gpu.draw_tracked_text(utf8_w(meta), f.mono_xs.Get(),
                                  D2D1::RectF(pad_l + 20, y + 49, pad_r, y + 66),
                                  solid(dc, p.mirror_synced ? rgba(146, 206, 248, 0.78f) : rgba(244, 198, 152, 0.86f)).Get(),
                                  0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            dc->DrawLine({ pad_l, y + 72.0f }, { pad_r, y + 72.0f }, solid(dc, rgba(168, 210, 244, 0.08f)).Get(), 1.0f);
            y += 75.0f;
        }
    } else if (st.lens_tab == 5) {
        render_lens_pulse_timeline(gpu, st, pad_l, pad_r, y, t);
    } else if (st.lens_tab == 6) {
        render_lens_kb_library(gpu, st, pad_l, pad_r, y, t);
    } else {
        // TAB 4: 原生 CreatePseudoConsole (ConPTY) 实时终端流检视切面!
        gpu.draw_tracked_text(L"原生 ConPTY 实时终端流", f.serif_sec.Get(), D2D1::RectF(pad_l, y, pad_r - 92, y + 22), solid(dc, rgba(224, 240, 255, 0.90f)).Get(), 0.14f);
        D2D1_RECT_F prb_rc = D2D1::RectF(pad_r - 92, y - 2, pad_r, y + 24);
        bool phov = pt_in_rect(st.cursor_x, st.cursor_y, prb_rc);
        gpu.draw_tracked_text(L"▶ 诊断探针", f.serif_small.Get(), D2D1::RectF(prb_rc.left, prb_rc.top + 3, prb_rc.right, prb_rc.bottom),
                              solid(dc, phov ? rgba(255, 246, 235) : rgba(146, 218, 255, 0.90f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        if (phov) draw_horiz_fade_line(dc, prb_rc.left + 8, prb_rc.right, prb_rc.bottom - 2, rgba(146, 218, 255, 0.90f), 1.0f);
        add_hit(st, prb_rc, HitKind::ConPtyProbe);
        y += 28.0f;

        gpu.draw_tracked_text(L"Windows CreatePseudoConsole · 0 Web · 门禁/无头 CLI 实时输出", f.mono_xs.Get(),
                              D2D1::RectF(pad_l, y, pad_r, y + 18), solid(dc, rgba(146, 192, 232, 0.72f)).Get());
        y += 24.0f;
        draw_horiz_fade_line(dc, pad_l, pad_r, y, rgba(162, 214, 255, 0.16f), 1.0f);
        y += 12.0f;

        if (st.conpty_streams.empty()) {
            D2D1_RECT_F empty_rc = D2D1::RectF(pad_l, y, pad_r, y + 92.0f);
            gpu.draw_frosted_block(empty_rc, 0.62f, 0.46f);
            gpu.draw_tracked_text(L"ConPTY 伪终端管线已就绪 · 当前无活跃后台子进程", f.serif_small.Get(),
                                  D2D1::RectF(pad_l + 14, y + 18, pad_r - 14, y + 40), solid(dc, rgba(218, 236, 252, 0.88f)).Get(), 0.04f);
            gpu.draw_tracked_text(L"当 Gatekeeper 运行 gate-fast.js、无头派单 CLI 或点击右上「▶ 诊断探针」时，ANSI 剥离后的实时行流将在此逐帧回显。", f.body_micro.Get(),
                                  D2D1::RectF(pad_l + 14, y + 44, pad_r - 14, y + 84), solid(dc, rgba(146, 182, 214, 0.68f)).Get());
            y += 106.0f;
        } else {
            for (const auto& cs : st.conpty_streams) {
                int lcnt = std::min<int>(static_cast<int>(cs.lines.size()), 12);
                float ch = 46.0f + std::max(1, lcnt) * 16.0f + 10.0f;
                D2D1_RECT_F crc = D2D1::RectF(pad_l - 2, y, pad_r + 2, y + ch);
                gpu.draw_frosted_block(crc, 0.68f, 0.54f);

                D2D1_COLOR_F dot_c = cs.running ? rgba(115, 204, 255, 0.95f)
                    : (cs.exit_code == 0 ? rgba(92, 224, 184, 0.92f) : rgba(242, 142, 130, 0.92f));
                dc->FillEllipse(D2D1::Ellipse({ pad_l + 10.0f, y + 17.0f }, 3.0f, 3.0f), solid(dc, dot_c).Get());

                std::string hdr = cs.label + " [" + cs.seat_id + "]";
                gpu.draw_tracked_text(utf8_w(hdr), f.serif_small.Get(), D2D1::RectF(pad_l + 20, y + 7, pad_r - (cs.running ? 132.0f : 74.0f), y + 26),
                                      solid(dc, rgba(236, 246, 255, 0.94f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                if (cs.running) {
                    D2D1_RECT_F krc = D2D1::RectF(pad_r - 128.0f, y + 6.0f, pad_r - 76.0f, y + 25.0f);
                    bool kh = pt_in_rect(st.cursor_x, st.cursor_y, krc);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(krc, 4.5f, 4.5f), solid(dc, kh ? rgba(242, 128, 118, 0.28f) : rgba(242, 128, 118, 0.14f)).Get());
                    gpu.draw_tracked_text(L"■ 终止", f.mono_xs.Get(), D2D1::RectF(krc.left, krc.top + 3.0f, krc.right, krc.bottom),
                                          solid(dc, rgba(252, 178, 166, 0.96f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
                    add_hit(st, krc, HitKind::ConPtyKill, cs.stream_id);
                }
                std::string badge = cs.running ? "RUNNING" : ("EXIT " + std::to_string(cs.exit_code));
                gpu.draw_tracked_text(utf8_w(badge), f.mono_xs.Get(), D2D1::RectF(pad_r - 74, y + 10, pad_r - 8, y + 24),
                                      solid(dc, dot_c).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                gpu.draw_tracked_text(utf8_w(cs.cmdline), f.mono_xs.Get(), D2D1::RectF(pad_l + 10, y + 26, pad_r - 8, y + 41),
                                      solid(dc, rgba(132, 170, 206, 0.64f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                dc->DrawLine({ pad_l + 8, y + 43.0f }, { pad_r - 8, y + 43.0f }, solid(dc, rgba(154, 210, 255, 0.10f)).Get(), 0.8f);

                float ly = y + 47.0f;
                int start_i = std::max<int>(0, static_cast<int>(cs.lines.size()) - lcnt);
                if (lcnt == 0) {
                    gpu.draw_tracked_text(L"(等待标准输出流…)", f.mono_xs.Get(), D2D1::RectF(pad_l + 10, ly, pad_r - 8, ly + 15),
                                          solid(dc, rgba(132, 170, 206, 0.48f)).Get());
                } else {
                    for (int li = start_i; li < static_cast<int>(cs.lines.size()); ++li) {
                        gpu.draw_tracked_text(utf8_w(cs.lines[static_cast<size_t>(li)]), f.mono_xs.Get(),
                                              D2D1::RectF(pad_l + 10, ly, pad_r - 8, ly + 15),
                                              solid(dc, rgba(208, 232, 252, 0.88f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                        ly += 16.0f;
                    }
                }
                y += ch + 10.0f;
            }
        }
    }

    st.lens_max_scroll = std::max(0.0f, (y - y0) - (body_rc.bottom - body_rc.top));
    st.lens_scroll = std::clamp(st.lens_scroll, 0.0f, st.lens_max_scroll);
    dc->PopAxisAlignedClip();
    if (st.lens_tab == 4) {
        render_conpty_command_bar(gpu, st, pad_l, pad_r, H - 68.0f, H - 10.0f, t);
    }
    dc->PopAxisAlignedClip();
}

} // namespace shuji
