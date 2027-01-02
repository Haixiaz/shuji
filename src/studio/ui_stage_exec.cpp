// Master Optical Frame Orchestration, Top Spectral Filament & Live Execution Steps Card (shuji-studio.exe v1.3.0)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;

namespace {

std::wstring format_elapsed_ms(int64_t started_ms) {
    if (started_ms <= 0) return L"0s";
    int64_t diff_s = std::max<int64_t>(0, (now_epoch_ms() - started_ms) / 1000LL);
    int64_t h = diff_s / 3600;
    int64_t m = (diff_s % 3600) / 60;
    int64_t s = diff_s % 60;
    wchar_t buf[48];
    if (h > 0) std::swprintf(buf, 48, L"%lldh %lldm", h, m);
    else if (m > 0) std::swprintf(buf, 48, L"%lldm %02llds", m, s);
    else std::swprintf(buf, 48, L"%llds", s);
    return buf;
}

} // namespace

void StudioChrome::render(GpuRenderer& gpu, MediaScrubber& media, StudioState& st, float elapsed_s) {
    st.hits.clear();
    const float W = gpu.dip_width();
    const float H = gpu.dip_height();
    auto* dc = gpu.d2d();

    auto smoothstep_f = [](float e0, float e1, float x) -> float {
        float u = std::clamp((x - e0) / std::max(1e-4f, e1 - e0), 0.0f, 1.0f);
        return u * u * (3.0f - 2.0f * u);
    };
    const float intro_p = st.intro_active ? std::clamp(st.intro_elapsed / std::max(0.1f, st.intro_duration), 0.0f, 1.0f) : 1.0f;
    const float crown_reveal = st.intro_active ? smoothstep_f(0.62f, 0.88f, intro_p) : 1.0f;
    const float stage_reveal = st.intro_active ? smoothstep_f(0.66f, 0.98f, intro_p) : 1.0f;

    if (stage_reveal > 0.01f && st.view_mode == kViewStage) {
        const bool wrap_stage = (stage_reveal < 0.998f);
        if (wrap_stage) {
            float ease_y = 1.0f - std::pow(1.0f - stage_reveal, 3.5f);
            float dy = (1.0f - ease_y) * 16.0f;
            D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
                D2D1::RectF(0.0f, 0.0f, W, H), nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                D2D1::Matrix3x2F::Translation(0.0f, dy), stage_reveal);
            dc->PushLayer(lp, nullptr);
        }
        render_stage(gpu, media, st, W, H, elapsed_s);
        if (wrap_stage) dc->PopLayer();
    } else if (!st.intro_active) {
        render_stage(gpu, media, st, W, H, elapsed_s);
    }

    if (st.sea_anim > 0.02f && (!st.intro_active || intro_p > 0.50f)) {
        render_sea_mode(gpu, st, W, H, elapsed_s);
    }
    if (st.orbit_anim > 0.02f && (!st.intro_active || intro_p > 0.50f)) {
        render_orbit_mode(gpu, st, W, H, elapsed_s);
    }

    if (stage_reveal > 0.01f) {
        bool hide_std_drawers = (st.view_mode == kViewOrbit && st.orbit_anim > 0.5f && mandate_view_ != nullptr);
        const bool wrap_v = (stage_reveal < 0.998f);
        if (wrap_v) {
            D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
                D2D1::RectF(0.0f, 0.0f, W, H), nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                D2D1::Matrix3x2F::Identity(), stage_reveal);
            dc->PushLayer(lp, nullptr);
        }
        if (!hide_std_drawers && st.left_anim > 0.005f) render_left_veil(gpu, st, W, H);
        if (!hide_std_drawers && st.right_anim > 0.005f) render_right_lens(gpu, st, W, H, elapsed_s);
        if (wrap_v) dc->PopLayer();
    }

    if (crown_reveal > 0.01f) {
        const bool wrap_crown = (crown_reveal < 0.998f);
        if (wrap_crown) {
            float ease_c = 1.0f - std::pow(1.0f - crown_reveal, 3.0f);
            float dy = -(1.0f - ease_c) * 8.0f;
            D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(
                D2D1::RectF(0.0f, 0.0f, W, H), nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                D2D1::Matrix3x2F::Translation(0.0f, dy), crown_reveal);
            dc->PushLayer(lp, nullptr);
        }
        render_top_spectrum(gpu, st, W);
        render_crown_and_corners(gpu, st, W, H);
        if (wrap_crown) dc->PopLayer();
    }

    if (st.pure_anim > 0.02f && stage_reveal > 0.25f) render_pure_whisper(gpu, st, W, H);
    if (st.xray_anim > 0.02f && !st.intro_active) render_xray_astrolabe(gpu, st, W, H);

    if (st.ov.account_popover_anim > 0.01f && !st.intro_active) render_account_switcher_popover(gpu, st, W, H);
    if (st.ov.ultra.mainseat_pop_anim > 0.01f && !st.intro_active) render_mainseat_mandate_popover(gpu, st, W, H, elapsed_s);
    if (st.conv_picker_open && !st.intro_active) render_conv_picker_modal(gpu, st, W, H);
    if (st.ov.new_seat_open && !st.intro_active) render_new_seat_modal(gpu, st, W, H, elapsed_s);
    if (st.ov.collab.new_room_open && !st.intro_active) render_new_room_modal(gpu, st, W, H, elapsed_s);
    if (st.lightbox_open && !st.intro_active) render_lightbox_modal(gpu, media, st, W, H, elapsed_s);
    if (st.ov.settings_anim > 0.01f && !st.intro_active) render_settings_modal(gpu, st, W, H, elapsed_s);

    if (st.intro_active) render_intro_cinema(gpu, st, W, H);

    if (st.toast_timer > 0.01f && !st.toast_text.empty() && !st.intro_active) render_toast(gpu, st, W);
}

void StudioChrome::render_top_spectrum(GpuRenderer& gpu, const StudioState& st, float W) {
    auto* dc = gpu.d2d();
    float alpha = 0.86f * (1.0f - 0.72f * st.pure_anim) * (1.0f - 0.58f * st.xray_anim);
    float seg_w = W / 3.0f;
    struct Seg { float x0, x1; D2D1_COLOR_F c0, c1; };
    Seg segs[3] = {
        { 0.0f, seg_w, rgba(115, 204, 255, 0.0f), rgba(115, 204, 255, (st.agy_online ? 0.80f : 0.28f) * alpha) },
        { seg_w, seg_w * 2.0f,
          st.codex_disabled ? rgba(227, 140, 122, 0.28f * alpha) : rgba(244, 214, 182, 0.92f * alpha),
          st.codex_disabled ? rgba(227, 140, 122, 0.22f * alpha) : rgba(244, 214, 182, 0.54f * alpha) },
        { seg_w * 2.0f, W, rgba(115, 204, 255, (st.dsh_online ? 0.44f : 0.16f) * alpha), rgba(115, 204, 255, 0.0f) }
    };
    for (const auto& s : segs) {
        D2D1_GRADIENT_STOP gs[2] = { { 0.0f, s.c0 }, { 1.0f, s.c1 } };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
        dc->CreateGradientStopCollection(gs, 2, &sc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(s.x0, 0), D2D1::Point2F(s.x1, 0)), sc.Get(), &br);
        dc->FillRectangle(D2D1::RectF(s.x0, 0.0f, s.x1, 1.5f), br.Get());
    }
}

void StudioChrome::render_stage(GpuRenderer& gpu, MediaScrubber& media, StudioState& st, float W, float H, float t) {
    auto* dc = gpu.d2d();
    float stage_opacity = (1.0f - st.pure_anim) * (1.0f - st.sea_anim) * (1.0f - st.orbit_anim);
    if (st.xray_anim > 0.01f) stage_opacity *= (1.0f - 0.985f * st.xray_anim);
    if (!st.rail_pinned && st.left_anim > 0.01f) stage_opacity *= (1.0f - 0.44f * st.left_anim);
    if (st.right_anim > 0.01f) stage_opacity *= (1.0f - 0.38f * st.right_anim);

    if (stage_opacity <= 0.01f) {
        if (st.pure_canvas) add_hit(st, D2D1::RectF(0, 52, W, H), HitKind::PureCanvasBg);
        return;
    }

    float left_pad = st.rail_pinned ? (312.0f * st.left_anim) : 0.0f;
    bool has_blocker_banner = false;
    if (!st.pure_canvas && !st.xray_on() && !st.intro_active) {
        for (const auto& r : st.ov.collab.collab_rooms) {
            if (r.status == "BLOCKED_ALERT") {
                if (!(st.ov.collab.left_section == 1 && st.ov.collab.active_room_id == r.room_id && st.view_mode == kViewStage)) {
                    has_blocker_banner = true;
                }
                break;
            }
        }
    }
    D2D1_RECT_F stage_rc = D2D1::RectF(left_pad, has_blocker_banner ? 94.0f : 52.0f, W, H);

    D2D1_LAYER_PARAMETERS1 lp = D2D1::LayerParameters1(stage_rc, nullptr, D2D1_ANTIALIAS_MODE_PER_PRIMITIVE,
                                                        D2D1::Matrix3x2F::Identity(), stage_opacity);
    dc->PushLayer(lp, nullptr);

    if (st.ov.collab.left_section == 1 && !st.ov.collab.active_room_id.empty()) {
        st.active_pane = 0;
        render_collab_room_stage(gpu, st, stage_rc, t);
    } else if (st.threads.empty()) {
        render_empty_workspace_stage(gpu, st, stage_rc);
    } else if (st.split_open) {
        float mid = (stage_rc.left + stage_rc.right) * 0.5f;
        D2D1_RECT_F left_p = D2D1::RectF(stage_rc.left, stage_rc.top, mid, stage_rc.bottom);
        D2D1_RECT_F right_p = D2D1::RectF(mid, stage_rc.top, stage_rc.right, stage_rc.bottom);
        if (auto* th0 = st.pane_thread(0)) render_thread_pane(gpu, media, st, *th0, left_p, 0, t);
        if (auto* th1 = st.pane_thread(1)) render_thread_pane(gpu, media, st, *th1, right_p, 1, t);
        dc->DrawLine(D2D1::Point2F(mid, stage_rc.top), D2D1::Point2F(mid, stage_rc.bottom - 24.0f),
                     solid(dc, rgba(154, 210, 255, 0.14f)).Get(), 1.0f);
        // Unclipped single global 3-vendor status bar centered across full stage width in split mode
        {
            const bool rem = st.ov.show_remaining_pct;
            char line2[232];
            int a5 = rem ? st.ov.agy_rem_5h : st.agy_pct;
            int a7 = rem ? st.ov.agy_rem_7d : st.agy_7d_pct;
            int c7 = rem ? st.ov.codex_rem_7d : st.codex_7d_pct;
            if (st.ov.codex_has_5h) {
                int c5 = rem ? st.ov.codex_rem_5h : st.codex_pct;
                std::snprintf(line2, sizeof(line2), "三端%s  ·  Antigravity 5H %d%%/7D %d%%  ·  Codex [%s] 5H %d%%/7D %d%%  ·  DeepSeek 余额 ¥%.2f (今日 ¥%.2f)",
                              rem ? "余量" : "已用", a5, a7, st.ov.codex_plan_tier.c_str(), c5, c7, st.ov.dsh_balance_cny, st.ov.dsh_today_cny);
            } else {
                std::snprintf(line2, sizeof(line2), "三端%s  ·  Antigravity 5H %d%%/7D %d%%  ·  Codex [%s] 7D %d%%%s  ·  DeepSeek 余额 ¥%.2f (今日 ¥%.2f)",
                              rem ? "余量" : "已用", a5, a7, st.ov.codex_plan_tier.c_str(), c7,
                              st.codex_disabled ? "(熔断)" : "", st.ov.dsh_balance_cny, st.ov.dsh_today_cny);
            }
            float ty2 = stage_rc.bottom - 20.0f;
            gpu.draw_tracked_text(utf8_w(line2), gpu.fonts().mono_xs.Get(),
                                  D2D1::RectF(stage_rc.left + 20.0f, ty2, stage_rc.right - 20.0f, ty2 + 14.0f),
                                  solid(dc, rgba(132, 168, 202, 0.62f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER, false, true);
        }
    } else {
        st.active_pane = 0;
        if (auto* th = st.pane_thread(0)) render_thread_pane(gpu, media, st, *th, stage_rc, 0, t);
    }

    dc->PopLayer();
    render_global_blocker_strip(gpu, st, W, left_pad);
}

const ExecutionProgressState* StudioChrome::resolve_pane_exec_progress(const StudioState& st, const std::string& tid, int /*pane_idx*/) const {
    auto it = st.exec_progress.find(tid);
    if (it != st.exec_progress.end() && (!it->second.steps.empty() || !it->second.focus.empty())) {
        return &it->second;
    }
    return nullptr;
}

float StudioChrome::measure_exec_progress_height(const StudioState& st, const ExecutionProgressState* ep) const {
    if (!ep) return 0.0f;
    float status_h = 26.0f;
    if (!st.exec_card_expanded || ep->steps.empty()) return status_h + 6.0f;
    int shown = std::min<int>(static_cast<int>(ep->steps.size()), 7);
    return 14.0f + static_cast<float>(shown) * 22.0f + status_h + 10.0f;
}

void StudioChrome::render_execution_progress(GpuRenderer& gpu, StudioState& st, const ExecutionProgressState& ep,
                                             float x0, float x1, float y_bottom, float t) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float status_h = 24.0f;
    int shown = std::min<int>(static_cast<int>(ep.steps.size()), 7);
    float card_h = (st.exec_card_expanded && shown > 0) ? (12.0f + static_cast<float>(shown) * 22.0f) : 0.0f;
    float y_status = y_bottom - status_h;
    float y_card_top = y_status - (card_h > 0.0f ? card_h + 7.0f : 0.0f);

    if (card_h > 0.0f) {
        D2D1_RECT_F crc = D2D1::RectF(x0, y_card_top, x1, y_card_top + card_h);
        D2D1_GRADIENT_STOP hgs[4] = {
            { 0.00f, rgba(2, 8, 20, 0.08f) },
            { 0.10f, rgba(3, 11, 24, 0.62f) },
            { 0.90f, rgba(3, 11, 24, 0.62f) },
            { 1.00f, rgba(2, 8, 20, 0.08f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> hsc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> hbr;
        dc->CreateGradientStopCollection(hgs, 4, &hsc);
        dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ crc.left, crc.top }, { crc.right, crc.top }), hsc.Get(), &hbr);
        dc->FillRectangle(crc, hbr.Get());
        draw_horiz_fade_line(dc, crc.left + 8.0f, crc.right - 8.0f, crc.top + 0.5f, rgba(176, 222, 255, 0.34f), 0.85f);
        draw_horiz_fade_line(dc, crc.left + 20.0f, crc.right - 20.0f, crc.bottom - 0.5f, rgba(164, 210, 246, 0.16f), 0.7f);

        float ry = crc.top + 6.0f;
        for (int i = 0; i < shown; ++i) {
            const auto& step = ep.steps[static_cast<size_t>(i)];
            float cx = crc.left + 16.0f, cy = ry + 11.0f;

            if (step.status == "in_progress") {
                D2D1_GRADIENT_STOP ags[3] = {
                    { 0.0f, rgba(132, 208, 255, 0.00f) },
                    { 0.18f, rgba(132, 208, 255, 0.09f) },
                    { 1.0f, rgba(132, 208, 255, 0.00f) }
                };
                Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> asc;
                Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> abr;
                dc->CreateGradientStopCollection(ags, 3, &asc);
                dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ crc.left, ry }, { crc.right, ry }), asc.Get(), &abr);
                dc->FillRectangle(D2D1::RectF(crc.left, ry, crc.right, ry + 22.0f), abr.Get());

                static constexpr float dx[4] = { -2.4f, 2.4f, 2.4f, -2.4f };
                static constexpr float dy[4] = { -2.4f, -2.4f, 2.4f, 2.4f };
                for (int d = 0; d < 4; ++d) {
                    float phase = t * 4.0f - static_cast<float>(d) * 1.15f;
                    float a = 0.25f + 0.75f * (0.5f + 0.5f * std::sin(phase));
                    dc->FillEllipse(D2D1::Ellipse({ cx + dx[d], cy + dy[d] }, 1.55f, 1.55f),
                                    solid(dc, rgba(246, 224, 194, a)).Get());
                }
            } else if (step.status == "done") {
                draw_mini_star(dc, cx, cy, 4.4f, false, 0.82f);
            } else if (step.status == "failed") {
                auto xb = solid(dc, rgba(232, 134, 120, 0.92f));
                dc->DrawLine({ cx - 2.6f, cy - 2.6f }, { cx + 2.6f, cy + 2.6f }, xb.Get(), 1.15f);
                dc->DrawLine({ cx + 2.6f, cy - 2.6f }, { cx - 2.6f, cy + 2.6f }, xb.Get(), 1.15f);
            } else {
                D2D1::Matrix3x2F prev;
                dc->GetTransform(&prev);
                dc->SetTransform(D2D1::Matrix3x2F::Rotation(45.0f, { cx, cy }) * prev);
                dc->DrawRectangle(D2D1::RectF(cx - 2.4f, cy - 2.4f, cx + 2.4f, cy + 2.4f),
                                  solid(dc, rgba(164, 202, 234, 0.44f)).Get(), 0.85f);
                dc->SetTransform(prev);
            }

            D2D1_COLOR_F tc = (step.status == "in_progress")
                ? rgba(250, 253, 255, 0.96f)
                : (step.status == "done" ? rgba(168, 202, 230, 0.56f) : rgba(206, 224, 242, 0.80f));
            gpu.draw_tracked_text(utf8_w(step.title), f.body_sub.Get(),
                                  D2D1::RectF(crc.left + 32.0f, ry + 2.5f, crc.right - 10.0f, ry + 20.5f),
                                  solid(dc, tc).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, true, true);
            ry += 22.0f;
        }
    }

    D2D1_RECT_F srow = D2D1::RectF(x0, y_status, x1, y_bottom);
    bool sh = pt_in_rect(st.cursor_x, st.cursor_y, srow);
    int done_cnt = 0;
    for (const auto& s : ep.steps) if (s.status == "done") ++done_cnt;

    std::wstring focus_txt = ep.focus.empty()
        ? (L"实时步骤同步（" + utf8_w(ep.platform) + L" · " + std::to_wstring(done_cnt) + L"/" + std::to_wstring(ep.steps.size()) + L"）")
        : utf8_w(ep.focus);
    std::wstring timer_txt = ep.running
        ? (format_elapsed_ms(ep.started_ms) + (st.exec_card_expanded ? L"  ▾" : L"  ›"))
        : (std::to_wstring(done_cnt) + L"/" + std::to_wstring(ep.steps.size()) + (st.exec_card_expanded ? L"  ▾" : L"  ›"));

    gpu.draw_tracked_text(focus_txt, f.body_sub.Get(),
                          D2D1::RectF(x0 + 8.0f, y_status + 3.0f, x1 - 92.0f, y_bottom),
                          solid(dc, sh ? rgba(232, 244, 255, 0.92f) : rgba(164, 190, 216, 0.72f)).Get(),
                          0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    gpu.draw_tracked_text(timer_txt, f.mono_sm.Get(),
                          D2D1::RectF(x1 - 96.0f, y_status + 5.0f, x1 - 6.0f, y_bottom),
                          solid(dc, ep.running ? rgba(214, 232, 248, 0.82f) : rgba(154, 184, 212, 0.66f)).Get(),
                          0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    if (!st.pure_canvas && !st.xray_on() && !st.lightbox_open && !st.conv_picker_open) {
        add_hit(st, srow, HitKind::ExecProgressToggle);
    }
}

} // namespace shuji
