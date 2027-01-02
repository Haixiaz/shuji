// Pure Deterministic 0.0px-Locked 3D Constellation Solver Implementation (Cleanroom, <= 435L, UTF-8 LF)
// Zero side effects, zero mutation: identical (sx, sy) drives both D3D11 HLSL Linear HDR stars and D2D typography.
#include "ui_orbit_hdr_layout.hpp"
#include "ui_i18n.hpp"
#include <algorithm>
#include <cmath>
#include <unordered_set>

namespace shuji::celestial {

#ifdef SHUJI_ENABLE_MANDATE_TAB
using namespace uidraw;

namespace {

struct Vec3 { float x = 0.0f, y = 0.0f, z = 0.0f; };

Vec3 rotate_3d(Vec3 v, float yaw, float pitch) {
    float cy = std::cos(yaw), sy = std::sin(yaw);
    float x1 = v.x * cy + v.z * sy;
    float z1 = -v.x * sy + v.z * cy;
    float cp = std::cos(pitch), sp = std::sin(pitch);
    float y2 = v.y * cp - z1 * sp;
    float z2 = v.y * sp + z1 * cp;
    return { x1, y2, z2 };
}

void project_3d(Vec3 v, float yaw, float pitch, float cx, float cy, float sx_scale, float sy_scale,
                float& out_x, float& out_y, float& out_z, float& out_p) {
    Vec3 r = rotate_3d(v, yaw, pitch);
    const float focal = 4.8f;
    out_p = focal / std::max(1.55f, focal - r.z);
    out_x = cx + r.x * sx_scale * out_p;
    out_y = cy + r.y * sy_scale * out_p;
    out_z = r.z;
}

float part_y_band(mandate::MandatePartition p) {
    switch (p) {
    case mandate::MandatePartition::EngineCore:  return -0.34f;
    case mandate::MandatePartition::NativeUi:    return  0.02f;
    case mandate::MandatePartition::Toolchain:   return  0.34f;
    case mandate::MandatePartition::DocsRelease: return  0.54f;
    default:                                     return  0.0f;
    }
}

bool is_multi_seat_task(const mandate::MandateTask& tk) {
    const std::string& e = tk.actual_executor;
    return (e.find('+') != std::string::npos) || (e.find('/') != std::string::npos)
        || (e.find("双") != std::string::npos) || (!tk.dispatched_to.empty() && !e.empty() && tk.dispatched_to != e);
}

float estimate_text_px(const std::wstring& w, float cjk_px, float ascii_px) {
    float px = 0.0f;
    for (wchar_t ch : w) {
        px += (ch >= 0x2E80) ? cjk_px : ((ch == L' ') ? (ascii_px * 0.6f) : ascii_px);
    }
    return px;
}

float estimate_star_label_half_w(const OrbitHdrStar& s, bool veils_open, bool en_mode) {
    auto maybe_en = [&](const std::string& raw) -> std::wstring {
        std::wstring w = utf8_to_wide(raw);
        return en_mode ? i18n::translate_en(w) : w;
    };
    if (s.is_primary) {
        float r1 = estimate_text_px(maybe_en(s.d_code + " · " + s.status_zh), 11.4f, 6.8f) + 24.0f;
        float r2 = estimate_text_px(maybe_en(s.title_zh), 13.8f, 7.6f) + 10.0f;
        float max_half = veils_open ? (en_mode ? 96.0f : 86.0f) : (en_mode ? 122.0f : 108.0f);
        return std::clamp(std::max(r1, r2) * 0.5f + 6.0f, 66.0f, max_half);
    }
    float cw = estimate_text_px(maybe_en(s.title_zh), 11.6f, 6.8f) + 14.0f;
    return std::clamp(cw * 0.5f + 4.0f, 40.0f, en_mode ? 72.0f : 60.0f);
}

} // namespace

icons::VendorKind resolve_actor_vendor(const std::string& actor) {
    std::string lo = to_lower_ascii(actor);
    if (lo.find("codex") != std::string::npos || lo.find("cdx") != std::string::npos) {
        return icons::VendorKind::Codex;
    }
    if (lo.find("dsh") != std::string::npos || lo.find("deepseek") != std::string::npos) {
        return icons::VendorKind::Dsh;
    }
    return icons::VendorKind::Agy;
}

icons::VendorKind resolve_mandate_vendor(const mandate::MandateTask& tk) {
    if (!tk.actual_executor.empty()) {
        auto v = resolve_actor_vendor(tk.actual_executor);
        if (v != icons::VendorKind::Agy) return v;
    }
    if (!tk.dispatched_to.empty()) {
        auto v = resolve_actor_vendor(tk.dispatched_to);
        if (v != icons::VendorKind::Agy) return v;
    }
    return resolve_actor_vendor(tk.title + " " + tk.mandate_id);
}

std::string make_constellation_short_title(const std::string& raw, size_t max_chars) {
    std::string s = clean_title_zh(raw);
    std::wstring w = utf8_to_wide(s);
    if (w.size() > 4 && w[0] == L'[') {
        size_t rb = w.find(L']');
        if (rb != std::wstring::npos && rb < 14 && rb + 1 < w.size()) {
            w = w.substr(rb + 1);
            while (!w.empty() && (w[0] == L' ' || w[0] == L'·' || w[0] == L'-')) w.erase(w.begin());
        }
    }
    if (w.size() <= max_chars) return wide_to_utf8(w);
    return wide_to_utf8(w.substr(0, max_chars > 1 ? max_chars - 1 : 1)) + "…";
}

std::string compact_star_status_zh(const mandate::MandateTask& tk) {
    if (tk.is_archived) return "已归档";
    if (tk.route_health == "awaiting_producer_signoff") return "待拍板";
    if (tk.rework_active || tk.route_health == "reopened_kickback") return "返修";
    if (mandate::is_true_alert_task(tk)) return "告警";
    if (tk.route_health == "completed_verified") return "已核验";
    if (tk.route_health == "deferred_backlog") return "挂起";
    return "流转中";
}

OrbitConstellationLayout compute_orbit_hdr_constellation(
    const StudioState& st,
    const mandate::MandateSnapshot& snap,
    const mandate_ui::MandateUiState& uis,
    float W, float H, float t) {
    OrbitConstellationLayout lay{};
    const auto& u = st.ov.ultra;
    const bool en_mode = (st.ov.ui_language == "en-US");
    const float lw = std::clamp(u.left_w, 280.0f, std::min(460.0f, W * 0.32f));
    const float rw = std::clamp(u.right_w, 330.0f, std::min(520.0f, W * 0.36f));
    lay.left_inset = lw * u.left_anim;
    lay.right_inset = rw * u.right_anim;

    const float pad_l = 28.0f;
    const float pad_r = 30.0f;
    lay.safe_left = pad_l + lay.left_inset;
    lay.safe_right = W - pad_r - lay.right_inset;
    if (lay.safe_right < lay.safe_left + 180.0f) {
        const float mid = (lay.safe_left + lay.safe_right) * 0.5f;
        lay.safe_left = std::max(12.0f, mid - 90.0f);
        lay.safe_right = std::min(W - 12.0f, mid + 90.0f);
    }

    const float top_y = 58.0f;
    const float bot_y = H - 46.0f;
    const float split_y = std::clamp(top_y + (bot_y - top_y) * 0.565f, top_y + 230.0f, bot_y - 210.0f);

    lay.sky_rc = D2D1::RectF(lay.safe_left - 8.0f, top_y, lay.safe_right + 8.0f, split_y);
    lay.mesh_rc = D2D1::RectF(lay.safe_left, top_y + 48.0f, lay.safe_right, split_y);
    lay.planet_rc = D2D1::RectF(lay.safe_left, split_y - 4.0f, lay.safe_right, bot_y);

    lay.filtered = filter_tasks(snap, uis.filter);
    for (const auto* tk : lay.filtered) {
        if (tk->mandate_id == uis.selected_mandate_id) { lay.cur = tk; break; }
    }
    if (!lay.cur && !lay.filtered.empty()) lay.cur = lay.filtered[0];

    const float mw = lay.safe_right - lay.safe_left;
    const float mh = lay.mesh_rc.bottom - lay.mesh_rc.top;
    if (mw < 200.0f || mh < 140.0f) return lay;

    const float veil_blend = std::clamp(std::max(u.left_anim, u.right_anim), 0.0f, 1.0f);
    const bool veils_open = (lay.left_inset > 40.0f || lay.right_inset > 40.0f);
    const float full_extra = std::max(56.0f, W * 0.045f) * (1.0f - veil_blend);
    const float safe_cx = (lay.safe_left + lay.safe_right) * 0.5f;
    const float sky_top = lay.mesh_rc.top + 68.0f;
    const float sky_bot = lay.mesh_rc.bottom - 62.0f;
    const float cx = safe_cx + uis.mesh_cam.mesh_pan_x;
    const float cy = (sky_top + sky_bot) * 0.52f + uis.mesh_cam.mesh_pan_y;

    lay.zenith_pt = D2D1::Point2F(safe_cx, lay.mesh_rc.top + 32.0f);

    const float dyaw = (uis.mesh_cam.mesh_yaw + 0.34f) + std::sin(t * 0.17f) * 0.024f;
    const float dpitch = std::clamp((uis.mesh_cam.mesh_pitch - 0.24f) + std::cos(t * 0.13f) * 0.015f, -0.95f, 0.95f);
    const float zoom = std::clamp(uis.mesh_cam.mesh_zoom, 0.55f, 2.40f);
    lay.yaw = dyaw;
    lay.pitch = dpitch;
    lay.zoom = zoom;

    const float nominal_half = veils_open ? 88.0f : 108.0f;
    const float usable_star_span = std::max(140.0f, mw - 2.0f * (nominal_half + full_extra));
    const float sx_scale = usable_star_span * (0.295f - 0.042f * veil_blend) * zoom;
    const float sy_scale = std::max(72.0f, (sky_bot - sky_top) * 0.52f) * zoom;

    std::vector<const mandate::MandateTask*> primaries;
    const size_t max_primaries = veils_open ? 9u : 11u;
    if (lay.cur) primaries.push_back(lay.cur);
    for (const auto* tp : lay.filtered) {
        if (primaries.size() >= max_primaries) break;
        if (tp == lay.cur) continue;
        if (!uis.filter.only_deferred && !uis.filter.only_archived && tp->route_health == "deferred_backlog") continue;
        primaries.push_back(tp);
    }
    if (primaries.empty() && !snap.tasks.empty() && !uis.filter.only_alerts && !uis.filter.only_producer && !uis.filter.only_archived) {
        for (const auto& tk : snap.tasks) {
            if (primaries.size() >= max_primaries) break;
            if (!tk.is_archived && tk.route_health != "deferred_backlog") primaries.push_back(&tk);
        }
    }

    std::vector<Vec3> p3_list;
    p3_list.reserve(16);
    lay.stars.reserve(16);

    const size_t pn = primaries.size();
    for (size_t i = 0; i < pn; ++i) {
        const auto& tk = *primaries[i];
        Vec3 p3{};
        if (uis.mesh_cam.timeline_mode) {
            float frac = (pn > 1) ? (static_cast<float>(i) / static_cast<float>(pn - 1)) : 0.5f;
            float ang = frac * 4.2f;
            p3.x = (frac - 0.5f) * 3.55f;
            p3.y = part_y_band(tk.partition) * 0.92f + std::sin(ang) * 0.24f;
            p3.z = std::cos(ang) * 0.44f;
        } else if (i == 0) {
            p3 = { 0.0f, -0.06f, 0.54f };
        } else {
            size_t k = i - 1;
            size_t rem = std::max<size_t>(1, pn - 1);
            bool inner = (k < 4 && rem >= 5);
            if (inner) {
                static const float kInX[4] = { -0.78f, 0.78f, -0.52f, 0.54f };
                static const float kInY[4] = { -0.34f, -0.30f, 0.36f, 0.34f };
                static const float kInZ[4] = {  0.24f,  0.30f, 0.14f, 0.20f };
                p3 = { kInX[k], kInY[k], kInZ[k] };
            } else {
                size_t oi = inner ? 0 : (rem >= 5 ? (k - 4) : k);
                size_t on = rem >= 5 ? std::max<size_t>(1, rem - 4) : rem;
                float u_pos = (on > 1) ? (static_cast<float>(oi) / static_cast<float>(on - 1)) : 0.5f;
                float side = (oi % 2 == 0) ? -1.0f : 1.0f;
                float tier = static_cast<float>(oi / 2) / static_cast<float>(std::max<size_t>(1, (on + 1) / 2));
                p3.x = side * (1.18f + 0.36f * std::sin(tier * 2.4f + 0.6f));
                p3.y = (u_pos - 0.5f) * 1.18f + ((oi % 2 == 0) ? -0.08f : 0.08f);
                p3.z = -0.36f + 0.66f * std::cos(u_pos * 4.2f + 0.8f);
            }
        }

        OrbitHdrStar s{};
        s.id = tk.mandate_id;
        s.kind = "galaxy_mandate";
        std::string dc = tk.parent_d_id.empty() ? tk.mandate_id : tk.parent_d_id;
        s.d_code = "[" + dc + "]";
        s.status_zh = compact_star_status_zh(tk);
        s.title_zh = en_mode
            ? clean_title_zh(tk.title.empty() ? tk.mandate_id : tk.title)
            : make_constellation_short_title(tk.title.empty() ? tk.mandate_id : tk.title, veils_open ? 10 : 14);
        s.tooltip = s.d_code + " " + clean_title_zh(tk.title) + "（单击聚光 · 双击潜入对话）";
        s.jump_actor = tk.actual_executor.empty() ? tk.dispatched_to : tk.actual_executor;
        s.jump_mandate_id = tk.mandate_id;
        s.vendor = resolve_mandate_vendor(tk);
        s.phase = static_cast<float>(i) * 1.17f;
        s.is_primary = true;
        s.is_focus = (i == 0);
        s.awaiting_prod = (tk.route_health == "awaiting_producer_signoff");
        s.running = (tk.route_health == "flowing" || tk.rework_active || tk.bg_task_active);
        s.alert = mandate::is_true_alert_task(tk);
        s.warm = s.is_focus || s.awaiting_prod || is_warm_task(tk);
        s.binary = s.is_focus || s.awaiting_prod || is_multi_seat_task(tk);
        s.label_half_w = estimate_star_label_half_w(s, veils_open, en_mode);
        p3_list.push_back(p3);
        lay.stars.push_back(std::move(s));
    }

    const size_t comp_start = lay.stars.size();
    const size_t max_comp = std::min<size_t>(4u, (lay.stars.size() < 16u) ? (16u - lay.stars.size()) : 0u);
    if (lay.cur && !snap.active_events.empty() && max_comp > 0) {
        std::vector<const mandate::MandateEvent*> picked;
        std::unordered_set<std::string> seen_lbl;
        auto try_pick = [&](const mandate::MandateEvent* ev) {
            if (!ev || picked.size() >= max_comp) return;
            for (const auto* ex : picked) if (ex->event_id == ev->event_id) return;
            std::string lbl = short_event_star_label(*ev);
            if (seen_lbl.count(lbl) && picked.size() + 1 < max_comp) return;
            seen_lbl.insert(lbl);
            picked.push_back(ev);
        };
        for (const auto& ev : snap.active_events) if (ev.event_kind == "UTTERANCE_CREATED") { try_pick(&ev); break; }
        for (auto it = snap.active_events.rbegin(); it != snap.active_events.rend(); ++it) {
            if (it->event_kind == "KICKED_BACK" || it->event_kind == "GATE_REJECTED") { try_pick(&(*it)); break; }
        }
        for (auto it = snap.active_events.rbegin(); it != snap.active_events.rend(); ++it) {
            if (it->event_kind == "VERIFIED_SECOND_PARTY" || it->event_kind == "SEALED_DESTINATION") { try_pick(&(*it)); break; }
        }
        for (auto it = snap.active_events.rbegin(); it != snap.active_events.rend(); ++it) {
            if (picked.size() >= max_comp) break;
            try_pick(&(*it));
        }

        const Vec3 hero_p = p3_list.empty() ? Vec3{} : p3_list[0];
        static const Vec3 kCompOff[4] = {
            { -0.44f, -0.34f,  0.34f },
            {  0.46f, -0.30f,  0.28f },
            { -0.38f,  0.32f,  0.24f },
            {  0.42f,  0.30f,  0.32f }
        };
        for (size_t ci = 0; ci < picked.size(); ++ci) {
            const auto& ev = *picked[ci];
            Vec3 off = kCompOff[ci % 4];
            Vec3 p3{ hero_p.x + off.x, hero_p.y + off.y, hero_p.z + off.z };
            OrbitHdrStar s{};
            s.id = ev.event_id;
            s.kind = "mesh_active";
            s.title_zh = short_event_star_label(ev);
            s.tooltip = s.title_zh + " · " + clip_utf8(ev.detail_summary, 36);
            s.jump_actor = ev.to_actor.empty() ? ev.from_actor : ev.to_actor;
            s.jump_mandate_id = ev.mandate_id;
            s.vendor = resolve_actor_vendor(s.jump_actor);
            s.phase = 3.1f + static_cast<float>(ci) * 1.43f;
            s.is_primary = false;
            s.is_focus = (ev.event_id == uis.selected_event_id);
            s.alert = (ev.event_kind == "KICKED_BACK" || ev.event_kind == "GATE_REJECTED" || ev.event_kind == "STALLED");
            s.warm = s.is_focus || ev.event_kind == "UTTERANCE_CREATED" || ev.event_kind == "VERIFIED_SECOND_PARTY";
            s.label_half_w = estimate_star_label_half_w(s, veils_open, en_mode);
            p3_list.push_back(p3);
            lay.stars.push_back(std::move(s));
        }
    }

    for (size_t i = 0; i < lay.stars.size(); ++i) {
        auto& s = lay.stars[i];
        project_3d(p3_list[i], dyaw, dpitch, cx, cy, sx_scale, sy_scale, s.sx, s.sy, s.depth, s.persp);
        s.depth_norm = std::clamp(0.50f + s.depth * 0.38f, 0.0f, 1.0f);
    }

    const float prim_h = 76.0f;
    const float comp_h = 52.0f;
    const float x_bias = uis.mesh_cam.timeline_mode ? 0.34f : (veils_open ? 0.56f : 0.46f);
    for (int pass = 0; pass < 72; ++pass) {
        for (size_t i = 0; i < lay.stars.size(); ++i) {
            auto& si = lay.stars[i];
            float zdx = si.sx - lay.zenith_pt.x;
            float zdy = si.sy - (lay.zenith_pt.y + 10.0f);
            float zdist = std::hypot(zdx, zdy);
            float zmin = si.is_primary ? (veils_open ? 86.0f : 92.0f) : 68.0f;
            if (zdist < zmin) {
                float ux = (zdist > 1.0f) ? (zdx / zdist) : ((i % 2 == 0) ? -0.7f : 0.7f);
                float uy = (zdist > 1.0f) ? (zdy / zdist) : 0.7f;
                si.sx += ux * (zmin - zdist) * 0.50f;
                si.sy += std::abs(uy) * (zmin - zdist) * 0.65f;
            }
            for (size_t j = i + 1; j < lay.stars.size(); ++j) {
                auto& sj = lay.stars[j];
                float dx = sj.sx - si.sx;
                float dy = sj.sy - si.sy;
                float dist = std::hypot(dx, dy);
                float min_r = (si.is_primary && sj.is_primary) ? (veils_open ? 98.0f : 108.0f) : (veils_open ? 78.0f : 86.0f);
                if (dist < min_r) {
                    float ux = (dist > 1.0f) ? (dx / dist) : ((i % 2 == 0) ? 0.85f : -0.85f);
                    float uy = (dist > 1.0f) ? (dy / dist) : 0.52f;
                    float push = (min_r - dist) * 0.40f;
                    si.sx -= ux * push; si.sy -= uy * push;
                    sj.sx += ux * push; sj.sy += uy * push;
                    dx = sj.sx - si.sx; dy = sj.sy - si.sy;
                }
                float bw = si.label_half_w + sj.label_half_w + (veils_open ? 10.0f : 14.0f);
                float bh = 0.5f * ((si.is_primary ? prim_h : comp_h) + (sj.is_primary ? prim_h : comp_h));
                float ox = bw - std::abs(dx);
                float oy = bh - std::abs(dy);
                if (ox > 0.0f && oy > 0.0f) {
                    float sx_dir = (dx >= 0.0f) ? 1.0f : -1.0f;
                    float sy_dir = (dy >= 0.0f) ? 1.0f : -1.0f;
                    if (std::abs(dx) < 1.0f) sx_dir = ((i + j) % 2 == 0) ? 1.0f : -1.0f;
                    if (std::abs(dy) < 1.0f) sy_dir = ((i % 2) == 0) ? -1.0f : 1.0f;
                    float wi = (i == 0 && !uis.mesh_cam.timeline_mode) ? 0.24f : 0.48f;
                    float wj = (j == 0 && !uis.mesh_cam.timeline_mode) ? 0.24f : 0.48f;
                    if (ox * x_bias < oy) {
                        si.sx -= sx_dir * ox * wi;
                        sj.sx += sx_dir * ox * wj;
                    } else {
                        si.sy -= sy_dir * oy * wi;
                        sj.sy += sy_dir * oy * wj;
                    }
                }
            }
            const float margin_x = si.label_half_w + full_extra;
            const float min_x = lay.safe_left + margin_x;
            const float max_x = lay.safe_right - margin_x;
            si.sx = (max_x > min_x) ? std::clamp(si.sx, min_x, max_x) : safe_cx;
            si.sy = std::clamp(si.sy, sky_top, std::max(sky_top + 28.0f, sky_bot));
        }
    }

    for (size_t i = 0; i < std::min<size_t>(pn, 6u); ++i) {
        lay.edges.push_back({ i, i, true, lay.stars[i].warm, false, true, false });
    }
    for (size_t i = 0; i + 1 < pn; ++i) {
        if (i == 0 && pn >= 3) {
            lay.edges.push_back({ 0, 1, false, true, false, false, false });
            lay.edges.push_back({ 0, 2, false, lay.stars[2].warm, false, false, false });
        } else if (primaries[i]->partition == primaries[i + 1]->partition) {
            lay.edges.push_back({ i, i + 1, false, lay.stars[i].warm || lay.stars[i + 1].warm, false, false, false });
        }
    }
    for (size_t ci = comp_start; ci < lay.stars.size(); ++ci) {
        if (pn > 0) {
            lay.edges.push_back({ 0, ci, false, lay.stars[ci].warm, lay.stars[ci].alert, lay.stars[ci].alert, true });
        }
    }

    lay.gpu_order.reserve(std::min<size_t>(16u, lay.stars.size()));
    for (size_t i = 0; i < lay.stars.size(); ++i) lay.gpu_order.push_back(i);
    auto gpu_rank = [&](size_t idx) -> int {
        const auto& s = lay.stars[idx];
        if (s.is_primary && s.is_focus) return 0;
        if (s.is_primary && (s.awaiting_prod || s.alert)) return 1;
        if (s.is_primary && s.running) return 2;
        if (s.is_primary) return 3;
        return 4;
    };
    std::stable_sort(lay.gpu_order.begin(), lay.gpu_order.end(), [&](size_t a, size_t b) {
        int ra = gpu_rank(a), rb = gpu_rank(b);
        return (ra != rb) ? (ra < rb) : (lay.stars[a].depth > lay.stars[b].depth);
    });
    if (lay.gpu_order.size() > 16u) lay.gpu_order.resize(16u);

    return lay;
}

#endif // SHUJI_ENABLE_MANDATE_TAB

} // namespace shuji::celestial
