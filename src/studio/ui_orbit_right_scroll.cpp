// Module A-4: ShuJi Orbit Right Monograph Veil — Pure Frameless Obsidian-Gold Aesthetic (Cleanroom, <= 350L, UTF-8 LF)
// 3-stop horizontal feathered obsidian mist + single 0.75px antique-gold vertical spine + unified dual-track progress filament.
#include "ui_chrome.hpp"
#include "ui_celestial_mandate.hpp"
#include "ui_draw_util.hpp"
#include "ui_i18n.hpp"
#include "ui_markdown.hpp"
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "../mandate_core/mandate_db.hpp"
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

#ifdef SHUJI_ENABLE_MANDATE_TAB
using namespace uidraw;
using namespace celestial;

void StudioChrome::render_orbit_right_scroll(
    GpuRenderer& gpu, StudioState& st, float W, float H, float rw,
    const mandate::MandateSnapshot& snap, const mandate::MandateTask* cur,
    mandate_ui::MandateUiState& uis, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    auto& u = st.ov.ultra;
    if (!dc || u.right_anim <= 0.01f) return;

    const float a = u.right_anim;
    const float slide_x = (1.0f - a) * 44.0f;
    const float rx0 = W - rw + slide_x;
    const float rx1 = W + slide_x;
    const float top_y = 52.0f;
    const float bot_y = H - 46.0f;
    u.right_drawer_rect = D2D1::RectF(rx0, top_y, rx1, bot_y);

    D2D1_GRADIENT_STOP bgs[3] = {
        { 0.00f, rgba(3, 8, 18, 0.00f) },
        { 0.09f, rgba(4, 10, 20, 0.78f * a) },
        { 1.00f, rgba(3, 8, 16, 0.90f * a) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> bsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> bbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(bgs, 3, &bsc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ rx0 - 34.0f, top_y }, { rx1, top_y }), bsc.Get(), &bbr))) {
        dc->FillRectangle(D2D1::RectF(rx0 - 34.0f, top_y, rx1, H), bbr.Get());
    }

    draw_fade_vline(dc, rx0, top_y + 10.0f, bot_y - 6.0f, kChampagne(0.38f * a), 0.75f);
    add_hit(st, D2D1::RectF(rx0 - 5.0f, top_y + 10.0f, rx0 + 5.0f, bot_y), HitKind::OrbitSplitRight, "", 0, false, true);

    const float pad_l = rx0 + 26.0f;
    const float pad_r = rx1 - 24.0f;
    const float cw = std::max(180.0f, pad_r - pad_l);

    if (!cur) {
        gpu.draw_tracked_text(L"轻触星辰查看任务详情", f.serif_small.Get(),
                              D2D1::RectF(pad_l, top_y + 40.0f, pad_r, top_y + 66.0f),
                              solid(dc, kMist(0.66f * a)).Get(), 0.08f);
        return;
    }

    std::string dcode = cur->parent_d_id.empty() ? cur->mandate_id : cur->parent_d_id;
    std::string eyebrow = "[" + dcode + "]  ·  " + compact_health_zh(*cur);
    if (mandate::requires_lead_signoff(cur->signoff_tier)) eyebrow += "  ·  须主理人拍板";
    gpu.draw_tracked_text(utf8_w(eyebrow), f.serif_micro.Get(),
                          D2D1::RectF(pad_l, top_y + 14.0f, pad_r - 122.0f, top_y + 32.0f),
                          solid(dc, health_tint(*cur, 0.90f * a)).Get(), 0.06f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);

    D2D1_RECT_F pin_rc = D2D1::RectF(pad_r - 48.0f, top_y + 11.0f, pad_r, top_y + 33.0f);
    bool phov = pt_in_rect(st.cursor_x, st.cursor_y, pin_rc);
    gpu.draw_tracked_text(u.right_pinned ? L"已钉住" : L"钉住", f.serif_micro.Get(), pin_rc,
                          solid(dc, (u.right_pinned || phov) ? kChampagneBright(0.96f * a) : kMist(0.64f * a)).Get(),
                          0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
    if (u.right_pinned || phov) draw_fade_hline(dc, pin_rc.left + 4.0f, pin_rc.right, pin_rc.bottom - 1.0f, kChampagne(0.62f * a), 0.75f);
    add_hit(st, pin_rc, HitKind::OrbitPinRight);

    D2D1_RECT_F jrc = D2D1::RectF(pin_rc.left - 80.0f, top_y + 11.0f, pin_rc.left - 8.0f, top_y + 33.0f);
    bool jhov = pt_in_rect(st.cursor_x, st.cursor_y, jrc);
    gpu.draw_tracked_text(L"定位对话 ↗", f.serif_micro.Get(), jrc,
                          solid(dc, jhov ? kChampagneBright(0.98f * a) : kGlacier(0.76f * a)).Get(),
                          0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
    if (jhov) draw_fade_hline(dc, jrc.left + 4.0f, jrc.right, jrc.bottom - 1.0f, kChampagne(0.54f * a), 0.75f);
    add_hit(st, jrc, HitKind::OrbitJumpTaskConv, cur->mandate_id);

    D2D1_RECT_F view_rc = D2D1::RectF(rx0 + 6.0f, top_y + 38.0f, rx1 - 4.0f, bot_y);
    dc->PushAxisAlignedClip(view_rc, D2D1_ANTIALIAS_MODE_ALIASED);
    float y = view_rc.top + 4.0f - uis.right_scroll;
    const float y0 = y;

    {
        std::wstring wt = utf8_w(clean_title_zh(cur->title.empty() ? cur->mandate_id : cur->title));
        if (st.ov.ui_language == "en-US") wt = i18n::translate_en(wt);
        Microsoft::WRL::ComPtr<IDWriteTextLayout> tl;
        if (SUCCEEDED(gpu.dwrite()->CreateTextLayout(wt.c_str(), static_cast<UINT32>(wt.size()), f.serif_sec.Get(), cw, 120.0f, &tl))) {
            DWRITE_TEXT_METRICS tm{};
            tl->GetMetrics(&tm);
            if (y + tm.height >= view_rc.top - 20.0f && y <= view_rc.bottom + 20.0f) {
                dc->DrawTextLayout({ std::round(pad_l), std::round(y) }, tl.Get(), solid(dc, kPearl(0.98f * a)).Get());
            }
            y += std::ceil(tm.height) + 10.0f;
        }
    }

    bool sexp = uis.expanded_steps.count(cur->mandate_id) > 0;
    D2D1_RECT_F stog{};
    y += draw_shuji_celestial_progress_filament(gpu, *cur, pad_l, pad_r, y, sexp, true, st.cursor_x, st.cursor_y, t, &stog);
    if (stog.right > stog.left && stog.bottom >= view_rc.top && stog.top <= view_rc.bottom) {
        uis.hits.push_back({ stog, mandate_ui::UiHitKind::ToggleSteps, cur->mandate_id, 0, false });
    }
    y += 4.0f;

    if (!cur->final_destination.empty()) {
        std::string dest = "落盘目标  " + cur->final_destination;
        gpu.draw_tracked_text(utf8_w(dest), f.mono_xs.Get(), D2D1::RectF(pad_l, y, pad_r, y + 16.0f),
                              solid(dc, kMist(0.62f * a)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        y += 20.0f;
    }

    draw_fade_hline(dc, pad_l, pad_r, y, kChampagne(0.28f * a), 0.75f);
    y += 10.0f;

    const char* tkeys[3] = { "detail", "audit", "card" };
    const wchar_t* tlbls[3] = { L"指令与拆解", L"五问核验", L"执行卡与反馈" };
    const float tw = cw / 3.0f;
    dc->DrawLine({ pad_l, y + 25.0f }, { pad_r, y + 25.0f }, solid(dc, rgba(182, 210, 238, 0.12f * a)).Get(), 0.75f);
    for (int i = 0; i < 3; ++i) {
        D2D1_RECT_F trc = D2D1::RectF(pad_l + tw * i, y, pad_l + tw * (i + 1), y + 25.0f);
        bool act = (uis.right_tab == tkeys[i]);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, trc);
        gpu.draw_tracked_text(tlbls[i], act ? f.serif_small.Get() : f.serif_micro.Get(),
                              D2D1::RectF(trc.left, trc.top + 3.0f, trc.right, trc.bottom),
                              solid(dc, act ? kChampagneBright(0.98f * a) : (hov ? kPearl(0.90f * a) : kMist(0.66f * a))).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        if (act) draw_fade_hline(dc, trc.left + 8.0f, trc.right - 8.0f, y + 24.8f, kChampagne(0.92f * a), 1.2f);
        if (trc.bottom >= view_rc.top && trc.top <= view_rc.bottom) {
            uis.hits.push_back({ trc, mandate_ui::UiHitKind::RightTab, tkeys[i], 0, false });
        }
    }
    y += 34.0f;

    if (uis.right_tab == "detail") {
        gpu.draw_tracked_text(L"指令原话", f.serif_small.Get(), D2D1::RectF(pad_l, y, pad_r - 74.0f, y + 20.0f),
                              solid(dc, kChampagne(0.86f * a)).Get(), 0.10f);
        D2D1_RECT_F copy_rc = D2D1::RectF(pad_r - 68.0f, y, pad_r, y + 20.0f);
        bool chov = pt_in_rect(st.cursor_x, st.cursor_y, copy_rc);
        gpu.draw_tracked_text(L"复制原文", f.serif_micro.Get(), copy_rc,
                              solid(dc, chov ? kChampagneBright(0.98f * a) : kMist(0.66f * a)).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
        if (copy_rc.bottom >= view_rc.top && copy_rc.top <= view_rc.bottom) {
            uis.hits.push_back({ copy_rc, mandate_ui::UiHitKind::CopyText, cur->utterance.verbatim, 0, false });
        }
        y += 26.0f;

        std::string verb = cur->utterance.verbatim.empty() ? "（当前任务尚未绑定指令原话正文）" : cur->utterance.verbatim;
        {
            std::wstring wv = utf8_w(verb);
            if (st.ov.ui_language == "en-US") wv = i18n::translate_en(wv);
            Microsoft::WRL::ComPtr<IDWriteTextLayout> vl;
            if (SUCCEEDED(gpu.dwrite()->CreateTextLayout(wv.c_str(), static_cast<UINT32>(wv.size()), f.body_sub.Get(), cw - 16.0f, 1200.0f, &vl))) {
                DWRITE_TEXT_METRICS tm{};
                vl->GetMetrics(&tm);
                float vh = std::ceil(tm.height);
                if (y + vh >= view_rc.top - 24.0f && y <= view_rc.bottom + 24.0f) {
                    dc->DrawLine({ pad_l + 2.0f, y + 2.0f }, { pad_l + 2.0f, y + std::max(14.0f, vh - 2.0f) },
                                 solid(dc, rgba(244, 214, 174, 0.50f * a)).Get(), 1.25f);
                    dc->DrawTextLayout({ std::round(pad_l + 14.0f), std::round(y) }, vl.Get(),
                                       solid(dc, rgba(226, 234, 244, 0.88f * a)).Get());
                }
                y += vh + 20.0f;
            }
        }

        draw_fade_hline(dc, pad_l, pad_r, y, rgba(182, 210, 238, 0.14f * a), 0.70f);
        y += 14.0f;

        wchar_t shdr[48]{}; swprintf_s(shdr, L"拆解子项（共 %zu 项）", cur->subitems.size());
        gpu.draw_tracked_text(shdr, f.serif_small.Get(), D2D1::RectF(pad_l, y, pad_r, y + 20.0f),
                              solid(dc, kChampagne(0.86f * a)).Get(), 0.08f);
        y += 26.0f;
        if (cur->subitems.empty()) {
            gpu.draw_tracked_text(L"暂无拆解子项", f.body_micro.Get(), D2D1::RectF(pad_l, y, pad_r, y + 18.0f),
                                  solid(dc, kMist(0.56f * a)).Get());
            y += 24.0f;
        } else {
            for (const auto& sub : cur->subitems) {
                bool sdone = (sub.status == "done" || sub.status == "verified");
                char nb[16]{}; std::snprintf(nb, sizeof(nb), "%02d", sub.seq);
                std::wstring wc = utf8_w(sub.clause);
                float ch = std::max(18.0f, gpu.measure_wrapped_height(wc, f.body_micro.Get(), cw - 72.0f));
                if (y + ch >= view_rc.top - 20.0f && y <= view_rc.bottom + 20.0f) {
                    gpu.draw_tracked_text(utf8_w(nb), f.mono_xs.Get(), D2D1::RectF(pad_l, y + 1.0f, pad_l + 24.0f, y + 18.0f),
                                          solid(dc, sdone ? kChampagne(0.86f * a) : kGlacier(0.68f * a)).Get());
                    gpu.draw_tracked_text(wc, f.body_micro.Get(), D2D1::RectF(pad_l + 26.0f, y, pad_r - 44.0f, y + ch + 2.0f),
                                          solid(dc, kPearl(0.88f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, false);
                    gpu.draw_tracked_text(sdone ? L"已验" : L"待办", f.serif_micro.Get(),
                                          D2D1::RectF(pad_r - 42.0f, y, pad_r, y + 18.0f),
                                          solid(dc, sdone ? kChampagne(0.86f * a) : kMist(0.60f * a)).Get(),
                                          0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
                    draw_fade_hline(dc, pad_l, pad_r, y + ch + 6.0f, rgba(186, 224, 252, 0.08f * a), 0.65f);
                }
                y += ch + 13.0f;
            }
        }
    } else if (uis.right_tab == "audit") {
        gpu.draw_tracked_text(L"五问硬核验", f.serif_small.Get(), D2D1::RectF(pad_l, y, pad_r, y + 20.0f),
                              solid(dc, kChampagne(0.88f * a)).Get(), 0.10f);
        y += 26.0f;
        const mandate::MandateAudit* last_a = nullptr;
        for (const auto& au : snap.audits) {
            if (au.mandate_id == cur->mandate_id && (!last_a || au.audited_at_ms >= last_a->audited_at_ms)) {
                last_a = &au;
            }
        }
        for (int q = 0; q < 5; ++q) {
            std::string qtxt = (q < static_cast<int>(cur->five_questions.size())) ? cur->five_questions[static_cast<size_t>(q)] : ("核验项 Q" + std::to_string(q + 1));
            bool pass = last_a ? last_a->q_pass[q] : uis.audit_draft.q_pass[q];
            std::wstring wq = utf8_w(qtxt);
            float qh = std::max(18.0f, gpu.measure_wrapped_height(wq, f.body_micro.Get(), cw - 24.0f));
            if (y + qh >= view_rc.top - 20.0f && y <= view_rc.bottom + 20.0f) {
                gpu.draw_tracked_text(pass ? L"✦" : L"◇", f.mono_xs.Get(), D2D1::RectF(pad_l, y + 1.0f, pad_l + 18.0f, y + 18.0f),
                                      solid(dc, pass ? kChampagneBright(0.95f * a) : kMist(0.62f * a)).Get());
                gpu.draw_tracked_text(wq, f.body_micro.Get(), D2D1::RectF(pad_l + 20.0f, y, pad_r, y + qh + 2.0f),
                                      solid(dc, kPearl(0.88f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, false);
                if (last_a && !last_a->q_proof[q].empty()) {
                    gpu.draw_tracked_text(utf8_w("证据：" + last_a->q_proof[q]), f.mono_xs.Get(),
                                          D2D1::RectF(pad_l + 20.0f, y + qh + 2.0f, pad_r, y + qh + 18.0f),
                                          solid(dc, kMist(0.62f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                    qh += 18.0f;
                }
                draw_fade_hline(dc, pad_l, pad_r, y + qh + 6.0f, rgba(186, 224, 252, 0.08f * a), 0.65f);
            }
            y += qh + 13.0f;
        }
        if (last_a) {
            std::string meta = "主执 " + mandate::alias_seat_zh(last_a->author_seat) + "  ·  异席核验 " + mandate::alias_seat_zh(last_a->verifier_seat);
            gpu.draw_tracked_text(utf8_w(meta), f.mono_xs.Get(), D2D1::RectF(pad_l, y + 4.0f, pad_r, y + 22.0f),
                                  solid(dc, kGlacier(0.76f * a)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            y += 28.0f;
        }
    } else {
        gpu.draw_tracked_text(L"精准派发执行卡", f.serif_small.Get(), D2D1::RectF(pad_l, y, pad_r - 78.0f, y + 20.0f),
                              solid(dc, kChampagne(0.88f * a)).Get(), 0.10f);
        D2D1_RECT_F comp_rc = D2D1::RectF(pad_r - 74.0f, y, pad_r, y + 20.0f);
        bool ch = pt_in_rect(st.cursor_x, st.cursor_y, comp_rc);
        gpu.draw_tracked_text(L"编译执行卡", f.serif_micro.Get(), comp_rc,
                              solid(dc, ch ? kChampagneBright(0.98f * a) : kChampagne(0.82f * a)).Get(),
                              0.04f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
        if (comp_rc.bottom >= view_rc.top && comp_rc.top <= view_rc.bottom) {
            uis.hits.push_back({ comp_rc, mandate_ui::UiHitKind::CompileCard, cur->mandate_id, 0, false });
        }
        y += 26.0f;
        if (!uis.compiled_card_md.empty()) {
            y = md::render_markdown_block(gpu, dc, uis.compiled_card_md, pad_l, pad_r, y,
                                          rgba(232, 238, 246, 0.90f * a), view_rc.top, view_rc.bottom);
            y += 16.0f;
        } else {
            gpu.draw_tracked_text(L"点击右上「编译执行卡」生成现行契约与指令摘要。", f.body_micro.Get(),
                                  D2D1::RectF(pad_l, y, pad_r, y + 36.0f), solid(dc, kMist(0.64f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, false);
            y += 42.0f;
        }

        draw_fade_hline(dc, pad_l, pad_r, y, rgba(182, 210, 238, 0.14f * a), 0.70f);
        y += 14.0f;

        std::vector<const mandate::MandateFeedback*> fb_list;
        for (const auto& fb : snap.feedback) {
            if (fb.mandate_id == cur->mandate_id) fb_list.push_back(&fb);
        }
        bool fb_global = false;
        if (fb_list.empty() && !snap.feedback.empty()) {
            fb_global = true;
            for (const auto& fb : snap.feedback) fb_list.push_back(&fb);
        }
        wchar_t fhdr[64]{};
        if (fb_list.empty()) swprintf_s(fhdr, L"流程适配反馈（共 0 条）");
        else swprintf_s(fhdr, L"流程适配反馈（%s %zu 条）", fb_global ? L"全局" : L"本任务", fb_list.size());
        gpu.draw_tracked_text(fhdr, f.serif_small.Get(), D2D1::RectF(pad_l, y, pad_r, y + 20.0f),
                              solid(dc, kChampagne(0.86f * a)).Get(), 0.08f);
        y += 26.0f;

        if (fb_list.empty()) {
            gpu.draw_tracked_text(L"暂无流程适配反馈记录", f.body_micro.Get(), D2D1::RectF(pad_l, y, pad_r, y + 18.0f),
                                  solid(dc, kMist(0.56f * a)).Get());
            y += 24.0f;
        } else {
            const size_t flim = std::min<size_t>(fb_list.size(), 12);
            for (size_t i = 0; i < flim; ++i) {
                const auto& fb = *fb_list[i];
                std::string st_zh = (fb.status == "resolved") ? "已采纳" : ((fb.status == "dismissed") ? "已忽略" : "待处理");
                std::string head = mandate::alias_seat_zh(fb.reporter_seat.empty() ? "执行席" : fb.reporter_seat);
                if (!fb.kind.empty()) head += " · " + fb.kind;
                std::wstring wd = utf8_w(fb.detail.empty() ? fb.feedback_id : fb.detail);
                float dh = std::max(18.0f, gpu.measure_wrapped_height(wd, f.body_micro.Get(), cw));
                float ph_h = 0.0f;
                std::wstring wp;
                if (!fb.proposed_change.empty()) {
                    wp = utf8_w("建议：" + fb.proposed_change);
                    ph_h = std::max(16.0f, gpu.measure_wrapped_height(wp, f.mono_xs.Get(), cw));
                }
                float block_h = 18.0f + dh + (ph_h > 0.0f ? (ph_h + 4.0f) : 0.0f);
                if (y + block_h >= view_rc.top - 20.0f && y <= view_rc.bottom + 20.0f) {
                    gpu.draw_tracked_text(utf8_w(head), f.mono_xs.Get(), D2D1::RectF(pad_l, y, pad_r - 48.0f, y + 16.0f),
                                          solid(dc, kGlacier(0.78f * a)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
                    gpu.draw_tracked_text(utf8_w(st_zh), f.serif_micro.Get(), D2D1::RectF(pad_r - 46.0f, y, pad_r, y + 16.0f),
                                          solid(dc, fb.status == "resolved" ? kChampagne(0.86f * a) : kMist(0.64f * a)).Get(),
                                          0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
                    gpu.draw_tracked_text(wd, f.body_micro.Get(), D2D1::RectF(pad_l, y + 18.0f, pad_r, y + 18.0f + dh + 2.0f),
                                          solid(dc, kPearl(0.88f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, false);
                    if (ph_h > 0.0f) {
                        gpu.draw_tracked_text(wp, f.mono_xs.Get(), D2D1::RectF(pad_l, y + 20.0f + dh, pad_r, y + 20.0f + dh + ph_h + 2.0f),
                                              solid(dc, kMist(0.64f * a)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, false);
                    }
                    draw_fade_hline(dc, pad_l, pad_r, y + block_h + 6.0f, rgba(186, 224, 252, 0.08f * a), 0.65f);
                }
                y += block_h + 13.0f;
            }
        }
    }

    uis.right_max_scroll = std::max(0.0f, (y - y0 + 28.0f) - (view_rc.bottom - view_rc.top));
    uis.right_scroll = std::clamp(uis.right_scroll, 0.0f, uis.right_max_scroll);
    dc->PopAxisAlignedClip();
}

#else
void StudioChrome::render_orbit_right_scroll(
    GpuRenderer&, StudioState&, float, float, float, const mandate::MandateSnapshot&,
    const mandate::MandateTask*, mandate_ui::MandateUiState&, float) {}
#endif

} // namespace shuji
