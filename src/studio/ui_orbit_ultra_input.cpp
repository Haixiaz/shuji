// Module A-3: ShuJi Star-Arc Orbit + Mainseat Popover + Observatory Input & Animation Controller (Cleanroom, <= 405L, UTF-8 LF)
#include "ui_chrome.hpp"
#include "ui_celestial_mandate.hpp"
#include "ui_draw_util.hpp"
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "../mandate_core/mandate_db.hpp"
#include "../mandate_ui/mandate_board_view.hpp"
#endif
#include <algorithm>
#include <cmath>

namespace shuji {

#ifdef SHUJI_ENABLE_MANDATE_TAB
using namespace uidraw;
namespace mui = shuji::mandate_ui;

void StudioChrome::tick_orbit_ultra(StudioState& st, float dt, float /*elapsed_s*/) {
    auto& u = st.ov.ultra;
    auto spring_to = [&](float& v, float target, float k_stiff, float eps = 0.002f) {
        float k = 1.0f - std::exp(-k_stiff * dt);
        v += (target - v) * k;
        if (std::abs(v - target) < eps) v = target;
    };
    bool modal_open = st.lightbox_open || st.conv_picker_open || st.ov.settings_open || st.ov.new_seat_open;
    bool in_orbit = (st.view_mode == kViewOrbit && !st.pure_canvas && !modal_open);
    spring_to(u.left_anim, (in_orbit && (u.left_pinned || u.left_open)) ? 1.0f : 0.0f, 16.5f);
    spring_to(u.right_anim, (in_orbit && (u.right_pinned || u.right_open)) ? 1.0f : 0.0f, 16.5f);
    bool want_pop = (st.view_mode == kViewStage && u.mainseat_pop_open && !st.pure_canvas && !st.xray_on() && !modal_open);
    spring_to(u.mainseat_pop_anim, want_pop ? 1.0f : 0.0f, 19.0f);
    u.mainseat_scroll_target_x = std::clamp(u.mainseat_scroll_target_x, 0.0f, u.mainseat_max_scroll_x);
    spring_to(u.mainseat_scroll_x, u.mainseat_scroll_target_x, 18.0f, 0.25f);
    if (mandate_view_) {
        celestial::step_camera_inertia(mandate_view_->ui_state_mut().mesh_cam, dt);
    }
}

void StudioChrome::open_mandate_in_orbit(StudioState& st, const std::string& mandate_id) {
    if (mandate_view_ && !mandate_id.empty()) {
        mandate_view_->select_task(mandate_id);
    }
    st.ov.ultra.mainseat_pop_open = false;
    st.ov.ultra.right_pinned = true;
    st.ov.ultra.right_open = true;
    set_view_mode(st, kViewOrbit);
    show_toast(st, "已切入星轨天穹详情：" + mandate_id);
}

void StudioChrome::jump_to_mandate_actor(StudioState& st, const std::string& actor, const std::string& /*mandate_id*/) {
    std::string target_tid;
    std::string lo_actor = to_lower_ascii(mandate::alias_seat_zh(actor) + " " + actor);
    for (const auto& [tid, th] : st.threads) {
        std::string hay = to_lower_ascii(th.id + " " + th.seat + " " + th.title + " " + th.session_id + " " + th.platform);
        if (!actor.empty() && actor.size() >= 6 && hay.find(to_lower_ascii(actor.substr(0, 8))) != std::string::npos) {
            target_tid = tid; break;
        }
    }
    if (target_tid.empty() && !lo_actor.empty()) {
        struct KeyPair { const char* needle; const char* match; };
        const KeyPair kps[] = {
            { "核心", "核心" }, { "引擎", "引擎" }, { "界面", "前端" }, { "渲染", "渲染" },
            { "工具", "维护" }, { "维护", "维护" }, { "复核", "架构" }, { "架构", "架构" },
            { "主理", "架构" }, { "文档", "发布" }, { "发布", "发布" },
            { "codex", "codex" }, { "dsh", "deepseek" }, { "deepseek", "deepseek" }
        };
        for (const auto& kp : kps) {
            if (lo_actor.find(kp.needle) == std::string::npos) continue;
            for (const auto& [tid, th] : st.threads) {
                std::string hay = to_lower_ascii(th.id + " " + th.seat + " " + th.title + " " + th.platform);
                if (hay.find(kp.match) != std::string::npos) { target_tid = tid; break; }
            }
            if (!target_tid.empty()) break;
        }
    }
    if (!target_tid.empty()) {
        st.ov.ultra.mainseat_pop_open = false;
        set_view_mode(st, kViewStage);
        select_thread(st, target_tid);
        show_toast(st, "已定位至对应席位对话：" + st.threads[target_tid].seat);
        return;
    }
    show_toast(st, "已定位席位：" + mandate::alias_seat_zh(actor));
}

bool StudioChrome::handle_ultra_mouse_move(StudioState& st, float x, float y, float w, float h) {
    if (!mandate_view_) return false;
    auto& u = st.ov.ultra;
    if (st.view_mode != kViewOrbit || st.pure_canvas || st.lightbox_open || st.conv_picker_open || st.ov.settings_open) {
        return false;
    }
    auto& uis = mandate_view_->ui_state_mut();
    uis.cursor_x = x; uis.cursor_y = y;

    if (u.dragging_splitter == 1) {
        u.left_w = std::clamp(u.split_drag_sw + (x - u.split_drag_sx), 280.0f, std::min(480.0f, w * 0.34f));
        return true;
    }
    if (u.dragging_splitter == 2) {
        u.right_w = std::clamp(u.split_drag_sw - (x - u.split_drag_sx), 310.0f, std::min(520.0f, w * 0.36f));
        return true;
    }
    if (u.dragging_sky_mesh) {
        float dx = x - u.sky_drag_lx, dy = y - u.sky_drag_ly;
        if (std::hypot(x - u.sky_drag_sx, y - u.sky_drag_sy) > 4.0f) u.sky_drag_moved = true;
        if (u.dragging_sky_pan) { uis.mesh_cam.mesh_pan_x += dx; uis.mesh_cam.mesh_pan_y += dy; }
        else {
            uis.mesh_cam.mesh_yaw += dx * 0.008f;
            uis.mesh_cam.mesh_pitch = std::clamp(uis.mesh_cam.mesh_pitch + dy * 0.007f, -1.22f, 1.22f);
            uis.mesh_cam.vel_yaw = dx * 0.004f; uis.mesh_cam.vel_pitch = dy * 0.003f;
        }
        u.sky_drag_lx = x; u.sky_drag_ly = y;
        return true;
    }

    if (x <= 34.0f && y > 54.0f && y < h - 52.0f) u.left_open = true;
    else if (!u.left_pinned && u.left_open && x > u.left_w + 34.0f && uis.active_field != "search") u.left_open = false;

    if (x >= w - 34.0f && y > 54.0f && y < h - 52.0f) u.right_open = true;
    else if (!u.right_pinned && u.right_open && x < w - u.right_w - 34.0f && uis.active_field.empty()) u.right_open = false;

    u.hovered_holo_id.clear();
    u.hovered_holo_tip.clear();
    const bool in_side_veil = (u.left_anim > 0.05f && pt_in_rect(x, y, u.left_drawer_rect))
                           || (u.right_anim > 0.05f && pt_in_rect(x, y, u.right_drawer_rect));
    if (!in_side_veil) {
        for (int i = static_cast<int>(u.holo_hits.size()) - 1; i >= 0; --i) {
            if (pt_in_rect(x, y, u.holo_hits[static_cast<size_t>(i)].rc)) {
                const auto& hh = u.holo_hits[static_cast<size_t>(i)];
                u.hovered_holo_id = hh.id; u.hovered_holo_tip = hh.tooltip;
                u.hovered_holo_x = x; u.hovered_holo_y = y;
                break;
            }
        }
        const auto* vh = celestial::hit_test_viz(uis.viz_hits, x, y);
        uis.hovered_viz_id = vh ? vh->id : "";
        uis.hovered_viz_tooltip = vh ? vh->tooltip : "";
        uis.hovered_viz_x = x; uis.hovered_viz_y = y;
    } else {
        uis.hovered_viz_id.clear();
        uis.hovered_viz_tooltip.clear();
    }
    return false;
}

bool StudioChrome::handle_ultra_mouse_down(StudioState& st, float x, float y, float /*w*/, float /*h*/, bool right_btn, bool shift) {
    if (!mandate_view_) return false;
    auto& u = st.ov.ultra;
    if (st.view_mode != kViewOrbit || st.pure_canvas || st.lightbox_open || st.conv_picker_open || st.ov.settings_open) {
        return false;
    }
    if (y < 52.0f) return false;

    auto& uis = mandate_view_->ui_state_mut();
    for (int i = static_cast<int>(st.hits.size()) - 1; i >= 0; --i) {
        const auto& hr = st.hits[static_cast<size_t>(i)];
        if (!pt_in_rect(x, y, hr.rect)) continue;
        if (hr.kind == HitKind::OrbitSplitLeft && !right_btn) { u.dragging_splitter = 1; u.split_drag_sx = x; u.split_drag_sw = u.left_w; return true; }
        if (hr.kind == HitKind::OrbitSplitRight && !right_btn) { u.dragging_splitter = 2; u.split_drag_sx = x; u.split_drag_sw = u.right_w; return true; }
        if (handle_ultra_hit(st, hr)) return true;
    }

    if (!right_btn) {
        for (int i = static_cast<int>(uis.hits.size()) - 1; i >= 0; --i) {
            const auto& mh = uis.hits[static_cast<size_t>(i)];
            if (!pt_in_rect(x, y, mh.rc)) continue;
            if (mh.kind == mui::UiHitKind::NodeHudJump) {
                for (const auto& e : mandate_view_->snapshot().active_events) {
                    if (e.event_id == mh.sarg) { jump_to_mandate_actor(st, e.to_actor.empty() ? e.from_actor : e.to_actor, e.mandate_id); return true; }
                }
            }
            if (mh.kind == mui::UiHitKind::CardJumpConv) {
                for (const auto& tk : mandate_view_->snapshot().tasks) {
                    if (tk.mandate_id == mh.sarg) { jump_to_mandate_actor(st, tk.actual_executor.empty() ? tk.dispatched_to : tk.actual_executor, tk.mandate_id); return true; }
                }
            }
            mandate_view_->dispatch_ui_hit(mh);
            if (!uis.toast_text.empty() && uis.toast_timer > 0.0f) { show_toast(st, uis.toast_text); uis.toast_timer = 0.0f; }
            return true;
        }
    }

    if ((u.left_anim > 0.05f && pt_in_rect(x, y, u.left_drawer_rect)) ||
        (u.right_anim > 0.05f && pt_in_rect(x, y, u.right_drawer_rect))) {
        uis.active_field.clear();
        return true;
    }

    if (!right_btn) {
        for (int i = static_cast<int>(u.holo_hits.size()) - 1; i >= 0; --i) {
            const auto& hh = u.holo_hits[static_cast<size_t>(i)];
            if (pt_in_rect(x, y, hh.rc)) {
                jump_to_mandate_actor(st, hh.jump_actor, hh.jump_mandate_id);
                return true;
            }
        }
    }

    uis.active_field.clear();
    if (pt_in_rect(x, y, u.sky_rect)) {
        u.dragging_sky_mesh = true;
        u.dragging_sky_pan = (right_btn || shift);
        u.sky_drag_moved = false;
        u.sky_drag_sx = u.sky_drag_lx = x;
        u.sky_drag_sy = u.sky_drag_ly = y;
        uis.mesh_cam.vel_yaw = uis.mesh_cam.vel_pitch = 0.0f;
        return true;
    }
    return false;
}

bool StudioChrome::handle_ultra_mouse_up(StudioState& st) {
    auto& u = st.ov.ultra;
    if (u.dragging_splitter != 0) { u.dragging_splitter = 0; return true; }
    if (u.dragging_sky_mesh && mandate_view_) {
        bool was_click = !u.sky_drag_moved && !u.dragging_sky_pan;
        u.dragging_sky_mesh = false;
        if (was_click) {
            auto& uis = mandate_view_->ui_state_mut();
            const auto* vh = celestial::hit_test_viz(uis.viz_hits, st.cursor_x, st.cursor_y);
            if (vh) {
                if (vh->kind == "galaxy_mandate") mandate_view_->select_task(vh->id);
                else mandate_view_->dispatch_viz_click(*vh);
            } else {
                uis.selected_event_id.clear();
            }
        }
        return true;
    }
    return false;
}

bool StudioChrome::handle_ultra_double_click(StudioState& st, float x, float y) {
    if (!mandate_view_ || st.view_mode != kViewOrbit) return false;
    auto& uis = mandate_view_->ui_state_mut();
    const auto* vh = celestial::hit_test_viz(uis.viz_hits, x, y);
    if (vh) {
        if (vh->kind == "galaxy_mandate") {
            for (const auto& tk : mandate_view_->snapshot().tasks) {
                if (tk.mandate_id == vh->id) {
                    jump_to_mandate_actor(st, tk.actual_executor.empty() ? tk.dispatched_to : tk.actual_executor, tk.mandate_id);
                    return true;
                }
            }
            mandate_view_->select_task(vh->id);
            return true;
        }
        for (const auto& e : mandate_view_->snapshot().active_events) {
            if (e.event_id == vh->id) { jump_to_mandate_actor(st, e.to_actor.empty() ? e.from_actor : e.to_actor, e.mandate_id); return true; }
        }
    }
    return false;
}

bool StudioChrome::handle_ultra_mouse_wheel(StudioState& st, float x, float y, float delta, float /*w*/, float /*h*/) {
    auto& u = st.ov.ultra;
    if (st.view_mode == kViewStage && u.mainseat_pop_open && pt_in_rect(x, y, u.mainseat_pop_rect)) {
        u.mainseat_scroll_target_x = std::clamp(u.mainseat_scroll_target_x - delta * 124.0f, 0.0f, u.mainseat_max_scroll_x);
        return true;
    }
    if (!mandate_view_ || st.view_mode != kViewOrbit || st.pure_canvas) return false;
    auto& uis = mandate_view_->ui_state_mut();
    if (u.left_anim > 0.5f && pt_in_rect(x, y, u.left_drawer_rect)) {
        uis.cards_scroll = std::clamp(uis.cards_scroll - delta * 64.0f, 0.0f, uis.cards_max_scroll);
        return true;
    }
    if (u.right_anim > 0.5f && pt_in_rect(x, y, u.right_drawer_rect)) {
        uis.right_scroll = std::clamp(uis.right_scroll - delta * 64.0f, 0.0f, uis.right_max_scroll);
        return true;
    }
    if (pt_in_rect(x, y, u.sky_rect)) {
        uis.mesh_cam.mesh_zoom = std::clamp(uis.mesh_cam.mesh_zoom * (delta > 0.0f ? 1.12f : 0.90f), 0.45f, 2.8f);
        return true;
    }
    return false;
}

bool StudioChrome::handle_ultra_key_down(StudioState& st, WPARAM vk, bool /*shift*/, bool ctrl) {
    auto& u = st.ov.ultra;
    if (vk == VK_ESCAPE && st.view_mode == kViewStage && u.mainseat_pop_open) {
        u.mainseat_pop_open = false;
        return true;
    }
    if (!mandate_view_ || st.view_mode != kViewOrbit) return false;
    if (ctrl && (vk == 'K' || vk == 'k')) {
        u.left_open = true;
        mandate_view_->ui_state_mut().active_field = "search";
        return true;
    }
    return mandate_view_->on_key_down(vk, ctrl);
}

bool StudioChrome::handle_ultra_char(StudioState& st, wchar_t ch) {
    if (!mandate_view_ || st.view_mode != kViewOrbit) return false;
    return mandate_view_->on_char(ch);
}

bool StudioChrome::handle_ultra_ime(StudioState& st, const std::wstring& comp, bool finalized) {
    if (!mandate_view_ || st.view_mode != kViewOrbit || !mandate_view_->has_active_field()) return false;
    mandate_view_->on_ime(comp, finalized);
    return true;
}

bool StudioChrome::handle_ultra_hit(StudioState& st, const HitRect& hr) {
    auto& u = st.ov.ultra;
    switch (hr.kind) {
    case HitKind::OrbitPinLeft:
        u.left_pinned = !u.left_pinned; u.left_open = u.left_pinned;
        show_toast(st, u.left_pinned ? "已钉住左侧任务脉络" : "左侧帷幕已切回边缘热区自动收放");
        return true;
    case HitKind::OrbitPinRight:
        u.right_pinned = !u.right_pinned; u.right_open = u.right_pinned;
        show_toast(st, u.right_pinned ? "已钉住右侧任务详情" : "右侧帷幕已切回边缘热区自动收放");
        return true;
    case HitKind::OrbitEdgeRevealLeft: u.left_open = true; return true;
    case HitKind::OrbitEdgeRevealRight: u.right_open = true; return true;
    case HitKind::OrbitJumpTaskConv:
        if (mandate_view_) {
            for (const auto& tk : mandate_view_->snapshot().tasks) {
                if (tk.mandate_id == hr.str_arg) {
                    jump_to_mandate_actor(st, tk.actual_executor.empty() ? tk.dispatched_to : tk.actual_executor, tk.mandate_id);
                    return true;
                }
            }
        }
        return true;
    case HitKind::MainseatMandateToggle:
        u.mainseat_pop_open = !u.mainseat_pop_open;
        if (u.mainseat_pop_open) { u.mainseat_scroll_x = u.mainseat_scroll_target_x = 0.0f; }
        return true;
    case HitKind::MainseatMandateBackdrop: u.mainseat_pop_open = false; return true;
    case HitKind::MainseatMandateBody: return true;
    case HitKind::MainseatMandatePart:
        u.mainseat_part_idx = std::clamp(hr.int_arg, 0, 4);
        u.mainseat_scroll_x = u.mainseat_scroll_target_x = 0.0f;
        return true;
    case HitKind::MainseatMandateScroll:
        u.mainseat_scroll_target_x = std::clamp(u.mainseat_scroll_target_x + static_cast<float>(hr.int_arg) * 300.0f, 0.0f, u.mainseat_max_scroll_x);
        return true;
    case HitKind::MainseatMandateOpenOrbit:
    case HitKind::ObsMandateOpenOrbit:
        open_mandate_in_orbit(st, hr.str_arg);
        return true;
    case HitKind::MainseatMandateJumpConv:
    case HitKind::ObsMandateJumpConv: {
        auto bar = hr.str_arg.find('|');
        std::string mid = (bar != std::string::npos) ? hr.str_arg.substr(0, bar) : hr.str_arg;
        std::string actor = (bar != std::string::npos) ? hr.str_arg.substr(bar + 1) : "";
        jump_to_mandate_actor(st, actor, mid);
        return true;
    }
    case HitKind::ObsMandatePart:
        u.obs_part_idx = std::clamp(hr.int_arg, 0, 4);
        u.obs_show_archived = false;
        st.lens_scroll_target = 0.0f;
        return true;
    case HitKind::ObsMandateArchiveToggle:
        u.obs_show_archived = !u.obs_show_archived;
        st.lens_scroll_target = 0.0f;
        return true;
    case HitKind::ObsMandateDeferredToggle:
        u.obs_deferred_expanded = !u.obs_deferred_expanded;
        return true;
    case HitKind::ObsMandateToggleSteps:
        if (mandate_view_) {
            auto& ex = mandate_view_->ui_state_mut().expanded_steps;
            if (ex.count(hr.str_arg)) ex.erase(hr.str_arg); else ex.insert(hr.str_arg);
        }
        return true;
    default: return false;
    }
}

HCURSOR StudioChrome::get_ultra_cursor(const StudioState& st) const {
    const auto& u = st.ov.ultra;
    if (u.dragging_splitter != 0) return LoadCursorW(nullptr, IDC_SIZEWE);
    if (u.dragging_sky_mesh) return LoadCursorW(nullptr, IDC_SIZEALL);
    if (st.view_mode == kViewOrbit && mandate_view_) {
        for (const auto& mh : mandate_view_->ui_state().hits) {
            if (pt_in_rect(st.cursor_x, st.cursor_y, mh.rc)) {
                return LoadCursorW(nullptr, mh.ibeam ? IDC_IBEAM : IDC_HAND);
            }
        }
        if (!u.hovered_holo_id.empty()) return LoadCursorW(nullptr, IDC_HAND);
    }
    return nullptr;
}
#else
void StudioChrome::tick_orbit_ultra(StudioState&, float, float) {}
void StudioChrome::open_mandate_in_orbit(StudioState&, const std::string&) {}
void StudioChrome::jump_to_mandate_actor(StudioState&, const std::string&, const std::string&) {}
bool StudioChrome::handle_ultra_mouse_move(StudioState&, float, float, float, float) { return false; }
bool StudioChrome::handle_ultra_mouse_down(StudioState&, float, float, float, float, bool, bool) { return false; }
bool StudioChrome::handle_ultra_mouse_up(StudioState&) { return false; }
bool StudioChrome::handle_ultra_double_click(StudioState&, float, float) { return false; }
bool StudioChrome::handle_ultra_mouse_wheel(StudioState&, float, float, float, float, float) { return false; }
bool StudioChrome::handle_ultra_key_down(StudioState&, WPARAM, bool, bool) { return false; }
bool StudioChrome::handle_ultra_char(StudioState&, wchar_t) { return false; }
bool StudioChrome::handle_ultra_ime(StudioState&, const std::wstring&, bool) { return false; }
bool StudioChrome::handle_ultra_hit(StudioState&, const HitRect&) { return false; }
HCURSOR StudioChrome::get_ultra_cursor(const StudioState&) const { return nullptr; }
#endif

} // namespace shuji
