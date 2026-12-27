// Optical Primitives, 64-Slot WIC Cache & Frame-Rate-Independent Spring Animator (shuji-studio.exe v1.3.0)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_markdown.hpp"
#include "vendor_icons.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace shuji {

using namespace uidraw;

void StudioChrome::release_gpu_resources() {
    wic_cache_.clear();
    wic_factory_.Reset();
    icons::release_vendor_icon_cache();
    md::clear_markdown_cache();
}

ID2D1Bitmap1* StudioChrome::load_wic_bitmap(const std::string& utf8_path, ID2D1DeviceContext* dc) {
    if (utf8_path.empty() || !dc) return nullptr;
    std::wstring wpath = utf8_to_wide(utf8_path);
    auto it = wic_cache_.find(wpath);
    if (it != wic_cache_.end()) return it->second.Get();

    if (!std::filesystem::exists(wpath)) {
        wic_cache_[wpath] = nullptr;
        return nullptr;
    }
    if (!wic_factory_) {
        CoCreateInstance(CLSID_WICImagingFactory2, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic_factory_));
        if (!wic_factory_) {
            CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic_factory_));
        }
    }
    if (!wic_factory_) return nullptr;

    Microsoft::WRL::ComPtr<IWICBitmapDecoder> decoder;
    if (FAILED(wic_factory_->CreateDecoderFromFilename(wpath.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder))) {
        wic_cache_[wpath] = nullptr;
        return nullptr;
    }
    Microsoft::WRL::ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(decoder->GetFrame(0, &frame))) {
        wic_cache_[wpath] = nullptr;
        return nullptr;
    }
    UINT fw = 0, fh = 0;
    frame->GetSize(&fw, &fh);
    Microsoft::WRL::ComPtr<IWICBitmapSource> src_bmp = frame;
    if (fw > 1440 || fh > 1440) {
        double sc = 1440.0 / static_cast<double>(std::max(fw, fh));
        UINT nw = std::max<UINT>(1, static_cast<UINT>(std::round(fw * sc)));
        UINT nh = std::max<UINT>(1, static_cast<UINT>(std::round(fh * sc)));
        Microsoft::WRL::ComPtr<IWICBitmapScaler> scaler;
        if (SUCCEEDED(wic_factory_->CreateBitmapScaler(&scaler)) &&
            SUCCEEDED(scaler->Initialize(frame.Get(), nw, nh, WICBitmapInterpolationModeFant))) {
            src_bmp = scaler;
        }
    }
    Microsoft::WRL::ComPtr<IWICFormatConverter> conv;
    if (FAILED(wic_factory_->CreateFormatConverter(&conv))) return nullptr;
    if (FAILED(conv->Initialize(src_bmp.Get(), GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        wic_cache_[wpath] = nullptr;
        return nullptr;
    }

    Microsoft::WRL::ComPtr<ID2D1Bitmap1> bmp;
    D2D1_BITMAP_PROPERTIES1 props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED));
    if (FAILED(dc->CreateBitmapFromWicBitmap(conv.Get(), &props, &bmp))) {
        wic_cache_[wpath] = nullptr;
        return nullptr;
    }
    // 64-slot partial eviction (never clear() entire pool!)
    if (wic_cache_.size() >= 64) {
        wic_cache_.erase(wic_cache_.begin());
    }
    wic_cache_[wpath] = bmp;
    return bmp.Get();
}

void StudioChrome::add_hit(StudioState& st, D2D1_RECT_F r, HitKind kind, const std::string& sarg, int iarg, bool ibeam, bool ew) {
    st.hits.push_back({ r, kind, sarg, iarg, ibeam, ew });
}

void StudioChrome::tick(StudioState& st, float dt, float elapsed_s) {
    st.elapsed_s = elapsed_s;
    dt = std::clamp(dt, 0.001f, 0.05f);

    if (st.intro_active) {
        st.intro_elapsed += dt * st.intro_speed;
        if (st.intro_elapsed >= st.intro_duration) {
            st.intro_active = false;
            st.intro_elapsed = st.intro_duration;
            st.intro_speed = 1.0f;
            if (st.pending_onboarding && !st.onboarded && !st.conv_picker_open && !st.local_convs.empty()) {
                st.pending_onboarding = false;
                open_conv_picker_onboarding(st);
            }
        }
    }
    if (!st.drag_press_tid.empty() && st.dragging_thread_id.empty() && (elapsed_s - st.drag_press_s) >= 0.14f) {
        st.dragging_thread_id = st.drag_press_tid;
        st.drag_card_y = st.cursor_y - st.drag_grab_dy;
        st.left_open = true;
    }
    if (!st.dragging_thread_id.empty()) {
        if (st.cursor_y < 132.0f && st.cursor_y > 56.0f) {
            st.rail_scroll_target = std::max(0.0f, st.rail_scroll_target - dt * 280.0f);
        } else if (st.cursor_y > 680.0f) {
            st.rail_scroll_target = std::min(st.rail_max_scroll, st.rail_scroll_target + dt * 280.0f);
        }
    }
    auto spring_to = [&](float& v, float target, float stiffness, float eps = 0.001f) {
        float k = 1.0f - std::exp(-stiffness * dt);
        v += (target - v) * k;
        if (std::abs(v - target) < eps) v = target;
    };

    bool modal_open = st.lightbox_open || st.conv_picker_open || st.ov.settings_open;
    bool want_left = (st.left_open || st.rail_pinned || st.ov.account_popover_open) && !st.pure_canvas && !st.xray_on() && !modal_open;
    bool want_right = st.right_open && !st.pure_canvas && !st.xray_on() && !modal_open;
    spring_to(st.left_anim, want_left ? 1.0f : 0.0f, 16.5f);
    spring_to(st.right_anim, want_right ? 1.0f : 0.0f, 16.5f);
    spring_to(st.pure_anim, st.pure_canvas ? 1.0f : 0.0f, 10.5f);
    spring_to(st.xray_anim, st.xray_on() ? 1.0f : 0.0f, 17.0f);
    spring_to(st.top_anim, (st.top_engaged && !st.pure_canvas && !st.xray_on() && !modal_open) ? 1.0f : 0.0f, 16.0f);
    spring_to(st.sea_anim, (st.view_mode == kViewSea && !st.pure_canvas) ? 1.0f : 0.0f, 9.5f);
    spring_to(st.orbit_anim, (st.view_mode == kViewOrbit && !st.pure_canvas) ? 1.0f : 0.0f, 9.5f);
    spring_to(st.codex_anim, (st.view_mode == kViewCodex && !st.pure_canvas) ? 1.0f : 0.0f, 9.5f);
    spring_to(st.ov.kb.reader_anim, (st.view_mode == kViewCodex && st.ov.kb.reader_open && !st.pure_canvas) ? 1.0f : 0.0f, 12.5f);
    spring_to(st.ov.account_popover_anim, (st.ov.account_popover_open && !modal_open) ? 1.0f : 0.0f, 20.0f);
    spring_to(st.ov.settings_anim, st.ov.settings_open ? 1.0f : 0.0f, 19.0f);
    st.ov.settings_scroll_target = std::clamp(st.ov.settings_scroll_target, 0.0f, st.ov.settings_max_scroll);
    spring_to(st.ov.settings_scroll, st.ov.settings_scroll_target, 20.0f, 0.25f);

    st.msg_scroll_target = std::clamp(st.msg_scroll_target, 0.0f, st.msg_max_scroll);
    st.split_scroll_target = std::clamp(st.split_scroll_target, 0.0f, st.split_max_scroll);
    st.rail_scroll_target = std::clamp(st.rail_scroll_target, 0.0f, st.rail_max_scroll);
    st.lens_scroll_target = std::clamp(st.lens_scroll_target, 0.0f, st.lens_max_scroll);
    st.conv_picker_scroll_target = std::clamp(st.conv_picker_scroll_target, 0.0f, st.conv_picker_max_scroll);
    st.ov.v14.room_scroll_target = std::clamp(st.ov.v14.room_scroll_target, 0.0f, st.ov.v14.room_max_scroll);

    if (st.dragging_scrollbar_pane == 0) st.msg_scroll_target = st.msg_scroll;
    else spring_to(st.msg_scroll, st.msg_scroll_target, 18.0f, 0.25f);
    if (st.dragging_scrollbar_pane == 1) st.split_scroll_target = st.split_scroll;
    else spring_to(st.split_scroll, st.split_scroll_target, 18.0f, 0.25f);
    spring_to(st.rail_scroll, st.rail_scroll_target, 20.0f, 0.25f);
    spring_to(st.lens_scroll, st.lens_scroll_target, 20.0f, 0.25f);
    spring_to(st.conv_picker_scroll, st.conv_picker_scroll_target, 20.0f, 0.25f);
    spring_to(st.ov.v14.room_scroll, st.ov.v14.room_scroll_target, 18.0f, 0.25f);

    spring_to(st.drag_lift_anim, st.dragging_thread_id.empty() ? 0.0f : 1.0f, 22.0f);
    if (!st.dragging_thread_id.empty()) {
        spring_to(st.drag_card_y, st.cursor_y - st.drag_grab_dy, 34.0f, 0.2f);
    }
    for (const auto& [tid, ty] : st.row_target_y) {
        auto it = st.row_anim_y.find(tid);
        if (it == st.row_anim_y.end()) st.row_anim_y[tid] = ty;
        else spring_to(it->second, ty, 22.0f, 0.25f);
    }
    for (const auto& [wid, wy] : st.ws_target_y) {
        auto it = st.ws_anim_y.find(wid);
        if (it == st.ws_anim_y.end()) st.ws_anim_y[wid] = wy;
        else spring_to(it->second, wy, 22.0f, 0.25f);
    }

    spring_to(st.mouse_nx, st.target_mx, 6.5f);
    spring_to(st.mouse_ny, st.target_my, 6.5f);
    spring_to(st.stream_energy, st.target_stream, 5.5f);
    if (st.target_stream > 0.145f) st.target_stream = std::max(0.14f, st.target_stream - dt * 0.22f);

    if (st.handoff_active) {
        st.handoff_wave += dt * 0.58f;
        if (st.handoff_wave >= 1.0f) { st.handoff_wave = 0.0f; st.handoff_active = false; }
    }
    if (st.ripple_active) {
        st.ripple_age += dt * 1.15f;
        if (st.ripple_age >= 1.0f) { st.ripple_age = 0.0f; st.ripple_active = false; }
    }
    if (st.shot_playing && !st.scrubbing) {
        st.shot_time += static_cast<double>(dt);
        if (st.shot_time >= st.shot_duration) st.shot_time = 0.0;
    }
    if (st.toast_timer > 0.0f) {
        st.toast_timer = std::max(0.0f, st.toast_timer - dt);
    }
}

void StudioChrome::draw_airy_star(ID2D1DeviceContext2* dc, float x, float y, float scale, bool warm, float alpha) {
    float rHalo = scale * 2.5f;
    D2D1_GRADIENT_STOP gs[3] = {
        { 0.00f, warm ? rgba(255, 250, 242, 0.72f * alpha) : rgba(255, 255, 255, 0.72f * alpha) },
        { 0.35f, warm ? rgba(246, 214, 174, 0.26f * alpha) : rgba(148, 218, 255, 0.24f * alpha) },
        { 1.00f, warm ? rgba(246, 214, 174, 0.00f)         : rgba(148, 218, 255, 0.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> rb;
    dc->CreateGradientStopCollection(gs, 3, &sc);
    dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties(D2D1::Point2F(x, y), D2D1::Point2F(0, 0), rHalo, rHalo), sc.Get(), &rb);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), rHalo, rHalo), rb.Get());

    float spH = scale * 2.5f, spV = scale * 1.9f;
    D2D1_COLOR_F midH = warm ? rgba(255, 244, 224, 0.88f * alpha) : rgba(232, 248, 255, 0.88f * alpha);
    D2D1_COLOR_F midV = warm ? rgba(255, 244, 224, 0.80f * alpha) : rgba(232, 248, 255, 0.80f * alpha);
    draw_horiz_fade_line(dc, x - spH, x + spH, y, midH, 0.65f);

    D2D1_GRADIENT_STOP vs[3] = { { 0.0f, rgba(255, 255, 255, 0) }, { 0.5f, midV }, { 1.0f, rgba(255, 255, 255, 0) } };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> vsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> vbr;
    dc->CreateGradientStopCollection(vs, 3, &vsc);
    dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x, y - spV), D2D1::Point2F(x, y + spV)), vsc.Get(), &vbr);
    dc->DrawLine(D2D1::Point2F(x, y - spV), D2D1::Point2F(x, y + spV), vbr.Get(), 0.65f);

    auto core_br = solid(dc, rgba(255, 255, 255, 0.95f * alpha));
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(x, y), std::max(0.95f, scale * 0.34f), std::max(0.95f, scale * 0.34f)), core_br.Get());
}

void StudioChrome::draw_mini_star(ID2D1DeviceContext2* dc, float cx, float cy, float r, bool warm, float alpha) {
    Microsoft::WRL::ComPtr<ID2D1Factory> fac;
    dc->GetFactory(&fac);
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(fac->CreatePathGeometry(&geo))) return;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(&sink))) return;
    float ir = r * 0.14f;
    sink->BeginFigure(D2D1::Point2F(cx, cy - r), D2D1_FIGURE_BEGIN_FILLED);
    D2D1_POINT_2F pts[7] = {
        { cx + ir, cy - ir }, { cx + r, cy }, { cx + ir, cy + ir },
        { cx, cy + r }, { cx - ir, cy + ir }, { cx - r, cy }, { cx - ir, cy - ir }
    };
    sink->AddLines(pts, 7);
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();
    dc->FillGeometry(geo.Get(), solid(dc, warm ? rgba(246, 218, 185, alpha) : rgba(186, 228, 255, alpha)).Get());
}

void StudioChrome::draw_star_sigil(ID2D1DeviceContext2* dc, float cx, float cy, float size, const std::string& mode) {
    float r = size * 0.46f;
    if (mode == "warm") draw_mini_star(dc, cx, cy, r, true, 0.95f);
    else if (mode == "live") draw_mini_star(dc, cx, cy, r, false, 0.94f);
    else {
        D2D1::Matrix3x2F prev;
        dc->GetTransform(&prev);
        dc->SetTransform(D2D1::Matrix3x2F::Rotation(45.0f, D2D1::Point2F(cx, cy)) * prev);
        float h = size * 0.22f;
        dc->DrawRectangle(D2D1::RectF(cx - h, cy - h, cx + h, cy + h), solid(dc, rgba(168, 210, 244, 0.52f)).Get(), 0.9f);
        dc->SetTransform(prev);
        dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), 1.1f, 1.1f), solid(dc, rgba(206, 232, 252, 0.72f)).Get());
    }
}

void StudioChrome::draw_brand_emblem(ID2D1DeviceContext2* dc, float cx, float cy, float r, int view_mode, float alpha) {
    D2D1_COLOR_F col_back, col_front, col_edge;
    bool sat_warm = false;
    if (view_mode == kViewSea) {
        col_back  = rgba(76, 174, 255, 0.14f * alpha);
        col_front = rgba(232, 246, 255, 0.86f * alpha);
        col_edge  = rgba(132, 214, 255, 0.28f * alpha);
        sat_warm  = false;
    } else if (view_mode == kViewOrbit) {
        col_back  = rgba(136, 206, 252, 0.14f * alpha);
        col_front = rgba(248, 224, 188, 0.88f * alpha);
        col_edge  = rgba(244, 214, 182, 0.34f * alpha);
        sat_warm  = true;
    } else {
        col_back  = rgba(102, 196, 255, 0.16f * alpha);
        col_front = rgba(242, 249, 255, 0.88f * alpha);
        col_edge  = rgba(244, 214, 182, 0.42f * alpha);
        sat_warm  = true;
    }

    D2D1::Matrix3x2F prev;
    dc->GetTransform(&prev);
    dc->SetTransform(D2D1::Matrix3x2F::Rotation(-22.0f, D2D1::Point2F(cx, cy)) * prev);
    D2D1_GRADIENT_STOP gs[3] = { { 0.0f, col_back }, { 0.52f, col_front }, { 1.0f, col_edge } };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    dc->CreateGradientStopCollection(gs, 3, &sc);
    dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(cx - r, cy - r * 0.35f),
                                                                      D2D1::Point2F(cx + r, cy + r * 0.42f)), sc.Get(), &br);
    dc->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r * 0.41f), br.Get(), 0.68f);
    const float sx = cx + r * 0.62f, sy = cy + r * 0.32f;
    dc->FillEllipse(D2D1::Ellipse({ sx, sy }, 2.1f, 2.1f),
                    solid(dc, sat_warm ? rgba(246, 220, 186, 0.34f * alpha) : rgba(164, 224, 255, 0.34f * alpha)).Get());
    dc->FillEllipse(D2D1::Ellipse({ sx, sy }, 0.95f, 0.95f), solid(dc, rgba(255, 255, 255, 0.94f * alpha)).Get());
    dc->SetTransform(prev);
    draw_mini_star(dc, cx, cy, r * 0.84f, view_mode == kViewOrbit, 0.96f * alpha);
}

void StudioChrome::draw_hair_meter(ID2D1DeviceContext2* dc, float x, float y, float w, int pct, bool warm) {
    float frac = std::clamp(pct / 100.0f, 0.02f, 1.0f);
    dc->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(x + w, y), solid(dc, rgba(168, 210, 244, 0.10f)).Get(), 1.0f);
    float fx = x + w * frac;
    D2D1_GRADIENT_STOP gs[2] = {
        { 0.0f, warm ? rgba(244, 214, 182, 0.18f) : rgba(154, 212, 252, 0.16f) },
        { 1.0f, warm ? rgba(252, 232, 206, 0.82f) : rgba(218, 242, 255, 0.76f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    dc->CreateGradientStopCollection(gs, 2, &sc);
    dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x, y), D2D1::Point2F(fx, y)), sc.Get(), &br);
    dc->DrawLine(D2D1::Point2F(x, y), D2D1::Point2F(fx, y), br.Get(), 1.0f);
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fx, y), 3.0f, 3.0f),
                    solid(dc, warm ? rgba(246, 216, 180, 0.35f) : rgba(176, 228, 255, 0.35f)).Get());
    dc->FillEllipse(D2D1::Ellipse(D2D1::Point2F(fx, y), 1.4f, 1.4f), solid(dc, rgba(255, 255, 255, 0.96f)).Get());
}

void StudioChrome::draw_horiz_fade_line(ID2D1DeviceContext2* dc, float x0, float x1, float y, D2D1_COLOR_F mid_col, float w) {
    D2D1_GRADIENT_STOP gs[3] = {
        { 0.0f, D2D1::ColorF(mid_col.r, mid_col.g, mid_col.b, 0.0f) },
        { 0.5f, mid_col },
        { 1.0f, D2D1::ColorF(mid_col.r, mid_col.g, mid_col.b, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    dc->CreateGradientStopCollection(gs, 3, &sc);
    dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, y), D2D1::Point2F(x1, y)), sc.Get(), &br);
    dc->DrawLine(D2D1::Point2F(x0, y), D2D1::Point2F(x1, y), br.Get(), w);
}

void StudioChrome::draw_curved_star_arc(ID2D1DeviceContext2* dc, float x0, float x1, float y_base, float arch, float stroke_w, bool warm_right, float star_alpha) {
    Microsoft::WRL::ComPtr<ID2D1Factory> fac;
    dc->GetFactory(&fac);
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    if (FAILED(fac->CreatePathGeometry(&geo))) return;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(geo->Open(&sink))) return;
    float mx = (x0 + x1) * 0.5f;
    sink->BeginFigure(D2D1::Point2F(x0, y_base), D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(mx, y_base - arch * 2.0f), D2D1::Point2F(x1, y_base)));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();

    D2D1_GRADIENT_STOP gs[5] = {
        { 0.00f, rgba(107, 200, 255, 0.00f) },
        { 0.28f, rgba(168, 222, 255, 0.34f) },
        { 0.50f, rgba(246, 252, 255, 0.72f) },
        { 0.72f, warm_right ? rgba(244, 214, 182, 0.34f) : rgba(168, 222, 255, 0.34f) },
        { 1.00f, rgba(107, 200, 255, 0.00f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    dc->CreateGradientStopCollection(gs, 5, &sc);
    dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, y_base), D2D1::Point2F(x1, y_base)), sc.Get(), &br);
    dc->DrawGeometry(geo.Get(), br.Get(), stroke_w);

    if (star_alpha > 0.05f) draw_mini_star(dc, mx, y_base - arch, 4.2f, false, star_alpha);
}

void StudioChrome::trigger_intro(StudioState& st, float duration_s) {
    st.intro_active = true;
    st.intro_elapsed = 0.0f;
    float def_dur = (st.view_mode == kViewOrbit) ? 2.55f : ((st.view_mode == kViewSea) ? 2.50f : 2.40f);
    st.intro_duration = (duration_s > 0.1f) ? std::clamp(duration_s, 0.45f, 3.20f) : def_dur;
    st.intro_speed = 1.0f;
    st.pure_canvas = false;
    st.pure_anim = 0.0f;
    st.sea_anim = (st.view_mode == kViewSea) ? 1.0f : 0.0f;
    st.orbit_anim = (st.view_mode == kViewOrbit) ? 1.0f : 0.0f;
    st.left_open = st.rail_pinned;
    st.right_open = false;
    st.xray_pinned = false;
    st.intent_menu_open = false;
}

} // namespace shuji
