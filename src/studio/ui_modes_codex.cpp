// 「星弧海澜」4th Crown Main View · 星典 (kViewCodex) Full-Canvas Celestial Knowledge Hall (<= 350 lines)
// 100% Native Star-Arc Hailan optical grammar: quadratic Bezier arcs, 3-stop fading silk gradients,
// flowing stardust particles, collision-free short Chinese book titles (0 KB- codes, 0 boxes).
#include "ui_modes_layout.hpp"
#include "../kernel/kb_title_clean.hpp"
#include <cstdio>

namespace shuji {

using namespace uidraw;
using namespace modes_detail;

namespace {

void render_codex_search_veil(GpuRenderer& gpu, StudioState& st, float W, float H, float a) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float pw = std::min(560.0f, W - 96.0f);
    const float px0 = (W - pw) * 0.5f;
    const float py0 = 114.0f;
    const float ph = 320.0f;
    D2D1_RECT_F rc = D2D1::RectF(px0, py0, px0 + pw, py0 + ph);

    dc->FillRoundedRectangle(D2D1::RoundedRect(rc, 6.0f, 6.0f), solid(dc, rgba(4, 10, 22, 0.92f * a)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(rc, 6.0f, 6.0f), solid(dc, rgba(244, 214, 174, 0.28f * a)).Get(), 0.75f);

    gpu.draw_tracked_text(L"检 索 典 籍 · 随 手 入 馆", f.serif_sec.Get(),
                          D2D1::RectF(rc.left + 22.0f, rc.top + 16.0f, rc.right - 72.0f, rc.top + 38.0f),
                          solid(dc, rgba(248, 250, 255, 0.96f * a)).Get(), 0.16f);
    D2D1_RECT_F cls = D2D1::RectF(rc.right - 64.0f, rc.top + 12.0f, rc.right - 16.0f, rc.top + 36.0f);
    gpu.draw_tracked_text(L"收起", f.serif_micro.Get(), cls,
                          solid(dc, pt_in_rect(st.cursor_x, st.cursor_y, cls) ? rgba(255, 246, 230, a) : rgba(176, 206, 236, 0.72f * a)).Get(),
                          0.08f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    // Hit added by caller via member helper below
    (void)H;
}

} // namespace

void StudioChrome::render_codex_mode(GpuRenderer& gpu, StudioState& st, float W, float H, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float veil_dim = (1.0f - 0.56f * st.left_anim) * (1.0f - 0.45f * st.right_anim);
    const float a = st.codex_anim * veil_dim;
    if (a <= 0.01f) return;

    if (!st.ov.kb.graph_loaded && pipe_call_) refresh_kb_library(st);

    // 1. Top-Left Celestial Header (1:1 visual sibling of 「星 轨 天 穹」)
    auto pearl = make_vgrad(dc, 66.0f, 94.0f, rgba(255, 255, 255, a), rgba(244, 236, 222, a), rgba(212, 186, 148, a));
    gpu.draw_tracked_text(L"星 典 藏 书 阁", f.serif_drawer.Get(),
                          D2D1::RectF(42.0f, 66.0f, 380.0f, 94.0f), pearl.Get(), 0.30f, DWRITE_TEXT_ALIGNMENT_LEADING, true);

    wchar_t sub[128];
    int active_n = std::max(st.ov.kb.active_nodes_count, static_cast<int>(st.ov.kb.graph_nodes.size()));
    std::swprintf(sub, 128, L"馆藏 %d 册现行典籍 · 核心铁律 %d 卷 · 轻触星辰展卷精读", active_n, st.ov.kb.tier_s_count);
    gpu.draw_tracked_text(sub, f.serif_micro.Get(),
                          D2D1::RectF(42.0f, 96.0f, 720.0f, 114.0f),
                          solid(dc, rgba(196, 214, 234, 0.58f * a)).Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_LEADING, true);

    // 2. Top-Right Frameless Hairline Controls (when reader closed, place on right edge; when open, shift left of reader)
    float ctrl_r = st.ov.kb.reader_open ? std::max(440.0f, W * 0.50f - 28.0f) : (W - 44.0f);
    D2D1_RECT_F search_rc = D2D1::RectF(ctrl_r - 92.0f, 68.0f, ctrl_r, 94.0f);
    D2D1_RECT_F sup_rc = D2D1::RectF(ctrl_r - 196.0f, 68.0f, ctrl_r - 104.0f, 94.0f);

    bool s_hov = pt_in_rect(st.cursor_x, st.cursor_y, search_rc);
    gpu.draw_tracked_text(st.ov.kb.search_veil_open ? L"收起检索" : L"检索 / 入馆", f.serif_micro.Get(), search_rc,
                          solid(dc, (s_hov || st.ov.kb.search_veil_open) ? rgba(248, 224, 186, 0.96f * a) : rgba(182, 210, 238, 0.72f * a)).Get(),
                          0.12f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    if (s_hov || st.ov.kb.search_veil_open) draw_horiz_fade_line(dc, search_rc.left + 8.0f, search_rc.right, 92.0f, rgba(244, 214, 174, 0.78f * a), 0.8f);
    add_hit(st, search_rc, HitKind::CodexToggleSearch);

    bool h_hov = pt_in_rect(st.cursor_x, st.cursor_y, sup_rc);
    gpu.draw_tracked_text(st.ov.kb.show_superseded_edges ? L"历史星迹：显" : L"历史星迹", f.serif_micro.Get(), sup_rc,
                          solid(dc, (h_hov || st.ov.kb.show_superseded_edges) ? rgba(244, 214, 174, 0.94f * a) : rgba(176, 204, 234, 0.66f * a)).Get(),
                          0.12f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    if (h_hov || st.ov.kb.show_superseded_edges) draw_horiz_fade_line(dc, sup_rc.left + 8.0f, sup_rc.right, 92.0f, rgba(244, 214, 174, 0.66f * a), 0.75f);
    add_hit(st, sup_rc, HitKind::KbToggleSuperseded);

    // Subtle amber filigree conflict alert strip (ONLY when real pending conflicts exist)
    if (!st.ov.kb.pending_conflicts.empty()) {
        D2D1_RECT_F cbr = D2D1::RectF(42.0f, 118.0f, std::min(ctrl_r, 540.0f), 140.0f);
        bool ch = pt_in_rect(st.cursor_x, st.cursor_y, cbr);
        wchar_t cbuf[128];
        std::swprintf(cbuf, 128, L"◆ 待总监裁决 %zu 项铁律冲突 · 轻触展开新旧对比 ↗", st.ov.kb.pending_conflicts.size());
        gpu.draw_tracked_text(cbuf, f.serif_micro.Get(), cbr,
                              solid(dc, ch ? rgba(255, 232, 194, a) : rgba(244, 206, 152, 0.88f * a)).Get(), 0.10f);
        draw_horiz_fade_line(dc, cbr.left, cbr.right, cbr.bottom, rgba(244, 206, 152, 0.42f * a), 0.7f);
        add_hit(st, cbr, HitKind::CodexToggleConflicts);
    }

    if (st.ov.kb.graph_nodes.empty()) {
        gpu.draw_tracked_text(L"正在连接知识图谱索引…", f.body_sub.Get(),
                              D2D1::RectF(0.0f, H * 0.36f, W, H * 0.36f + 26.0f),
                              solid(dc, rgba(176, 210, 240, 0.66f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
        return;
    }

    // 3. Deterministic Collision-Free Constellation Layout
    int overlaps = 0;
    auto stars = compute_codex_layout(st, W, H, st.ov.kb.reader_anim, &overlaps);
    st.ov.kb.last_label_overlaps = overlaps;

    std::unordered_map<std::string, size_t> pos_by_id;
    for (size_t i = 0; i < stars.size(); ++i) {
        pos_by_id[st.ov.kb.graph_nodes[stars[i].node_idx].id] = i;
    }

    int hovered_i = -1;
    if (!st.ov.kb.search_veil_open && !st.ov.kb.conflict_modal_open) {
        for (size_t i = 0; i < stars.size(); ++i) {
            if (pt_in_rect(st.cursor_x, st.cursor_y, D2D1::RectF(stars[i].x - 74.0f, stars[i].y - 24.0f, stars[i].x + 74.0f, stars[i].y + 38.0f))) {
                hovered_i = static_cast<int>(i);
                break;
            }
        }
    }

    // 4. Curved Bezier Constellation Arcs + 3-Stop Fading Silk Gradients + Flowing Stardust
    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dash;
    {
        float dashes[2] = { 2.5f, 4.5f };
        gpu.d2d_factory()->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND,
                                             D2D1_LINE_JOIN_ROUND, 10.0f, D2D1_DASH_STYLE_CUSTOM, 0.0f), dashes, 2, &dash);
    }

    // Draw explicit graph edges plus gentle golden constellation threads tying core canons
    struct EdgeDraw { size_t ia; size_t ib; bool warm; bool dashed; };
    std::vector<EdgeDraw> draws;
    for (const auto& e : st.ov.kb.graph_edges) {
        if (e.type == "has_raw_source") continue;
        auto fa = pos_by_id.find(e.source), fb = pos_by_id.find(e.target);
        if (fa == pos_by_id.end() || fb == pos_by_id.end() || fa->second == fb->second) continue;
        bool is_sup = (e.type == "supersedes" || e.type == "superseded_by");
        bool is_hand = (e.type == "handover_boundary");
        draws.push_back({ fa->second, fb->second, is_hand || is_sup, is_sup });
    }
    if (draws.size() < 4) {
        std::vector<size_t> canon_pos;
        for (size_t i = 0; i < stars.size(); ++i) if (stars[i].is_canon) canon_pos.push_back(i);
        for (size_t k = 0; k + 1 < canon_pos.size(); ++k) {
            draws.push_back({ canon_pos[k], canon_pos[k + 1], true, false });
        }
        if (canon_pos.size() >= 3) draws.push_back({ canon_pos.back(), canon_pos.front(), true, false });
    }

    for (size_t ei = 0; ei < draws.size(); ++ei) {
        const auto& ed = draws[ei];
        D2D1_POINT_2F pa{ stars[ed.ia].x, stars[ed.ia].y };
        D2D1_POINT_2F pb{ stars[ed.ib].x, stars[ed.ib].y };
        bool rel = (hovered_i >= 0 && (static_cast<size_t>(hovered_i) == ed.ia || static_cast<size_t>(hovered_i) == ed.ib));
        float emul = (hovered_i < 0) ? 1.0f : (rel ? 1.65f : 0.34f);
        float lift = 28.0f + std::abs(pb.x - pa.x) * 0.11f;
        D2D1_POINT_2F pc{ (pa.x + pb.x) * 0.5f, std::min(pa.y, pb.y) - lift };

        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
        if (FAILED(gpu.d2d_factory()->CreatePathGeometry(&geo))) continue;
        Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
        if (FAILED(geo->Open(&sink))) continue;
        sink->BeginFigure(pa, D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(pc, pb));
        sink->EndFigure(D2D1_FIGURE_END_OPEN);
        sink->Close();

        bool warm_e = ed.warm || rel;
        D2D1_GRADIENT_STOP hgs[3] = {
            { 0.0f, warm_e ? rgba(244, 210, 170, 0.00f) : rgba(132, 204, 255, 0.00f) },
            { 0.5f, warm_e ? rgba(246, 218, 178, std::min(1.0f, 0.085f * emul) * a) : rgba(154, 218, 255, std::min(1.0f, 0.075f * emul) * a) },
            { 1.0f, warm_e ? rgba(244, 210, 170, 0.00f) : rgba(132, 204, 255, 0.00f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> hsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> hbr;
        dc->CreateGradientStopCollection(hgs, 3, &hsc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pa, pb), hsc.Get(), &hbr);
        dc->DrawGeometry(geo.Get(), hbr.Get(), rel ? 3.8f : 2.5f, ed.dashed ? dash.Get() : nullptr);

        D2D1_GRADIENT_STOP gs[3] = {
            { 0.0f, warm_e ? rgba(244, 214, 178, 0.01f) : rgba(150, 214, 255, 0.01f) },
            { 0.5f, warm_e ? rgba(252, 236, 208, std::min(1.0f, 0.42f * emul) * a) : rgba(214, 240, 255, std::min(1.0f, 0.36f * emul) * a) },
            { 1.0f, warm_e ? rgba(244, 214, 178, 0.01f) : rgba(150, 214, 255, 0.01f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
        dc->CreateGradientStopCollection(gs, 3, &sc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pa, pb), sc.Get(), &br);
        dc->DrawGeometry(geo.Get(), br.Get(), rel ? 0.90f : 0.55f, ed.dashed ? dash.Get() : nullptr);

        if (!ed.dashed) {
            float s = std::fmod(t * 0.11f + static_cast<float>(ei) * 0.29f, 1.0f);
            for (int tr = 0; tr < 3; ++tr) {
                float ss = std::max(0.0f, s - tr * 0.016f);
                D2D1_POINT_2F ph = quad_point(pa, pc, pb, ss);
                if (tr == 0) {
                    draw_radial_glow(dc, ph.x, ph.y, 6.5f, warm_e ? rgba(255, 234, 202, 0.48f * emul * a) : rgba(196, 236, 255, 0.46f * emul * a));
                    dc->FillEllipse(D2D1::Ellipse(ph, 1.05f, 1.05f), solid(dc, rgba(255, 255, 255, 0.90f * emul * a)).Get());
                } else {
                    float rr = std::max(0.45f, 0.85f - tr * 0.22f);
                    dc->FillEllipse(D2D1::Ellipse(ph, rr, rr), solid(dc, warm_e ? rgba(246, 222, 186, 0.24f * emul * a) : rgba(180, 228, 255, 0.24f * emul * a)).Get());
                }
            }
        }
    }

    // 5. Render Constellation Star Labels (PURE Short Chinese Book Titles — ZERO KB- IDs!)
    for (size_t i = 0; i < stars.size(); ++i) {
        const auto& cs = stars[i];
        const auto& nd = st.ov.kb.graph_nodes[cs.node_idx];
        bool hov = (static_cast<int>(i) == hovered_i);
        bool sel = (st.ov.kb.reader_open && st.ov.kb.expanded_node_id == nd.id);
        float na = (hovered_i < 0 || hov || sel) ? 1.0f : 0.72f;

        if (sel) {
            D2D1::Matrix3x2F prev;
            dc->GetTransform(&prev);
            dc->SetTransform(D2D1::Matrix3x2F::Rotation(-22.0f, { cs.x, cs.y }) * prev);
            dc->DrawEllipse(D2D1::Ellipse({ cs.x, cs.y }, 16.0f, 6.2f), solid(dc, rgba(248, 224, 184, 0.56f * a)).Get(), 0.75f);
            dc->SetTransform(prev);
        }

        // Subtle crisp star core anchor (linear HDR bloom already rendered underneath by GPU shader)
        draw_mini_star(dc, cs.x, cs.y, cs.is_canon ? (sel || hov ? 5.6f : 4.6f) : (sel || hov ? 4.4f : 3.4f),
                       cs.is_canon, (cs.is_retired ? 0.42f : 0.94f) * na * a);

        std::string lbl = !nd.short_title.empty() ? nd.short_title : kb_clean::make_short_constellation_title(nd.title, 10);
        D2D1_COLOR_F tc = cs.is_retired ? rgba(196, 152, 148, 0.58f * na * a)
                        : (cs.is_canon ? rgba(252, 238, 212, (sel || hov ? 1.0f : 0.92f) * na * a)
                                       : rgba(218, 234, 250, (sel || hov ? 1.0f : 0.80f) * na * a));
        gpu.draw_tracked_text(utf8_w(lbl), cs.is_canon ? f.serif_small.Get() : f.serif_micro.Get(),
                              D2D1::RectF(cs.x - 94.0f, cs.y + 15.0f, cs.x + 94.0f, cs.y + 34.0f),
                              solid(dc, tc).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);

        if (!st.ov.kb.search_veil_open && !st.ov.kb.conflict_modal_open) {
            add_hit(st, D2D1::RectF(cs.x - 74.0f, cs.y - 22.0f, cs.x + 74.0f, cs.y + 36.0f), HitKind::CodexStar, nd.id);
        }
    }

    // 6. Hovered Star Quiet Epigraph Whisper (when reader is closed)
    if (hovered_i >= 0 && !st.ov.kb.reader_open) {
        const auto& hd = st.ov.kb.graph_nodes[stars[static_cast<size_t>(hovered_i)].node_idx];
        std::string dtitle = hd.display_title.empty() ? kb_clean::clean_human_title(hd.title) : hd.display_title;
        float bx0 = W * 0.16f, bx1 = W * 0.84f;
        gpu.draw_tracked_text(utf8_w(dtitle), f.serif_sec.Get(),
                              D2D1::RectF(bx0, H - 84.0f, bx1, H - 62.0f),
                              solid(dc, rgba(252, 246, 236, 0.96f * a)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
        if (!hd.placard_3lines.empty()) {
            gpu.draw_tracked_text(utf8_w(hd.placard_3lines[0]), f.body_sub.Get(),
                                  D2D1::RectF(bx0, H - 58.0f, bx1, H - 38.0f),
                                  solid(dc, rgba(196, 218, 240, 0.76f * a)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
        }
    } else if (!st.ov.kb.reader_open && !st.ov.kb.flashcards.empty()) {
        // Serene bottom featured-monograph whisper bar
        int fi = std::clamp(st.ov.kb.flashcard_idx, 0, static_cast<int>(st.ov.kb.flashcards.size()) - 1);
        const auto& fc = st.ov.kb.flashcards[static_cast<size_t>(fi)];
        std::string ftitle = fc.display_title.empty() ? kb_clean::clean_human_title(fc.title) : fc.display_title;
        std::wstring wh = L"精选典藏 · " + utf8_w(ftitle) + L"  ·  轻触展卷 ↗";
        D2D1_RECT_F wrc = D2D1::RectF(W * 0.18f, H - 56.0f, W * 0.82f, H - 32.0f);
        bool whov = pt_in_rect(st.cursor_x, st.cursor_y, wrc);
        gpu.draw_tracked_text(wh, f.serif_micro.Get(), wrc,
                              solid(dc, whov ? rgba(252, 232, 198, a) : rgba(214, 224, 238, 0.68f * a)).Get(),
                              0.16f, DWRITE_TEXT_ALIGNMENT_CENTER, true, true);
        add_hit(st, wrc, HitKind::CodexStar, fc.id);
    }

    // 7. Right Translucent Monograph Reader Scroll
    if (st.ov.kb.reader_anim > 0.01f) {
        render_codex_reader(gpu, st, W, H, t);
    }

    // 8. Minimal Deep-Sky Search & Quick Drop Veil
    if (st.ov.kb.search_veil_open) {
        render_codex_search_veil(gpu, st, W, H, a);
        const float pw = std::min(560.0f, W - 96.0f);
        const float px0 = (W - pw) * 0.5f;
        const float py0 = 114.0f;
        add_hit(st, D2D1::RectF(px0 + pw - 64.0f, py0 + 12.0f, px0 + pw - 16.0f, py0 + 36.0f), HitKind::CodexToggleSearch);

        D2D1_RECT_F ibox = D2D1::RectF(px0 + 22.0f, py0 + 50.0f, px0 + pw - 96.0f, py0 + 82.0f);
        st.ov.kb.codex_search_rect = ibox;
        draw_horiz_fade_line(dc, ibox.left, ibox.right, ibox.bottom, rgba(244, 214, 174, 0.58f * a), 0.9f);
        std::wstring qd = st.ov.kb.codex_search_text + (st.focus == StudioState::FocusTarget::CodexSearch ? st.ime_comp : L"");
        gpu.draw_tracked_text(qd.empty() ? L"输入书名/痛点筛选，或输入一句心得点击右侧「入馆」…" : qd, f.body_sub.Get(),
                              D2D1::RectF(ibox.left + 2.0f, ibox.top + 6.0f, ibox.right - 4.0f, ibox.bottom),
                              solid(dc, qd.empty() ? rgba(154, 182, 212, 0.48f * a) : rgba(248, 252, 255, a)).Get(),
                              0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        add_hit(st, ibox, HitKind::CodexSearchInput, "", 0, true);

        D2D1_RECT_F dbtn = D2D1::RectF(px0 + pw - 86.0f, py0 + 52.0f, px0 + pw - 22.0f, py0 + 80.0f);
        bool dh = pt_in_rect(st.cursor_x, st.cursor_y, dbtn);
        gpu.draw_tracked_text(L"入馆 →", f.serif_micro.Get(), dbtn,
                              solid(dc, dh ? rgba(255, 236, 198, a) : rgba(244, 214, 174, 0.86f * a)).Get(),
                              0.10f, DWRITE_TEXT_ALIGNMENT_CENTER);
        add_hit(st, dbtn, HitKind::KbQuickDropSubmit);

        std::string ql = to_lower_ascii(wide_to_utf8(st.ov.kb.codex_search_text));
        float ry = py0 + 96.0f;
        int shown = 0;
        for (const auto& nd : st.ov.kb.graph_nodes) {
            if (shown >= 6) break;
            std::string dt = nd.display_title.empty() ? kb_clean::clean_human_title(nd.title) : nd.display_title;
            if (!ql.empty() && to_lower_ascii(dt + " " + nd.shelf_name).find(ql) == std::string::npos) continue;
            D2D1_RECT_F rrc = D2D1::RectF(px0 + 22.0f, ry, px0 + pw - 22.0f, ry + 32.0f);
            bool rh = pt_in_rect(st.cursor_x, st.cursor_y, rrc);
            if (rh) dc->FillRectangle(rrc, solid(dc, rgba(244, 214, 174, 0.08f * a)).Get());
            gpu.draw_tracked_text(utf8_w(dt), f.serif_small.Get(), D2D1::RectF(rrc.left + 4.0f, rrc.top + 6.0f, rrc.right - 96.0f, rrc.bottom),
                                  solid(dc, rh ? rgba(255, 248, 234, a) : rgba(226, 238, 250, 0.88f * a)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            gpu.draw_tracked_text(utf8_w(nd.shelf_name), f.serif_micro.Get(), D2D1::RectF(rrc.right - 96.0f, rrc.top + 8.0f, rrc.right - 4.0f, rrc.bottom),
                                  solid(dc, rgba(164, 192, 222, 0.62f * a)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
            add_hit(st, rrc, HitKind::CodexStar, nd.id);
            ry += 34.0f;
            ++shown;
        }
    }

    // 9. Conflict Binary Ruling Veil (only when user taps amber filigree banner)
    if (st.ov.kb.conflict_modal_open && !st.ov.kb.pending_conflicts.empty()) {
        const auto& cf = st.ov.kb.pending_conflicts.front();
        const float cw = std::min(620.0f, W - 96.0f);
        D2D1_RECT_F crc = D2D1::RectF((W - cw) * 0.5f, 150.0f, (W + cw) * 0.5f, 410.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 6.0f, 6.0f), solid(dc, rgba(8, 12, 22, 0.95f * a)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(crc, 6.0f, 6.0f), solid(dc, rgba(244, 206, 152, 0.42f * a)).Get(), 0.8f);
        gpu.draw_tracked_text(L"铁 律 冲 突 裁 决", f.serif_sec.Get(), D2D1::RectF(crc.left + 24.0f, crc.top + 18.0f, crc.right - 72.0f, crc.top + 40.0f),
                              solid(dc, rgba(252, 232, 198, a)).Get(), 0.16f);
        D2D1_RECT_F clc = D2D1::RectF(crc.right - 68.0f, crc.top + 16.0f, crc.right - 20.0f, crc.top + 38.0f);
        gpu.draw_tracked_text(L"关闭", f.serif_micro.Get(), clc, solid(dc, rgba(176, 204, 232, 0.76f * a)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_TRAILING);
        add_hit(st, clc, HitKind::CodexToggleConflicts);
        draw_horiz_fade_line(dc, crc.left + 24.0f, crc.right - 24.0f, crc.top + 48.0f, rgba(244, 214, 174, 0.30f * a), 0.75f);
        gpu.draw_tracked_text(utf8_w("现行铁律：" + kb_clean::clean_human_title(cf.existing_title)), f.serif_small.Get(),
                              D2D1::RectF(crc.left + 24.0f, crc.top + 60.0f, crc.right - 24.0f, crc.top + 84.0f),
                              solid(dc, rgba(244, 248, 255, 0.94f * a)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(utf8_w("待审新提案：" + cf.proposed_title), f.body_sub.Get(),
                              D2D1::RectF(crc.left + 24.0f, crc.top + 90.0f, crc.right - 24.0f, crc.top + 114.0f),
                              solid(dc, rgba(244, 212, 172, 0.88f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(utf8_w(cf.conflict_reason), f.body_micro.Get(),
                              D2D1::RectF(crc.left + 24.0f, crc.top + 124.0f, crc.right - 24.0f, crc.bottom - 58.0f),
                              solid(dc, rgba(196, 214, 234, 0.80f * a)).Get());
        D2D1_RECT_F b1 = D2D1::RectF(crc.right - 266.0f, crc.bottom - 46.0f, crc.right - 146.0f, crc.bottom - 18.0f);
        D2D1_RECT_F b2 = D2D1::RectF(crc.right - 134.0f, crc.bottom - 46.0f, crc.right - 22.0f, crc.bottom - 18.0f);
        gpu.draw_tracked_text(L"维持原铁律", f.serif_micro.Get(), b1, solid(dc, rgba(164, 224, 255, 0.94f * a)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_CENTER);
        gpu.draw_tracked_text(L"采纳新规覆盖", f.serif_micro.Get(), b2, solid(dc, rgba(248, 216, 168, 0.96f * a)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_CENTER);
        draw_horiz_fade_line(dc, b1.left, b1.right, b1.bottom, rgba(164, 224, 255, 0.55f * a), 0.75f);
        draw_horiz_fade_line(dc, b2.left, b2.right, b2.bottom, rgba(248, 216, 168, 0.65f * a), 0.75f);
        add_hit(st, b1, HitKind::KbResolveConflict, cf.decision_id + "|keep_tier_s");
        add_hit(st, b2, HitKind::KbResolveConflict, cf.decision_id + "|approve_new_rule");
    }
}

} // namespace shuji
