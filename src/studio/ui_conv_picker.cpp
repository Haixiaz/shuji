// Local Conversation Discovery & Onboarding Modal (AGY / Codex / DSH Top-Level Sessions, Zero Forbidden Vendors)
#include "ui_modes_layout.hpp"
#include "vendor_icons.hpp"
#include "../kernel/guard_hook.hpp"
#include <unordered_set>

namespace shuji {

using namespace uidraw;
using namespace modes_detail;

void StudioChrome::ingest_local_convs(StudioState& st, const Json& resp) {
    if (!resp.get_bool("ok")) return;
    const auto& arr = resp.at_or_null("conversations");
    if (!arr.is_array()) return;

    std::unordered_set<std::string> prev_sel;
    for (const auto& lc : st.local_convs) if (lc.selected) prev_sel.insert(lc.session_id);
    std::unordered_set<std::string> bound_ids;
    for (const auto& [k, th] : st.threads) if (!th.session_id.empty()) bound_ids.insert(th.session_id);

    st.local_convs.clear();
    int unbound = 0;
    for (const auto& c : arr.as_array()) {
        LocalConvItem lc;
        lc.platform = c.get_str("platform", "AGY");
        lc.session_id = c.get_str("session_id");
        if (lc.session_id.empty()) continue;
        if (GuardHook::is_claude_token(lc.platform) || GuardHook::is_claude_token(c.get_str("title"))) continue;
        if (lc.platform != "AGY" && lc.platform != "Codex" && lc.platform != "DSH") continue;
        lc.title = c.get_str("title", lc.session_id);
        lc.preview = c.get_str("preview");
        lc.cwd = c.get_str("cwd");
        lc.updated_at = c.get_str("updated_at");
        lc.running = c.get_bool("running", false);
        lc.step_count = static_cast<int>(c.get_int("step_count", 0));
        lc.bound = bound_ids.count(lc.session_id) > 0;
        lc.selected = !lc.bound && prev_sel.count(lc.session_id) > 0;
        if (!lc.bound) ++unbound;
        st.local_convs.push_back(std::move(lc));
    }
    st.unbound_conv_count = unbound;
    st.local_convs_loaded = true;
}

void StudioChrome::open_conv_picker(StudioState& st, const std::string& ws_id) {
    st.conv_picker_ws_id = ws_id.empty() ? (st.workspaces.empty() ? "ws_core" : st.workspaces.front().id) : ws_id;
    st.conv_picker_open = true;
    st.conv_picker_onboarding = false;
    st.conv_picker_scroll = 0.0f;
    if (pipe_call_) {
        Json resp;
        if (pipe_call_("list_local_conversations", Json::object(), resp)) ingest_local_convs(st, resp);
    }
}

void StudioChrome::open_conv_picker_onboarding(StudioState& st) {
    st.conv_picker_ws_id = st.workspaces.empty() ? "ws_core" : st.workspaces.front().id;
    st.conv_picker_open = true;
    st.conv_picker_onboarding = true;
    st.conv_picker_filter = 0;
    st.conv_picker_scroll = 0.0f;
}

void StudioChrome::close_conv_picker(StudioState& st) {
    st.conv_picker_open = false;
    if (st.conv_picker_onboarding) {
        st.conv_picker_onboarding = false;
        st.onboarded = true;
        st.prefs_dirty = true;
    }
}

void StudioChrome::bind_selected_convs(StudioState& st) {
    std::vector<size_t> picks;
    for (size_t i = 0; i < st.local_convs.size(); ++i) {
        if (st.local_convs[i].selected && !st.local_convs[i].bound) picks.push_back(i);
    }
    if (picks.empty()) { show_toast(st, "请先勾选需要接入的对话"); return; }
    if (!pipe_call_) { show_toast(st, "接入失败：shujid 未连接"); return; }

    int ok_cnt = 0;
    std::string last_tid;
    for (size_t i : picks) {
        auto& c = st.local_convs[i];
        Json p = Json::object();
        p["ws_id"] = st.conv_picker_ws_id;
        p["platform"] = c.platform;
        p["session_id"] = c.session_id;
        p["title"] = c.title;
        p["cwd"] = c.cwd;
        Json resp;
        if (pipe_call_("bind_conversation", p, resp) && resp.get_bool("ok")) {
            ++ok_cnt;
            c.bound = true;
            c.selected = false;
            last_tid = resp.get_str("thread_id");
        }
    }
    refresh_snapshot_now(st);
    int unbound = 0;
    for (const auto& lc : st.local_convs) if (!lc.bound) ++unbound;
    st.unbound_conv_count = unbound;

    const auto* grp = st.find_ws(st.conv_picker_ws_id);
    std::string ws_name = grp ? grp->name : st.conv_picker_ws_id;
    close_conv_picker(st);
    if (!last_tid.empty()) select_thread(st, last_tid);
    show_toast(st, "已接入 " + std::to_string(ok_cnt) + " / " + std::to_string(picks.size()) + " 条完整对话 → 「" + ws_name + "」");
}

void StudioChrome::render_conv_picker_modal(GpuRenderer& gpu, StudioState& st, float W, float H) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();

    dc->FillRectangle(D2D1::RectF(0, 0, W, H), solid(dc, rgba(2, 6, 14, 0.76f)).Get());

    const float mw = std::min(820.0f, W - 80.0f);
    const float mh = std::min(640.0f, H - 80.0f);
    D2D1_RECT_F mrc = D2D1::RectF((W - mw) * 0.5f, (H - mh) * 0.5f, (W + mw) * 0.5f, (H + mh) * 0.5f);
    gpu.draw_frosted_block(mrc, 0.93f, 0.90f);
    draw_horiz_fade_line(dc, mrc.left + 24, mrc.right - 24, mrc.top + 1.0f, rgba(214, 240, 255, 0.55f), 1.0f);

    int total = static_cast<int>(st.local_convs.size());
    int counts[4] = { total, 0, 0, 0 };
    int unbound = 0, selected = 0;
    for (const auto& c : st.local_convs) {
        if (c.platform == "AGY") ++counts[1];
        else if (c.platform == "Codex") ++counts[2];
        else if (c.platform == "DSH") ++counts[3];
        if (!c.bound) ++unbound;
        if (c.selected && !c.bound) ++selected;
    }

    std::wstring hdr = st.conv_picker_onboarding
        ? (L"初次启用 · 已自动发现三端 " + std::to_wstring(total) + L" 条完整对话")
        : (L"接入本地完整对话 · 共 " + std::to_wstring(total) + L" 条");
    draw_mini_star(dc, mrc.left + 26.0f, mrc.top + 29.0f, 5.0f, true, 0.95f);
    gpu.draw_tracked_text(hdr, f.serif_drawer.Get(), D2D1::RectF(mrc.left + 40, mrc.top + 16, mrc.right - 100, mrc.top + 42),
                          solid(dc, rgba(244, 250, 255)).Get(), 0.12f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    std::wstring sub = st.conv_picker_onboarding
        ? L"已自动过滤子代理与碎片探测，仅列出 Antigravity / Codex / DeepSeek 原生顶层完整会话；接入后同步在「星海」生成小四芒星入口"
        : (L"未接入 " + std::to_wstring(unbound) + L" 条 · 可多选后一次接入 · 自动同步完整多轮对话历史");
    gpu.draw_tracked_text(sub, f.body_micro.Get(), D2D1::RectF(mrc.left + 40, mrc.top + 44, mrc.right - 24, mrc.top + 62),
                          solid(dc, rgba(164, 200, 232, 0.76f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

    D2D1_RECT_F cl_rc = D2D1::RectF(mrc.right - 80, mrc.top + 14, mrc.right - 18, mrc.top + 40);
    gpu.draw_tracked_text(L"关闭 ×", f.serif_small.Get(), D2D1::RectF(cl_rc.left, cl_rc.top + 4, cl_rc.right, cl_rc.bottom),
                          solid(dc, pt_in_rect(st.cursor_x, st.cursor_y, cl_rc) ? rgba(255, 246, 235) : rgba(176, 210, 240, 0.78f)).Get(),
                          0.10f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    add_hit(st, cl_rc, HitKind::ConvPickerClose);

    const wchar_t* flts[4] = { L"全部", L"Antigravity", L"Codex", L"DeepSeek" };
    float fx = mrc.left + 28.0f;
    const float tab_y = mrc.top + 70.0f;
    for (int i = 0; i < 4; ++i) {
        std::wstring lbl = std::wstring(flts[i]) + L" " + std::to_wstring(counts[i]);
        float tw_i = (i == 1) ? 132.0f : (i == 3 ? 118.0f : 98.0f);
        D2D1_RECT_F frc = D2D1::RectF(fx, tab_y, fx + tw_i, tab_y + 26.0f);
        bool act = (st.conv_picker_filter == i);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, frc);
        if (i >= 1) {
            icons::VendorKind tvk = (i == 1) ? icons::VendorKind::Agy : (i == 2 ? icons::VendorKind::Codex : icons::VendorKind::Dsh);
            icons::draw_vendor_astrolabe(dc, tvk, frc.left + 13.0f, frc.top + 13.0f, 14.0f, act, false, act || hov ? 0.98f : 0.72f);
        }
        gpu.draw_tracked_text(lbl, f.serif_small.Get(), D2D1::RectF(frc.left + (i >= 1 ? 16.0f : 0.0f), frc.top + 4, frc.right, frc.bottom),
                              solid(dc, (act || hov) ? rgba(255, 255, 255) : rgba(162, 198, 232, 0.70f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (act) draw_horiz_fade_line(dc, frc.left + 8, frc.right - 8, frc.bottom - 1, rgba(244, 214, 182, 0.92f), 1.0f);
        add_hit(st, frc, HitKind::ConvPickerFilter, "", i);
        fx += tw_i + 8.0f;
    }
    dc->DrawLine({ mrc.left + 18, tab_y + 30.0f }, { mrc.right - 18, tab_y + 30.0f }, solid(dc, rgba(164, 210, 246, 0.14f)).Get(), 1.0f);

    const float foot_h = 58.0f;
    D2D1_RECT_F foot = D2D1::RectF(mrc.left + 18, mrc.bottom - foot_h, mrc.right - 18, mrc.bottom - 8);

    D2D1_RECT_F list_rc = D2D1::RectF(mrc.left + 12, tab_y + 34.0f, mrc.right - 12, foot.top - 6.0f);
    dc->PushAxisAlignedClip(list_rc, D2D1_ANTIALIAS_MODE_ALIASED);
    float y = list_rc.top - st.conv_picker_scroll;
    const float y0 = y;
    const char* wanted = picker_platform_filter(st.conv_picker_filter);
    int shown = 0;
    for (size_t i = 0; i < st.local_convs.size(); ++i) {
        const auto& c = st.local_convs[i];
        if (wanted[0] && c.platform != wanted) continue;
        ++shown;
        D2D1_RECT_F rrc = D2D1::RectF(list_rc.left + 8, y, list_rc.right - 8, y + 58.0f);
        if (rrc.bottom >= list_rc.top - 2.0f && rrc.top <= list_rc.bottom + 2.0f) {
            bool hov = !c.bound && pt_in_rect(st.cursor_x, st.cursor_y, rrc);
            if (c.selected) dc->FillRectangle(rrc, solid(dc, rgba(244, 214, 182, 0.08f)).Get());
            else if (hov) dc->FillRectangle(rrc, solid(dc, rgba(115, 204, 255, 0.09f)).Get());

            float gx = rrc.left + 18.0f, gy = y + 26.0f;
            if (c.bound) {
                auto ck = solid(dc, rgba(150, 214, 200, 0.72f));
                dc->DrawLine({ gx - 4.5f, gy }, { gx - 1.0f, gy + 3.5f }, ck.Get(), 1.1f);
                dc->DrawLine({ gx - 1.0f, gy + 3.5f }, { gx + 5.0f, gy - 3.5f }, ck.Get(), 1.1f);
            } else if (c.selected) {
                draw_mini_star(dc, gx, gy, 6.2f, true, 1.0f);
            } else {
                draw_mini_star(dc, gx, gy, 4.4f, false, hov ? 0.86f : 0.36f);
            }

            icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(c.platform),
                                         rrc.left + 42.0f, gy, 18.0f, c.running || c.selected, c.bound, c.bound ? 0.56f : 0.98f);

            float ta = c.bound ? 0.50f : 0.96f;
            gpu.draw_tracked_text(utf8_w(c.title), f.serif_act.Get(), D2D1::RectF(rrc.left + 62, y + 7, rrc.right - 210, y + 28),
                                  solid(dc, rgba(238, 246, 255, ta)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            std::string sid8 = short_sid_display(c.session_id);
            std::string badge = c.platform + " · " + sid8 + (c.running ? " · 运行中" : "") + (c.bound ? " · 已接入" : "");
            gpu.draw_tracked_text(utf8_w(badge), f.mono_xs.Get(), D2D1::RectF(rrc.right - 210, y + 10, rrc.right - 12, y + 26),
                                  solid(dc, c.bound ? rgba(150, 214, 200, 0.70f) : (c.running ? rgba(244, 214, 182, 0.94f) : rgba(146, 202, 246, 0.82f))).Get(),
                                  0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
            std::string line2 = c.preview.empty() ? c.cwd : c.preview;
            if (!c.updated_at.empty()) line2 = c.updated_at.substr(0, std::min<size_t>(c.updated_at.size(), 16)) + "  " + line2;
            gpu.draw_tracked_text(utf8_w(line2), f.body_micro.Get(), D2D1::RectF(rrc.left + 62, y + 31, rrc.right - 16, y + 49),
                                  solid(dc, rgba(154, 188, 218, c.bound ? 0.40f : 0.70f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            dc->DrawLine({ rrc.left + 12, y + 57.0f }, { rrc.right - 12, y + 57.0f }, solid(dc, rgba(164, 210, 246, 0.07f)).Get(), 1.0f);
            if (!c.bound) add_hit(st, rrc, HitKind::ConvPickerToggle, "", static_cast<int>(i));
        }
        y += 60.0f;
    }
    if (shown == 0) {
        gpu.draw_tracked_text(st.local_convs_loaded ? L"该引擎下暂无本地会话记录" : L"正在扫描本机 Antigravity / Codex / DeepSeek 会话…",
                              f.body_sub.Get(), D2D1::RectF(list_rc.left + 20, list_rc.top + 40, list_rc.right - 20, list_rc.top + 70),
                              solid(dc, rgba(164, 198, 230, 0.72f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
    st.conv_picker_max_scroll = std::max(0.0f, (y - y0) - (list_rc.bottom - list_rc.top));
    st.conv_picker_scroll = std::clamp(st.conv_picker_scroll, 0.0f, st.conv_picker_max_scroll);
    dc->PopAxisAlignedClip();

    draw_horiz_fade_line(dc, foot.left, foot.right, foot.top, rgba(164, 214, 255, 0.30f), 1.0f);
    const float fy = foot.top + 16.0f;
    gpu.draw_tracked_text(L"接入到", f.serif_micro.Get(), D2D1::RectF(foot.left + 8, fy + 3, foot.left + 60, fy + 21),
                          solid(dc, rgba(150, 192, 228, 0.70f)).Get(), 0.16f);
    const auto* grp = st.find_ws(st.conv_picker_ws_id);
    D2D1_RECT_F ws_rc = D2D1::RectF(foot.left + 58, fy - 2, foot.left + 268, fy + 24);
    bool ws_hov = pt_in_rect(st.cursor_x, st.cursor_y, ws_rc);
    gpu.draw_tracked_text(L"‹ " + utf8_w(grp ? grp->name : st.conv_picker_ws_id) + L" ›", f.serif_small.Get(),
                          D2D1::RectF(ws_rc.left, ws_rc.top + 5, ws_rc.right, ws_rc.bottom),
                          solid(dc, ws_hov ? rgba(255, 246, 235) : rgba(244, 214, 182, 0.92f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    add_hit(st, ws_rc, HitKind::ConvPickerTargetWs);

    auto text_btn = [&](D2D1_RECT_F r, const std::wstring& label, HitKind hk, bool warm, bool enabled) {
        bool hov = enabled && pt_in_rect(st.cursor_x, st.cursor_y, r);
        D2D1_COLOR_F col = !enabled ? rgba(140, 170, 200, 0.40f)
                         : warm ? (hov ? rgba(255, 248, 238) : rgba(246, 220, 188, 0.95f))
                                : (hov ? rgba(255, 255, 255) : rgba(176, 212, 242, 0.80f));
        gpu.draw_tracked_text(label, f.serif_small.Get(), D2D1::RectF(r.left, r.top + 5, r.right, r.bottom), solid(dc, col).Get(),
                              0.12f, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (hov || (warm && enabled)) {
            draw_horiz_fade_line(dc, r.left + 10, r.right - 10, r.bottom - 1.0f,
                                 warm ? rgba(246, 218, 185, hov ? 0.95f : 0.55f) : rgba(150, 220, 255, 0.80f), 1.0f);
        }
        if (enabled) add_hit(st, r, hk);
    };
    float bx = foot.left + 230.0f;
    text_btn(D2D1::RectF(bx, fy - 2, bx + 114, fy + 24), L"✦ 新建角色席位", HitKind::NewSeatOpen, false, true);
    text_btn(D2D1::RectF(bx + 118, fy - 2, bx + 206, fy + 24), L"全选未接入", HitKind::ConvPickerSelectAll, false, unbound > 0);
    text_btn(D2D1::RectF(bx + 208, fy - 2, bx + 258, fy + 24), L"清空", HitKind::ConvPickerClear, false, selected > 0);
    float rx = foot.right;
    std::wstring go = L"✦ 接入所选 · " + std::to_wstring(selected);
    text_btn(D2D1::RectF(rx - 150, fy - 2, rx - 4, fy + 24), go, HitKind::ConvPickerBatchBind, true, selected > 0);
    if (st.conv_picker_onboarding) {
        text_btn(D2D1::RectF(rx - 236, fy - 2, rx - 156, fy + 24), L"稍后再说", HitKind::ConvPickerLater, false, true);
    }
}

} // namespace shuji
