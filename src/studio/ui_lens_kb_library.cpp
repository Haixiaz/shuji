// ShuJi v1.4.0 Pure Native Direct2D Knowledge Star-Graph, Flashcards, 10s Review Cheat Sheet & Tier-S Conflict UI (<= 460 lines)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;

namespace {

std::filesystem::path resolve_kb_root_studio() {
    std::string ov = get_env_utf8(L"SHUJI_KB_ROOT_OVERRIDE");
    if (!ov.empty()) return std::filesystem::path(utf8_to_wide(ov));
    std::string ev = get_env_utf8(L"KB_ROOT_DIR");
    if (!ev.empty()) return std::filesystem::path(utf8_to_wide(ev));
    return std::filesystem::path(L"knowledge-base");
}

std::string resolve_kb_img_abs(const std::string& rel_or_abs) {
    if (rel_or_abs.empty()) return {};
    if (rel_or_abs.size() > 2 && rel_or_abs[1] == ':') return rel_or_abs;
    auto p = resolve_kb_root_studio() / utf8_to_wide(rel_or_abs);
    return wide_to_utf8(p.wstring());
}

void draw_kb_pill_btn(GpuRenderer& gpu, D2D1_RECT_F rc, const wchar_t* label,
                      D2D1_COLOR_F tint, bool hov, bool strong = false) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rc, 6.0f, 6.0f);
    float fa = strong ? (hov ? 0.26f : 0.16f) : (hov ? 0.18f : 0.08f);
    float ba = strong ? (hov ? 0.58f : 0.38f) : (hov ? 0.42f : 0.22f);
    dc->FillRoundedRectangle(rr, solid(dc, D2D1::ColorF(tint.r, tint.g, tint.b, fa)).Get());
    dc->DrawRoundedRectangle(rr, solid(dc, D2D1::ColorF(tint.r, tint.g, tint.b, ba)).Get(), 0.70f);
    gpu.draw_tracked_text(label, f.serif_micro.Get(),
                          D2D1::RectF(rc.left + 2.0f, rc.top + 4.0f, rc.right - 2.0f, rc.bottom),
                          solid(dc, hov ? rgba(255, 255, 255) : rgba(232, 244, 255, 0.94f)).Get(),
                          0.01f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
}

KbFlashcardUiItem parse_flashcard(const Json& j) {
    KbFlashcardUiItem fc;
    fc.id = j.get_str("id");
    fc.title = j.get_str("title", fc.id);
    fc.tier = j.get_str("tier", "Tier-A");
    fc.depth_layer = j.get_str("depthLayer", "L2_domain");
    if (j.at_or_null("placard3Lines").is_array()) {
        for (const auto& s : j.at_or_null("placard3Lines").as_array()) {
            if (s.is_string() && !s.as_string().empty()) fc.placard_3lines.push_back(s.as_string());
        }
    }
    const Json& wvr = j.at_or_null("wrongVsRight");
    if (wvr.is_object()) {
        fc.wrong_img = resolve_kb_img_abs(wvr.get_str("wrong_img"));
        fc.wrong_caption = wvr.get_str("wrong_caption");
        fc.right_img = resolve_kb_img_abs(wvr.get_str("right_img"));
        fc.right_caption = wvr.get_str("right_caption");
    }
    return fc;
}

} // namespace

void apply_kb_snapshot_fields(StudioState& st, const Json& snap) {
    const Json& ks = snap.at_or_null("kb_summary");
    if (!ks.is_object()) return;
    st.ov.kb.active_nodes_count = static_cast<int>(ks.get_int("active_nodes", 0));
    st.ov.kb.tier_s_count = static_cast<int>(ks.get_int("tier_s_count", 0));
    st.ov.kb.superseded_count = static_cast<int>(ks.get_int("superseded_count", 0));
    st.ov.kb.raw_core_count = static_cast<int>(ks.get_int("raw_core_count", 0));

    if (ks.at_or_null("pending_conflicts").is_array()) {
        st.ov.kb.pending_conflicts.clear();
        for (const auto& cj : ks.at_or_null("pending_conflicts").as_array()) {
            st.ov.kb.pending_conflicts.push_back({
                cj.get_str("decision_id"), cj.get_str("existing_node_id"),
                cj.get_str("existing_title"), cj.get_str("existing_body"),
                cj.get_str("proposed_title"), cj.get_str("proposed_body"),
                cj.get_str("conflict_reason"), cj.get_str("actor")
            });
        }
    }
    if (ks.at_or_null("flashcards").is_array() && !ks.at_or_null("flashcards").as_array().empty()) {
        st.ov.kb.flashcards.clear();
        for (const auto& fj : ks.at_or_null("flashcards").as_array()) {
            st.ov.kb.flashcards.push_back(parse_flashcard(fj));
        }
        if (st.ov.kb.flashcard_idx >= static_cast<int>(st.ov.kb.flashcards.size())) st.ov.kb.flashcard_idx = 0;
    }
}

void StudioChrome::refresh_kb_library(StudioState& st) {
    if (!pipe_call_) return;
    Json p = Json::object();
    p["include_superseded"] = st.ov.kb.show_superseded_edges;
    Json resp;
    if (pipe_call_("kb_graph_overview", p, resp) && resp.get_bool("ok")) {
        st.ov.kb.graph_loaded = true;
        st.ov.kb.graph_nodes.clear();
        if (resp.at_or_null("nodes").is_array()) {
            for (const auto& nj : resp.at_or_null("nodes").as_array()) {
                KbGraphNodeUiItem gn;
                gn.id = nj.get_str("id"); gn.title = nj.get_str("title");
                gn.tier = nj.get_str("tier", "Tier-A"); gn.depth_layer = nj.get_str("depthLayer", "L2_domain");
                gn.status = nj.get_str("status", "active");
                if (nj.at_or_null("placard3Lines").is_array()) {
                    for (const auto& l : nj.at_or_null("placard3Lines").as_array()) gn.placard_3lines.push_back(l.as_string());
                }
                st.ov.kb.graph_nodes.push_back(std::move(gn));
            }
        }
        st.ov.kb.graph_edges.clear();
        if (resp.at_or_null("edges").is_array()) {
            for (const auto& ej : resp.at_or_null("edges").as_array()) {
                st.ov.kb.graph_edges.push_back({ ej.get_str("source"), ej.get_str("type"), ej.get_str("target"), ej.get_str("note") });
            }
        }
    }
    Json fc_resp;
    if (pipe_call_("get_kb_flashcards", Json::object(), fc_resp) && fc_resp.get_bool("ok") && fc_resp.at_or_null("flashcards").is_array()) {
        st.ov.kb.flashcards.clear();
        for (const auto& fj : fc_resp.at_or_null("flashcards").as_array()) st.ov.kb.flashcards.push_back(parse_flashcard(fj));
    }
}

void StudioChrome::refresh_review_cheatsheet(StudioState& st, const std::string& code, const std::string& title) {
    if (code.empty() || !pipe_call_ || (st.ov.kb.cheat_sheet.loaded && st.ov.kb.cheat_sheet.target_code == code)) return;
    Json resp;
    Json p = Json::object();
    p["title"] = title; p["task_id"] = code;
    pipe_call_("kb_review_cheatsheet", p, resp);
    if (!resp.get_bool("ok") || !resp.at_or_null("primaryNode").is_object()) return;
    const Json& pn = resp.at_or_null("primaryNode");
    KbCheatSheetUiItem cs;
    cs.loaded = true;
    cs.target_code = code;
    cs.node_id = pn.get_str("id");
    cs.node_title = pn.get_str("title");
    cs.tier = pn.get_str("tier", "Tier-S");
    if (pn.at_or_null("placard3Lines").is_array()) {
        for (const auto& l : pn.at_or_null("placard3Lines").as_array()) cs.placard_3lines.push_back(l.as_string());
    }
    if (pn.at_or_null("wrongVsRight").is_object()) {
        const auto& w = pn.at_or_null("wrongVsRight");
        cs.wrong_img = resolve_kb_img_abs(w.get_str("wrong_img"));
        cs.right_img = resolve_kb_img_abs(w.get_str("right_img"));
        cs.wrong_caption = w.get_str("wrong_caption");
        cs.right_caption = w.get_str("right_caption");
    }
    st.ov.kb.cheat_sheet = std::move(cs);
}

void StudioChrome::render_review_cheatsheet_strip(GpuRenderer& gpu, StudioState& st, float x0, float x1, float& y) {
    const auto& cs = st.ov.kb.cheat_sheet;
    if (!cs.loaded || cs.node_id.empty()) return;
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();

    const float strip_h = 104.0f;
    D2D1_RECT_F rc = D2D1::RectF(x0, y, x1, y + strip_h);
    dc->FillRoundedRectangle(D2D1::RoundedRect(rc, 7.5f, 7.5f), solid(dc, rgba(16, 36, 62, 0.54f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(rc, 7.5f, 7.5f), solid(dc, rgba(246, 214, 168, 0.34f)).Get(), 0.72f);

    std::string hdr = "10秒验收小抄 · " + cs.node_id + " (" + cs.tier + ")";
    gpu.draw_tracked_text(utf8_w(hdr), f.serif_micro.Get(),
                          D2D1::RectF(rc.left + 8.0f, rc.top + 5.0f, rc.right - 68.0f, rc.top + 20.0f),
                          solid(dc, rgba(248, 220, 178, 0.96f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    D2D1_RECT_F exp_rc = D2D1::RectF(rc.right - 64.0f, rc.top + 4.0f, rc.right - 6.0f, rc.top + 20.0f);
    draw_kb_pill_btn(gpu, exp_rc, L"全展开", rgba(146, 216, 255, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, exp_rc));
    add_hit(st, exp_rc, HitKind::KbExpandNode, cs.node_id);

    float img_w = 52.0f;
    float text_r = rc.right - 8.0f;
    if (!cs.wrong_img.empty() || !cs.right_img.empty()) {
        text_r = rc.right - (img_w * 2.0f + 16.0f);
        auto draw_thumb = [&](const std::string& p, float tx, const wchar_t* tag, D2D1_COLOR_F rim) {
            D2D1_RECT_F trc = D2D1::RectF(tx, rc.top + 24.0f, tx + img_w, rc.bottom - 18.0f);
            if (auto* bmp = load_wic_bitmap(p, dc)) {
                dc->DrawBitmap(bmp, trc, 0.96f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            } else {
                dc->FillRectangle(trc, solid(dc, rgba(6, 16, 30, 0.75f)).Get());
            }
            dc->DrawRectangle(trc, solid(dc, rim).Get(), 0.9f);
            gpu.draw_tracked_text(tag, f.mono_xs.Get(), D2D1::RectF(tx, rc.bottom - 16.0f, tx + img_w, rc.bottom - 2.0f),
                                  solid(dc, rim).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
        };
        draw_thumb(cs.wrong_img, text_r + 6.0f, L"错例", rgba(242, 146, 134, 0.92f));
        draw_thumb(cs.right_img, text_r + img_w + 10.0f, L"正例", rgba(110, 232, 192, 0.92f));
    }

    float ly = rc.top + 24.0f;
    for (size_t i = 0; i < cs.placard_3lines.size() && i < 3; ++i) {
        std::string line = std::to_string(i + 1) + ". " + cs.placard_3lines[i];
        gpu.draw_tracked_text(utf8_w(line), f.body_micro.Get(),
                              D2D1::RectF(rc.left + 8.0f, ly, text_r, ly + 23.0f),
                              solid(dc, rgba(226, 240, 252, 0.92f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        ly += 24.0f;
    }
    y += strip_h + 6.0f;
}

void StudioChrome::render_lens_kb_library(GpuRenderer& gpu, StudioState& st, float pad_l, float pad_r, float& y, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float cw = pad_r - pad_l;
    if (!st.ov.kb.graph_loaded && pipe_call_) refresh_kb_library(st);

    wchar_t hdr_tag[64];
    std::swprintf(hdr_tag, 64, L"活跃 %d · S铁律 %d", st.ov.kb.active_nodes_count, st.ov.kb.tier_s_count);
    gpu.draw_tracked_text(L"知识星图 · 图书馆", f.serif_sec.Get(),
                          D2D1::RectF(pad_l, y, pad_r - 126.0f, y + 22.0f),
                          solid(dc, rgba(228, 244, 255, 0.94f)).Get(), 0.14f);
    gpu.draw_tracked_text(hdr_tag, f.mono_xs.Get(),
                          D2D1::RectF(pad_r - 128.0f, y + 3.0f, pad_r, y + 20.0f),
                          solid(dc, rgba(146, 214, 255, 0.86f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    y += 28.0f;

    // 1. Tier-S Conflict Binary Decision Cards (if any pending)
    for (const auto& cf : st.ov.kb.pending_conflicts) {
        const float ch = 132.0f;
        D2D1_RECT_F crc = D2D1::RectF(pad_l - 2.0f, y, pad_r + 2.0f, y + ch);
        dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 9.0f, 9.0f), solid(dc, rgba(56, 28, 26, 0.56f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(crc, 9.0f, 9.0f), solid(dc, rgba(248, 172, 146, 0.46f)).Get(), 0.85f);
        gpu.draw_tracked_text(utf8_w("⚠ Tier-S 冲突熔断待裁决 · " + cf.decision_id), f.serif_ws.Get(),
                              D2D1::RectF(crc.left + 10.0f, crc.top + 7.0f, crc.right - 10.0f, crc.top + 25.0f),
                              solid(dc, rgba(254, 214, 192, 0.96f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(utf8_w("原铁律: " + cf.existing_node_id + " · " + cf.existing_title), f.body_micro.Get(),
                              D2D1::RectF(crc.left + 10.0f, crc.top + 29.0f, crc.right - 10.0f, crc.top + 47.0f),
                              solid(dc, rgba(164, 224, 255, 0.90f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(utf8_w("新提案: " + cf.proposed_title), f.body_micro.Get(),
                              D2D1::RectF(crc.left + 10.0f, crc.top + 48.0f, crc.right - 10.0f, crc.top + 66.0f),
                              solid(dc, rgba(248, 212, 174, 0.88f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(utf8_w(cf.conflict_reason), f.mono_xs.Get(),
                              D2D1::RectF(crc.left + 10.0f, crc.top + 69.0f, crc.right - 10.0f, crc.top + 92.0f),
                              solid(dc, rgba(232, 190, 178, 0.78f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        float bw = (cw - 24.0f) * 0.5f;
        D2D1_RECT_F b1 = D2D1::RectF(crc.left + 10.0f, crc.bottom - 31.0f, crc.left + 10.0f + bw, crc.bottom - 7.0f);
        D2D1_RECT_F b2 = D2D1::RectF(b1.right + 8.0f, crc.bottom - 31.0f, crc.right - 10.0f, crc.bottom - 7.0f);
        draw_kb_pill_btn(gpu, b1, L"保留原 Tier-S", rgba(110, 228, 192, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, b1), true);
        draw_kb_pill_btn(gpu, b2, L"批准新规替代", rgba(246, 188, 132, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, b2), true);
        add_hit(st, b1, HitKind::KbResolveConflict, cf.decision_id + "|keep_tier_s");
        add_hit(st, b2, HitKind::KbResolveConflict, cf.decision_id + "|approve_new_rule");
        y += ch + 10.0f;
    }

    // 2. Idle 3-Card Illustrated Flashcards Carousel
    if (!st.ov.kb.flashcards.empty()) {
        int idx = std::clamp(st.ov.kb.flashcard_idx, 0, static_cast<int>(st.ov.kb.flashcards.size()) - 1);
        const auto& fc = st.ov.kb.flashcards[static_cast<size_t>(idx)];
        const float fh = 198.0f;
        D2D1_RECT_F frc = D2D1::RectF(pad_l - 2.0f, y, pad_r + 2.0f, y + fh);
        dc->FillRoundedRectangle(D2D1::RoundedRect(frc, 10.0f, 10.0f), solid(dc, rgba(10, 22, 42, 0.56f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(frc, 10.0f, 10.0f), solid(dc, rgba(154, 212, 252, 0.28f)).Get(), 0.78f);

        wchar_t ftag[48];
        std::swprintf(ftag, 48, L"闲时图文闪卡 %d/%zu · %s", idx + 1, st.ov.kb.flashcards.size(), utf8_w(fc.tier).c_str());
        gpu.draw_tracked_text(ftag, f.mono_xs.Get(),
                              D2D1::RectF(frc.left + 10.0f, frc.top + 7.0f, frc.right - 92.0f, frc.top + 22.0f),
                              solid(dc, rgba(248, 220, 178, 0.92f)).Get());
        D2D1_RECT_F pbtn = D2D1::RectF(frc.right - 88.0f, frc.top + 5.0f, frc.right - 50.0f, frc.top + 23.0f);
        D2D1_RECT_F nbtn = D2D1::RectF(frc.right - 46.0f, frc.top + 5.0f, frc.right - 8.0f, frc.top + 23.0f);
        draw_kb_pill_btn(gpu, pbtn, L"◀", rgba(154, 208, 250, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, pbtn));
        draw_kb_pill_btn(gpu, nbtn, L"▶", rgba(154, 208, 250, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, nbtn));
        add_hit(st, pbtn, HitKind::KbFlashcardNav, "", -1);
        add_hit(st, nbtn, HitKind::KbFlashcardNav, "", +1);

        gpu.draw_tracked_text(utf8_w(fc.title), f.serif_ws.Get(),
                              D2D1::RectF(frc.left + 10.0f, frc.top + 26.0f, frc.right - 10.0f, frc.top + 45.0f),
                              solid(dc, rgba(244, 250, 255, 0.96f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

        // Wrong vs Right side-by-side thumbnails
        float half_w = (cw - 24.0f) * 0.5f;
        float img_top = frc.top + 49.0f, img_bot = frc.top + 106.0f;
        auto draw_pair = [&](const std::string& p, float x0, const wchar_t* badge, D2D1_COLOR_F col) {
            D2D1_RECT_F ir = D2D1::RectF(x0, img_top, x0 + half_w, img_bot);
            if (auto* bmp = load_wic_bitmap(p, dc)) dc->DrawBitmap(bmp, ir, 0.95f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            else dc->FillRectangle(ir, solid(dc, rgba(4, 12, 24, 0.72f)).Get());
            dc->DrawRectangle(ir, solid(dc, col).Get(), 0.85f);
            gpu.draw_tracked_text(badge, f.mono_xs.Get(), D2D1::RectF(x0 + 4.0f, img_top + 3.0f, x0 + 52.0f, img_top + 17.0f),
                                  solid(dc, col).Get());
        };
        draw_pair(fc.wrong_img, frc.left + 10.0f, L"错例", rgba(242, 146, 134, 0.92f));
        draw_pair(fc.right_img, frc.left + 14.0f + half_w, L"正例", rgba(110, 232, 192, 0.92f));

        float py = img_bot + 6.0f;
        for (size_t i = 0; i < fc.placard_3lines.size() && i < 3; ++i) {
            gpu.draw_tracked_text(utf8_w(std::to_string(i + 1) + ". " + fc.placard_3lines[i]), f.body_micro.Get(),
                                  D2D1::RectF(frc.left + 10.0f, py, frc.right - 10.0f, py + 17.0f),
                                  solid(dc, rgba(214, 232, 248, 0.88f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            py += 18.0f;
        }
        D2D1_RECT_F ex_btn = D2D1::RectF(frc.left + 10.0f, frc.bottom - 26.0f, frc.right - 10.0f, frc.bottom - 6.0f);
        draw_kb_pill_btn(gpu, ex_btn, L"一次性 100% 无损展开原貌核 ↗", rgba(132, 212, 255, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, ex_btn), true);
        add_hit(st, ex_btn, HitKind::KbExpandNode, fc.id);
        y += fh + 10.0f;
    }

    // 3. Interactive Knowledge Star-Graph Constellation Canvas
    D2D1_RECT_F g_hdr = D2D1::RectF(pad_l, y, pad_r - 122.0f, y + 22.0f);
    gpu.draw_tracked_text(L"交互式知识星图", f.serif_small.Get(), g_hdr, solid(dc, rgba(224, 240, 255, 0.90f)).Get(), 0.08f);
    D2D1_RECT_F sup_rc = D2D1::RectF(pad_r - 120.0f, y, pad_r, y + 21.0f);
    draw_kb_pill_btn(gpu, sup_rc, st.ov.kb.show_superseded_edges ? L"历史虚线：开" : L"历史虚线：关",
                     rgba(168, 214, 252, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, sup_rc));
    add_hit(st, sup_rc, HitKind::KbToggleSuperseded);
    y += 26.0f;

    const float gh = 148.0f;
    D2D1_RECT_F grc = D2D1::RectF(pad_l - 2.0f, y, pad_r + 2.0f, y + gh);
    dc->FillRoundedRectangle(D2D1::RoundedRect(grc, 9.0f, 9.0f), solid(dc, rgba(3, 9, 20, 0.62f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(grc, 9.0f, 9.0f), solid(dc, rgba(146, 204, 248, 0.20f)).Get(), 0.7f);

    int show_n = std::min<int>(static_cast<int>(st.ov.kb.graph_nodes.size()), 9);
    std::vector<D2D1_POINT_2F> pts;
    float cx = (grc.left + grc.right) * 0.5f, cy = (grc.top + grc.bottom) * 0.5f;
    for (int i = 0; i < show_n; ++i) {
        float ang = (i == 0) ? 0.0f : (static_cast<float>(i - 1) * 6.28318f / std::max(1, show_n - 1) + 0.25f * std::sin(t * 0.2f));
        float rx = (i == 0) ? 0.0f : (cw * 0.34f);
        float ry = (i == 0) ? 0.0f : (gh * 0.34f);
        pts.push_back({ cx + std::cos(ang) * rx, cy + std::sin(ang) * ry });
    }
    for (int i = 1; i < show_n; ++i) {
        D2D1_COLOR_F ec = (st.ov.kb.graph_nodes[i].status == "superseded") ? rgba(212, 162, 128, 0.34f) : rgba(132, 204, 252, 0.32f);
        dc->DrawLine(pts[0], pts[i], solid(dc, ec).Get(), 0.85f);
    }
    for (int i = 0; i < show_n; ++i) {
        const auto& gn = st.ov.kb.graph_nodes[i];
        bool is_s = (gn.tier == "Tier-S");
        draw_mini_star(dc, pts[i].x, pts[i].y, is_s ? 5.2f : 3.8f, is_s, gn.status == "superseded" ? 0.45f : 0.96f);
        std::string lbl = gn.id.size() > 14 ? gn.id.substr(0, 14) : gn.id;
        gpu.draw_tracked_text(utf8_w(lbl), f.mono_xs.Get(),
                              D2D1::RectF(pts[i].x - 54.0f, pts[i].y + 6.0f, pts[i].x + 54.0f, pts[i].y + 20.0f),
                              solid(dc, is_s ? rgba(248, 224, 184, 0.92f) : rgba(178, 214, 244, 0.78f)).Get(),
                              0.0f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        add_hit(st, D2D1::RectF(pts[i].x - 24.0f, pts[i].y - 12.0f, pts[i].x + 24.0f, pts[i].y + 18.0f), HitKind::KbExpandNode, gn.id);
    }
    y += gh + 10.0f;

    // 4. Expanded Lossless Node Preview (if selected)
    if (!st.ov.kb.expanded_node_id.empty()) {
        const float eh = 112.0f;
        D2D1_RECT_F erc = D2D1::RectF(pad_l - 2.0f, y, pad_r + 2.0f, y + eh);
        dc->FillRoundedRectangle(D2D1::RoundedRect(erc, 8.5f, 8.5f), solid(dc, rgba(8, 20, 38, 0.68f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(erc, 8.5f, 8.5f), solid(dc, rgba(132, 212, 255, 0.36f)).Get(), 0.78f);
        std::string et = st.ov.kb.expanded_node_id + " · 原貌 " + std::to_string(st.ov.kb.expanded_raw_bytes) +
            "B · " + std::to_string(st.ov.kb.expanded_keyframes_count) + "帧";
        gpu.draw_tracked_text(utf8_w(et), f.mono_xs.Get(),
                              D2D1::RectF(erc.left + 8.0f, erc.top + 6.0f, erc.right - 8.0f, erc.top + 20.0f),
                              solid(dc, rgba(132, 218, 255, 0.92f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        D2D1_RECT_F brc = D2D1::RectF(erc.left + 8.0f, erc.top + 23.0f, erc.right - 8.0f, erc.bottom - 6.0f);
        dc->PushAxisAlignedClip(brc, D2D1_ANTIALIAS_MODE_ALIASED);
        gpu.draw_tracked_text(utf8_w(st.ov.kb.expanded_body), f.body_micro.Get(), brc, solid(dc, rgba(220, 236, 250, 0.90f)).Get());
        dc->PopAxisAlignedClip();
        y += eh + 10.0f;
    }

    // 5. Quick Drop Bar (随手丢入馆)
    D2D1_RECT_F qbox = D2D1::RectF(pad_l - 2.0f, y, pad_r - 68.0f, y + 29.0f);
    st.ov.kb.quick_drop_rect = qbox;
    bool qfoc = (st.focus == StudioState::FocusTarget::KbQuickDrop);
    dc->FillRoundedRectangle(D2D1::RoundedRect(qbox, 6.5f, 6.5f), solid(dc, rgba(2, 7, 16, 0.78f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(qbox, 6.5f, 6.5f),
                             solid(dc, qfoc ? rgba(162, 224, 255, 0.56f) : rgba(146, 198, 240, 0.22f)).Get(), 0.72f);
    std::wstring qdisp = st.ov.kb.quick_drop_text + (qfoc ? st.ime_comp : L"");
    gpu.draw_tracked_text(qdisp.empty() ? L"随手丢一句吐槽/口令/图片路径自动归架…" : qdisp, f.body_micro.Get(),
                          D2D1::RectF(qbox.left + 8.0f, qbox.top + 6.0f, qbox.right - 6.0f, qbox.bottom),
                          solid(dc, qdisp.empty() ? rgba(138, 174, 208, 0.50f) : rgba(246, 252, 255)).Get(),
                          0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    add_hit(st, qbox, HitKind::KbQuickDropInput, "", 0, true);

    D2D1_RECT_F sbtn = D2D1::RectF(pad_r - 62.0f, y, pad_r + 2.0f, y + 29.0f);
    draw_kb_pill_btn(gpu, sbtn, L"入馆", rgba(110, 230, 192, 1.0f), pt_in_rect(st.cursor_x, st.cursor_y, sbtn), true);
    add_hit(st, sbtn, HitKind::KbQuickDropSubmit);
    y += 38.0f;
}

bool StudioChrome::handle_kb_mouse_down(StudioState& st, const HitRect& hr) {
    if (hr.kind == HitKind::KbFlashcardNav) {
        if (!st.ov.kb.flashcards.empty()) {
            int n = static_cast<int>(st.ov.kb.flashcards.size());
            st.ov.kb.flashcard_idx = (st.ov.kb.flashcard_idx + hr.int_arg + n) % n;
        }
        return true;
    }
    if (hr.kind == HitKind::KbToggleSuperseded) {
        st.ov.kb.show_superseded_edges = !st.ov.kb.show_superseded_edges;
        refresh_kb_library(st);
        return true;
    }
    if (hr.kind == HitKind::KbExpandNode) {
        Json resp;
        if (pipe_call_) {
            Json p = Json::object(); p["node_id"] = hr.str_arg;
            pipe_call_("kb_expand_node", p, resp);
        }
        if (resp.get_bool("ok")) {
            st.ov.kb.expanded_node_id = resp.get_str("id", hr.str_arg);
            st.ov.kb.expanded_title = resp.get_str("title");
            st.ov.kb.expanded_body = resp.get_str("canonicalBody");
            st.ov.kb.expanded_raw_bytes = static_cast<int>(resp.get_int("rawCoreBytes", 0));
            st.ov.kb.expanded_keyframes_count = resp.at_or_null("keyframes").is_array()
                ? static_cast<int>(resp.at_or_null("keyframes").as_array().size()) : 0;
            st.lens_tab = 6;
            st.right_open = true;
            show_toast(st, "已 100% 无损展开节点：" + st.ov.kb.expanded_node_id);
        }
        return true;
    }
    if (hr.kind == HitKind::KbResolveConflict) {
        auto bar = hr.str_arg.find('|');
        std::string did = (bar != std::string::npos) ? hr.str_arg.substr(0, bar) : hr.str_arg;
        std::string choice = (bar != std::string::npos) ? hr.str_arg.substr(bar + 1) : "keep_tier_s";
        if (pipe_call_) {
            Json p = Json::object(); p["decision_id"] = did; p["choice"] = choice;
            Json resp;
            if (pipe_call_("kb_resolve_conflict", p, resp) && resp.get_bool("ok")) {
                refresh_snapshot_now(st);
                refresh_kb_library(st);
                show_toast(st, choice == "approve_new_rule" ? "已批准新规替代原 Tier-S" : "已保留原 Tier-S 铁律");
            }
        }
        return true;
    }
    if (hr.kind == HitKind::KbQuickDropInput) {
        st.focus = StudioState::FocusTarget::KbQuickDrop;
        st.ov.kb.cur_quick_drop.move_to_end(st.ov.kb.quick_drop_text);
        return true;
    }
    if (hr.kind == HitKind::KbQuickDropSubmit) {
        std::string txt = wide_to_utf8(st.ov.kb.quick_drop_text);
        if (!txt.empty() && pipe_call_) {
            Json p = Json::object(); p["input"] = txt;
            Json resp;
            if (pipe_call_("kb_quick_drop", p, resp) && resp.get_bool("ok")) {
                st.ov.kb.quick_drop_text.clear();
                refresh_snapshot_now(st);
                refresh_kb_library(st);
                show_toast(st, "随手丢已离线归架：" + resp.get_str("id"));
            }
        }
        return true;
    }
    return false;
}

bool StudioChrome::handle_kb_key_input(StudioState& st, WPARAM vk, bool shift, bool ctrl) {
    if (st.focus != StudioState::FocusTarget::KbQuickDrop) return false;
    if (vk == VK_RETURN && !shift) {
        HitRect dummy{}; dummy.kind = HitKind::KbQuickDropSubmit;
        handle_kb_mouse_down(st, dummy);
        return true;
    }
    return textedit::handle_edit_key(st.ov.kb.quick_drop_text, st.ov.kb.cur_quick_drop, vk, shift, ctrl, false, 512);
}

bool StudioChrome::handle_kb_char(StudioState& st, wchar_t ch) {
    if (st.focus != StudioState::FocusTarget::KbQuickDrop) return false;
    textedit::insert_char(st.ov.kb.quick_drop_text, st.ov.kb.cur_quick_drop, ch, 512);
    return true;
}

bool StudioChrome::handle_kb_ime(StudioState& st, const std::wstring& comp, bool finalized) {
    if (st.focus != StudioState::FocusTarget::KbQuickDrop) return false;
    if (finalized) {
        st.ime_comp.clear();
        textedit::insert_text(st.ov.kb.quick_drop_text, st.ov.kb.cur_quick_drop, comp, 512);
    } else {
        st.ime_comp = comp;
    }
    return true;
}

} // namespace shuji
