// ShuJi v1.0.0 Star-Orbit Causal Topology & Full-Spectrum Director Review Triage Workbench
// Replaces cramped single-line review lists with 3-stage triage (在途与新审 | 已阅暂挂 | 近期已结),
// auto-fold after viewing, inline IME critique input, quick tags, and 4 distinct review decisions.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_modes_layout.hpp"
#include "ui_vector_icons.hpp"
#include "vendor_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;
using uivec::UiIcon;

namespace {

void draw_mini_review_btn(GpuRenderer& gpu, D2D1_RECT_F rc, const wchar_t* label,
                          D2D1_COLOR_F tint, bool hov, bool strong = false) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rc, 6.5f, 6.5f);
    float fa = strong ? (hov ? 0.24f : 0.15f) : (hov ? 0.16f : 0.08f);
    float ba = strong ? (hov ? 0.56f : 0.36f) : (hov ? 0.42f : 0.22f);
    dc->FillRoundedRectangle(rr, solid(dc, D2D1::ColorF(tint.r, tint.g, tint.b, fa)).Get());
    dc->DrawRoundedRectangle(rr, solid(dc, D2D1::ColorF(tint.r, tint.g, tint.b, ba)).Get(), 0.68f);
    D2D1_COLOR_F fg = hov ? rgba(252, 254, 255, 0.99f) : D2D1::ColorF(
        std::min(1.0f, tint.r + 0.18f), std::min(1.0f, tint.g + 0.16f), std::min(1.0f, tint.b + 0.14f), 0.95f);
    gpu.draw_tracked_text(label, f.serif_micro.Get(),
                          D2D1::RectF(rc.left + 2.0f, rc.top + 4.5f, rc.right - 2.0f, rc.bottom),
                          solid(dc, fg).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
}

} // namespace

void StudioChrome::execute_review_triage(
    StudioState& st, const std::string& code, const std::string& action, const std::string& note)
{
    const DagNode* target = nullptr;
    for (const auto& n : st.all_dag_tasks) {
        if (n.code == code) { target = &n; break; }
    }

    if (pipe_call_) {
        Json p = Json::object();
        p["code"] = code;
        p["action"] = action;
        p["note"] = note;
        if (target) {
            p["seat_id"] = target->id;
            p["title"] = target->full_title.empty() ? target->label : target->full_title;
            p["updated_iso"] = target->updated_iso;
        }
        Json resp;
        if (pipe_call_("triage_task", p, resp) && resp.is_object()) {
            if (resp.contains("dag") || resp.contains("threads")) apply_daemon_snapshot(st, resp);
            if (action == "batch_archive_stale") {
                int cnt = static_cast<int>(resp.at_or_null("triage_result").get_int("archived_count", 0));
                show_toast(st, "已批量归档 " + std::to_string(cnt) + " 项历史积压待审单");
                return;
            }
        }
    } else if (target) {
        for (auto& n : st.all_dag_tasks) {
            if (n.code != code) continue;
            if (action == "mark_viewed") n.is_viewed = true;
            else if (action == "fold_viewed") { n.is_viewed = true; n.triage_bucket = "viewed"; }
            else if (action == "reopen_review") { n.is_viewed = false; n.triage_bucket = "active"; n.status = "review"; }
            else if (action == "approve_done") n.status = "done";
            else if (action == "archive_dismiss") n.status = "archived";
            else if (action == "request_changes") { n.status = "in_progress"; n.triage_bucket = "active"; }
        }
    }

    if (action == "approve_done" || action == "request_changes" ||
        action == "fold_viewed" || action == "archive_dismiss") {
        if (st.ov.expanded_review_code == code) st.ov.expanded_review_code.clear();
        if (st.ov.last_viewed_review_code == code) st.ov.last_viewed_review_code.clear();
        st.ov.review_note_text.clear();
        if (st.focus == StudioState::FocusTarget::ReviewNote) st.focus = StudioState::FocusTarget::Composer;
    }

    if (action == "approve_done") show_toast(st, "已验收通过并结单：" + code);
    else if (action == "request_changes") show_toast(st, "已将 " + code + " 退回重修并向对应席位下发修订要求");
    else if (action == "fold_viewed") show_toast(st, "已将 " + code + " 标记已阅并移入「已阅暂挂」");
    else if (action == "archive_dismiss") show_toast(st, "已归档销单：" + code);
    else if (action == "reopen_review") show_toast(st, "已将 " + code + " 移回「在途与新审」队列");
}

void StudioChrome::render_lens_orbit_and_reviews(
    GpuRenderer& gpu, StudioState& st, float pad_l, float pad_r, float& y, float t)
{
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float cw = pad_r - pad_l;

    std::vector<const DagNode*> active_list;
    std::vector<const DagNode*> viewed_list;
    for (const auto& n : st.all_dag_tasks) {
        if (n.status == "done" || n.status == "archived") continue;
        if (n.triage_bucket == "viewed") viewed_list.push_back(&n);
        else active_list.push_back(&n);
    }

    // 1. Top Causal Topology Astrolabe (strictly clean active/unread nodes + real causal & hub filaments)
    wchar_t dag_tag[64];
    std::swprintf(dag_tag, 64, L"%zu 焦点 · %zu 因果链", st.dag_nodes.size(), st.dag_edges.size());
    gpu.draw_tracked_text(L"在途星轨因果拓扑", f.serif_sec.Get(),
                          D2D1::RectF(pad_l, y, pad_r - 124.0f, y + 22.0f),
                          solid(dc, rgba(224, 240, 255, 0.92f)).Get(), 0.14f);
    gpu.draw_tracked_text(dag_tag, f.mono_xs.Get(),
                          D2D1::RectF(pad_r - 126.0f, y + 3.0f, pad_r, y + 20.0f),
                          solid(dc, rgba(136, 202, 250, 0.82f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    y += 26.0f;

    render_dag_astrolabe(gpu, st, pad_l, y, cw, t);
    y += 242.0f;

    // 2. Three-Stage Review Triage Filter Bar (在途与新审 | 已阅暂挂 | 近期已结)
    wchar_t t0[32], t1[32], t2[32];
    std::swprintf(t0, 32, L"在途与新审 %zu", active_list.size());
    std::swprintf(t1, 32, L"已阅暂挂 %zu", viewed_list.size());
    std::swprintf(t2, 32, L"近期已结 %zu", st.ov.recent_resolved_tasks.size());
    const wchar_t* rtabs[3] = { t0, t1, t2 };
    float tw = cw / 3.0f;
    dc->DrawLine({ pad_l, y + 26.0f }, { pad_r, y + 26.0f }, solid(dc, rgba(164, 208, 246, 0.14f)).Get(), 0.75f);
    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F trc = D2D1::RectF(pad_l + tw * i, y, pad_l + tw * (i + 1), y + 26.0f);
        bool act = (st.ov.review_triage_tab == i);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, trc);
        bool warm_t = (i == 0 && !active_list.empty());
        gpu.draw_tracked_text(rtabs[i], act ? f.serif_ws.Get() : f.serif_micro.Get(),
                              D2D1::RectF(trc.left, trc.top + 4.0f, trc.right, trc.bottom),
                              solid(dc, act ? (warm_t ? rgba(252, 234, 206) : rgba(248, 252, 255))
                                            : (hov ? rgba(214, 234, 252, 0.90f) : rgba(146, 182, 216, 0.62f))).Get(),
                              0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        if (act) {
            draw_horiz_fade_line(dc, trc.left + 6.0f, trc.right - 6.0f, y + 25.8f,
                                 warm_t ? rgba(246, 216, 178, 0.95f) : rgba(148, 220, 255, 0.95f), 1.6f);
        }
        add_hit(st, trc, HitKind::ReviewTriageTab, "", i);
    }
    y += 34.0f;

    // 3A. Tab 2: Recent Resolved Tasks (近期已结)
    if (st.ov.review_triage_tab == 2) {
        if (st.ov.recent_resolved_tasks.empty()) {
            gpu.draw_tracked_text(L"近期暂无已验收结单记录", f.body_micro.Get(),
                                  D2D1::RectF(pad_l + 4.0f, y + 8.0f, pad_r, y + 32.0f),
                                  solid(dc, rgba(146, 182, 216, 0.62f)).Get());
            y += 40.0f;
        } else {
            for (const auto& rt : st.ov.recent_resolved_tasks) {
                D2D1_RECT_F crc = D2D1::RectF(pad_l - 2.0f, y, pad_r + 2.0f, y + 54.0f);
                bool ch = pt_in_rect(st.cursor_x, st.cursor_y, crc);
                dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 9.0f, 9.0f),
                                         solid(dc, ch ? rgba(118, 192, 252, 0.06f) : rgba(4, 11, 24, 0.36f)).Get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(crc, 9.0f, 9.0f),
                                         solid(dc, rgba(154, 198, 236, 0.12f)).Get(), 0.65f);

                icons::VendorKind vk = icons::resolve_vendor(rt.platform, rt.platform);
                icons::draw_vendor_astrolabe(dc, vk, crc.left + 13.0f, y + 17.0f, 13.0f, false, false, 0.86f);
                std::string hdr = rt.code + " · " + ui_platform_full_name(rt.platform) + " · " + rt.age_label;
                gpu.draw_tracked_text(utf8_w(hdr), f.mono_xs.Get(),
                                      D2D1::RectF(crc.left + 25.0f, y + 7.5f, crc.right - 72.0f, y + 23.0f),
                                      solid(dc, rgba(146, 186, 222, 0.76f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

                D2D1_RECT_F rb = D2D1::RectF(crc.right - 66.0f, y + 6.0f, crc.right - 8.0f, y + 25.0f);
                draw_mini_review_btn(gpu, rb, L"重回待审", rgba(154, 206, 248, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, rb));
                add_hit(st, rb, HitKind::ReviewActionDecide, rt.code + "|reopen_review");

                std::string clean_t = modes_detail::clean_orbit_title(rt.title);
                gpu.draw_tracked_text(utf8_w(clean_t), f.body_micro.Get(),
                                      D2D1::RectF(crc.left + 12.0f, y + 28.0f, crc.right - 10.0f, y + 47.0f),
                                      solid(dc, rgba(206, 226, 244, 0.82f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                y += 61.0f;
            }
        }
    } else {
        // 3B. Tab 0 (在途与新审) & Tab 1 (已阅暂挂)
        const auto& cur_list = (st.ov.review_triage_tab == 1) ? viewed_list : active_list;

        if (st.ov.review_triage_tab == 1 && !viewed_list.empty()) {
            D2D1_RECT_F bar = D2D1::RectF(pad_l - 2.0f, y, pad_r + 2.0f, y + 32.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(bar, 8.0f, 8.0f), solid(dc, rgba(244, 206, 156, 0.06f)).Get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(bar, 8.0f, 8.0f), solid(dc, rgba(244, 208, 162, 0.18f)).Get(), 0.65f);
            gpu.draw_tracked_text(L"已阅或超 36h 历史提审已自动收折于此", f.body_micro.Get(),
                                  D2D1::RectF(bar.left + 10.0f, bar.top + 7.5f, bar.right - 114.0f, bar.bottom),
                                  solid(dc, rgba(214, 194, 168, 0.82f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            D2D1_RECT_F bbtn = D2D1::RectF(bar.right - 108.0f, bar.top + 4.5f, bar.right - 6.0f, bar.bottom - 4.5f);
            draw_mini_review_btn(gpu, bbtn, L"一键归档旧单", rgba(246, 206, 152, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, bbtn), true);
            add_hit(st, bbtn, HitKind::ReviewActionDecide, "|batch_archive_stale");
            y += 40.0f;
        }

        if (cur_list.empty()) {
            D2D1_RECT_F emp = D2D1::RectF(pad_l - 2.0f, y, pad_r + 2.0f, y + 54.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(emp, 9.0f, 9.0f), solid(dc, rgba(5, 13, 28, 0.36f)).Get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(emp, 9.0f, 9.0f), solid(dc, rgba(154, 198, 236, 0.12f)).Get(), 0.65f);
            const wchar_t* etxt = (st.ov.review_triage_tab == 0)
                ? L"当前无未审积压 · 已阅提审单均已自动收折至「已阅暂挂」"
                : L"「已阅暂挂」为空 · 全部提审单均已处理完毕";
            gpu.draw_tracked_text(etxt, f.body_micro.Get(),
                                  D2D1::RectF(emp.left + 12.0f, emp.top + 18.0f, emp.right - 12.0f, emp.bottom),
                                  solid(dc, rgba(148, 186, 220, 0.72f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
            y += 62.0f;
        }

        for (const auto* n : cur_list) {
            bool is_exp = (st.ov.expanded_review_code == n->code);
            if (is_exp) refresh_review_cheatsheet(st, n->code, n->full_title.empty() ? n->label : n->full_title);
            bool show_cs = is_exp && st.ov.kb.cheat_sheet.loaded && st.ov.kb.cheat_sheet.target_code == n->code;
            bool is_rev = (n->status == "review");
            bool is_run = (n->status == "in_progress" || n->status == "running");
            bool has_cs_imgs = show_cs && (!st.ov.kb.cheat_sheet.wrong_img.empty() || !st.ov.kb.cheat_sheet.right_img.empty());
            float card_h = is_exp ? (show_cs ? (has_cs_imgs ? 350.0f : 296.0f) : 220.0f) : 58.0f;
            D2D1_RECT_F crc = D2D1::RectF(pad_l - 3.0f, y, pad_r + 3.0f, y + card_h);
            bool chov = pt_in_rect(st.cursor_x, st.cursor_y, D2D1::RectF(crc.left, crc.top, crc.right, crc.top + 58.0f));
            if (chov) st.hovered_dag = n->code;

            D2D1_ROUNDED_RECT crr = D2D1::RoundedRect(crc, 10.5f, 10.5f);
            D2D1_COLOR_F top_c = is_exp ? rgba(18, 42, 76, 0.56f)
                               : (is_rev && !n->is_viewed ? rgba(52, 40, 26, chov ? 0.44f : 0.30f)
                                                          : rgba(7, 17, 34, chov ? 0.54f : 0.38f));
            dc->FillRoundedRectangle(crr, make_vgrad(dc, crc.top, crc.bottom, top_c,
                                                     rgba(4, 10, 22, 0.42f), rgba(2, 7, 16, 0.46f)).Get());
            D2D1_COLOR_F rim_c = is_exp ? rgba(176, 224, 255, 0.44f)
                               : (is_rev && !n->is_viewed ? rgba(246, 214, 172, 0.34f)
                                                          : rgba(154, 200, 240, chov ? 0.28f : 0.14f));
            dc->DrawRoundedRectangle(crr, solid(dc, rim_c).Get(), is_exp ? 0.85f : 0.68f);

            // Left status accent filament
            D2D1_COLOR_F bar_c = is_run ? rgba(132, 214, 255, 0.94f)
                               : (is_rev && !n->is_viewed ? rgba(248, 214, 168, 0.94f) : rgba(142, 182, 218, 0.52f));
            dc->FillRoundedRectangle(
                D2D1::RoundedRect(D2D1::RectF(crc.left + 1.4f, crc.top + 12.0f, crc.left + 3.2f, crc.top + 46.0f), 1.0f, 1.0f),
                solid(dc, bar_c).Get());

            // Row 1: Vendor Crest + Code + Seat Full Label + Etched Status Tag
            icons::VendorKind vk = icons::resolve_vendor(n->platform, n->platform);
            icons::draw_vendor_astrolabe(dc, vk, crc.left + 14.5f, crc.top + 17.5f, 13.5f, is_rev, false, 0.95f);

            std::string r1 = n->code + " · " + (n->seat_name.empty() ? ui_platform_full_name(n->platform) : n->seat_name);
            gpu.draw_tracked_text(utf8_w(r1), f.serif_ws.Get(),
                                  D2D1::RectF(crc.left + 27.0f, crc.top + 7.5f, crc.right - 92.0f, crc.top + 26.5f),
                                  solid(dc, rgba(244, 250, 255, 0.96f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

            std::string st_txt = is_run ? "进行中" : (is_rev ? (n->triage_bucket == "viewed" ? "已阅暂挂" : (n->is_viewed ? "审阅中" : "新提审")) : "排队");
            std::string st_tone = is_run ? "AGY" : (is_rev && n->triage_bucket != "viewed" ? "Codex" : "DSH");
            uivec::draw_etched_tag(gpu, crc.right - 74.0f, crc.top + 17.5f, st_txt, st_tone, 66.0f);

            // Row 2: Clean readable title + age
            std::string clean_t = modes_detail::clean_orbit_title(n->full_title.empty() ? n->label : n->full_title);
            gpu.draw_tracked_text(utf8_w(clean_t), f.body_micro.Get(),
                                  D2D1::RectF(crc.left + 12.0f, crc.top + 31.5f, crc.right - 66.0f, crc.top + 50.0f),
                                  solid(dc, rgba(176, 206, 234, 0.84f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            std::wstring age_w = utf8_w(n->age_label) + (is_exp ? L" ▴" : L" ▾");
            gpu.draw_tracked_text(age_w, f.mono_xs.Get(),
                                  D2D1::RectF(crc.right - 66.0f, crc.top + 33.0f, crc.right - 9.0f, crc.top + 49.0f),
                                  solid(dc, rgba(138, 176, 212, 0.66f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);

            add_hit(st, D2D1::RectF(crc.left, crc.top, crc.right, crc.top + 56.0f), HitKind::ReviewCardToggle, n->code);

            // Expanded In-Place Full-Spectrum Review Inspector
            if (is_exp) {
                float iy = crc.top + 58.0f;
                draw_horiz_fade_line(dc, crc.left + 12.0f, crc.right - 12.0f, iy, rgba(168, 214, 252, 0.16f), 0.7f);
                iy += 7.0f;

                // Full wrapped title + platform/dependency summary (clipped cleanly to 3 lines so it never touches buttons)
                std::string meta_full = "[" + ui_platform_full_name(n->platform) + "] " + (n->full_title.empty() ? n->label : n->full_title);
                if (!n->deps.empty()) {
                    meta_full += "  (前置: " + n->deps.front() + ")";
                }
                D2D1_RECT_F sum_rc = D2D1::RectF(crc.left + 12.0f, iy, crc.right - 12.0f, iy + 47.0f);
                dc->PushAxisAlignedClip(sum_rc, D2D1_ANTIALIAS_MODE_ALIASED);
                gpu.draw_tracked_text(utf8_w(meta_full), f.body_micro.Get(),
                                      sum_rc,
                                      solid(dc, rgba(224, 238, 252, 0.92f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING);
                dc->PopAxisAlignedClip();
                iy += 53.0f;

                // Quick Inspect Links: 潜入对话 | 预览产物 | 定位目录
                float qw = (cw - 16.0f) / 3.0f;
                D2D1_RECT_F q1 = D2D1::RectF(crc.left + 10.0f, iy, crc.left + 10.0f + qw, iy + 23.0f);
                D2D1_RECT_F q2 = D2D1::RectF(q1.right + 4.0f, iy, q1.right + 4.0f + qw, iy + 23.0f);
                D2D1_RECT_F q3 = D2D1::RectF(q2.right + 4.0f, iy, crc.right - 10.0f, iy + 23.0f);
                draw_mini_review_btn(gpu, q1, L"潜入席位对话 ↗", rgba(142, 210, 255, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, q1));
                draw_mini_review_btn(gpu, q2, L"预览最新产物",   rgba(142, 210, 255, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, q2));
                draw_mini_review_btn(gpu, q3, L"打开工程目录",   rgba(142, 210, 255, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, q3));
                add_hit(st, q1, HitKind::ReviewJumpThread, n->id);
                add_hit(st, q2, HitKind::ReviewPreviewMedia, n->id);
                add_hit(st, q3, HitKind::ReviewOpenFolder, n->worktree_path.empty() ? n->id : n->worktree_path);
                iy += 28.0f;

                if (show_cs) render_review_cheatsheet_strip(gpu, st, crc.left + 10.0f, crc.right - 10.0f, iy);
                // Inline DirectWrite + IME Review Critique Input + Quick Preset Chips
                D2D1_RECT_F nbox = D2D1::RectF(crc.left + 10.0f, iy, crc.right - 10.0f, iy + 27.0f);
                st.ov.review_note_rect = nbox;
                bool nfoc = (st.focus == StudioState::FocusTarget::ReviewNote);
                dc->FillRoundedRectangle(D2D1::RoundedRect(nbox, 6.0f, 6.0f), solid(dc, rgba(2, 6, 15, 0.78f)).Get());
                dc->DrawRoundedRectangle(D2D1::RoundedRect(nbox, 6.0f, 6.0f),
                                         solid(dc, nfoc ? rgba(176, 224, 255, 0.52f) : rgba(154, 198, 236, 0.16f)).Get(), 0.68f);

                std::wstring ndisp = st.ov.review_note_text + (nfoc ? st.ime_comp : L"");
                gpu.draw_tracked_text(ndisp.empty() ? L"输入审阅批注或退修指令（点右侧词条速填）…" : ndisp, f.body_micro.Get(),
                                      D2D1::RectF(nbox.left + 8.0f, nbox.top + 5.5f, nbox.right - 118.0f, nbox.bottom),
                                      solid(dc, ndisp.empty() ? rgba(138, 174, 208, 0.48f) : rgba(248, 252, 255)).Get(),
                                      0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                add_hit(st, D2D1::RectF(nbox.left, nbox.top, nbox.right - 118.0f, nbox.bottom), HitKind::ReviewNoteInput, n->code, 0, true);

                const wchar_t* chips[2] = { L"质感退修", L"补跑门禁" };
                const char* chip_vals[2] = { "视觉质感与细节未达标，请彻底重塑后再提审。", "请补跑完整独立黑盒验收门禁并附实测证据。" };
                for (int ci = 0; ci < 2; ++ci) {
                    D2D1_RECT_F ch_rc = D2D1::RectF(nbox.right - 114.0f + ci * 56.0f, nbox.top + 3.5f, nbox.right - 61.0f + ci * 56.0f, nbox.bottom - 3.5f);
                    bool chh = pt_in_rect(st.cursor_x, st.cursor_y, ch_rc);
                    dc->FillRoundedRectangle(D2D1::RoundedRect(ch_rc, 4.5f, 4.5f), solid(dc, rgba(244, 212, 172, chh ? 0.20f : 0.09f)).Get());
                    gpu.draw_tracked_text(chips[ci], f.mono_xs.Get(),
                                          D2D1::RectF(ch_rc.left, ch_rc.top + 2.0f, ch_rc.right, ch_rc.bottom),
                                          solid(dc, rgba(246, 222, 188, 0.90f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
                    add_hit(st, ch_rc, HitKind::ReviewQuickChip, chip_vals[ci]);
                }
                iy += 33.0f;

                // 4 Full-Spectrum Director Review Actions
                float bw = (cw - 20.0f) / 4.0f;
                D2D1_RECT_F b1 = D2D1::RectF(crc.left + 10.0f,          iy, crc.left + 10.0f + bw,      iy + 27.0f);
                D2D1_RECT_F b2 = D2D1::RectF(b1.right + 3.5f,           iy, b1.right + 3.5f + bw,       iy + 27.0f);
                D2D1_RECT_F b3 = D2D1::RectF(b2.right + 3.5f,           iy, b2.right + 3.5f + bw,       iy + 27.0f);
                D2D1_RECT_F b4 = D2D1::RectF(b3.right + 3.5f,           iy, crc.right - 10.0f,          iy + 27.0f);

                draw_mini_review_btn(gpu, b1, L"✓ 验收结单", rgba(96, 228, 188, 1.0f),  pt_in_rect(st.cursor_x, st.cursor_y, b1), true);
                draw_mini_review_btn(gpu, b2, L"↩ 退回重修", rgba(246, 196, 132, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, b2), true);
                draw_mini_review_btn(gpu, b3, n->triage_bucket == "viewed" ? L"↑ 恢复新审" : L"◐ 已阅暂挂",
                                     rgba(136, 204, 252, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, b3));
                draw_mini_review_btn(gpu, b4, L"✕ 归档销单", rgba(226, 148, 138, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, b4));

                add_hit(st, b1, HitKind::ReviewActionDecide, n->code + "|approve_done");
                add_hit(st, b2, HitKind::ReviewActionDecide, n->code + "|request_changes");
                add_hit(st, b3, HitKind::ReviewActionDecide, n->code + (n->triage_bucket == "viewed" ? "|reopen_review" : "|fold_viewed"));
                add_hit(st, b4, HitKind::ReviewActionDecide, n->code + "|archive_dismiss");
            }

            y += card_h + 8.0f;
        }
    }

    y += 6.0f;
    draw_horiz_fade_line(dc, pad_l, pad_r, y, rgba(162, 214, 255, 0.18f), 1.0f);
    y += 16.0f;
}

} // namespace shuji
