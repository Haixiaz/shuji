// Haute-Horlogerie Precision Geometric Vector UI Icons & Etched Crystal Badges (shuji-studio.exe v1.0.0)
#include "ui_vector_icons.hpp"
#include "ui_draw_util.hpp"
#include "vendor_icons.hpp"
#include <algorithm>
#include <cmath>

namespace shuji::uivec {

using namespace uidraw;

void draw_icon(ID2D1DeviceContext2* dc, ID2D1Factory3* fac, UiIcon icon,
               float cx, float cy, float size, D2D1_COLOR_F col, float stroke_w, bool filled_state)
{
    if (!dc) return;
    auto br = solid(dc, col);
    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> round_st;
    if (fac) {
        D2D1_STROKE_STYLE_PROPERTIES ssp = D2D1::StrokeStyleProperties(
            D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_CAP_STYLE_ROUND, D2D1_LINE_JOIN_ROUND);
        fac->CreateStrokeStyle(ssp, nullptr, 0, &round_st);
    }
    const float r = size * 0.44f;

    switch (icon) {
    case UiIcon::Gear: {
        float ri = r * 0.36f, rm = r * 0.72f, ro = r * 0.98f;
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, rm, rm), br.Get(), stroke_w);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, ri, ri), br.Get(), stroke_w * 0.92f);
        for (int i = 0; i < 6; ++i) {
            float a = i * 1.04719755f;
            dc->DrawLine({ cx + std::cos(a) * rm, cy + std::sin(a) * rm },
                         { cx + std::cos(a) * ro, cy + std::sin(a) * ro }, br.Get(), stroke_w * 1.15f, round_st.Get());
        }
        break;
    }
    case UiIcon::Pin: {
        D2D1::Matrix3x2F prev;
        dc->GetTransform(&prev);
        if (!filled_state) dc->SetTransform(D2D1::Matrix3x2F::Rotation(32.0f, { cx, cy }) * prev);
        dc->DrawLine({ cx - r * 0.52f, cy - r * 0.72f }, { cx + r * 0.52f, cy - r * 0.72f }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx - r * 0.34f, cy - r * 0.72f }, { cx - r * 0.48f, cy + r * 0.08f }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx + r * 0.34f, cy - r * 0.72f }, { cx + r * 0.48f, cy + r * 0.08f }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx - r * 0.64f, cy + r * 0.08f }, { cx + r * 0.64f, cy + r * 0.08f }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx, cy + r * 0.08f }, { cx, cy + r * 0.92f }, br.Get(), stroke_w, round_st.Get());
        if (filled_state) {
            dc->FillRectangle(D2D1::RectF(cx - r * 0.32f, cy - r * 0.68f, cx + r * 0.32f, cy + r * 0.06f),
                              solid(dc, D2D1::ColorF(col.r, col.g, col.b, col.a * 0.28f)).Get());
        }
        dc->SetTransform(prev);
        break;
    }
    case UiIcon::ChevronsUpDown: {
        float w = r * 0.46f, dy = r * 0.56f, ch = r * 0.30f;
        dc->DrawLine({ cx - w, cy - dy + ch }, { cx, cy - dy - ch }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx, cy - dy - ch }, { cx + w, cy - dy + ch }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx - w, cy + dy - ch }, { cx, cy + dy + ch }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx, cy + dy + ch }, { cx + w, cy + dy - ch }, br.Get(), stroke_w, round_st.Get());
        break;
    }
    case UiIcon::Refresh: {
        if (!fac) break;
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
        if (SUCCEEDED(fac->CreatePathGeometry(&geo))) {
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> sk;
            if (SUCCEEDED(geo->Open(&sk))) {
                float rr = r * 0.82f;
                float a0 = -0.75f, a1 = 4.55f;
                sk->BeginFigure({ cx + rr * std::cos(a0), cy + rr * std::sin(a0) }, D2D1_FIGURE_BEGIN_HOLLOW);
                sk->AddArc(D2D1::ArcSegment({ cx + rr * std::cos(a1), cy + rr * std::sin(a1) },
                           { rr, rr }, 0.0f, D2D1_SWEEP_DIRECTION_CLOCKWISE, D2D1_ARC_SIZE_LARGE));
                sk->EndFigure(D2D1_FIGURE_END_OPEN);
                sk->Close();
                dc->DrawGeometry(geo.Get(), br.Get(), stroke_w, round_st.Get());
                float ax = cx + rr * std::cos(a0), ay = cy + rr * std::sin(a0);
                dc->DrawLine({ ax - 3.2f, ay - 0.5f }, { ax + 0.4f, ay + 0.4f }, br.Get(), stroke_w, round_st.Get());
                dc->DrawLine({ ax + 0.4f, ay - 3.4f }, { ax + 0.4f, ay + 0.4f }, br.Get(), stroke_w, round_st.Get());
            }
        }
        break;
    }
    case UiIcon::Plus: {
        float arm = r * 0.78f;
        dc->DrawLine({ cx - arm, cy }, { cx + arm, cy }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx, cy - arm }, { cx, cy + arm }, br.Get(), stroke_w, round_st.Get());
        break;
    }
    case UiIcon::TideHorizon: {
        if (fac) {
            Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
            if (SUCCEEDED(fac->CreatePathGeometry(&geo))) {
                Microsoft::WRL::ComPtr<ID2D1GeometrySink> sk;
                if (SUCCEEDED(geo->Open(&sk))) {
                    sk->BeginFigure({ cx - r, cy + r * 0.36f }, D2D1_FIGURE_BEGIN_HOLLOW);
                    sk->AddQuadraticBezier(D2D1::QuadraticBezierSegment({ cx, cy - r * 0.24f }, { cx + r, cy + r * 0.36f }));
                    sk->EndFigure(D2D1_FIGURE_END_OPEN);
                    sk->Close();
                    dc->DrawGeometry(geo.Get(), br.Get(), stroke_w, round_st.Get());
                }
            }
        }
        dc->FillEllipse(D2D1::Ellipse({ cx, cy - r * 0.46f }, 1.55f, 1.55f), br.Get());
        dc->DrawLine({ cx - r * 0.62f, cy + r * 0.72f }, { cx + r * 0.62f, cy + r * 0.72f },
                     solid(dc, D2D1::ColorF(col.r, col.g, col.b, col.a * 0.48f)).Get(), stroke_w * 0.85f, round_st.Get());
        break;
    }
    case UiIcon::Accounts: {
        D2D1::Matrix3x2F prev;
        dc->GetTransform(&prev);
        dc->SetTransform(D2D1::Matrix3x2F::Rotation(-22.0f, { cx, cy }) * prev);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, r * 0.96f, r * 0.46f), br.Get(), stroke_w * 0.95f);
        dc->SetTransform(prev);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, r * 0.56f, r * 0.56f), br.Get(), stroke_w * 0.92f);
        dc->FillEllipse(D2D1::Ellipse({ cx, cy }, 1.4f, 1.4f), br.Get());
        break;
    }
    case UiIcon::Profile: {
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy - r * 0.32f }, r * 0.38f, r * 0.38f), br.Get(), stroke_w);
        if (fac) {
            Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
            if (SUCCEEDED(fac->CreatePathGeometry(&geo))) {
                Microsoft::WRL::ComPtr<ID2D1GeometrySink> sk;
                if (SUCCEEDED(geo->Open(&sk))) {
                    sk->BeginFigure({ cx - r * 0.76f, cy + r * 0.82f }, D2D1_FIGURE_BEGIN_HOLLOW);
                    sk->AddQuadraticBezier(D2D1::QuadraticBezierSegment({ cx, cy + r * 0.12f }, { cx + r * 0.76f, cy + r * 0.82f }));
                    sk->EndFigure(D2D1_FIGURE_END_OPEN);
                    sk->Close();
                    dc->DrawGeometry(geo.Get(), br.Get(), stroke_w, round_st.Get());
                }
            }
        }
        break;
    }
    case UiIcon::Layout: {
        D2D1_RECT_F b = D2D1::RectF(cx - r * 0.88f, cy - r * 0.72f, cx + r * 0.88f, cy + r * 0.72f);
        dc->DrawRoundedRectangle(D2D1::RoundedRect(b, 2.4f, 2.4f), br.Get(), stroke_w);
        dc->DrawLine({ b.left + (b.right - b.left) * 0.33f, b.top + 0.5f },
                     { b.left + (b.right - b.left) * 0.33f, b.bottom - 0.5f }, br.Get(), stroke_w * 0.9f);
        dc->DrawLine({ b.left + (b.right - b.left) * 0.33f, cy }, { b.right - 0.5f, cy }, br.Get(), stroke_w * 0.85f);
        break;
    }
    case UiIcon::Command: {
        D2D1_RECT_F b = D2D1::RectF(cx - r * 0.88f, cy - r * 0.70f, cx + r * 0.88f, cy + r * 0.70f);
        dc->DrawRoundedRectangle(D2D1::RoundedRect(b, 2.5f, 2.5f), br.Get(), stroke_w);
        dc->DrawLine({ cx - r * 0.44f, cy - r * 0.24f }, { cx - r * 0.12f, cy + 0.04f }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx - r * 0.12f, cy + 0.04f }, { cx - r * 0.44f, cy + r * 0.30f }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx + r * 0.06f, cy + r * 0.30f }, { cx + r * 0.46f, cy + r * 0.30f }, br.Get(), stroke_w, round_st.Get());
        break;
    }
    case UiIcon::Shield: {
        if (fac) {
            Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
            if (SUCCEEDED(fac->CreatePathGeometry(&geo))) {
                Microsoft::WRL::ComPtr<ID2D1GeometrySink> sk;
                if (SUCCEEDED(geo->Open(&sk))) {
                    sk->BeginFigure({ cx, cy - r * 0.90f }, D2D1_FIGURE_BEGIN_HOLLOW);
                    sk->AddLine({ cx + r * 0.76f, cy - r * 0.54f });
                    sk->AddQuadraticBezier(D2D1::QuadraticBezierSegment({ cx + r * 0.74f, cy + r * 0.42f }, { cx, cy + r * 0.92f }));
                    sk->AddQuadraticBezier(D2D1::QuadraticBezierSegment({ cx - r * 0.74f, cy + r * 0.42f }, { cx - r * 0.76f, cy - r * 0.54f }));
                    sk->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sk->Close();
                    dc->DrawGeometry(geo.Get(), br.Get(), stroke_w, round_st.Get());
                }
            }
        }
        dc->DrawLine({ cx, cy - r * 0.36f }, { cx, cy + r * 0.38f },
                     solid(dc, D2D1::ColorF(col.r, col.g, col.b, col.a * 0.65f)).Get(), stroke_w * 0.85f, round_st.Get());
        break;
    }
    case UiIcon::Relay: {
        float w = r * 0.78f, dy = r * 0.36f;
        dc->DrawLine({ cx - w, cy - dy }, { cx + w, cy - dy }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx + w - 2.6f, cy - dy - 2.4f }, { cx + w, cy - dy }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx + w - 2.6f, cy - dy + 2.4f }, { cx + w, cy - dy }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx + w, cy + dy }, { cx - w, cy + dy }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx - w + 2.6f, cy + dy - 2.4f }, { cx - w, cy + dy }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx - w + 2.6f, cy + dy + 2.4f }, { cx - w, cy + dy }, br.Get(), stroke_w, round_st.Get());
        break;
    }
    case UiIcon::Gateway: {
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, r * 0.88f, r * 0.88f),
                        solid(dc, D2D1::ColorF(col.r, col.g, col.b, col.a * 0.50f)).Get(), stroke_w * 0.88f);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, r * 0.48f, r * 0.48f), br.Get(), stroke_w);
        dc->FillEllipse(D2D1::Ellipse({ cx, cy }, 1.6f, 1.6f), br.Get());
        break;
    }
    case UiIcon::Search: {
        float lr = r * 0.62f;
        float lcx = cx - r * 0.16f, lcy = cy - r * 0.16f;
        dc->DrawEllipse(D2D1::Ellipse({ lcx, lcy }, lr, lr), br.Get(), stroke_w);
        dc->DrawLine({ lcx + lr * 0.72f, lcy + lr * 0.72f }, { cx + r * 0.82f, cy + r * 0.82f }, br.Get(), stroke_w * 1.1f, round_st.Get());
        break;
    }
    case UiIcon::Edit: {
        if (fac) {
            Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
            if (SUCCEEDED(fac->CreatePathGeometry(&geo))) {
                Microsoft::WRL::ComPtr<ID2D1GeometrySink> sk;
                if (SUCCEEDED(geo->Open(&sk))) {
                    sk->BeginFigure({ cx - r * 0.62f, cy + r * 0.62f }, D2D1_FIGURE_BEGIN_HOLLOW);
                    sk->AddLine({ cx - r * 0.50f, cy + r * 0.16f });
                    sk->AddLine({ cx + r * 0.34f, cy - r * 0.68f });
                    sk->AddLine({ cx + r * 0.68f, cy - r * 0.34f });
                    sk->AddLine({ cx - r * 0.16f, cy + r * 0.50f });
                    sk->EndFigure(D2D1_FIGURE_END_CLOSED);
                    sk->Close();
                    dc->DrawGeometry(geo.Get(), br.Get(), stroke_w * 0.96f, round_st.Get());
                }
            }
        }
        dc->DrawLine({ cx - r * 0.66f, cy + r * 0.86f }, { cx + r * 0.66f, cy + r * 0.86f },
                     solid(dc, D2D1::ColorF(col.r, col.g, col.b, col.a * 0.42f)).Get(), stroke_w * 0.82f, round_st.Get());
        break;
    }
    case UiIcon::Check: {
        dc->DrawLine({ cx - r * 0.68f, cy + r * 0.04f }, { cx - r * 0.16f, cy + r * 0.56f }, br.Get(), stroke_w * 1.15f, round_st.Get());
        dc->DrawLine({ cx - r * 0.16f, cy + r * 0.56f }, { cx + r * 0.74f, cy - r * 0.48f }, br.Get(), stroke_w * 1.15f, round_st.Get());
        break;
    }
    case UiIcon::Close: {
        float a = r * 0.62f;
        dc->DrawLine({ cx - a, cy - a }, { cx + a, cy + a }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx + a, cy - a }, { cx - a, cy + a }, br.Get(), stroke_w, round_st.Get());
        break;
    }
    case UiIcon::Spark: {
        if (!fac) break;
        Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
        if (SUCCEEDED(fac->CreatePathGeometry(&geo))) {
            Microsoft::WRL::ComPtr<ID2D1GeometrySink> sk;
            if (SUCCEEDED(geo->Open(&sk))) {
                float ir = r * 0.20f;
                sk->BeginFigure({ cx, cy - r }, D2D1_FIGURE_BEGIN_FILLED);
                D2D1_POINT_2F pts[7] = {
                    { cx + ir, cy - ir }, { cx + r, cy }, { cx + ir, cy + ir },
                    { cx, cy + r }, { cx - ir, cy + ir }, { cx - r, cy }, { cx - ir, cy - ir }
                };
                sk->AddLines(pts, 7);
                sk->EndFigure(D2D1_FIGURE_END_CLOSED);
                sk->Close();
                dc->FillGeometry(geo.Get(), br.Get());
            }
        }
        break;
    }
    case UiIcon::ExternalArrow: {
        float a = r * 0.56f;
        dc->DrawLine({ cx - a, cy + a }, { cx + a, cy - a }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx - a * 0.15f, cy - a }, { cx + a, cy - a }, br.Get(), stroke_w, round_st.Get());
        dc->DrawLine({ cx + a, cy - a }, { cx + a, cy + a * 0.15f }, br.Get(), stroke_w, round_st.Get());
        break;
    }
    }
}

float draw_etched_tag(GpuRenderer& gpu, float x, float cy, const std::string& label,
                      const std::string& theme, float max_w)
{
    if (label.empty()) return x;
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    std::wstring wl = utf8_w(label);
    float tw = std::min(max_w, gpu.measure_tracked_width(wl, f.serif_micro.Get(), 0.03f) + 12.0f);
    D2D1_RECT_F rc = D2D1::RectF(x, cy - 8.5f, x + tw, cy + 8.5f);

    D2D1_COLOR_F fill_c, rim_top, rim_bot, txt_c;
    if (theme == "Codex" || theme == "warm") {
        fill_c  = rgba(244, 210, 166, 0.075f);
        rim_top = rgba(248, 222, 186, 0.34f);
        rim_bot = rgba(244, 206, 158, 0.10f);
        txt_c   = rgba(246, 222, 188, 0.94f);
    } else if (theme == "DSH" || theme == "jade") {
        fill_c  = rgba(102, 226, 194, 0.075f);
        rim_top = rgba(142, 238, 212, 0.32f);
        rim_bot = rgba(96, 214, 182, 0.10f);
        txt_c   = rgba(162, 238, 216, 0.94f);
    } else {
        fill_c  = rgba(126, 198, 255, 0.078f);
        rim_top = rgba(178, 226, 255, 0.32f);
        rim_bot = rgba(126, 192, 246, 0.10f);
        txt_c   = rgba(202, 232, 255, 0.94f);
    }

    D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(rc, 4.2f, 4.2f);
    dc->FillRoundedRectangle(rr, solid(dc, fill_c).Get());

    D2D1_GRADIENT_STOP gs[2] = { { 0.0f, rim_top }, { 1.0f, rim_bot } };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> rbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 2, &sc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ rc.left, rc.top }, { rc.left, rc.bottom }), sc.Get(), &rbr))) {
        dc->DrawRoundedRectangle(rr, rbr.Get(), 0.68f);
    }

    gpu.draw_tracked_text(wl, f.serif_micro.Get(),
                          D2D1::RectF(rc.left + 4.0f, rc.top + 1.0f, rc.right - 4.0f, rc.bottom),
                          solid(dc, txt_c).Get(), 0.03f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
    return rc.right;
}

void draw_account_avatar(GpuRenderer& gpu, ID2D1Bitmap1* bmp, const std::string& name,
                         const std::string& platform, float cx, float cy, float r,
                         bool online, bool show_vendor_subbadge)
{
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    D2D1_ELLIPSE el = D2D1::Ellipse({ cx, cy }, r, r);

    if (bmp) {
        Microsoft::WRL::ComPtr<ID2D1EllipseGeometry> egeo;
        if (SUCCEEDED(gpu.d2d_factory()->CreateEllipseGeometry(el, &egeo))) {
            D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
                D2D1::RectF(cx - r, cy - r, cx + r, cy + r), egeo.Get(),
                D2D1_ANTIALIAS_MODE_PER_PRIMITIVE, D2D1::Matrix3x2F::Identity(), 1.0f);
            dc->PushLayer(lp, nullptr);
            dc->DrawBitmap(bmp, D2D1::RectF(cx - r, cy - r, cx + r, cy + r), 1.0f, D2D1_INTERPOLATION_MODE_HIGH_QUALITY_CUBIC);
            dc->PopLayer();
        }
    } else if (platform == "DSH") {
        // DeepSeek Abyssal-Sapphire Optical Crystal Disc + Sculpted Whale Emblem
        D2D1_GRADIENT_STOP gs[3] = {
            { 0.0f, rgba(22, 74, 126, 0.95f) },
            { 0.65f, rgba(8, 34, 68, 0.96f) },
            { 1.0f, rgba(3, 14, 32, 0.98f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> rb;
        if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
            SUCCEEDED(dc->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties({ cx - r * 0.25f, cy - r * 0.28f }, { 0, 0 }, r * 1.35f, r * 1.35f), sc.Get(), &rb))) {
            dc->FillEllipse(el, rb.Get());
        }
        icons::draw_vendor_astrolabe(dc, icons::VendorKind::Dsh, cx, cy + 0.5f, r * 1.38f, false, false, 0.98f);
    } else if (platform == "Codex") {
        // OpenAI Codex Authentic Warm Terracotta-Champagne Radial Jewel Monogram (matches Codex native HA identity)
        D2D1_GRADIENT_STOP gs[3] = {
            { 0.0f, rgba(216, 102, 42, 0.94f) },
            { 0.72f, rgba(158, 62, 20, 0.95f) },
            { 1.0f, rgba(92, 32, 12, 0.98f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> rb;
        if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
            SUCCEEDED(dc->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties({ cx - r * 0.24f, cy - r * 0.28f }, { 0, 0 }, r * 1.35f, r * 1.35f), sc.Get(), &rb))) {
            dc->FillEllipse(el, rb.Get());
        }
        std::string ini;
        for (char c : name) {
            if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) {
                ini.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
                if (ini.size() >= 2) break;
            }
        }
        if (ini.empty()) ini = "HA";
        gpu.draw_tracked_text(utf8_w(ini), f.engrave_sm.Get(),
                              D2D1::RectF(cx - r, cy - 6.2f, cx + r, cy + 7.5f),
                              solid(dc, rgba(255, 249, 242, 0.98f)).Get(), 0.05f, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else {
        // AGY Sapphire Crystal Monogram / Emblem fallback when no Google OAuth photo is cached
        D2D1_GRADIENT_STOP gs[2] = { { 0.0f, rgba(36, 98, 178, 0.94f) }, { 1.0f, rgba(10, 32, 68, 0.98f) } };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> lb;
        if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 2, &sc)) &&
            SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ cx, cy - r }, { cx, cy + r }), sc.Get(), &lb))) {
            dc->FillEllipse(el, lb.Get());
        }
        icons::draw_vendor_astrolabe(dc, icons::VendorKind::Agy, cx, cy, r * 1.32f, false, false, 0.96f);
    }

    // Directional top-lit subpixel metallic bezel (0.75 DIP)
    D2D1_GRADIENT_STOP bgs[2] = {
        { 0.0f, (platform == "Codex") ? rgba(252, 224, 190, 0.48f) : rgba(214, 238, 255, 0.44f) },
        { 1.0f, rgba(120, 168, 214, 0.12f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> bsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> bbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(bgs, 2, &bsc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ cx, cy - r }, { cx, cy + r }), bsc.Get(), &bbr))) {
        dc->DrawEllipse(el, bbr.Get(), 0.78f);
    }

    if (show_vendor_subbadge && bmp) {
        float bx = cx - r * 0.70f, by = cy + r * 0.68f;
        dc->FillEllipse(D2D1::Ellipse({ bx, by }, 5.6f, 5.6f), solid(dc, rgba(3, 8, 18, 0.94f)).Get());
        icons::draw_vendor_astrolabe(dc, icons::resolve_vendor(platform, platform), bx, by, 9.6f, platform == "Codex", false, 0.96f);
    }

    // Subtle jewel status beacon (bottom-right)
    float dx = cx + r * 0.70f, dy = cy + r * 0.70f;
    dc->FillEllipse(D2D1::Ellipse({ dx, dy }, 4.1f, 4.1f), solid(dc, rgba(2, 6, 15, 0.96f)).Get());
    dc->FillEllipse(D2D1::Ellipse({ dx, dy }, 2.75f, 2.75f),
                    solid(dc, online ? rgba(78, 226, 176, 0.98f) : rgba(238, 154, 134, 0.92f)).Get());
}

} // namespace shuji::uivec
