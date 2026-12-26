// Native WIC/MF Lightbox, Pure 「观澜」 Whisper, X-Ray Astrolabe, Tri-Theme Cinema Intro & Toast (shuji-studio.exe v1.0.0)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;

void StudioChrome::render_lightbox_modal(GpuRenderer& gpu, MediaScrubber& media, StudioState& st, float W, float H, float /*t*/) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();

    dc->FillRectangle(D2D1::RectF(0, 0, W, H), solid(dc, rgba(2, 5, 12, 0.94f)).Get());

    D2D1_RECT_F top_bar = D2D1::RectF(0, 0, W, 52.0f);
    dc->FillRectangle(top_bar, solid(dc, rgba(4, 10, 22, 0.86f)).Get());
    draw_horiz_fade_line(dc, 24, W - 24, 51.5f, rgba(176, 220, 252, 0.24f), 1.0f);

    std::wstring title_w = utf8_w(st.lightbox_title.empty() ? st.lightbox_path : st.lightbox_title);
    gpu.draw_tracked_text(title_w, f.serif_sec.Get(), D2D1::RectF(24, 15, W - 440, 38), solid(dc, rgba(242, 248, 255)).Get(), 0.08f);

    auto draw_btn = [&](float x0, float x1, const wchar_t* lbl, HitKind hk, bool warm = false) {
        D2D1_RECT_F r = D2D1::RectF(x0, 10, x1, 42);
        bool h = pt_in_rect(st.cursor_x, st.cursor_y, r);
        gpu.draw_tracked_text(lbl, f.serif_small.Get(), D2D1::RectF(r.left, r.top + 6, r.right, r.bottom),
                              solid(dc, h ? rgba(255, 255, 255) : (warm ? rgba(244, 214, 182, 0.90f) : rgba(186, 220, 248, 0.82f))).Get(),
                              0.08f, DWRITE_TEXT_ALIGNMENT_CENTER);
        if (h) draw_horiz_fade_line(dc, r.left + 6, r.right - 6, r.bottom - 2, rgba(244, 214, 182, 0.88f), 1.0f);
        add_hit(st, r, hk);
    };

    float rx = W - 20.0f;
    draw_btn(rx - 74, rx, L"关闭 ×", HitKind::LightboxClose, true); rx -= 82;
    draw_btn(rx - 86, rx, L"打开目录", HitKind::LightboxOpenFolder); rx -= 92;
    if (st.lightbox_kind == "video") {
        draw_btn(rx - 44, rx, L"+1f", HitKind::ShotStepNext); rx -= 48;
        draw_btn(rx - 44, rx, L"-1f", HitKind::ShotStepPrev); rx -= 48;
        draw_btn(rx - 68, rx, st.shot_playing ? L"⏸ 暂停" : L"▶ 播放", HitKind::ShotPlayPause, true); rx -= 76;
    } else {
        draw_btn(rx - 44, rx, L"放大", HitKind::LightboxZoomIn); rx -= 48;
        draw_btn(rx - 44, rx, L"1:1", HitKind::LightboxReset); rx -= 48;
        draw_btn(rx - 44, rx, L"缩小", HitKind::LightboxZoomOut); rx -= 54;
    }
    if (st.workspace_media.size() > 1) {
        draw_btn(rx - 66, rx, L"下一个 →", HitKind::LightboxNext); rx -= 72;
        draw_btn(rx - 66, rx, L"← 上一个", HitKind::LightboxPrev);
    }

    D2D1_RECT_F stage = D2D1::RectF(24, 62, W - 24, H - 56);
    dc->PushAxisAlignedClip(stage, D2D1_ANTIALIAS_MODE_ALIASED);

    ID2D1Bitmap1* bmp = nullptr;
    if (st.lightbox_kind == "video") {
        media.open_if_needed(utf8_to_wide(st.lightbox_path));
        if (media.is_open()) st.shot_duration = media.duration();
        bmp = media.get_frame_bitmap(st.shot_time, dc);
    } else {
        bmp = load_wic_bitmap(st.lightbox_path, dc);
    }

    if (bmp) {
        D2D1_SIZE_F bs = bmp->GetSize();
        float sw = stage.right - stage.left, sh = stage.bottom - stage.top;
        float fit = std::min(sw / std::max(1.0f, bs.width), sh / std::max(1.0f, bs.height));
        float z = (st.lightbox_kind == "video") ? 1.0f : std::clamp(st.lightbox_zoom, 0.25f, 6.0f);
        float dw = bs.width * fit * z;
        float dh = bs.height * fit * z;
        float dx = stage.left + (sw - dw) * 0.5f + ((st.lightbox_kind == "video") ? 0.0f : st.lightbox_pan_x);
        float dy = stage.top + (sh - dh) * 0.5f + ((st.lightbox_kind == "video") ? 0.0f : st.lightbox_pan_y);
        dc->DrawBitmap(bmp, D2D1::RectF(dx, dy, dx + dw, dy + dh), 1.0f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
    } else {
        gpu.draw_tracked_text(L"无法加载媒体文件：" + utf8_w(st.lightbox_path), f.body_prose.Get(),
                              D2D1::RectF(stage.left, (stage.top + stage.bottom) * 0.5f - 16, stage.right, (stage.top + stage.bottom) * 0.5f + 24),
                              solid(dc, rgba(227, 140, 122)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
    dc->PopAxisAlignedClip();

    if (st.lightbox_kind == "video") {
        D2D1_RECT_F sbar = D2D1::RectF(48, H - 44, W - 48, H - 14);
        dc->FillRectangle(D2D1::RectF(sbar.left, H - 30, sbar.right, H - 27), solid(dc, rgba(164, 210, 246, 0.22f)).Get());
        double dur = std::max(0.1, st.shot_duration);
        float ratio = static_cast<float>(std::clamp(st.shot_time / dur, 0.0, 1.0));
        float px = sbar.left + (sbar.right - sbar.left) * ratio;
        dc->FillRectangle(D2D1::RectF(sbar.left, H - 30, px, H - 27), solid(dc, rgba(244, 214, 182, 0.90f)).Get());
        draw_airy_star(dc, px, H - 28.5f, 3.0f, true, 0.96f);
        add_hit(st, sbar, HitKind::ScrubStage, "", 0, false, true);

        wchar_t ibuf[128];
        std::swprintf(ibuf, 128, L"%.2fs / %.2fs · 空格播放/暂停 · ←/→ 切素材 · ESC 关闭", st.shot_time, dur);
        gpu.draw_tracked_text(ibuf, f.mono_xs.Get(), D2D1::RectF(48, H - 20, W - 48, H - 4),
                              solid(dc, rgba(168, 206, 238, 0.72f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    } else {
        add_hit(st, stage, HitKind::LightboxStage);
        wchar_t zbuf[128];
        std::swprintf(zbuf, 128, L"缩放 %.0f%% · 滚轮缩放 · 左键拖拽平移 · ←/→ 切换多工作区素材 (%d/%zu) · ESC 关闭",
                      st.lightbox_zoom * 100.0f,
                      st.lightbox_media_idx >= 0 ? st.lightbox_media_idx + 1 : 1,
                      std::max<size_t>(1, st.workspace_media.size()));
        gpu.draw_tracked_text(zbuf, f.mono_xs.Get(), D2D1::RectF(24, H - 36, W - 24, H - 14),
                              solid(dc, rgba(168, 206, 238, 0.74f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    }
}

void StudioChrome::render_pure_whisper(GpuRenderer& gpu, const StudioState& st, float W, float H) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    float a = st.pure_anim * (1.0f - st.xray_anim);
    if (a <= 0.01f) return;
    auto bot_scrim = make_vgrad(dc, H - 140.0f, H, rgba(1, 5, 14, 0.0f), rgba(1, 6, 16, 0.38f * a), rgba(1, 5, 14, 0.62f * a));
    dc->FillRectangle(D2D1::RectF(0.0f, H - 140.0f, W, H), bot_scrim.Get());
    auto pearl = make_vgrad(dc, H - 88.0f, H - 56.0f, rgba(255, 255, 255, a), rgba(236, 246, 255, a), rgba(192, 222, 246, a));
    gpu.draw_tracked_text(L"枢 机 · 星 弧 海 澜", f.serif_pure.Get(),
                          D2D1::RectF(0.0f, H - 86.0f, W, H - 52.0f), pearl.Get(), 0.46f, DWRITE_TEXT_ALIGNMENT_CENTER, true);
    gpu.draw_tracked_text(L"SHUJI KERNEL V1.3.0 · 单击海面激发涟漪 · 双击激发双星潮汐 · 右上角或按 ESC 返座",
                          f.serif_micro.Get(), D2D1::RectF(0.0f, H - 46.0f, W, H - 24.0f),
                          solid(dc, rgba(210, 234, 252, 0.78f * a)).Get(), 0.20f, DWRITE_TEXT_ALIGNMENT_CENTER, true);
}

void StudioChrome::render_xray_astrolabe(GpuRenderer& gpu, const StudioState& st, float W, float H) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    float a = st.xray_anim;

    D2D1_GRADIENT_STOP bg[2] = { { 0.0f, rgba(1, 5, 14, 0.08f * a) }, { 1.0f, rgba(1, 4, 12, 0.56f * a) } };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> bsc;
    Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> bbr;
    dc->CreateGradientStopCollection(bg, 2, &bsc);
    dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({ W * 0.5f, H * 0.46f }, { 0, 0 }, W * 0.65f, H * 0.65f), bsc.Get(), &bbr);
    dc->FillRectangle(D2D1::RectF(0, 0, W, H), bbr.Get());

    float cx = W * 0.5f, cy = H * 0.45f;
    float s = std::min(W / 1440.0f, H / 900.0f);
    Microsoft::WRL::ComPtr<ID2D1StrokeStyle> dash1, dash2;
    float d1[2] = { 3.0f, 6.0f }, d2[2] = { 2.0f, 10.0f };
    gpu.d2d_factory()->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_LINE_JOIN_MITER, 10.0f, D2D1_DASH_STYLE_CUSTOM), d1, 2, &dash1);
    gpu.d2d_factory()->CreateStrokeStyle(D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_CAP_STYLE_FLAT, D2D1_LINE_JOIN_MITER, 10.0f, D2D1_DASH_STYLE_CUSTOM), d2, 2, &dash2);

    auto draw_gossamer_ring = [&](float rad, bool warm, ID2D1StrokeStyle* st_dash, float peak_op, float w_px) {
        D2D1_GRADIENT_STOP rgs[3] = {
            { 0.0f, warm ? rgba(244, 214, 182, 0.03f * a) : rgba(132, 206, 255, 0.03f * a) },
            { 0.5f, warm ? rgba(248, 224, 192, peak_op * a) : rgba(186, 228, 255, peak_op * a) },
            { 1.0f, warm ? rgba(244, 214, 182, 0.05f * a) : rgba(132, 206, 255, 0.05f * a) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> rsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> rbr;
        dc->CreateGradientStopCollection(rgs, 3, &rsc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ cx - rad, cy - rad * 0.4f }, { cx + rad, cy + rad * 0.4f }), rsc.Get(), &rbr);
        dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, rad, rad), rbr.Get(), w_px, st_dash);
    };
    draw_gossamer_ring(155 * s, false, dash1.Get(), 0.24f, 0.60f);
    draw_gossamer_ring(295 * s, false, nullptr,     0.18f, 0.55f);
    draw_gossamer_ring(445 * s, true,  dash2.Get(), 0.16f, 0.55f);

    D2D1_RECT_F pl = D2D1::RectF(cx - 290, 70, cx + 290, 128);
    dc->FillRectangle(pl, solid(dc, rgba(2, 10, 24, 0.68f * a)).Get());
    draw_horiz_fade_line(dc, pl.left + 30, pl.right - 30, pl.top, rgba(226, 246, 255, 0.56f * a), 1.0f);
    draw_horiz_fade_line(dc, pl.left + 30, pl.right - 30, pl.bottom, rgba(244, 214, 182, 0.62f * a), 1.0f);
    gpu.draw_tracked_text(L"枢 机 v1.3.0 · 星 弧 海 澜 隐 性 交 互 蓝 图", f.serif_brand.Get(), D2D1::RectF(pl.left, pl.top + 10, pl.right, pl.top + 34), solid(dc, rgba(246, 250, 255, a)).Get(), 0.28f, DWRITE_TEXT_ALIGNMENT_CENTER);
    gpu.draw_tracked_text(L"显性胶囊 0 · 多文件完整 Diff · 原生 ConPTY 终端切面 · 四缘四角无限热区", f.serif_micro.Get(), D2D1::RectF(pl.left, pl.top + 36, pl.right, pl.bottom - 6), solid(dc, rgba(196, 224, 248, 0.78f * a)).Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_CENTER);

    auto draw_zone = [&](D2D1_RECT_F r, const wchar_t* txt, bool warm) {
        dc->FillRectangle(r, solid(dc, warm ? rgba(244, 214, 182, 0.06f * a) : rgba(115, 204, 255, 0.055f * a)).Get());
        auto br = solid(dc, warm ? rgba(244, 214, 182, 0.65f * a) : rgba(152, 222, 255, 0.62f * a));
        dc->DrawLine({ r.left, r.top }, { r.left + 9, r.top }, br.Get(), 1.0f);
        dc->DrawLine({ r.left, r.top }, { r.left, r.top + 9 }, br.Get(), 1.0f);
        dc->DrawLine({ r.right, r.bottom }, { r.right - 9, r.bottom }, br.Get(), 1.0f);
        dc->DrawLine({ r.right, r.bottom }, { r.right, r.bottom - 9 }, br.Get(), 1.0f);
        gpu.draw_tracked_text(txt, f.serif_micro.Get(), D2D1::RectF(r.left + 6, (r.top + r.bottom) * 0.5f - 8, r.right - 6, r.bottom),
                              solid(dc, warm ? rgba(255, 238, 218, 0.92f * a) : rgba(226, 244, 255, 0.90f * a)).Get(), 0.12f, DWRITE_TEXT_ALIGNMENT_CENTER);
    };
    draw_zone(D2D1::RectF(6, 6, 220, 46), L"TL · 钉住/收起左轨星脉", false);
    draw_zone(D2D1::RectF(234, 6, W - 178, 46), L"W = ∞  顶缘无限热区 · 接棒 / 分屏 / 画廊 / 透视", true);
    draw_zone(D2D1::RectF(W - 164, 6, W - 6, 46), L"TR · 纯净观澜", false);
    draw_zone(D2D1::RectF(6, H - 48, 118, H - 6), L"BL · 插件管理", false);
    draw_zone(D2D1::RectF(W - 118, H - 48, W - 6, H - 6), L"BR · 独立分屏", true);
    draw_zone(D2D1::RectF(132, H - 82, W - 132, H - 6), L"底缘对话地板（分屏双侧独立输入）+ 实时执行步骤卡片", false);
}

namespace {
float intro_sstep(float e0, float e1, float x) {
    float u = std::clamp((x - e0) / std::max(1e-4f, e1 - e0), 0.0f, 1.0f);
    return u * u * (3.0f - 2.0f * u);
}
float intro_ease_cubic(float u) {
    float v = 1.0f - std::clamp(u, 0.0f, 1.0f);
    return 1.0f - v * v * v;
}
float intro_ease_quint(float u) {
    float v = 1.0f - std::clamp(u, 0.0f, 1.0f);
    return 1.0f - v * v * v * v * v;
}
} // namespace

void StudioChrome::render_intro_cinema(GpuRenderer& gpu, const StudioState& st, float W, float H) {
    const float p = std::clamp(st.intro_elapsed / std::max(0.1f, st.intro_duration), 0.0f, 1.0f);
    if (p >= 0.995f) return;
    if (st.view_mode == kViewSea)        render_intro_sea(gpu, st, W, H, p);
    else if (st.view_mode == kViewOrbit) render_intro_orbit(gpu, st, W, H, p);
    else                                 render_intro_stage(gpu, st, W, H, p);
}

void StudioChrome::render_intro_sea(GpuRenderer& gpu, const StudioState& /*st*/, float W, float H, float p) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float hx = W * 0.50f, hy = H * 0.432f;
    const float s = std::clamp(std::min(W / 1440.0f, H / 900.0f), 0.72f, 1.35f);

    const float txt_in = intro_sstep(0.19f, 0.35f, p);
    const float txt_out = 1.0f - intro_sstep(0.46f, 0.60f, p);
    const float txt_a = txt_in * txt_out;
    if (txt_a > 0.005f) {
        const float lift_y = (1.0f - intro_ease_quint((p - 0.19f) / 0.28f)) * 10.0f - intro_sstep(0.46f, 0.60f, p) * 7.0f;
        const float title_y = std::min(H - 186.0f, hy + 132.0f * s) + lift_y;
        const float tracking = 0.82f - 0.24f * intro_ease_cubic((p - 0.19f) / 0.34f);

        IDWriteTextFormat* hero_fmt = f.serif_hero ? f.serif_hero.Get() : f.serif_pure.Get();
        auto pearl = make_vgrad(dc, title_y, title_y + 44.0f, rgba(255, 255, 255, txt_a), rgba(226, 244, 255, 0.96f * txt_a), rgba(168, 212, 246, 0.90f * txt_a));
        gpu.draw_tracked_text(L"星 海", hero_fmt, D2D1::RectF(0.0f, title_y + 2.0f, W, title_y + 54.0f), solid(dc, rgba(1, 4, 12, 0.52f * txt_a)).Get(), tracking, DWRITE_TEXT_ALIGNMENT_CENTER, false);
        gpu.draw_tracked_text(L"星 海", hero_fmt, D2D1::RectF(0.0f, title_y, W, title_y + 52.0f), pearl.Get(), tracking, DWRITE_TEXT_ALIGNMENT_CENTER, false);

        const float line_u = intro_ease_quint((p - 0.23f) / 0.22f);
        const float half_w = 118.0f * s * line_u, line_y = title_y + 54.0f;
        if (half_w > 2.0f) {
            draw_horiz_fade_line(dc, hx - half_w, hx + half_w, line_y, rgba(206, 236, 255, 0.34f * txt_a), 0.55f);
            if (p > 0.29f && p < 0.49f) {
                float gu = (p - 0.29f) / 0.20f;
                float gx = (hx - half_w) + (half_w * 2.0f) * gu;
                float ga = std::sin(gu * 3.14159265f) * txt_a;
                draw_horiz_fade_line(dc, gx - 28.0f, gx + 28.0f, line_y, rgba(255, 240, 218, 0.78f * ga), 1.05f);
            }
            draw_mini_star(dc, hx, line_y, 2.6f * s * line_u, false, 0.86f * txt_a);
        }
        const float sub_a = intro_sstep(0.27f, 0.40f, p) * txt_out;
        if (sub_a > 0.005f) {
            gpu.draw_tracked_text(L"枢 机   ·   S T A R   S E A   O B S E R V A T O R Y",
                                  f.engrave_sm.Get(), D2D1::RectF(0.0f, line_y + 12.0f, W, line_y + 30.0f),
                                  solid(dc, rgba(190, 224, 250, 0.74f * sub_a)).Get(), 0.26f, DWRITE_TEXT_ALIGNMENT_CENTER, false);
        }
    }
}

void StudioChrome::render_intro_stage(GpuRenderer& gpu, const StudioState& st, float W, float H, float p) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float sx = W * 0.50f, sy = (0.50f - 0.10f) * H;
    const float s = std::clamp(std::min(W / 1440.0f, H / 900.0f), 0.72f, 1.35f);

    const float txt_in = intro_sstep(0.18f, 0.34f, p);
    const float txt_out = 1.0f - intro_sstep(0.47f, 0.62f, p);
    const float txt_a = txt_in * txt_out;
    if (txt_a > 0.005f) {
        const float lift_y = (1.0f - intro_ease_quint((p - 0.18f) / 0.28f)) * 11.0f - intro_sstep(0.47f, 0.62f, p) * 9.0f;
        const float title_y = std::max(88.0f, sy - 146.0f * s) + lift_y;
        const float tracking = 0.78f - 0.24f * intro_ease_cubic((p - 0.18f) / 0.34f);

        auto pearl = make_vgrad(dc, title_y, title_y + 44.0f, rgba(255, 255, 255, txt_a), rgba(232, 245, 255, 0.96f * txt_a), rgba(176, 214, 244, 0.90f * txt_a));
        IDWriteTextFormat* hero_fmt = f.serif_hero ? f.serif_hero.Get() : f.serif_pure.Get();
        gpu.draw_tracked_text(L"枢 机", hero_fmt, D2D1::RectF(0.0f, title_y + 2.0f, W, title_y + 54.0f), solid(dc, rgba(1, 5, 14, 0.52f * txt_a)).Get(), tracking, DWRITE_TEXT_ALIGNMENT_CENTER, false);
        gpu.draw_tracked_text(L"枢 机", hero_fmt, D2D1::RectF(0.0f, title_y, W, title_y + 52.0f), pearl.Get(), tracking, DWRITE_TEXT_ALIGNMENT_CENTER, false);

        const float line_u = intro_ease_quint((p - 0.22f) / 0.24f);
        const float half_w = 124.0f * s * line_u, line_y = title_y + 54.0f;
        if (half_w > 2.0f) {
            draw_horiz_fade_line(dc, sx - half_w, sx + half_w, line_y, rgba(214, 238, 255, 0.36f * txt_a), 0.55f);
            if (p > 0.28f && p < 0.50f) {
                float gu = (p - 0.28f) / 0.22f;
                float gx = (sx - half_w) + (half_w * 2.0f) * gu;
                float ga = std::sin(gu * 3.14159265f) * txt_a;
                draw_horiz_fade_line(dc, gx - 30.0f, gx + 30.0f, line_y, rgba(255, 238, 214, 0.80f * ga), 1.05f);
            }
            draw_mini_star(dc, sx, line_y, 2.7f * s * line_u, true, 0.86f * txt_a);
        }
        const float sub_a = intro_sstep(0.26f, 0.40f, p) * txt_out;
        if (sub_a > 0.005f) {
            gpu.draw_tracked_text(L"星 弧 海 澜   ·   S H U J I   K E R N E L   V 1 . 0 . 1",
                                  f.engrave_sm.Get(), D2D1::RectF(0.0f, line_y + 12.0f, W, line_y + 30.0f),
                                  solid(dc, rgba(196, 224, 248, 0.76f * sub_a)).Get(), 0.26f, DWRITE_TEXT_ALIGNMENT_CENTER, false);
        }
    }
    if (p > 0.64f && p < 0.92f) {
        float sa = intro_sstep(0.64f, 0.74f, p) * (1.0f - intro_sstep(0.80f, 0.92f, p));
        if (sa > 0.01f) draw_airy_star(dc, 29.0f, 26.0f, 4.6f * s, false, sa * 0.68f);
    }
    const float bot_a = intro_sstep(0.28f, 0.42f, p) * (1.0f - intro_sstep(0.49f, 0.61f, p));
    if (bot_a > 0.005f) {
        std::wstring seal = st.daemon_connected
            ? L"SHUJID · V1.3.0 · LIVE  ·  三端实测通道已就绪"
            : L"SHUJI NATIVE OPTICAL WORKSTATION  ·  D3D11 / DIRECT2D";
        gpu.draw_tracked_text(seal, f.mono_xs.Get(), D2D1::RectF(0.0f, H - 52.0f, W, H - 32.0f),
                              solid(dc, rgba(164, 206, 240, 0.56f * bot_a)).Get(), 0.14f, DWRITE_TEXT_ALIGNMENT_CENTER, false);
    }
}

void StudioChrome::render_intro_orbit(GpuRenderer& gpu, const StudioState& st, float W, float H, float p) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float sx = W * 0.50f;
    const float s = std::clamp(std::min(W / 1440.0f, H / 900.0f), 0.72f, 1.35f);

    const float txt_in = intro_sstep(0.18f, 0.34f, p);
    const float txt_out = 1.0f - intro_sstep(0.46f, 0.60f, p);
    const float txt_a = txt_in * txt_out;
    if (txt_a > 0.005f) {
        const float lift_y = (1.0f - intro_ease_quint((p - 0.18f) / 0.28f)) * 10.0f - intro_sstep(0.46f, 0.60f, p) * 7.0f;
        const float title_y = std::max(78.0f, H * 0.155f) + lift_y;
        const float tracking = 0.80f - 0.24f * intro_ease_cubic((p - 0.18f) / 0.34f);

        IDWriteTextFormat* hero_fmt = f.serif_hero ? f.serif_hero.Get() : f.serif_pure.Get();
        auto pearl = make_vgrad(dc, title_y, title_y + 44.0f, rgba(255, 252, 246, txt_a), rgba(236, 246, 255, 0.96f * txt_a), rgba(212, 198, 178, 0.90f * txt_a));
        gpu.draw_tracked_text(L"星 轨", hero_fmt, D2D1::RectF(0.0f, title_y + 2.0f, W, title_y + 54.0f), solid(dc, rgba(1, 4, 12, 0.52f * txt_a)).Get(), tracking, DWRITE_TEXT_ALIGNMENT_CENTER, false);
        gpu.draw_tracked_text(L"星 轨", hero_fmt, D2D1::RectF(0.0f, title_y, W, title_y + 52.0f), pearl.Get(), tracking, DWRITE_TEXT_ALIGNMENT_CENTER, false);

        const float line_u = intro_ease_quint((p - 0.22f) / 0.22f);
        const float half_w = 128.0f * s * line_u, line_y = title_y + 54.0f;
        if (half_w > 2.0f) {
            draw_horiz_fade_line(dc, sx - half_w, sx + half_w, line_y, rgba(246, 222, 190, 0.36f * txt_a), 0.55f);
            if (p > 0.28f && p < 0.49f) {
                float gu = (p - 0.28f) / 0.21f;
                float gx = (sx - half_w) + (half_w * 2.0f) * gu;
                float ga = std::sin(gu * 3.14159265f) * txt_a;
                draw_horiz_fade_line(dc, gx - 30.0f, gx + 30.0f, line_y, rgba(210, 238, 255, 0.80f * ga), 1.05f);
            }
            draw_mini_star(dc, sx, line_y, 2.7f * s * line_u, true, 0.88f * txt_a);
        }
        const float sub_a = intro_sstep(0.26f, 0.40f, p) * txt_out;
        if (sub_a > 0.005f) {
            wchar_t obuf[96];
            std::swprintf(obuf, 96, L"枢 机   ·   O R B I T A L   T O P O L O G Y   ·   %zu NODES", st.dag_nodes.size());
            gpu.draw_tracked_text(obuf, f.engrave_sm.Get(), D2D1::RectF(0.0f, line_y + 12.0f, W, line_y + 30.0f),
                                  solid(dc, rgba(226, 214, 198, 0.76f * sub_a)).Get(), 0.22f, DWRITE_TEXT_ALIGNMENT_CENTER, false);
        }
    }
}

void StudioChrome::render_toast(GpuRenderer& gpu, const StudioState& st, float W) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    float a = std::min(1.0f, st.toast_timer * 2.2f);
    std::wstring tw = utf8_w(st.toast_text);
    float w = std::min(W - 80.0f, gpu.measure_tracked_width(tw, f.serif_act.Get(), 0.10f) + 64.0f);
    D2D1_RECT_F rc = D2D1::RectF((W - w) * 0.5f, 58.0f, (W + w) * 0.5f, 92.0f);
    D2D1_GRADIENT_STOP gs[4] = {
        { 0.00f, rgba(2, 10, 24, 0.0f) },
        { 0.16f, rgba(2, 10, 24, 0.88f * a) },
        { 0.84f, rgba(2, 10, 24, 0.88f * a) },
        { 1.00f, rgba(2, 10, 24, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    dc->CreateGradientStopCollection(gs, 4, &sc);
    dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ rc.left, rc.top }, { rc.right, rc.top }), sc.Get(), &br);
    dc->FillRectangle(rc, br.Get());
    draw_horiz_fade_line(dc, rc.left, rc.right, rc.top, rgba(168, 220, 255, 0.25f * a), 1.0f);
    draw_horiz_fade_line(dc, rc.left, rc.right, rc.bottom, rgba(244, 214, 182, 0.52f * a), 1.0f);
    gpu.draw_tracked_text(tw, f.serif_act.Get(), D2D1::RectF(rc.left + 12, rc.top + 8, rc.right - 12, rc.bottom - 4),
                          solid(dc, rgba(255, 246, 235, a)).Get(), 0.10f, DWRITE_TEXT_ALIGNMENT_CENTER);
}

} // namespace shuji
