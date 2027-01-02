#include "gpu_renderer.hpp"
#include "shaders_embedded.hpp"
#include "ui_i18n.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace shuji {


void GpuRenderer::draw_feathered_left_veil(float width_dip, float height_dip, float x_offset_dip) {
    if (x_offset_dip <= -width_dip + 1.0f) return;
    const float x0 = x_offset_dip;
    const float x1 = x_offset_dip + width_dip;
    D2D1_RECT_F rc = D2D1::RectF(std::max(0.0f, x0), 0.0f, std::max(0.0f, x1), height_dip);
    if (rc.right <= rc.left) return;

    // 1. Alpha-feathered Gaussian blur layer (smoothly dissolves into live GPU star-ocean)
    D2D1_GRADIENT_STOP mask_stops[4] = {
        { 0.00f, D2D1::ColorF(1, 1, 1, 1.00f) },
        { 0.78f, D2D1::ColorF(1, 1, 1, 0.96f) },
        { 0.94f, D2D1::ColorF(1, 1, 1, 0.45f) },
        { 1.00f, D2D1::ColorF(1, 1, 1, 0.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> mask_sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> mask_br;
    d2d_ctx_->CreateGradientStopCollection(mask_stops, 4, &mask_sc);
    d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, 0), D2D1::Point2F(x1, 0)), mask_sc.Get(), &mask_br);

    D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(rc, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                                        D2D1::Matrix3x2F::Identity(), 1.0f, mask_br.Get());
    d2d_ctx_->PushLayer(lp, nullptr);
    if (d2d_bg_blur_bmp_) {
        D2D1_RECT_F full_dst = D2D1::RectF(0.0f, 0.0f, dip_width(), dip_height());
        d2d_ctx_->DrawBitmap(d2d_bg_blur_bmp_.Get(), &full_dst, 1.0f, D2D1_INTERPOLATION_MODE_LINEAR);
    }
    d2d_ctx_->PopLayer();

    // 2. Feathered obsidian optical tint (zero hard edges, crisp foreground isolation)
    D2D1_GRADIENT_STOP tint_stops[4] = {
        { 0.00f, D2D1::ColorF(0.004f, 0.015f, 0.040f, 0.94f) },
        { 0.82f, D2D1::ColorF(0.004f, 0.020f, 0.052f, 0.88f) },
        { 0.95f, D2D1::ColorF(0.004f, 0.022f, 0.055f, 0.42f) },
        { 1.00f, D2D1::ColorF(0.004f, 0.024f, 0.059f, 0.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> tint_sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> tint_br;
    d2d_ctx_->CreateGradientStopCollection(tint_stops, 4, &tint_sc);
    d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, 0), D2D1::Point2F(x1, 0)), tint_sc.Get(), &tint_br);
    d2d_ctx_->FillRectangle(rc, tint_br.Get());

    // 3. Single razor-fine 1px fading platinum hairline at right inner edge
    D2D1_GRADIENT_STOP h_stops[5] = {
        { 0.00f, D2D1::ColorF(0.68f, 0.85f, 0.98f, 0.00f) },
        { 0.35f, D2D1::ColorF(0.68f, 0.85f, 0.98f, 0.16f) },
        { 0.50f, D2D1::ColorF(0.89f, 0.96f, 1.00f, 0.30f) },
        { 0.65f, D2D1::ColorF(0.68f, 0.85f, 0.98f, 0.14f) },
        { 1.00f, D2D1::ColorF(0.68f, 0.85f, 0.98f, 0.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> h_sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> h_br;
    d2d_ctx_->CreateGradientStopCollection(h_stops, 5, &h_sc);
    d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x1, height_dip * 0.08f), D2D1::Point2F(x1, height_dip * 0.92f)), h_sc.Get(), &h_br);
    d2d_ctx_->DrawLine(D2D1::Point2F(x1 - 0.5f, height_dip * 0.08f), D2D1::Point2F(x1 - 0.5f, height_dip * 0.92f), h_br.Get(), 1.0f);
}

void GpuRenderer::draw_feathered_right_veil(float width_dip, float height_dip, float win_w_dip, float x_offset_dip) {
    if (x_offset_dip >= width_dip - 1.0f) return;
    const float x0 = win_w_dip - width_dip + x_offset_dip;
    const float x1 = win_w_dip + x_offset_dip;
    D2D1_RECT_F rc = D2D1::RectF(std::max(0.0f, x0), 0.0f, std::min(win_w_dip, x1), height_dip);
    if (rc.right <= rc.left) return;

    D2D1_GRADIENT_STOP mask_stops[4] = {
        { 0.00f, D2D1::ColorF(1, 1, 1, 0.00f) },
        { 0.06f, D2D1::ColorF(1, 1, 1, 0.45f) },
        { 0.22f, D2D1::ColorF(1, 1, 1, 0.96f) },
        { 1.00f, D2D1::ColorF(1, 1, 1, 1.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> mask_sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> mask_br;
    d2d_ctx_->CreateGradientStopCollection(mask_stops, 4, &mask_sc);
    d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, 0), D2D1::Point2F(x1, 0)), mask_sc.Get(), &mask_br);

    D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(rc, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                                        D2D1::Matrix3x2F::Identity(), 1.0f, mask_br.Get());
    d2d_ctx_->PushLayer(lp, nullptr);
    if (d2d_bg_blur_bmp_) {
        D2D1_RECT_F full_dst = D2D1::RectF(0.0f, 0.0f, dip_width(), dip_height());
        d2d_ctx_->DrawBitmap(d2d_bg_blur_bmp_.Get(), &full_dst, 1.0f, D2D1_INTERPOLATION_MODE_LINEAR);
    }
    d2d_ctx_->PopLayer();

    D2D1_GRADIENT_STOP tint_stops[4] = {
        { 0.00f, D2D1::ColorF(0.004f, 0.024f, 0.059f, 0.00f) },
        { 0.05f, D2D1::ColorF(0.004f, 0.022f, 0.055f, 0.42f) },
        { 0.18f, D2D1::ColorF(0.004f, 0.020f, 0.052f, 0.88f) },
        { 1.00f, D2D1::ColorF(0.004f, 0.015f, 0.040f, 0.94f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> tint_sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> tint_br;
    d2d_ctx_->CreateGradientStopCollection(tint_stops, 4, &tint_sc);
    d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, 0), D2D1::Point2F(x1, 0)), tint_sc.Get(), &tint_br);
    d2d_ctx_->FillRectangle(rc, tint_br.Get());

    D2D1_GRADIENT_STOP h_stops[5] = {
        { 0.00f, D2D1::ColorF(0.68f, 0.85f, 0.98f, 0.00f) },
        { 0.35f, D2D1::ColorF(0.68f, 0.85f, 0.98f, 0.14f) },
        { 0.50f, D2D1::ColorF(0.96f, 0.88f, 0.78f, 0.28f) },
        { 0.65f, D2D1::ColorF(0.68f, 0.85f, 0.98f, 0.14f) },
        { 1.00f, D2D1::ColorF(0.68f, 0.85f, 0.98f, 0.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> h_sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> h_br;
    d2d_ctx_->CreateGradientStopCollection(h_stops, 5, &h_sc);
    d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, height_dip * 0.08f), D2D1::Point2F(x0, height_dip * 0.92f)), h_sc.Get(), &h_br);
    d2d_ctx_->DrawLine(D2D1::Point2F(x0 + 0.5f, height_dip * 0.08f), D2D1::Point2F(x0 + 0.5f, height_dip * 0.92f), h_br.Get(), 1.0f);
}

void GpuRenderer::draw_frosted_block(D2D1_RECT_F rect, float tint_alpha_top, float tint_alpha_bot) {
    if (d2d_bg_blur_bmp_) {
        d2d_ctx_->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_ALIASED);
        D2D1_RECT_F full_dst = D2D1::RectF(0.0f, 0.0f, dip_width(), dip_height());
        d2d_ctx_->DrawBitmap(d2d_bg_blur_bmp_.Get(), &full_dst, 1.0f, D2D1_INTERPOLATION_MODE_LINEAR);
        d2d_ctx_->PopAxisAlignedClip();
    }

    D2D1_GRADIENT_STOP stops[2] = {
        { 0.0f, D2D1::ColorF(0.008f, 0.035f, 0.078f, tint_alpha_top) },
        { 1.0f, D2D1::ColorF(0.004f, 0.024f, 0.059f, tint_alpha_bot) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    d2d_ctx_->CreateGradientStopCollection(stops, 2, &sc);
    d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.left, rect.top), D2D1::Point2F(rect.left, rect.bottom)), sc.Get(), &br);
    d2d_ctx_->FillRectangle(rect, br.Get());

    // Hairline top & bottom optical edges + central specular crest
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> top_b, bot_b;
    d2d_ctx_->CreateSolidColorBrush(D2D1::ColorF(0.73f, 0.88f, 0.99f, 0.18f), &top_b);
    d2d_ctx_->CreateSolidColorBrush(D2D1::ColorF(0.66f, 0.82f, 0.96f, 0.09f), &bot_b);
    d2d_ctx_->DrawLine(D2D1::Point2F(rect.left, rect.top + 0.5f), D2D1::Point2F(rect.right, rect.top + 0.5f), top_b.Get(), 1.0f);
    d2d_ctx_->DrawLine(D2D1::Point2F(rect.left, rect.bottom - 0.5f), D2D1::Point2F(rect.right, rect.bottom - 0.5f), bot_b.Get(), 1.0f);

    float w = rect.right - rect.left;
    D2D1_GRADIENT_STOP sp_stops[3] = {
        { 0.0f, D2D1::ColorF(0.85f, 0.95f, 1.0f, 0.00f) },
        { 0.5f, D2D1::ColorF(0.85f, 0.95f, 1.0f, 0.52f) },
        { 1.0f, D2D1::ColorF(0.85f, 0.95f, 1.0f, 0.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sp_sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> sp_br;
    d2d_ctx_->CreateGradientStopCollection(sp_stops, 3, &sp_sc);
    d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(rect.left + w * 0.12f, rect.top), D2D1::Point2F(rect.right - w * 0.12f, rect.top)), sp_sc.Get(), &sp_br);
    d2d_ctx_->DrawLine(D2D1::Point2F(rect.left + w * 0.12f, rect.top + 0.5f), D2D1::Point2F(rect.right - w * 0.12f, rect.top + 0.5f), sp_br.Get(), 1.0f);
}

void GpuRenderer::clear_text_cache() {
    text_cache_.clear();
    text_lru_.clear();
}

// World-class Optical Liquid-Glass Card (Apple VisionOS / Linear craft: real GPU frosted backdrop + directional top specular rim, ZERO flat plastic border!)
void GpuRenderer::draw_optical_glass_card(D2D1_RECT_F rect, float radius,
                                          float fill_top_a, float fill_bot_a,
                                          float rim_alpha, bool warm_accent,
                                          bool with_shadow) {
    if (rect.right <= rect.left || rect.bottom <= rect.top) return;
    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rect, radius, radius);

    // 1. Multi-layered soft ambient elevation shadow (for lifted drag cards / popovers)
    if (with_shadow) {
        for (int s = 3; s >= 1; --s) {
            float exp_px = static_cast<float>(s) * 4.5f;
            float y_off = static_cast<float>(s) * 2.6f;
            float sa = (0.26f / static_cast<float>(s));
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> sbr;
            d2d_ctx_->CreateSolidColorBrush(D2D1::ColorF(0.002f, 0.008f, 0.022f, sa), &sbr);
            D2D1_ROUNDED_RECT srr = D2D1::RoundedRect(
                D2D1::RectF(rect.left - exp_px * 0.6f, rect.top + y_off - exp_px * 0.2f,
                            rect.right + exp_px * 0.6f, rect.bottom + y_off + exp_px * 0.7f),
                radius + exp_px * 0.5f, radius + exp_px * 0.5f);
            d2d_ctx_->FillRoundedRectangle(srr, sbr.Get());
        }
    }

    // 2. Real-time hardware blurred cosmic backdrop clipped cleanly to rounded glass silhouette
    if (d2d_bg_blur_bmp_) {
        Microsoft::WRL::ComPtr<ID2D1RoundedRectangleGeometry> rgeo;
        if (SUCCEEDED(d2d_factory_->CreateRoundedRectangleGeometry(rr, &rgeo))) {
            D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(rect, rgeo.Get());
            d2d_ctx_->PushLayer(lp, nullptr);
            D2D1_RECT_F full_dst = D2D1::RectF(0.0f, 0.0f, dip_width(), dip_height());
            d2d_ctx_->DrawBitmap(d2d_bg_blur_bmp_.Get(), &full_dst, 1.0f, D2D1_INTERPOLATION_MODE_LINEAR);
            d2d_ctx_->PopLayer();
        }
    }

    // 3. Translucent smoked sapphire-obsidian vertical depth gradient
    D2D1_GRADIENT_STOP fstops[2] = {
        { 0.0f, warm_accent ? D2D1::ColorF(0.048f, 0.056f, 0.095f, fill_top_a)
                            : D2D1::ColorF(0.018f, 0.046f, 0.098f, fill_top_a) },
        { 1.0f, D2D1::ColorF(0.006f, 0.018f, 0.044f, fill_bot_a) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> fsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> fbr;
    d2d_ctx_->CreateGradientStopCollection(fstops, 2, &fsc);
    d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ rect.left, rect.top }, { rect.left, rect.bottom }), fsc.Get(), &fbr);
    d2d_ctx_->FillRoundedRectangle(rr, fbr.Get());

    // 4. Directional top-lit optical glass rim (bright translucent crest -> whisper sides -> near-zero bottom: ZERO uniform plastic outline!)
    if (rim_alpha > 0.01f) {
        D2D1_GRADIENT_STOP rstops[3] = {
            { 0.00f, warm_accent ? D2D1::ColorF(0.98f, 0.89f, 0.78f, rim_alpha * 1.15f)
                                 : D2D1::ColorF(0.84f, 0.94f, 1.00f, rim_alpha * 1.15f) },
            { 0.35f, D2D1::ColorF(0.68f, 0.84f, 0.98f, rim_alpha * 0.38f) },
            { 1.00f, D2D1::ColorF(0.50f, 0.72f, 0.94f, rim_alpha * 0.14f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> rsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> rbr;
        d2d_ctx_->CreateGradientStopCollection(rstops, 3, &rsc);
        d2d_ctx_->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ rect.left, rect.top }, { rect.left, rect.bottom }), rsc.Get(), &rbr);
        d2d_ctx_->DrawRoundedRectangle(rr, rbr.Get(), 0.85f);
    }

    // 5. Whisper horizontal top specular highlight reflection
    float w = rect.right - rect.left;
    if (w > 40.0f && rim_alpha > 0.05f) {
        D2D1_GRADIENT_STOP sp[3] = {
            { 0.0f, D2D1::ColorF(1, 1, 1, 0.0f) },
            { 0.5f, warm_accent ? D2D1::ColorF(1.0f, 0.93f, 0.84f, rim_alpha * 1.45f)
                                : D2D1::ColorF(0.92f, 0.97f, 1.0f, rim_alpha * 1.35f) },
            { 1.0f, D2D1::ColorF(1, 1, 1, 0.0f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> spsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> spbr;
        d2d_ctx_->CreateGradientStopCollection(sp, 3, &spsc);
        d2d_ctx_->CreateLinearGradientBrush(
            D2D1::LinearGradientBrushProperties({ rect.left + radius, rect.top }, { rect.right - radius, rect.top }),
            spsc.Get(), &spbr);
        d2d_ctx_->DrawLine({ rect.left + radius, rect.top + 0.5f }, { rect.right - radius, rect.top + 0.5f }, spbr.Get(), 0.85f);
    }
}

void GpuRenderer::draw_tracked_text(
    const std::wstring& text, IDWriteTextFormat* fmt, D2D1_RECT_F rect,
    ID2D1Brush* brush, float tracking_em, DWRITE_TEXT_ALIGNMENT align, bool drop_shadow,
    bool single_line_ellipsis, bool wrap_clip_ellipsis) {
    if (!fmt || !brush || text.empty()) return;
    float w = std::max(1.0f, rect.right - rect.left);
    float h = std::max(1.0f, rect.bottom - rect.top);
    std::wstring tr_storage;
    std::wstring clean_storage;
    const std::wstring* src = &text;
    if (english_ui_) {
        tr_storage = i18n::translate_en(text);
        src = &tr_storage;
        if (tracking_em > 0.055f) tracking_em = 0.055f;
    }
    const bool has_fffd = (src->find(static_cast<wchar_t>(0xFFFD)) != std::wstring::npos);
    if (single_line_ellipsis || has_fffd) {
        clean_storage.reserve(src->size());
        bool prev_sp = false;
        for (wchar_t ch : *src) {
            if (ch == static_cast<wchar_t>(0xFFFD)) continue;
            if (single_line_ellipsis && (ch == L'\r' || ch == L'\n' || ch == L'\t')) {
                if (!prev_sp) { clean_storage.push_back(L' '); prev_sp = true; }
            } else {
                clean_storage.push_back(ch);
                prev_sp = (ch == L' ');
            }
        }
        src = &clean_storage;
        if (src->empty()) return;
    }

    uint64_t h64 = 14695981039346656037ULL;
    for (wchar_t wc : *src) { h64 ^= static_cast<uint16_t>(wc); h64 *= 1099511628211ULL; }
    uint32_t trk_q = static_cast<uint32_t>(std::round(tracking_em * 100.0f)) & 0xFFFFu;
    uint32_t flg = (static_cast<uint32_t>(align) & 0x7u)
                 | ((single_line_ellipsis ? 1u : 0u) << 3)
                 | ((wrap_clip_ellipsis ? 1u : 0u) << 4)
                 | (trk_q << 5);
    TextCacheKey key{ h64, static_cast<uint32_t>(src->size()), static_cast<int>(std::round(w)), static_cast<int>(std::round(h)),
                      reinterpret_cast<uintptr_t>(fmt), flg };

    IDWriteTextLayout* lay_ptr = nullptr;
    auto it = text_cache_.find(key);
    if (it != text_cache_.end()) {
        text_lru_.splice(text_lru_.begin(), text_lru_, it->second.second);
        lay_ptr = it->second.first.Get();
    } else {
        auto build_layout = [&](const std::wstring& s) -> Microsoft::WRL::ComPtr<IDWriteTextLayout> {
            Microsoft::WRL::ComPtr<IDWriteTextLayout> lay;
            if (FAILED(dwrite_factory_->CreateTextLayout(s.c_str(), static_cast<UINT32>(s.size()), fmt, w, h, &lay))) return nullptr;
            lay->SetTextAlignment(align);
            if (single_line_ellipsis || wrap_clip_ellipsis) {
                if (single_line_ellipsis) lay->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                Microsoft::WRL::ComPtr<IDWriteInlineObject> trim_sign;
                if (SUCCEEDED(dwrite_factory_->CreateEllipsisTrimmingSign(fmt, &trim_sign))) {
                    DWRITE_TRIMMING trim{};
                    trim.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER;
                    lay->SetTrimming(&trim, trim_sign.Get());
                }
            }
            if (tracking_em > 0.001f) {
                Microsoft::WRL::ComPtr<IDWriteTextLayout1> l1;
                if (SUCCEEDED(lay.As(&l1))) {
                    DWRITE_TEXT_RANGE rng{ 0, static_cast<UINT32>(s.size()) };
                    l1->SetCharacterSpacing(0.0f, fmt->GetFontSize() * tracking_em, 0.0f, rng);
                }
            }
            Microsoft::WRL::ComPtr<IDWriteTypography> typo;
            if (SUCCEEDED(dwrite_factory_->CreateTypography(&typo))) {
                typo->AddFontFeature({ DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES, 1 });
                typo->AddFontFeature({ DWRITE_FONT_FEATURE_TAG_KERNING, 1 });
                DWRITE_TEXT_RANGE rng{ 0, static_cast<UINT32>(s.size()) };
                lay->SetTypography(typo.Get(), rng);
            }
            return lay;
        };

        auto layout = build_layout(*src);
        if (!layout) return;
        if (!single_line_ellipsis && wrap_clip_ellipsis) {
            DWRITE_TEXT_METRICS tm{};
            if (SUCCEEDED(layout->GetMetrics(&tm)) && tm.height > h + 0.5f && tm.lineCount > 1) {
                std::vector<DWRITE_LINE_METRICS> lms(tm.lineCount);
                UINT32 actual = 0;
                if (SUCCEEDED(layout->GetLineMetrics(lms.data(), tm.lineCount, &actual)) && actual > 0) {
                    float acc_h = 0.0f;
                    size_t keep_chars = 0;
                    for (UINT32 i = 0; i < actual; ++i) {
                        if (i > 0 && acc_h + lms[i].height > h + 0.5f) break;
                        acc_h += lms[i].height;
                        keep_chars += lms[i].length;
                    }
                    keep_chars = std::min(keep_chars, src->size());
                    while (keep_chars > 1 && ((*src)[keep_chars - 1] == L'\n' || (*src)[keep_chars - 1] == L'\r' || (*src)[keep_chars - 1] == L' ')) {
                        --keep_chars;
                    }
                    for (int tries = 0; tries < 24 && keep_chars > 1; ++tries) {
                        --keep_chars;
                        if (keep_chars > 0 && (*src)[keep_chars] >= 0xDC00 && (*src)[keep_chars] <= 0xDFFF) --keep_chars;
                        std::wstring cand = src->substr(0, keep_chars) + L"…";
                        auto lay2 = build_layout(cand);
                        if (!lay2) break;
                        DWRITE_TEXT_METRICS tm2{};
                        if (SUCCEEDED(lay2->GetMetrics(&tm2)) && tm2.height <= h + 0.5f) {
                            layout = std::move(lay2);
                            break;
                        }
                    }
                }
            }
        }
        if (text_cache_.size() >= 512 && !text_lru_.empty()) {
            text_cache_.erase(text_lru_.back());
            text_lru_.pop_back();
        }
        text_lru_.push_front(key);
        lay_ptr = layout.Get();
        text_cache_.emplace(key, std::make_pair(std::move(layout), text_lru_.begin()));
    }

    float px = std::round(rect.left);
    float py = std::round(rect.top);
    const bool clip_rect = single_line_ellipsis || wrap_clip_ellipsis;
    if (clip_rect) {
        d2d_ctx_->PushAxisAlignedClip(rect, D2D1_ANTIALIAS_MODE_ALIASED);
    }
    if (drop_shadow && shadow_brush_) {
        d2d_ctx_->DrawTextLayout(D2D1::Point2F(px, py + 1.0f), lay_ptr, shadow_brush_.Get(), D2D1_DRAW_TEXT_OPTIONS_NONE);
    }
    d2d_ctx_->DrawTextLayout(D2D1::Point2F(px, py), lay_ptr, brush, D2D1_DRAW_TEXT_OPTIONS_NONE);
    if (clip_rect) {
        d2d_ctx_->PopAxisAlignedClip();
    }
}

float GpuRenderer::measure_tracked_width(const std::wstring& text, IDWriteTextFormat* fmt, float tracking_em) {
    if (!fmt || text.empty()) return 0.0f;
    std::wstring tr_storage;
    std::wstring clean;
    const std::wstring* src = &text;
    if (english_ui_) {
        tr_storage = i18n::translate_en(text);
        src = &tr_storage;
        if (tracking_em > 0.055f) tracking_em = 0.055f;
    }
    if (src->find(static_cast<wchar_t>(0xFFFD)) != std::wstring::npos) {
        clean = *src;
        clean.erase(std::remove(clean.begin(), clean.end(), static_cast<wchar_t>(0xFFFD)), clean.end());
        if (clean.empty()) return 0.0f;
        src = &clean;
    }
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwrite_factory_->CreateTextLayout(src->c_str(), static_cast<UINT32>(src->size()), fmt, 4096.0f, 200.0f, &layout))) return 0.0f;
    layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    if (tracking_em > 0.001f) {
        Microsoft::WRL::ComPtr<IDWriteTextLayout1> l1;
        if (SUCCEEDED(layout.As(&l1))) {
            DWRITE_TEXT_RANGE rng{ 0, static_cast<UINT32>(src->size()) };
            l1->SetCharacterSpacing(0.0f, fmt->GetFontSize() * tracking_em, 0.0f, rng);
        }
    }
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    return tm.widthIncludingTrailingWhitespace;
}

float GpuRenderer::measure_wrapped_height(const std::wstring& text, IDWriteTextFormat* fmt, float max_width, float tracking_em) {
    if (!fmt || text.empty()) return 20.0f;
    std::wstring tr_storage;
    std::wstring clean;
    const std::wstring* src = &text;
    if (english_ui_) {
        tr_storage = i18n::translate_en(text);
        src = &tr_storage;
        if (tracking_em > 0.055f) tracking_em = 0.055f;
    }
    if (src->find(static_cast<wchar_t>(0xFFFD)) != std::wstring::npos) {
        clean = *src;
        clean.erase(std::remove(clean.begin(), clean.end(), static_cast<wchar_t>(0xFFFD)), clean.end());
        if (clean.empty()) return 20.0f;
        src = &clean;
    }
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    if (FAILED(dwrite_factory_->CreateTextLayout(src->c_str(), static_cast<UINT32>(src->size()), fmt, std::max(1.0f, max_width), 4096.0f, &layout))) return 20.0f;
    if (tracking_em > 0.001f) {
        Microsoft::WRL::ComPtr<IDWriteTextLayout1> l1;
        if (SUCCEEDED(layout.As(&l1))) {
            DWRITE_TEXT_RANGE rng{ 0, static_cast<UINT32>(src->size()) };
            l1->SetCharacterSpacing(0.0f, fmt->GetFontSize() * tracking_em, 0.0f, rng);
        }
    }
    Microsoft::WRL::ComPtr<IDWriteTypography> typo;
    if (SUCCEEDED(dwrite_factory_->CreateTypography(&typo))) {
        typo->AddFontFeature({ DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES, 1 });
        typo->AddFontFeature({ DWRITE_FONT_FEATURE_TAG_KERNING, 1 });
        DWRITE_TEXT_RANGE rng{ 0, static_cast<UINT32>(src->size()) };
        layout->SetTypography(typo.Get(), rng);
    }
    DWRITE_TEXT_METRICS tm{};
    layout->GetMetrics(&tm);
    return std::ceil(tm.height);
}

} // namespace shuji
