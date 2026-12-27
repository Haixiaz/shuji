// 「星弧海澜」星典 Translucent Obsidian-Gold Monograph Scroll Reader (Pure Direct2D 1.3 + DirectWrite Markdown, <= 340 lines)
// Zero opaque plastic cards, zero red/green empty boxes, zero raw **Markdown** asterisks, zero default machine IDs.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_markdown.hpp"
#include "../kernel/kb_title_clean.hpp"
#include <algorithm>
#include <cstdio>

namespace shuji {

using namespace uidraw;

void StudioChrome::render_codex_reader(GpuRenderer& gpu, StudioState& st, float W, float H, float /*t*/) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const auto& kb = st.ov.kb;
    const float a = st.codex_anim * kb.reader_anim;
    if (a <= 0.01f || kb.expanded_node_id.empty()) return;

    const float rw = std::clamp(W * 0.49f, 460.0f, 920.0f);
    const float slide_x = (1.0f - kb.reader_anim) * 44.0f;
    const float rx0 = W - rw + slide_x;
    const float rx1 = W + slide_x;
    const float top_y = 54.0f;
    const float bot_y = H - 14.0f;

    // 1. Translucent Obsidian Atmospheric Veil (feathered smoothly on the left, zero hard plastic box!)
    D2D1_GRADIENT_STOP bgs[3] = {
        { 0.00f, rgba(3, 8, 18, 0.00f) },
        { 0.08f, rgba(4, 10, 20, 0.74f * a) },
        { 1.00f, rgba(3, 8, 16, 0.88f * a) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> bsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> bbr;
    dc->CreateGradientStopCollection(bgs, 3, &bsc);
    dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ rx0 - 36.0f, top_y }, { rx1, top_y }), bsc.Get(), &bbr);
    dc->FillRectangle(D2D1::RectF(rx0 - 36.0f, top_y, rx1, H), bbr.Get());

    // Single 0.7px fading antique-gold vertical hairline separating deep sky from monograph scroll
    auto spine_br = make_vgrad(dc, top_y, bot_y, rgba(244, 214, 172, 0.00f), rgba(244, 214, 172, 0.36f * a), rgba(244, 214, 172, 0.00f));
    dc->DrawLine({ rx0, top_y + 12.0f }, { rx0, bot_y - 12.0f }, spine_br.Get(), 0.75f);

    const float pad_l = rx0 + 38.0f;
    const float pad_r = rx1 - 40.0f;
    const float cw = std::max(180.0f, pad_r - pad_l);

    // 2. Quiet Top Shelf Eyebrow + Corner Provenance Micro-Link + Close
    std::string eyebrow = (kb.expanded_tier == "Tier-S")
        ? "核心宪章 · 最高铁律"
        : (kb.expanded_shelf_name.empty() ? "典藏专论" : kb.expanded_shelf_name);
    if (!kb.expanded_updated_at.empty()) eyebrow += "  ·  " + kb.expanded_updated_at.substr(0, 10);
    gpu.draw_tracked_text(utf8_w(eyebrow), f.serif_micro.Get(),
                          D2D1::RectF(pad_l, top_y + 18.0f, pad_r - 110.0f, top_y + 36.0f),
                          solid(dc, rgba(244, 214, 174, 0.84f * a)).Get(), 0.16f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);

    D2D1_RECT_F prov_rc = D2D1::RectF(pad_r - 96.0f, top_y + 14.0f, pad_r - 36.0f, top_y + 38.0f);
    bool phov = pt_in_rect(st.cursor_x, st.cursor_y, prov_rc);
    gpu.draw_tracked_text(L"ⓘ 溯源", f.serif_micro.Get(), prov_rc,
                          solid(dc, (phov || kb.reader_show_provenance) ? rgba(248, 224, 186, 0.94f * a) : rgba(164, 190, 216, 0.46f * a)).Get(),
                          0.08f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    add_hit(st, prov_rc, HitKind::CodexToggleProvenance);

    D2D1_RECT_F cls_rc = D2D1::RectF(pad_r - 28.0f, top_y + 12.0f, pad_r + 4.0f, top_y + 38.0f);
    bool chov = pt_in_rect(st.cursor_x, st.cursor_y, cls_rc);
    gpu.draw_tracked_text(L"✕", f.serif_sec.Get(), cls_rc,
                          solid(dc, chov ? rgba(255, 250, 240, a) : rgba(176, 200, 226, 0.56f * a)).Get(),
                          0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    add_hit(st, cls_rc, HitKind::CodexCloseReader);

    // 3. Scrollable Editorial Monograph Body
    D2D1_RECT_F view_rc = D2D1::RectF(rx0 + 10.0f, top_y + 48.0f, rx1 - 8.0f, bot_y);
    dc->PushAxisAlignedClip(view_rc, D2D1_ANTIALIAS_MODE_ALIASED);

    float y = view_rc.top + 8.0f - kb.reader_scroll;
    const float y0 = y;

    // Monograph Title (Full clean Chinese book title, wrapped via DirectWrite layout)
    std::string dtitle = !kb.expanded_display_title.empty()
        ? kb.expanded_display_title
        : kb_clean::clean_human_title(kb.expanded_title);
    {
        std::wstring wt = utf8_w(dtitle);
        Microsoft::WRL::ComPtr<IDWriteTextLayout> tl;
        if (SUCCEEDED(gpu.dwrite()->CreateTextLayout(wt.c_str(), static_cast<UINT32>(wt.size()), f.serif_drawer.Get(), cw, 220.0f, &tl))) {
            DWRITE_TEXT_METRICS tm{};
            tl->GetMetrics(&tm);
            if (y + tm.height >= view_rc.top - 24.0f && y <= view_rc.bottom + 24.0f) {
                dc->DrawTextLayout({ std::round(pad_l), std::round(y) }, tl.Get(), solid(dc, rgba(250, 246, 238, 0.98f * a)).Get());
            }
            y += std::ceil(tm.height) + 14.0f;
        }
    }

    draw_horiz_fade_line(dc, pad_l, pad_r, y, rgba(244, 214, 174, 0.34f * a), 0.75f);
    y += 18.0f;

    // Distilled Epigraph (single antique-gold left vertical accent, 0 plastic boxes)
    if (!kb.expanded_placard_3lines.empty()) {
        float ep_top = y;
        for (size_t i = 0; i < kb.expanded_placard_3lines.size() && i < 3; ++i) {
            std::wstring ln = utf8_w(kb.expanded_placard_3lines[i]);
            Microsoft::WRL::ComPtr<IDWriteTextLayout> el;
            if (SUCCEEDED(gpu.dwrite()->CreateTextLayout(ln.c_str(), static_cast<UINT32>(ln.size()), f.body_sub.Get(), cw - 18.0f, 120.0f, &el))) {
                DWRITE_TEXT_METRICS tm{};
                el->GetMetrics(&tm);
                if (y + tm.height >= view_rc.top - 24.0f && y <= view_rc.bottom + 24.0f) {
                    dc->DrawTextLayout({ std::round(pad_l + 16.0f), std::round(y) }, el.Get(), solid(dc, rgba(212, 224, 238, 0.84f * a)).Get());
                }
                y += std::ceil(tm.height) + 5.0f;
            }
        }
        dc->DrawLine({ pad_l + 2.0f, ep_top + 2.0f }, { pad_l + 2.0f, std::max(ep_top + 8.0f, y - 5.0f) },
                     solid(dc, rgba(244, 214, 174, 0.50f * a)).Get(), 1.25f);
        y += 18.0f;
    }

    // 4. Frameless WIC Museum Plates — RENDERED STRICTLY ONLY WHEN REAL BITMAPS DECODE (ZERO EMPTY BOXES!)
    ID2D1Bitmap1* bmp_w = !kb.expanded_wrong_img.empty() ? load_wic_bitmap(kb.expanded_wrong_img, dc) : nullptr;
    ID2D1Bitmap1* bmp_r = !kb.expanded_right_img.empty() ? load_wic_bitmap(kb.expanded_right_img, dc) : nullptr;
    if (bmp_w || bmp_r) {
        if (bmp_w && bmp_r) {
            float pw = (cw - 16.0f) * 0.5f;
            float ph = pw * 0.5625f;
            D2D1_RECT_F rw_rc = D2D1::RectF(pad_l, y, pad_l + pw, y + ph);
            D2D1_RECT_F rr_rc = D2D1::RectF(pad_l + pw + 16.0f, y, pad_r, y + ph);
            if (y + ph >= view_rc.top - 20.0f && y <= view_rc.bottom + 20.0f) {
                dc->DrawBitmap(bmp_w, rw_rc, 0.96f * a, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                dc->DrawRectangle(rw_rc, solid(dc, rgba(244, 214, 174, 0.16f * a)).Get(), 0.65f);
                dc->DrawBitmap(bmp_r, rr_rc, 0.96f * a, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                dc->DrawRectangle(rr_rc, solid(dc, rgba(244, 214, 174, 0.16f * a)).Get(), 0.65f);
                gpu.draw_tracked_text(L"反例对照", f.serif_micro.Get(), D2D1::RectF(rw_rc.left, rw_rc.bottom + 6.0f, rw_rc.right, rw_rc.bottom + 22.0f),
                                      solid(dc, rgba(212, 186, 152, 0.78f * a)).Get(), 0.12f);
                gpu.draw_tracked_text(L"标杆范式", f.serif_micro.Get(), D2D1::RectF(rr_rc.left, rr_rc.bottom + 6.0f, rr_rc.right, rr_rc.bottom + 22.0f),
                                      solid(dc, rgba(244, 214, 174, 0.88f * a)).Get(), 0.12f);
                add_hit(st, rw_rc, HitKind::OpenLightbox, "image|" + kb.expanded_wrong_img + "|反例对照");
                add_hit(st, rr_rc, HitKind::OpenLightbox, "image|" + kb.expanded_right_img + "|标杆范式");
            }
            y += ph + 34.0f;
        } else {
            ID2D1Bitmap1* bmp = bmp_r ? bmp_r : bmp_w;
            const std::string& pth = bmp_r ? kb.expanded_right_img : kb.expanded_wrong_img;
            const std::string& cap = bmp_r ? kb.expanded_right_cap : kb.expanded_wrong_cap;
            float ph = std::min(cw * 0.54f, 290.0f);
            D2D1_RECT_F prc = D2D1::RectF(pad_l, y, pad_r, y + ph);
            if (y + ph >= view_rc.top - 20.0f && y <= view_rc.bottom + 20.0f) {
                dc->DrawBitmap(bmp, prc, 0.96f * a, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                dc->DrawRectangle(prc, solid(dc, rgba(244, 214, 174, 0.16f * a)).Get(), 0.65f);
                if (!cap.empty()) {
                    gpu.draw_tracked_text(utf8_w(cap), f.serif_micro.Get(), D2D1::RectF(prc.left, prc.bottom + 6.0f, prc.right, prc.bottom + 22.0f),
                                          solid(dc, rgba(188, 206, 224, 0.70f * a)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                }
                add_hit(st, prc, HitKind::OpenLightbox, "image|" + pth + "|" + dtitle);
            }
            y += ph + 34.0f;
        }
    }

    // 5. Full Rich-Text Markdown Body (md::render_markdown_block — ZERO raw **Markdown** asterisks!)
    if (!kb.expanded_body.empty()) {
        y = md::render_markdown_block(gpu, dc, kb.expanded_body, pad_l, pad_r, y,
                                      rgba(232, 238, 246, 0.92f * a), view_rc.top, view_rc.bottom);
        y += 20.0f;
    }

    // 6. 100% Lossless Raw Core Appendix Toggle
    if (kb.expanded_raw_bytes > 0 || !kb.expanded_keyframe_paths.empty()) {
        draw_horiz_fade_line(dc, pad_l, pad_r, y, rgba(244, 214, 174, 0.28f * a), 0.7f);
        y += 14.0f;
        D2D1_RECT_F trc = D2D1::RectF(pad_l, y, pad_r, y + 32.0f);
        bool thov = pt_in_rect(st.cursor_x, st.cursor_y, trc);
        wchar_t albl[160];
        int kb_sz = std::max(1, kb.expanded_raw_bytes / 1024);
        if (kb.expanded_keyframes_count > 0) {
            std::swprintf(albl, 160, L"附卷 · 完整原貌文献与现场画面（%d KB · %d 幅 · 零删节）  %ls",
                          kb_sz, kb.expanded_keyframes_count, kb.reader_show_raw_core ? L"▴" : L"▾");
        } else {
            std::swprintf(albl, 160, L"附卷 · 完整原貌文献（%d KB · 零删节）  %ls",
                          kb_sz, kb.reader_show_raw_core ? L"▴" : L"▾");
        }
        gpu.draw_tracked_text(albl, f.serif_small.Get(), trc,
                              solid(dc, thov ? rgba(255, 238, 204, a) : rgba(244, 214, 174, 0.88f * a)).Get(),
                              0.08f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        if (trc.bottom >= view_rc.top && trc.top <= view_rc.bottom) add_hit(st, trc, HitKind::CodexToggleRawCore);
        y += 38.0f;

        if (kb.reader_show_raw_core) {
            // Render clickable WIC keyframe gallery row (up to 6 frames per view)
            if (!kb.expanded_keyframe_paths.empty()) {
                int cols = 3;
                float kw = (cw - 20.0f) / 3.0f;
                float kh = kw * 0.5625f;
                int max_kf = std::min<int>(static_cast<int>(kb.expanded_keyframe_paths.size()), 9);
                for (int ki = 0; ki < max_kf; ++ki) {
                    int r = ki / cols, c = ki % cols;
                    float kx = pad_l + static_cast<float>(c) * (kw + 10.0f);
                    float ky = y + static_cast<float>(r) * (kh + 10.0f);
                    D2D1_RECT_F krc = D2D1::RectF(kx, ky, kx + kw, ky + kh);
                    if (ky + kh >= view_rc.top - 20.0f && ky <= view_rc.bottom + 20.0f) {
                        if (auto* kbmp = load_wic_bitmap(kb.expanded_keyframe_paths[static_cast<size_t>(ki)], dc)) {
                            dc->DrawBitmap(kbmp, krc, 0.94f * a, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                            dc->DrawRectangle(krc, solid(dc, rgba(244, 214, 174, 0.14f * a)).Get(), 0.6f);
                            add_hit(st, krc, HitKind::OpenLightbox, "image|" + kb.expanded_keyframe_paths[static_cast<size_t>(ki)] + "|现场画面");
                        }
                    }
                }
                int rows_used = (max_kf + cols - 1) / cols;
                y += static_cast<float>(rows_used) * (kh + 10.0f) + 12.0f;
            }
            if (!kb.expanded_raw_core.empty()) {
                y = md::render_markdown_block(gpu, dc, kb.expanded_raw_core, pad_l, pad_r, y,
                                              rgba(202, 218, 236, 0.84f * a), view_rc.top, view_rc.bottom);
                y += 16.0f;
            }
        }
    }

    // 7. On-Demand Provenance Metadata (100% hidden until user clicks ⓘ 溯源)
    if (kb.reader_show_provenance) {
        draw_horiz_fade_line(dc, pad_l, pad_r, y, rgba(164, 206, 240, 0.24f * a), 0.7f);
        y += 14.0f;
        std::string prov = "节点标识：" + kb.expanded_node_id + "  ·  层级：" + kb.expanded_tier + " / " + kb.expanded_depth_layer +
                           "\n正文摘要：" + kb.expanded_sha256 +
                           (kb.expanded_roles.empty() ? "" : ("\n适用席位：" + kb.expanded_roles));
        Microsoft::WRL::ComPtr<IDWriteTextLayout> pl;
        std::wstring pw = utf8_w(prov);
        if (SUCCEEDED(gpu.dwrite()->CreateTextLayout(pw.c_str(), static_cast<UINT32>(pw.size()), f.mono_xs.Get(), cw, 160.0f, &pl))) {
            DWRITE_TEXT_METRICS tm{};
            pl->GetMetrics(&tm);
            if (y + tm.height >= view_rc.top && y <= view_rc.bottom) {
                dc->DrawTextLayout({ std::round(pad_l), std::round(y) }, pl.Get(), solid(dc, rgba(154, 186, 216, 0.72f * a)).Get());
            }
            y += std::ceil(tm.height) + 16.0f;
        }
    }

    st.ov.kb.reader_max_scroll = std::max(0.0f, (y - y0 + 36.0f) - (view_rc.bottom - view_rc.top));
    st.ov.kb.reader_scroll = std::clamp(st.ov.kb.reader_scroll, 0.0f, st.ov.kb.reader_max_scroll);
    dc->PopAxisAlignedClip();
}

} // namespace shuji
