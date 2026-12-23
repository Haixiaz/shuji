// ShuJi v1.0.0 Flagship Two-Column Settings Observatory: 「星弧海澜 · 司天仪枢台」
// Pure D3D11/Direct2D 1.3 Translucent Smoked-Sapphire Glass, Precision Vector Iconography & Editorial Serif+Sans Typography.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_vector_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;
using uivec::UiIcon;

void draw_settings_layout_wireframe_card(
    GpuRenderer& gpu, D2D1_RECT_F rc, int mode_idx, bool active, bool hov,
    const wchar_t* title, const wchar_t* desc)
{
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();

    // Seamless frameless chamber illumination inside the unified smoked-crystal gallery slab
    // (ZERO outer plastic border box, ZERO pasted inner dark wireframe rectangle!)
    bool is_warm = (mode_idx == kViewOrbit);
    if (active || hov) {
        D2D1_RECT_F wash_rc = D2D1::RectF(rc.left + 3.0f, rc.top + 3.0f, rc.right - 3.0f, rc.bottom - 3.0f);
        D2D1_COLOR_F top_c = active
            ? (is_warm ? rgba(246, 212, 168, 0.115f) : rgba(118, 198, 255, 0.115f))
            : rgba(132, 204, 255, 0.045f);
        auto wbr = make_vgrad(dc, wash_rc.top, wash_rc.bottom, top_c,
                              D2D1::ColorF(top_c.r, top_c.g, top_c.b, top_c.a * 0.24f),
                              rgba(2, 6, 15, 0.0f));
        dc->FillRoundedRectangle(D2D1::RoundedRect(wash_rc, 10.0f, 10.0f), wbr.Get());
    }

    // Soft radial celestial atmospheric halo behind the optical instrument miniature
    const float cx = (rc.left + rc.right) * 0.5f;
    const float cy = rc.top + 42.0f;
    {
        D2D1_COLOR_F hcore = is_warm
            ? rgba(246, 212, 168, active ? 0.17f : (hov ? 0.10f : 0.055f))
            : rgba(96, 186, 255,  active ? 0.18f : (hov ? 0.11f : 0.060f));
        D2D1_GRADIENT_STOP hgs[3] = {
            { 0.0f, hcore },
            { 0.45f, D2D1::ColorF(hcore.r, hcore.g, hcore.b, hcore.a * 0.35f) },
            { 1.0f, rgba(0, 0, 0, 0.0f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> hsc;
        Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> hrb;
        if (SUCCEEDED(dc->CreateGradientStopCollection(hgs, 3, &hsc)) &&
            SUCCEEDED(dc->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties({ cx, cy }, { 0, 0 }, (rc.right - rc.left) * 0.46f, 36.0f), hsc.Get(), &hrb))) {
            dc->FillEllipse(D2D1::Ellipse({ cx, cy }, (rc.right - rc.left) * 0.46f, 36.0f), hrb.Get());
        }
    }

    D2D1_COLOR_F acc = active ? rgba(172, 228, 255, 0.94f) : rgba(148, 194, 232, hov ? 0.72f : 0.48f);
    D2D1_COLOR_F wrm = active ? rgba(248, 222, 184, 0.94f) : rgba(218, 192, 158, hov ? 0.70f : 0.46f);
    const float sx0 = rc.left + 20.0f, sx1 = rc.right - 20.0f;

    auto draw_feathered_seg = [&](float x_a, float x_b, float y_ln, D2D1_COLOR_F c, float w_px) {
        D2D1_GRADIENT_STOP gs[3] = {
            { 0.0f, D2D1::ColorF(c.r, c.g, c.b, 0.02f) },
            { 0.25f, c },
            { 1.0f, D2D1::ColorF(c.r, c.g, c.b, 0.04f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
        if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ x_a, y_ln }, { x_b, y_ln }), sc.Get(), &br))) {
            dc->DrawLine({ x_a, y_ln }, { x_b, y_ln }, br.Get(), w_px);
        }
    };

    if (mode_idx == kViewStage) {
        // Optical Precision Dual-Pane Editorial Miniature (fine sub-pixel filaments + star pins + glass command lens)
        auto vfade = make_vgrad(dc, rc.top + 16.0f, rc.top + 68.0f,
                                rgba(164, 214, 252, 0.0f), rgba(164, 214, 252, active ? 0.30f : 0.14f), rgba(164, 214, 252, 0.0f));
        dc->DrawLine({ sx0 + 18.0f, rc.top + 16.0f }, { sx0 + 18.0f, rc.top + 68.0f }, vfade.Get(), 0.7f);
        dc->DrawLine({ sx1 - 16.0f, rc.top + 16.0f }, { sx1 - 16.0f, rc.top + 68.0f }, vfade.Get(), 0.6f);

        for (int r = 0; r < 3; ++r) {
            float ry = rc.top + 21.0f + r * 4.5f;
            dc->FillEllipse(D2D1::Ellipse({ sx0 + 6.0f, ry }, 1.0f, 1.0f), solid(dc, r == 0 ? acc : rgba(146, 188, 224, 0.38f)).Get());
            dc->DrawLine({ sx0 + 9.5f, ry }, { sx0 + 15.0f, ry }, solid(dc, rgba(164, 208, 244, r == 0 ? 0.55f : 0.24f)).Get(), 0.7f);
        }

        float tx = sx0 + 27.0f, tr = sx1 - 24.0f;
        dc->FillEllipse(D2D1::Ellipse({ tx, rc.top + 23.0f }, 1.6f, 1.6f), solid(dc, acc).Get());
        draw_feathered_seg(tx + 5.0f, tr - 18.0f, rc.top + 22.0f, acc, 1.15f);
        draw_feathered_seg(tx + 5.0f, tr - 34.0f, rc.top + 27.0f, D2D1::ColorF(acc.r, acc.g, acc.b, acc.a * 0.52f), 0.85f);

        dc->FillEllipse(D2D1::Ellipse({ tx + 8.0f, rc.top + 38.0f }, 1.6f, 1.6f), solid(dc, wrm).Get());
        draw_feathered_seg(tx + 13.0f, tr - 6.0f, rc.top + 37.0f, wrm, 1.15f);
        draw_feathered_seg(tx + 13.0f, tr - 24.0f, rc.top + 42.0f, rgba(126, 232, 198, active ? 0.66f : 0.34f), 0.85f);

        // Floating hairline optical command bar
        D2D1_RECT_F cbar = D2D1::RectF(tx, rc.top + 52.5f, tr, rc.top + 63.5f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(cbar, 5.5f, 5.5f), solid(dc, rgba(126, 200, 255, active ? 0.08f : 0.03f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(cbar, 5.5f, 5.5f), solid(dc, D2D1::ColorF(acc.r, acc.g, acc.b, acc.a * 0.46f)).Get(), 0.65f);
        dc->FillEllipse(D2D1::Ellipse({ cbar.right - 6.5f, (cbar.top + cbar.bottom) * 0.5f }, 2.2f, 2.2f), solid(dc, acc).Get());
    } else if (mode_idx == kViewSea) {
        // Curved Planetary Caustic Horizon + Star Plumb Filaments + Deep-Sea Shimmer
        float hy = rc.top + 49.0f;
        if (fac) {
            Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
            if (SUCCEEDED(fac->CreatePathGeometry(&geo))) {
                Microsoft::WRL::ComPtr<ID2D1GeometrySink> sk;
                if (SUCCEEDED(geo->Open(&sk))) {
                    sk->BeginFigure({ sx0, hy + 5.5f }, D2D1_FIGURE_BEGIN_HOLLOW);
                    sk->AddQuadraticBezier(D2D1::QuadraticBezierSegment({ cx, hy - 9.0f }, { sx1, hy + 5.5f }));
                    sk->EndFigure(D2D1_FIGURE_END_OPEN);
                    sk->Close();
                    D2D1_GRADIENT_STOP hgs[5] = {
                        { 0.00f, rgba(112, 198, 255, 0.0f) },
                        { 0.25f, D2D1::ColorF(acc.r, acc.g, acc.b, acc.a * 0.68f) },
                        { 0.50f, rgba(248, 252, 255, active ? 0.95f : 0.62f) },
                        { 0.75f, D2D1::ColorF(wrm.r, wrm.g, wrm.b, wrm.a * 0.68f) },
                        { 1.00f, rgba(246, 214, 176, 0.0f) }
                    };
                    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> hsc;
                    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> hbr;
                    if (SUCCEEDED(dc->CreateGradientStopCollection(hgs, 5, &hsc)) &&
                        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ sx0, hy }, { sx1, hy }), hsc.Get(), &hbr))) {
                        dc->DrawGeometry(geo.Get(), hbr.Get(), 1.15f);
                    }
                }
            }
        }
        draw_feathered_seg(cx - 38.0f, cx + 38.0f, hy + 5.5f, D2D1::ColorF(acc.r, acc.g, acc.b, acc.a * 0.28f), 0.6f);
        draw_feathered_seg(cx - 22.0f, cx + 24.0f, hy + 10.0f, D2D1::ColorF(acc.r, acc.g, acc.b, acc.a * 0.18f), 0.55f);

        const float stars[5][3] = {
            { 0.18f, 0.31f, 0.0f }, { 0.36f, 0.20f, 1.0f }, { 0.54f, 0.15f, 0.0f },
            { 0.71f, 0.24f, 1.0f }, { 0.85f, 0.33f, 0.0f }
        };
        for (int i = 0; i < 5; ++i) {
            float px = sx0 + (sx1 - sx0) * stars[i][0];
            float py = rc.top + 12.0f + 52.0f * stars[i][1];
            D2D1_COLOR_F sc = (stars[i][2] > 0.5f) ? wrm : acc;
            auto drop = make_vgrad(dc, py + 2.0f, hy - 1.0f,
                                   D2D1::ColorF(sc.r, sc.g, sc.b, sc.a * 0.34f),
                                   D2D1::ColorF(sc.r, sc.g, sc.b, sc.a * 0.08f),
                                   rgba(0, 0, 0, 0.0f));
            dc->DrawLine({ px, py + 2.0f }, { px, hy - 1.0f }, drop.Get(), 0.55f);
            dc->FillEllipse(D2D1::Ellipse({ px, py }, i == 2 ? 4.4f : 3.2f, i == 2 ? 4.4f : 3.2f),
                            solid(dc, D2D1::ColorF(sc.r, sc.g, sc.b, 0.20f)).Get());
            dc->FillEllipse(D2D1::Ellipse({ px, py }, i == 2 ? 1.85f : 1.35f, i == 2 ? 1.85f : 1.35f),
                            solid(dc, i == 2 ? rgba(255, 255, 255, active ? 0.98f : 0.76f) : sc).Get());
        }
    } else {
        // Multi-Ring -22° Armillary Celestial Astrolabe + Directed Causal Bezier Arcs
        D2D1::Matrix3x2F prev;
        dc->GetTransform(&prev);
        dc->SetTransform(D2D1::Matrix3x2F::Rotation(-20.0f, { cx, cy }) * prev);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, 46.0f, 17.5f), solid(dc, D2D1::ColorF(acc.r, acc.g, acc.b, acc.a * 0.52f)).Get(), 0.72f);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, 29.0f, 11.2f), solid(dc, D2D1::ColorF(wrm.r, wrm.g, wrm.b, wrm.a * 0.62f)).Get(), 0.70f);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, 13.5f, 5.2f),  solid(dc, D2D1::ColorF(acc.r, acc.g, acc.b, acc.a * 0.36f)).Get(), 0.58f);
        dc->SetTransform(prev);

        D2D1_POINT_2F n0{ cx - 34.0f, cy + 9.0f }, n1{ cx - 8.0f, cy - 11.0f }, n2{ cx + 31.0f, cy - 8.0f };
        if (fac) {
            Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
            if (SUCCEEDED(fac->CreatePathGeometry(&geo))) {
                Microsoft::WRL::ComPtr<ID2D1GeometrySink> sk;
                if (SUCCEEDED(geo->Open(&sk))) {
                    sk->BeginFigure(n0, D2D1_FIGURE_BEGIN_HOLLOW);
                    sk->AddQuadraticBezier(D2D1::QuadraticBezierSegment({ cx - 24.0f, cy - 10.0f }, n1));
                    sk->AddQuadraticBezier(D2D1::QuadraticBezierSegment({ cx + 12.0f, cy - 18.0f }, n2));
                    sk->EndFigure(D2D1_FIGURE_END_OPEN);
                    sk->Close();
                    dc->DrawGeometry(geo.Get(), solid(dc, wrm).Get(), 0.95f);
                }
            }
        }
        for (const auto& pt : { n0, n1, n2 }) {
            dc->FillEllipse(D2D1::Ellipse(pt, 3.6f, 3.6f), solid(dc, D2D1::ColorF(acc.r, acc.g, acc.b, 0.20f)).Get());
            dc->FillEllipse(D2D1::Ellipse(pt, 1.55f, 1.55f), solid(dc, acc).Get());
        }
        dc->FillEllipse(D2D1::Ellipse({ cx, cy }, 4.6f, 4.6f), solid(dc, D2D1::ColorF(wrm.r, wrm.g, wrm.b, 0.26f)).Get());
        dc->FillEllipse(D2D1::Ellipse({ cx, cy }, 2.0f, 2.0f), solid(dc, rgba(255, 252, 244, active ? 0.98f : 0.80f)).Get());
    }

    // Indented zero-end feathered horizon divider between optical chamber and editorial caption
    D2D1_GRADIENT_STOP dgs[3] = {
        { 0.0f, rgba(164, 212, 250, 0.0f) },
        { 0.5f, active ? (is_warm ? rgba(246, 216, 178, 0.36f) : rgba(164, 222, 255, 0.36f)) : rgba(164, 210, 248, 0.11f) },
        { 1.0f, rgba(164, 212, 250, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> dsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> dbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(dgs, 3, &dsc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ rc.left + 16.0f, rc.top + 73.0f }, { rc.right - 16.0f, rc.top + 73.0f }), dsc.Get(), &dbr))) {
        dc->DrawLine({ rc.left + 16.0f, rc.top + 73.0f }, { rc.right - 16.0f, rc.top + 73.0f }, dbr.Get(), active ? 1.1f : 0.65f);
    }

    if (active) {
        D2D1_COLOR_F jc = is_warm ? rgba(248, 220, 182, 0.96f) : rgba(148, 224, 255, 0.96f);
        dc->FillEllipse(D2D1::Ellipse({ rc.right - 16.0f, rc.top + 15.0f }, 3.8f, 3.8f),
                        solid(dc, D2D1::ColorF(jc.r, jc.g, jc.b, 0.22f)).Get());
        dc->FillEllipse(D2D1::Ellipse({ rc.right - 16.0f, rc.top + 15.0f }, 1.8f, 1.8f), solid(dc, jc).Get());
    }

    gpu.draw_tracked_text(title, f.serif_nav.Get(),
                          D2D1::RectF(rc.left + 16.0f, rc.top + 80.0f, rc.right - 14.0f, rc.top + 101.0f),
                          solid(dc, active ? rgba(250, 253, 255) : rgba(214, 232, 248, 0.86f)).Get(), 0.04f);
    gpu.draw_tracked_text(desc, f.body_micro.Get(),
                          D2D1::RectF(rc.left + 16.0f, rc.top + 102.5f, rc.right - 14.0f, rc.bottom - 8.0f),
                          solid(dc, rgba(142, 178, 212, active ? 0.82f : 0.66f)).Get());
}

void StudioChrome::open_settings_modal(StudioState& st, int tab) {
    st.ov.account_popover_open = false;
    st.ov.settings_open = true;
    st.ov.settings_tab = std::clamp(tab, 0, 6);
    st.ov.settings_scroll = 0.0f;
    st.ov.settings_scroll_target = 0.0f;
    st.ov.editing_profile_key.clear();
}

void StudioChrome::render_settings_modal(GpuRenderer& gpu, StudioState& st, float W, float H, float t) {
    if (st.ov.settings_anim <= 0.01f) return;
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();
    const float a = st.ov.settings_anim;

    // 1. Deep Obsidian Optical Vignette Scrim (preserves star-ocean depth at perimeter)
    dc->FillRectangle(D2D1::RectF(0.0f, 0.0f, W, H), solid(dc, rgba(1, 4, 11, 0.68f * a)).Get());
    if (st.ov.settings_open) {
        add_hit(st, D2D1::RectF(0.0f, 0.0f, W, H), HitKind::SettingsBackdrop);
    }

    const float mw = std::clamp(W * 0.78f, 890.0f, 1068.0f);
    const float mh = std::clamp(H * 0.84f, 590.0f, 728.0f);
    const float mx = (W - mw) * 0.5f;
    const float my = (H - mh) * 0.5f + (1.0f - a) * 14.0f;
    D2D1_RECT_F mrc = D2D1::RectF(mx, my, mx + mw, my + mh);

    D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
        mrc, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::Matrix3x2F::Identity(), a);
    dc->PushLayer(lp, nullptr);

    add_hit(st, mrc, HitKind::SettingsModalBody);
    // Translucent smoked-sapphire optical glass (live Kawase-blurred HLSL star-ocean refracts softly behind!)
    gpu.draw_optical_glass_card(mrc, 18.0f, 0.86f, 0.80f, 0.30f, false, true);
    draw_horiz_fade_line(dc, mrc.left + 48.0f, mrc.right - 48.0f, mrc.top + 0.6f, rgba(206, 236, 255, 0.44f), 0.9f);

    const float rail_w = 248.0f;
    const float rail_r = mrc.left + rail_w;

    // Left Navigation Rail Whisper Obsidian Backing + Vertical Zero-End Feathered Hairline
    D2D1_RECT_F rail_bg = D2D1::RectF(mrc.left + 1.0f, mrc.top + 1.0f, rail_r, mrc.bottom - 1.0f);
    dc->FillRoundedRectangle(D2D1::RoundedRect(rail_bg, 17.0f, 17.0f), solid(dc, rgba(1, 5, 13, 0.44f)).Get());
    auto vhair = make_vgrad(dc, mrc.top + 18.0f, mrc.bottom - 18.0f,
                            rgba(164, 214, 252, 0.0f), rgba(176, 222, 255, 0.16f), rgba(164, 214, 252, 0.0f));
    dc->DrawLine({ rail_r, mrc.top + 18.0f }, { rail_r, mrc.bottom - 18.0f }, vhair.Get(), 0.8f);

    // Brand Crest in Left Rail
    float ly = mrc.top + 20.0f;
    draw_brand_emblem(dc, mrc.left + 29.0f, ly + 11.0f, 8.8f, st.view_mode, 0.96f);
    auto pearl = make_vgrad(dc, ly, ly + 22.0f, rgba(255, 255, 255), rgba(230, 244, 255), rgba(182, 216, 244));
    gpu.draw_tracked_text(L"司天仪枢台", f.serif_brand.Get(),
                          D2D1::RectF(mrc.left + 45.0f, ly, rail_r - 14.0f, ly + 24.0f),
                          pearl.Get(), 0.18f, DWRITE_TEXT_ALIGNMENT_LEADING, true);
    gpu.draw_tracked_text(L"STAR-ARC OBSERVATORY", f.engrave_sm.Get(),
                          D2D1::RectF(mrc.left + 46.0f, ly + 22.5f, rail_r - 12.0f, ly + 36.0f),
                          solid(dc, rgba(148, 188, 224, 0.44f)).Get(), 0.15f);
    ly += 46.0f;

    // Live Search Lens (DirectWrite + IME + Precision Vector Search Icon)
    D2D1_RECT_F sbox = D2D1::RectF(mrc.left + 15.0f, ly, rail_r - 15.0f, ly + 33.0f);
    st.ov.settings_search_rect = sbox;
    bool sfoc = (st.focus == StudioState::FocusTarget::SettingsSearch);
    bool shov = pt_in_rect(st.cursor_x, st.cursor_y, sbox);
    dc->FillRoundedRectangle(D2D1::RoundedRect(sbox, 8.5f, 8.5f),
                             solid(dc, sfoc ? rgba(82, 166, 240, 0.10f) : rgba(2, 7, 17, 0.54f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(sbox, 8.5f, 8.5f),
                             solid(dc, sfoc ? rgba(172, 224, 255, 0.48f)
                                            : (shov ? rgba(164, 210, 248, 0.24f) : rgba(154, 198, 236, 0.12f))).Get(), 0.68f);
    uivec::draw_icon(dc, fac, UiIcon::Search, sbox.left + 15.5f, (sbox.top + sbox.bottom) * 0.5f, 12.5f,
                     sfoc ? rgba(196, 234, 255, 0.92f) : rgba(148, 188, 224, 0.64f), 1.15f);

    std::wstring sq = st.ov.settings_search + (sfoc ? st.ime_comp : L"");
    if (sq.empty()) {
        gpu.draw_tracked_text(L"搜索设置、配额或门禁…", f.body_micro.Get(),
                              D2D1::RectF(sbox.left + 29.0f, sbox.top + 8.0f, sbox.right - 10.0f, sbox.bottom),
                              solid(dc, rgba(138, 174, 208, 0.48f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    } else {
        gpu.draw_tracked_text(sq, f.body_micro.Get(),
                              D2D1::RectF(sbox.left + 29.0f, sbox.top + 8.0f, sbox.right - 26.0f, sbox.bottom),
                              solid(dc, rgba(246, 250, 255, 0.96f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        D2D1_RECT_F clr = D2D1::RectF(sbox.right - 24.0f, sbox.top + 4.0f, sbox.right - 4.0f, sbox.bottom - 4.0f);
        uivec::draw_icon(dc, fac, UiIcon::Close, (clr.left + clr.right) * 0.5f, (clr.top + clr.bottom) * 0.5f,
                         9.5f, rgba(186, 218, 246, 0.80f), 1.15f);
        add_hit(st, clr, HitKind::SettingsSearchClear);
    }
    if (sfoc && std::fmod(t, 1.05f) < 0.58f) {
        float cw = gpu.measure_tracked_width(sq, f.body_micro.Get());
        float cx = std::min(sbox.right - 26.0f, sbox.left + 29.0f + cw + 1.5f);
        dc->DrawLine({ cx, sbox.top + 8.0f }, { cx, sbox.bottom - 8.0f }, solid(dc, rgba(244, 214, 182, 0.92f)).Get(), 1.15f);
    }
    add_hit(st, D2D1::RectF(sbox.left, sbox.top, sbox.right - (sq.empty() ? 0.0f : 26.0f), sbox.bottom),
            HitKind::SettingsSearchBox, "", 0, true);
    ly += 45.0f;

    // 7 Categorized Navigation Tabs (Frameless Fitts-Law Light-Bar Highlight + Precision Vector Icons)
    struct NavDef { int group_head; const wchar_t* group_lbl; UiIcon icon; const wchar_t* title; bool warm; };
    const NavDef navs[7] = {
        { 1, L"星籍与配额",   UiIcon::Accounts, L"三端账号与额度", false },
        { 0, L"",             UiIcon::Profile,  L"个人星籍名片",   true  },
        { 1, L"视界与交互",   UiIcon::Layout,   L"通用与视界布局", false },
        { 0, L"",             UiIcon::Command,  L"发令框与快捷键", false },
        { 1, L"微内核与门禁", UiIcon::Shield,   L"风险确认与红线", true  },
        { 0, L"",             UiIcon::Relay,    L"潮汐接棒与门禁", false },
        { 0, L"",             UiIcon::Gateway,  L"灵汐伴侣与网关", false }
    };
    for (int i = 0; i < 7; ++i) {
        if (navs[i].group_head) {
            if (i > 0) ly += 9.0f;
            gpu.draw_tracked_text(navs[i].group_lbl, f.serif_micro.Get(),
                                  D2D1::RectF(mrc.left + 20.0f, ly, rail_r - 16.0f, ly + 16.0f),
                                  solid(dc, rgba(136, 172, 208, 0.48f)).Get(), 0.16f);
            ly += 19.0f;
        }
        D2D1_RECT_F nrc = D2D1::RectF(mrc.left + 12.0f, ly, rail_r - 12.0f, ly + 35.0f);
        bool act = st.ov.settings_search.empty() && (st.ov.settings_tab == i);
        bool hov = pt_in_rect(st.cursor_x, st.cursor_y, nrc);
        if (act) {
            D2D1_ROUNDED_RECT nrr = D2D1::RoundedRect(nrc, 8.5f, 8.5f);
            D2D1_COLOR_F tw = navs[i].warm ? rgba(244, 214, 180, 0.10f) : rgba(124, 198, 255, 0.12f);
            dc->FillRoundedRectangle(nrr, make_vgrad(dc, nrc.top, nrc.bottom, tw,
                                                     D2D1::ColorF(tw.r, tw.g, tw.b, 0.03f),
                                                     D2D1::ColorF(tw.r, tw.g, tw.b, 0.02f)).Get());
            draw_horiz_fade_line(dc, nrc.left + 12.0f, nrc.right - 12.0f, nrc.top + 0.5f,
                                 navs[i].warm ? rgba(248, 222, 186, 0.28f) : rgba(186, 228, 255, 0.28f), 0.7f);
            D2D1_ROUNDED_RECT bar = D2D1::RoundedRect(
                D2D1::RectF(nrc.left + 1.2f, nrc.top + 8.5f, nrc.left + 3.1f, nrc.bottom - 8.5f), 1.0f, 1.0f);
            dc->FillRoundedRectangle(bar, solid(dc, navs[i].warm ? rgba(248, 220, 184, 0.96f) : rgba(154, 222, 255, 0.96f)).Get());
        } else if (hov) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(nrc, 8.5f, 8.5f), solid(dc, rgba(148, 208, 252, 0.055f)).Get());
        }
        D2D1_COLOR_F ic_col = act ? (navs[i].warm ? rgba(248, 222, 188, 0.98f) : rgba(172, 228, 255, 0.98f))
                                  : (hov ? rgba(214, 234, 252, 0.88f) : rgba(146, 186, 222, 0.62f));
        uivec::draw_icon(dc, fac, navs[i].icon, nrc.left + 18.5f, (nrc.top + nrc.bottom) * 0.5f, 14.2f, ic_col, 1.18f);
        gpu.draw_tracked_text(navs[i].title, act ? f.serif_ws.Get() : f.serif_small.Get(),
                              D2D1::RectF(nrc.left + 36.0f, nrc.top + 8.0f, nrc.right - 8.0f, nrc.bottom),
                              solid(dc, (act || hov) ? rgba(248, 252, 255) : rgba(188, 214, 238, 0.78f)).Get(), 0.03f);
        add_hit(st, nrc, HitKind::SettingsNavTab, "", i);
        ly += 37.0f;
    }

    // Left Rail Bottom Director Identity Seal
    D2D1_RECT_F seal_rc = D2D1::RectF(mrc.left + 12.0f, mrc.bottom - 62.0f, rail_r - 12.0f, mrc.bottom - 12.0f);
    draw_horiz_fade_line(dc, mrc.left + 18.0f, rail_r - 18.0f, seal_rc.top - 6.0f, rgba(164, 210, 246, 0.16f), 0.75f);
    bool seal_hov = pt_in_rect(st.cursor_x, st.cursor_y, seal_rc);
    if (seal_hov) dc->FillRoundedRectangle(D2D1::RoundedRect(seal_rc, 10.0f, 10.0f), solid(dc, rgba(132, 204, 255, 0.065f)).Get());

    ID2D1Bitmap1* av_bmp = nullptr;
    for (const auto& ac : st.ov.accounts) {
        if (ac.platform == "AGY" && !ac.avatar_path.empty()) { av_bmp = load_wic_bitmap(ac.avatar_path, dc); if (av_bmp) break; }
    }
    uivec::draw_account_avatar(gpu, av_bmp, st.ov.director_name, "AGY",
                               seal_rc.left + 20.0f, (seal_rc.top + seal_rc.bottom) * 0.5f, 14.2f, true, false);

    gpu.draw_tracked_text(utf8_w(st.ov.director_name), f.serif_ws.Get(),
                          D2D1::RectF(seal_rc.left + 42.0f, seal_rc.top + 6.5f, seal_rc.right - 24.0f, seal_rc.top + 25.0f),
                          solid(dc, rgba(246, 250, 255, 0.96f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    gpu.draw_tracked_text(utf8_w(st.ov.director_email), f.mono_xs.Get(),
                          D2D1::RectF(seal_rc.left + 42.0f, seal_rc.top + 26.5f, seal_rc.right - 10.0f, seal_rc.bottom - 3.0f),
                          solid(dc, rgba(142, 178, 212, 0.66f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    uivec::draw_icon(dc, fac, UiIcon::ExternalArrow, seal_rc.right - 13.0f, seal_rc.top + 15.0f, 10.0f,
                     seal_hov ? rgba(232, 244, 255, 0.92f) : rgba(154, 196, 232, 0.56f), 1.1f);
    add_hit(st, seal_rc, HitKind::SettingsNavTab, "", 1);

    // Subtle Rotating Celestial Astrolabe Watermark
    {
        float wcx = mrc.right - 118.0f, wcy = mrc.top + 62.0f;
        dc->DrawEllipse(D2D1::Ellipse({ wcx, wcy }, 76.0f, 76.0f), solid(dc, rgba(154, 206, 248, 0.048f)).Get(), 0.65f);
        dc->DrawEllipse(D2D1::Ellipse({ wcx, wcy }, 46.0f, 46.0f), solid(dc, rgba(244, 214, 182, 0.042f)).Get(), 0.62f);
        for (int k = 0; k < 12; ++k) {
            float ang = t * 0.08f + (k / 12.0f) * 6.2831853f;
            dc->DrawLine({ wcx + std::cos(ang) * 70.0f, wcy + std::sin(ang) * 70.0f },
                         { wcx + std::cos(ang) * 76.0f, wcy + std::sin(ang) * 76.0f },
                         solid(dc, rgba(186, 226, 255, 0.07f)).Get(), 0.62f);
        }
    }

    // Close Button (Precision Vector ×)
    D2D1_RECT_F cls_rc = D2D1::RectF(mrc.right - 46.0f, mrc.top + 14.0f, mrc.right - 14.0f, mrc.top + 44.0f);
    bool ch = pt_in_rect(st.cursor_x, st.cursor_y, cls_rc);
    if (ch) dc->FillRoundedRectangle(D2D1::RoundedRect(cls_rc, 8.0f, 8.0f), solid(dc, rgba(240, 152, 138, 0.14f)).Get());
    uivec::draw_icon(dc, fac, UiIcon::Close, (cls_rc.left + cls_rc.right) * 0.5f, (cls_rc.top + cls_rc.bottom) * 0.5f,
                     13.0f, ch ? rgba(255, 224, 216, 0.98f) : rgba(168, 206, 238, 0.68f), 1.20f);
    add_hit(st, cls_rc, HitKind::SettingsClose);

    // Right Scrollable Page Viewport
    D2D1_RECT_F body_rc = D2D1::RectF(rail_r + 30.0f, mrc.top + 24.0f, mrc.right - 28.0f, mrc.bottom - 18.0f);
    dc->PushAxisAlignedClip(body_rc, D2D1_ANTIALIAS_MODE_ALIASED);

    float py = body_rc.top - st.ov.settings_scroll;
    const float py0 = py;
    render_settings_page_content(gpu, st, body_rc, py, t);

    float view_h = std::max(1.0f, body_rc.bottom - body_rc.top);
    float total_h = (py - py0) + 18.0f;
    st.ov.settings_max_scroll = std::max(0.0f, total_h - view_h);
    st.ov.settings_scroll = std::clamp(st.ov.settings_scroll, 0.0f, st.ov.settings_max_scroll);

    if (st.ov.settings_max_scroll > 4.0f) {
        float tr_h = view_h - 12.0f;
        float th_h = std::max(34.0f, tr_h * (view_h / std::max(view_h, total_h)));
        float th_y = body_rc.top + 6.0f + (st.ov.settings_scroll / st.ov.settings_max_scroll) * (tr_h - th_h);
        dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(mrc.right - 8.0f, th_y, mrc.right - 5.5f, th_y + th_h), 1.25f, 1.25f),
                                 solid(dc, rgba(168, 218, 255, 0.28f)).Get());
    }

    dc->PopAxisAlignedClip();
    dc->PopLayer();
}

} // namespace shuji
