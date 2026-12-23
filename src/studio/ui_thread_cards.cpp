// Inline Multi-File Switchable Full Git Diff Drawer, WIC Image Cards & MF 24fps Cinema Monitor (shuji-studio.exe v1.0.0)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace shuji {

using namespace uidraw;

void StudioChrome::render_message_attachments(GpuRenderer& gpu, MediaScrubber& media, StudioState& st,
                                              const ThreadState& th, const MessageItem& m, size_t mi,
                                              D2D1_RECT_F msg_area, float text_x0, float col_x1,
                                              int pane_idx, bool interactive, float& y) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float text_w = col_x1 - text_x0;
    const std::string msg_key = th.id + ":" + std::to_string(mi);

    // 1. Changed-Files Summary Bar
    if (!m.edited_files.empty()) {
        y += 4.0f;
        bool diff_open = (st.expanded_diff_ids.count(msg_key) > 0);
        int total_add = 0, total_del = 0;
        for (const auto& ef : m.edited_files) { total_add += ef.add; total_del += ef.del; }
        int shown_ef = diff_open ? std::min<int>(static_cast<int>(m.edited_files.size()), 16) : 0;
        float bar_h = 36.0f + (diff_open ? (static_cast<float>(shown_ef) * 22.0f + 8.0f) : 0.0f);
        if (y + bar_h >= msg_area.top - 24.0f && y <= msg_area.bottom + 24.0f) {
            D2D1_RECT_F erc = D2D1::RectF(text_x0, y, col_x1, y + bar_h);
            gpu.draw_optical_glass_card(erc, 10.0f, 0.66f, 0.56f, 0.18f, false, false);

            wchar_t ehdr[96];
            std::swprintf(ehdr, 96, L"%zu files changed", m.edited_files.size());
            gpu.draw_tracked_text(ehdr, f.body_sub.Get(), D2D1::RectF(text_x0 + 14, y + 9, text_x0 + 150, y + 27),
                                  solid(dc, rgba(226, 240, 254, 0.90f)).Get());
            if (total_add > 0 || total_del > 0) {
                wchar_t stat[48];
                std::swprintf(stat, 48, L"+%d", total_add);
                gpu.draw_tracked_text(stat, f.mono_sm.Get(), D2D1::RectF(text_x0 + 142, y + 10, text_x0 + 204, y + 27),
                                      solid(dc, rgba(92, 224, 184, 0.92f)).Get());
                std::swprintf(stat, 48, L"-%d", total_del);
                gpu.draw_tracked_text(stat, f.mono_sm.Get(), D2D1::RectF(text_x0 + 206, y + 10, text_x0 + 266, y + 27),
                                      solid(dc, rgba(242, 146, 134, 0.90f)).Get());
            }

            D2D1_RECT_F rev_rc = D2D1::RectF(col_x1 - 80, y + 6, col_x1 - 10, y + 30);
            bool rh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, rev_rc);
            if (rh) dc->FillRoundedRectangle(D2D1::RoundedRect(rev_rc, 6.0f, 6.0f), solid(dc, rgba(132, 206, 255, 0.14f)).Get());
            gpu.draw_tracked_text(diff_open ? L"收起 ⌃" : L"Review ›", f.mono_xs.Get(),
                                  D2D1::RectF(rev_rc.left, rev_rc.top + 5, rev_rc.right, rev_rc.bottom),
                                  solid(dc, rh ? rgba(255, 248, 238) : rgba(186, 222, 252, 0.88f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);
            if (interactive) add_hit(st, D2D1::RectF(text_x0, y, col_x1, y + 36.0f), HitKind::DiffExpandToggle, msg_key);

            if (diff_open) {
                dc->DrawLine({ text_x0 + 12, y + 36.0f }, { col_x1 - 12, y + 36.0f }, solid(dc, rgba(164, 214, 252, 0.10f)).Get(), 0.8f);
                float ry = y + 40.0f;
                for (int ei = 0; ei < shown_ef; ++ei) {
                    const auto& ef = m.edited_files[static_cast<size_t>(ei)];
                    D2D1_RECT_F rrc = D2D1::RectF(text_x0 + 4, ry, col_x1 - 4, ry + 22.0f);
                    bool eh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, rrc);
                    if (eh) dc->FillRectangle(rrc, solid(dc, rgba(115, 204, 255, 0.10f)).Get());
                    std::string short_p = ef.path;
                    if (short_p.size() > 74) short_p = "…" + short_p.substr(short_p.size() - 72);
                    gpu.draw_tracked_text(utf8_w(short_p), f.mono_xs.Get(),
                                          D2D1::RectF(text_x0 + 14, ry + 4, col_x1 - 80, ry + 20),
                                          solid(dc, eh ? rgba(255, 255, 255) : rgba(174, 208, 236, 0.86f)).Get(),
                                          0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                    if (ef.add > 0 || ef.del > 0) {
                        wchar_t dbuf[32];
                        std::swprintf(dbuf, 32, L"+%d  -%d", ef.add, ef.del);
                        gpu.draw_tracked_text(dbuf, f.mono_xs.Get(), D2D1::RectF(col_x1 - 84, ry + 4, col_x1 - 14, ry + 20),
                                              solid(dc, rgba(146, 224, 208, 0.88f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                    }
                    if (interactive) add_hit(st, rrc, HitKind::OpenPathExplorer, ef.path);
                    ry += 22.0f;
                }
            }
        }
        y += bar_h + 8.0f;
    }

    // 2. hub_ask Clickable Choices (Hick's Law <= 3)
    if (!m.ask_options.empty()) {
        float opt_h = 34.0f;
        float ox = text_x0;
        int ocnt = std::min<int>(static_cast<int>(m.ask_options.size()), 3);
        float ow = (text_w - 12.0f * (ocnt - 1)) / std::max(1, ocnt);
        for (int oi = 0; oi < ocnt; ++oi) {
            D2D1_RECT_F orc = D2D1::RectF(ox, y, ox + ow, y + opt_h);
            bool oh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, orc);
            D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(orc, 8.0f, 8.0f);
            dc->FillRoundedRectangle(rr, solid(dc, oh ? rgba(132, 206, 255, 0.16f) : rgba(8, 18, 36, 0.62f)).Get());
            dc->DrawRoundedRectangle(rr, solid(dc, oh ? rgba(244, 214, 182, 0.56f) : rgba(164, 214, 252, 0.22f)).Get(), 0.85f);
            gpu.draw_tracked_text(utf8_w(m.ask_options[static_cast<size_t>(oi)]), f.serif_small.Get(),
                                  D2D1::RectF(orc.left + 8, orc.top + 8, orc.right - 8, orc.bottom - 4),
                                  solid(dc, oh ? rgba(255, 246, 235) : rgba(218, 236, 252)).Get(),
                                  0.06f, DWRITE_TEXT_ALIGNMENT_CENTER);
            if (interactive) add_hit(st, orc, HitKind::AskOption, th.id + "|" + m.ask_options[static_cast<size_t>(oi)]);
            ox += ow + 12.0f;
        }
        y += opt_h + 10.0f;
    }

    // 3. Native WIC Inline Image Card
    if (!m.image_path.empty()) {
        y += 4.0f;
        const float img_w = std::min(text_w, 460.0f);
        const float img_h = 236.0f;
        const float foot_bar_h = 34.0f;
        D2D1_RECT_F brc = D2D1::RectF(text_x0, y, text_x0 + img_w, y + img_h + foot_bar_h);
        if (brc.bottom >= msg_area.top - 40.0f && brc.top <= msg_area.bottom + 40.0f) {
            gpu.draw_optical_glass_card(brc, 12.0f, 0.80f, 0.74f, 0.20f, false, false);
            std::string fname = wide_to_utf8(std::filesystem::path(utf8_to_wide(m.image_path)).filename().wstring());
            std::string cap = m.image_caption.empty() ? fname : m.image_caption;

            D2D1_RECT_F irect = D2D1::RectF(brc.left + 6.0f, brc.top + 6.0f, brc.right - 6.0f, brc.top + img_h - 2.0f);
            if (ID2D1Bitmap1* bmp = load_wic_bitmap(m.image_path, dc)) {
                D2D1_SIZE_F bs = bmp->GetSize();
                float sw = irect.right - irect.left, sh = irect.bottom - irect.top;
                float scale = std::min(sw / std::max(1.0f, bs.width), sh / std::max(1.0f, bs.height));
                float dw = bs.width * scale, dh = bs.height * scale;
                float dx = irect.left + (sw - dw) * 0.5f, dy = irect.top + (sh - dh) * 0.5f;
                dc->PushAxisAlignedClip(irect, D2D1_ANTIALIAS_MODE_ALIASED);
                dc->DrawBitmap(bmp, D2D1::RectF(dx, dy, dx + dw, dy + dh), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                dc->PopAxisAlignedClip();
            } else {
                gpu.draw_tracked_text(L"本地图片路径不可读：" + utf8_w(fname), f.mono_xs.Get(),
                                      D2D1::RectF(irect.left + 12, irect.top + 104, irect.right - 12, irect.top + 130),
                                      solid(dc, rgba(227, 140, 122, 0.85f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
            }
            if (interactive) add_hit(st, irect, HitKind::OpenLightbox, "image|" + m.image_path + "|" + cap);

            float fy = brc.top + img_h;
            draw_horiz_fade_line(dc, brc.left + 12.0f, brc.right - 12.0f, fy, rgba(164, 214, 252, 0.14f), 0.75f);
            gpu.draw_tracked_text(utf8_w(fname), f.mono_xs.Get(), D2D1::RectF(brc.left + 12, fy + 9, brc.right - 138, brc.bottom - 4),
                                  solid(dc, rgba(176, 208, 236, 0.80f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

            D2D1_RECT_F lb_btn = D2D1::RectF(brc.right - 120, fy + 5, brc.right - 48, brc.bottom - 5);
            D2D1_RECT_F ex_btn = D2D1::RectF(brc.right - 44, fy + 5, brc.right - 8, brc.bottom - 5);
            bool lbh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, lb_btn);
            bool exh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, ex_btn);
            if (lbh) dc->FillRoundedRectangle(D2D1::RoundedRect(lb_btn, 5.0f, 5.0f), solid(dc, rgba(132, 206, 255, 0.14f)).Get());
            if (exh) dc->FillRoundedRectangle(D2D1::RoundedRect(ex_btn, 5.0f, 5.0f), solid(dc, rgba(244, 214, 182, 0.14f)).Get());
            gpu.draw_tracked_text(L"预览/标注", f.serif_micro.Get(), D2D1::RectF(lb_btn.left, lb_btn.top + 3, lb_btn.right, lb_btn.bottom),
                                  solid(dc, lbh ? rgba(255, 248, 238) : rgba(186, 222, 250, 0.84f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);
            gpu.draw_tracked_text(L"目录", f.serif_micro.Get(), D2D1::RectF(ex_btn.left, ex_btn.top + 3, ex_btn.right, ex_btn.bottom),
                                  solid(dc, exh ? rgba(255, 248, 238) : rgba(244, 214, 182, 0.82f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);
            if (interactive) {
                add_hit(st, lb_btn, HitKind::OpenLightbox, "image|" + m.image_path + "|" + cap);
                add_hit(st, ex_btn, HitKind::OpenPathExplorer, m.image_path);
            }
        }
        y = brc.bottom + 10.0f;
    }

    // 4. Multi-File Switchable Full Git Diff Drawer (complete diff lines + file-scoped annotation!)
    if (m.has_diff && (!m.diff_files.empty() || !m.diff_lines.empty())) {
        y += 4.0f;
        const bool multi_files = (m.diff_files.size() > 1);
        int fidx = 0;
        if (!m.diff_files.empty()) {
            auto fit = st.active_diff_file_idx.find(msg_key);
            if (fit != st.active_diff_file_idx.end()) {
                fidx = std::clamp(fit->second, 0, static_cast<int>(m.diff_files.size()) - 1);
            }
        }
        const std::string& cur_file = !m.diff_files.empty() ? m.diff_files[static_cast<size_t>(fidx)].file : m.diff_file;
        const auto& cur_lines = !m.diff_files.empty() ? m.diff_files[static_cast<size_t>(fidx)].lines : m.diff_lines;
        const std::string full_key = msg_key + ":full:" + std::to_string(fidx);
        const bool show_all = (st.expanded_diff_ids.count(full_key) > 0);
        const int total_ln = static_cast<int>(cur_lines.size());
        const int shown_lines = show_all ? total_ln : std::min<int>(total_ln, 28);
        const bool can_expand_lines = (total_ln > 28);

        bool has_annot_row = false;
        if (st.active_annot_line > 0 && st.active_annot_pane == pane_idx &&
            (st.active_annot_file.empty() || st.active_annot_file == cur_file)) {
            for (int li = 0; li < shown_lines; ++li) {
                if (cur_lines[static_cast<size_t>(li)].ln == st.active_annot_line) { has_annot_row = true; break; }
            }
        }
        const float tab_strip_h = multi_files ? 28.0f : 0.0f;
        const float row_h = 24.0f;
        const float block_h = 38.0f + tab_strip_h + static_cast<float>(shown_lines) * row_h + (has_annot_row ? 36.0f : 0.0f) + 38.0f;
        D2D1_RECT_F brc = D2D1::RectF(text_x0, y, col_x1, y + block_h);
        if (brc.bottom < msg_area.top - 40.0f || brc.top > msg_area.bottom + 40.0f) {
            y = brc.bottom + 10.0f;
        } else {
            gpu.draw_frosted_block(brc, 0.64f, 0.48f);

            std::string hdr_txt = cur_file;
            if (multi_files) hdr_txt += "  (" + std::to_string(fidx + 1) + "/" + std::to_string(m.diff_files.size()) + " 文件)";
            gpu.draw_tracked_text(utf8_w(hdr_txt), f.serif_small.Get(),
                                  D2D1::RectF(text_x0 + 16, y + 10, col_x1 - 210, y + 30),
                                  solid(dc, rgba(205, 232, 255, 0.94f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            if (can_expand_lines) {
                D2D1_RECT_F exp_rc = D2D1::RectF(col_x1 - 208, y + 6, col_x1 - 12, y + 31);
                bool eh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, exp_rc);
                std::wstring elbl = show_all
                    ? (L"收起完整 Diff (" + std::to_wstring(total_ln) + L" 行) ⌃")
                    : (L"展开完整 Diff (" + std::to_wstring(total_ln) + L" 行) ⌄");
                gpu.draw_tracked_text(elbl, f.serif_micro.Get(), D2D1::RectF(exp_rc.left, exp_rc.top + 4, exp_rc.right, exp_rc.bottom),
                                      solid(dc, eh ? rgba(255, 246, 235) : rgba(244, 214, 182, 0.88f)).Get(), 0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                if (interactive) add_hit(st, exp_rc, HitKind::DiffExpandToggle, full_key);
            } else {
                gpu.draw_tracked_text(L"完整 Git Diff · 点击任意行原位批注", f.serif_micro.Get(),
                                      D2D1::RectF(text_x0 + 180, y + 11, col_x1 - 16, y + 29),
                                      solid(dc, rgba(146, 182, 214, 0.62f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            }
            auto sep = solid(dc, rgba(154, 210, 255, 0.08f));
            dc->DrawLine(D2D1::Point2F(text_x0, y + 36), D2D1::Point2F(col_x1, y + 36), sep.Get(), 1.0f);

            float ry = y + 38.0f;
            if (multi_files) {
                float tx = text_x0 + 12.0f;
                int max_tabs = std::min<int>(static_cast<int>(m.diff_files.size()), 6);
                for (int fi = 0; fi < max_tabs; ++fi) {
                    const auto& df = m.diff_files[static_cast<size_t>(fi)];
                    std::string bn = wide_to_utf8(std::filesystem::path(utf8_to_wide(df.file)).filename().wstring());
                    if (bn.empty()) bn = df.file;
                    std::wstring tlbl = utf8_w(bn) + L" +" + std::to_wstring(df.add) + L"/-" + std::to_wstring(df.del);
                    float tw = std::clamp(gpu.measure_tracked_width(tlbl, f.mono_xs.Get()) + 18.0f, 64.0f, 152.0f);
                    if (tx + tw > col_x1 - 10.0f) break;
                    D2D1_RECT_F trc = D2D1::RectF(tx, ry - 1.0f, tx + tw, ry + 23.0f);
                    bool act = (fi == fidx);
                    bool hov = interactive && pt_in_rect(st.cursor_x, st.cursor_y, trc);
                    if (act || hov) {
                        dc->FillRoundedRectangle(D2D1::RoundedRect(trc, 5.0f, 5.0f),
                                                 solid(dc, act ? rgba(132, 206, 255, 0.16f) : rgba(132, 206, 255, 0.08f)).Get());
                    }
                    gpu.draw_tracked_text(tlbl, f.mono_xs.Get(), D2D1::RectF(trc.left + 7, trc.top + 4, trc.right - 6, trc.bottom),
                                          solid(dc, act ? rgba(255, 248, 238) : rgba(164, 202, 234, 0.80f)).Get(),
                                          0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                    if (act) draw_horiz_fade_line(dc, trc.left + 6, trc.right - 6, trc.bottom, rgba(244, 214, 182, 0.88f), 0.9f);
                    if (interactive) add_hit(st, trc, HitKind::DiffFileTab, msg_key, fi);
                    tx += tw + 6.0f;
                }
                dc->DrawLine({ text_x0, ry + 25.0f }, { col_x1, ry + 25.0f }, sep.Get(), 0.8f);
                ry += tab_strip_h;
            }

            std::string hit_arg = std::to_string(pane_idx) + "|" + cur_file;
            for (int li = 0; li < shown_lines; ++li) {
                const auto& dl = cur_lines[static_cast<size_t>(li)];
                D2D1_RECT_F rrc = D2D1::RectF(text_x0 + 1.0f, ry, col_x1 - 1.0f, ry + row_h);
                bool hov = interactive && pt_in_rect(st.cursor_x, st.cursor_y, rrc);
                if (hov) dc->FillRectangle(rrc, solid(dc, rgba(115, 204, 255, 0.14f)).Get());
                else if (dl.type == "add") dc->FillRectangle(rrc, solid(dc, rgba(44, 136, 196, 0.11f)).Get());
                else if (dl.type == "del") dc->FillRectangle(rrc, solid(dc, rgba(186, 84, 72, 0.11f)).Get());

                wchar_t lnbuf[16];
                std::swprintf(lnbuf, 16, L"%d", dl.ln);
                gpu.draw_tracked_text(lnbuf, f.mono_sm.Get(), D2D1::RectF(text_x0 + 14, ry + 4, text_x0 + 48, ry + row_h), solid(dc, rgba(75, 103, 131, 0.90f)).Get());
                const wchar_t* sym = (dl.type == "add") ? L"+" : (dl.type == "del" ? L"-" : L" ");
                gpu.draw_tracked_text(sym, f.mono_code.Get(), D2D1::RectF(text_x0 + 50, ry + 3, text_x0 + 66, ry + row_h),
                                      solid(dc, dl.type == "del" ? rgba(227, 140, 122) : rgba(115, 204, 255)).Get());

                D2D1_COLOR_F code_c = (dl.type == "add") ? rgba(214, 239, 254) : (dl.type == "del" ? rgba(240, 187, 178) : rgba(137, 167, 194));
                gpu.draw_tracked_text(utf8_w(dl.code), f.mono_code.Get(), D2D1::RectF(text_x0 + 68, ry + 3, col_x1 - 74, ry + row_h),
                                      solid(dc, code_c).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                if (hov) {
                    gpu.draw_tracked_text(L"批注此行", f.serif_micro.Get(), D2D1::RectF(col_x1 - 80, ry + 5, col_x1 - 14, ry + row_h),
                                          solid(dc, rgba(244, 214, 182, 0.94f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                }
                if (interactive) add_hit(st, rrc, HitKind::DiffLine, hit_arg, dl.ln);
                ry += row_h;

                if (has_annot_row && st.active_annot_line == dl.ln) {
                    D2D1_RECT_F arc = D2D1::RectF(text_x0 + 54, ry + 2, col_x1 - 16, ry + 32);
                    st.annot_rect = arc;
                    dc->DrawLine(D2D1::Point2F(arc.left, arc.bottom), D2D1::Point2F(arc.right, arc.bottom), solid(dc, rgba(244, 214, 182, 0.56f)).Get(), 1.0f);
                    wchar_t lbl[24];
                    std::swprintf(lbl, 24, L"L%d：", dl.ln);
                    gpu.draw_tracked_text(lbl, f.body_sub.Get(), D2D1::RectF(arc.left, arc.top + 6, arc.left + 44, arc.bottom), solid(dc, rgba(244, 214, 182)).Get());
                    std::wstring disp_ann = st.annot_text + (st.focus == StudioState::FocusTarget::LineAnnot ? st.ime_comp : L"");
                    std::wstring show_txt = disp_ann.empty() ? L"写下打回批注，回车打包附入底缘对话流…" : (disp_ann + (st.focus == StudioState::FocusTarget::LineAnnot ? L"|" : L""));
                    gpu.draw_tracked_text(show_txt, f.body_sub.Get(), D2D1::RectF(arc.left + 44, arc.top + 6, arc.right - 56, arc.bottom),
                                          solid(dc, disp_ann.empty() ? rgba(146, 180, 212, 0.55f) : rgba(255, 247, 238)).Get());
                    D2D1_RECT_F sub_rc = D2D1::RectF(arc.right - 52, arc.top + 2, arc.right, arc.bottom - 2);
                    gpu.draw_tracked_text(L"附入", f.serif_small.Get(), sub_rc, solid(dc, rgba(244, 214, 182, 0.92f)).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                    if (interactive) add_hit(st, sub_rc, HitKind::AnnotSubmit, hit_arg, dl.ln);
                    ry += 36.0f;
                }
            }

            dc->DrawLine(D2D1::Point2F(text_x0, brc.bottom - 36), D2D1::Point2F(col_x1, brc.bottom - 36), sep.Get(), 1.0f);
            std::wstring foot_l = st.reverted_hash
                ? L"↺ 已按 revertPoint 安全回滚 (git revert --no-edit)"
                : (L"✦ Gatekeeper · TreeHash " + utf8_w(m.tree_hash));
            gpu.draw_tracked_text(foot_l, f.mono_sm.Get(), D2D1::RectF(text_x0 + 16, brc.bottom - 25, col_x1 - 110, brc.bottom - 5),
                                  solid(dc, st.reverted_hash ? rgba(244, 214, 182) : rgba(146, 206, 249)).Get());
            D2D1_RECT_F rv_rc = D2D1::RectF(col_x1 - 108, brc.bottom - 32, col_x1 - 12, brc.bottom - 4);
            bool rv_hov = interactive && pt_in_rect(st.cursor_x, st.cursor_y, rv_rc);
            gpu.draw_tracked_text(st.reverted_hash ? L"重新应用补丁" : L"撤回合并", f.serif_small.Get(),
                                  D2D1::RectF(rv_rc.left, rv_rc.top + 6, rv_rc.right, rv_rc.bottom),
                                  solid(dc, rv_hov ? rgba(255, 255, 255) : rgba(182, 214, 242, 0.80f)).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            if (rv_hov) draw_horiz_fade_line(dc, rv_rc.left + 12, rv_rc.right - 4, rv_rc.bottom - 4, rgba(150, 220, 255, 0.90f), 1.0f);
            if (interactive) add_hit(st, rv_rc, HitKind::RevertToggle);

            y = brc.bottom + 10.0f;
        }
    }

    // 5. Real Media Foundation 24fps Play/Pause + Direct-Scrub Cinema Monitor
    if (m.shot_review || !m.video_path.empty()) {
        y += 4.0f;
        const float head_h = 38.0f, stage_h = 248.0f, cut_h = 48.0f;
        D2D1_RECT_F brc = D2D1::RectF(text_x0, y, col_x1, y + head_h + stage_h + cut_h);
        if (brc.bottom < msg_area.top - 40.0f || brc.top > msg_area.bottom + 40.0f) {
            y = brc.bottom + 10.0f;
        } else {
            std::string vpath = m.video_path.empty() ? st.active_video_path : m.video_path;
            if (!vpath.empty()) {
                media.open_if_needed(utf8_to_wide(vpath));
                if (media.is_open()) st.shot_duration = media.duration();
            }
            gpu.draw_frosted_block(brc, 0.66f, 0.52f);

            std::string vname = vpath.empty() ? "星鉴审片室" : wide_to_utf8(std::filesystem::path(utf8_to_wide(vpath)).filename().wstring());
            gpu.draw_tracked_text(utf8_w(vname + " · 24 FPS"), f.serif_small.Get(),
                                  D2D1::RectF(text_x0 + 16, y + 10, col_x1 - 244, y + 30),
                                  solid(dc, rgba(205, 232, 255, 0.94f)).Get(), 0.06f);

            D2D1_RECT_F pb_rc = D2D1::RectF(col_x1 - 236, y + 7, col_x1 - 170, y + 31);
            D2D1_RECT_F pf_rc = D2D1::RectF(col_x1 - 166, y + 7, col_x1 - 126, y + 31);
            D2D1_RECT_F nf_rc = D2D1::RectF(col_x1 - 122, y + 7, col_x1 - 82,  y + 31);
            D2D1_RECT_F fs_rc = D2D1::RectF(col_x1 - 76,  y + 7, col_x1 - 14,  y + 31);
            auto draw_vctrl = [&](D2D1_RECT_F r, const wchar_t* lbl, HitKind hk, const std::string& arg = "") {
                bool h = interactive && pt_in_rect(st.cursor_x, st.cursor_y, r);
                gpu.draw_tracked_text(lbl, f.mono_sm.Get(), D2D1::RectF(r.left, r.top + 4, r.right, r.bottom),
                                      solid(dc, h ? rgba(255, 246, 235) : rgba(186, 222, 250, 0.86f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
                if (h) draw_horiz_fade_line(dc, r.left + 4, r.right - 4, r.bottom - 1, rgba(244, 214, 182, 0.88f), 1.0f);
                if (interactive) add_hit(st, r, hk, arg);
            };
            draw_vctrl(pb_rc, st.shot_playing ? L"⏸ 暂停" : L"▶ 播放", HitKind::ShotPlayPause);
            draw_vctrl(pf_rc, L"-1f", HitKind::ShotStepPrev);
            draw_vctrl(nf_rc, L"+1f", HitKind::ShotStepNext);
            draw_vctrl(fs_rc, L"灯箱", HitKind::OpenLightbox, "video|" + vpath + "|" + vname);

            D2D1_RECT_F srect = D2D1::RectF(text_x0 + 1, y + head_h, col_x1 - 1, y + head_h + stage_h);
            if (ID2D1Bitmap1* bmp = media.get_frame_bitmap(st.shot_time, dc)) {
                D2D1_SIZE_F bs = bmp->GetSize();
                float sw = srect.right - srect.left, sh = srect.bottom - srect.top;
                float scale = std::max(sw / std::max(1.0f, bs.width), sh / std::max(1.0f, bs.height));
                float dw = bs.width * scale, dh = bs.height * scale;
                float dx = srect.left + (sw - dw) * 0.5f, dy = srect.top + (sh - dh) * 0.5f;
                dc->PushAxisAlignedClip(srect, D2D1_ANTIALIAS_MODE_ALIASED);
                dc->DrawBitmap(bmp, D2D1::RectF(dx, dy, dx + dw, dy + dh), 0.94f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
                dc->FillRectangle(D2D1::RectF(srect.left, srect.top, srect.right, srect.top + 56),
                                  make_vgrad(dc, srect.top, srect.top + 56, rgba(1, 5, 14, 0.78f), rgba(1, 5, 14, 0.28f), rgba(1, 5, 14, 0.0f)).Get());
                dc->FillRectangle(D2D1::RectF(srect.left, srect.bottom - 102, srect.right, srect.bottom),
                                  make_vgrad(dc, srect.bottom - 102, srect.bottom, rgba(1, 5, 14, 0.0f), rgba(1, 5, 14, 0.68f), rgba(1, 5, 14, 0.90f)).Get());
                dc->PopAxisAlignedClip();
            } else {
                dc->FillRectangle(srect, make_vgrad(dc, srect.top, srect.bottom, rgba(3, 11, 24, 0.90f), rgba(8, 24, 44, 0.76f), rgba(3, 12, 26, 0.92f)).Get());
            }

            double dur = std::max(0.1, media.is_open() ? media.duration() : st.shot_duration);
            float ratio = static_cast<float>(std::clamp(st.shot_time / dur, 0.0, 1.0));
            float px = srect.left + (srect.right - srect.left) * ratio;
            dc->DrawLine({ px, srect.top }, { px, srect.bottom },
                         make_vgrad(dc, srect.top, srect.bottom, rgba(244, 214, 182, 0.95f), rgba(186, 226, 255, 0.90f), rgba(115, 204, 255, 0.85f)).Get(), 1.2f);
            draw_airy_star(dc, px, srect.top + 10.0f, 2.4f, true, 0.92f);

            wchar_t tbuf[64];
            int fno = static_cast<int>(std::floor(st.shot_time * 24.0 + 0.5));
            std::swprintf(tbuf, 64, L"F%03d · %.2fs / %.2fs", fno, st.shot_time, dur);
            gpu.draw_tracked_text(L"Media Foundation 实时帧解 · 拖曳画幅任意处滑帧", f.serif_micro.Get(),
                                  D2D1::RectF(srect.left + 18, srect.top + 11, srect.right - 165, srect.top + 29),
                                  solid(dc, rgba(206, 230, 250, 0.88f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_LEADING, true);
            gpu.draw_tracked_text(tbuf, f.mono_sm.Get(), D2D1::RectF(srect.right - 170, srect.top + 12, srect.right - 18, srect.top + 29),
                                  solid(dc, rgba(244, 214, 182, 0.94f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, true);

            if (!st.shot_cues.empty()) {
                const ShotCue* cue = &st.shot_cues[0];
                for (const auto& c : st.shot_cues) if (st.shot_time >= c.t) cue = &c;
                gpu.draw_tracked_text(utf8_w(cue->quote), f.serif_shot_line.Get(),
                                      D2D1::RectF(srect.left + 18, srect.bottom - 72, srect.right - 18, srect.bottom - 44),
                                      solid(dc, rgba(252, 245, 238, 0.98f)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_CENTER, true);
                gpu.draw_tracked_text(utf8_w(cue->act), f.body_sub.Get(),
                                      D2D1::RectF(srect.left + 18, srect.bottom - 42, srect.right - 18, srect.bottom - 24),
                                      solid(dc, rgba(176, 212, 240, 0.88f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER, true);
            }
            if (interactive) add_hit(st, srect, HitKind::ScrubStage, "", 0, false, true);

            float cy = srect.bottom, midx = (text_x0 + col_x1) * 0.5f;
            D2D1_RECT_F cA = D2D1::RectF(text_x0, cy, midx, cy + cut_h);
            D2D1_RECT_F cB = D2D1::RectF(midx, cy, col_x1, cy + cut_h);
            auto sep_c = solid(dc, rgba(154, 210, 255, 0.10f));
            dc->DrawLine({ text_x0, cy }, { col_x1, cy }, sep_c.Get(), 1.0f);
            dc->DrawLine({ midx, cy }, { midx, cy + cut_h }, sep_c.Get(), 1.0f);

            auto draw_cut = [&](D2D1_RECT_F r, const wchar_t* label, const char* id) {
                bool chosen = (st.selected_cut == id);
                bool hov = interactive && pt_in_rect(st.cursor_x, st.cursor_y, r);
                if (chosen) dc->FillRectangle(r, make_vgrad(dc, r.top, r.bottom, rgba(244, 214, 182, 0.16f), rgba(115, 204, 255, 0.06f), rgba(115, 204, 255, 0.03f)).Get());
                else if (hov) dc->FillRectangle(r, solid(dc, rgba(115, 204, 255, 0.09f)).Get());
                gpu.draw_tracked_text(label, f.serif_act.Get(), D2D1::RectF(r.left + 6, r.top + 14, r.right - 6, r.bottom - 8),
                                      solid(dc, chosen ? rgba(255, 246, 235) : (hov ? rgba(255, 255, 255) : rgba(188, 218, 244, 0.84f))).Get(),
                                      0.06f, DWRITE_TEXT_ALIGNMENT_CENTER);
                if (interactive) add_hit(st, r, HitKind::CutChoice, id);
            };
            draw_cut(cA, L"✦ 采纳切法 A · 入主轨", "A");
            draw_cut(cB, L"采纳切法 B · 留延长尾", "B");

            y = brc.bottom + 10.0f;
        }
    }

    // 6. PM Delegation Slabs
    if (!m.delegations.empty()) {
        y += 4.0f;
        float row_h = 56.0f;
        D2D1_RECT_F brc = D2D1::RectF(text_x0, y, col_x1, y + row_h * static_cast<float>(m.delegations.size()));
        gpu.draw_frosted_block(brc, 0.62f, 0.46f);
        float dy = y;
        for (size_t i = 0; i < m.delegations.size(); ++i) {
            const auto& d = m.delegations[i];
            D2D1_RECT_F rrc = D2D1::RectF(text_x0 + 1, dy, col_x1 - 1, dy + row_h);
            if (interactive && pt_in_rect(st.cursor_x, st.cursor_y, rrc)) {
                dc->FillRectangle(rrc, solid(dc, rgba(115, 204, 255, 0.09f)).Get());
            }
            gpu.draw_tracked_text(utf8_w(d.seat), f.serif_seat.Get(), D2D1::RectF(text_x0 + 16, dy + 10, col_x1 - 170, dy + 30), solid(dc, rgba(238, 246, 254)).Get(), 0.06f);
            float sw = gpu.measure_tracked_width(utf8_w(d.seat), f.serif_seat.Get(), 0.06f);
            gpu.draw_tracked_text(utf8_w(d.status), f.mono_sm.Get(), D2D1::RectF(text_x0 + 26 + sw, dy + 13, col_x1 - 82, dy + 29), solid(dc, rgba(146, 208, 250)).Get());
            gpu.draw_tracked_text(utf8_w(d.desc), f.body_sub.Get(), D2D1::RectF(text_x0 + 16, dy + 32, col_x1 - 82, dy + 50), solid(dc, rgba(176, 208, 236, 0.72f)).Get());
            gpu.draw_tracked_text(L"潜入 →", f.serif_small.Get(), D2D1::RectF(col_x1 - 88, dy + 19, col_x1 - 16, dy + 38), solid(dc, rgba(244, 214, 182, 0.90f)).Get(), 0.12f, DWRITE_TEXT_ALIGNMENT_TRAILING);
            if (i + 1 < m.delegations.size()) {
                dc->DrawLine({ text_x0, dy + row_h }, { col_x1, dy + row_h }, solid(dc, rgba(154, 210, 255, 0.08f)).Get(), 1.0f);
            }
            if (interactive) add_hit(st, rrc, HitKind::DelegationRow, d.target, pane_idx);
            dy += row_h;
        }
        y = brc.bottom + 10.0f;
    }
}

} // namespace shuji
