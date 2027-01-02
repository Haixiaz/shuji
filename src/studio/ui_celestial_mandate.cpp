// Shared ShuJi Native Celestial Optical Primitives Implementation (Cleanroom, <= 300L, UTF-8 LF)
// 100% Star-Arc Hailan frameless optical grammar: zero card borders, zero neon green, zero cyber purple.
#include "ui_celestial_mandate.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji::celestial {

using namespace uidraw;

namespace {
D2D1_POINT_2F quad_eval(D2D1_POINT_2F a, D2D1_POINT_2F c, D2D1_POINT_2F b, float u) {
    float m = 1.0f - u;
    return D2D1::Point2F(m * m * a.x + 2.0f * m * u * c.x + u * u * b.x,
                         m * m * a.y + 2.0f * m * u * c.y + u * u * b.y);
}
} // namespace

void draw_fade_hline(ID2D1DeviceContext2* dc, float x0, float x1, float y, D2D1_COLOR_F mid_col, float w) {
    if (!dc || x1 <= x0 + 1.0f) return;
    D2D1_GRADIENT_STOP gs[3] = {
        { 0.0f, D2D1::ColorF(mid_col.r, mid_col.g, mid_col.b, 0.0f) },
        { 0.5f, mid_col },
        { 1.0f, D2D1::ColorF(mid_col.r, mid_col.g, mid_col.b, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ x0, y }, { x1, y }), sc.Get(), &br))) {
        dc->DrawLine({ x0, y }, { x1, y }, br.Get(), w);
    }
}

void draw_fade_vline(ID2D1DeviceContext2* dc, float x, float y0, float y1, D2D1_COLOR_F mid_col, float w) {
    if (!dc || y1 <= y0 + 1.0f) return;
    D2D1_GRADIENT_STOP gs[3] = {
        { 0.0f, D2D1::ColorF(mid_col.r, mid_col.g, mid_col.b, 0.0f) },
        { 0.5f, mid_col },
        { 1.0f, D2D1::ColorF(mid_col.r, mid_col.g, mid_col.b, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ x, y0 }, { x, y1 }), sc.Get(), &br))) {
        dc->DrawLine({ x, y0 }, { x, y1 }, br.Get(), w);
    }
}

void draw_radial_halo(ID2D1DeviceContext2* dc, float x, float y, float r, D2D1_COLOR_F core, float mid_ratio) {
    if (!dc || r <= 0.5f || core.a <= 0.005f) return;
    D2D1_GRADIENT_STOP gs[3] = {
        { 0.00f, core },
        { 0.36f, D2D1::ColorF(core.r, core.g, core.b, core.a * mid_ratio) },
        { 1.00f, D2D1::ColorF(core.r, core.g, core.b, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({ x, y }, { 0, 0 }, r, r), sc.Get(), &br))) {
        dc->FillEllipse(D2D1::Ellipse({ x, y }, r, r), br.Get());
    }
}

void draw_cross_star(ID2D1DeviceContext2* dc, float cx, float cy, float r, bool warm, bool alert, float alpha) {
    if (!dc || r <= 0.4f || alpha <= 0.01f) return;
    D2D1_COLOR_F halo_c = alert ? rgba(232, 138, 132, 0.36f * alpha)
                                : (warm ? rgba(246, 218, 178, 0.34f * alpha) : rgba(182, 218, 248, 0.30f * alpha));
    draw_radial_halo(dc, cx, cy, r * 3.1f, halo_c, 0.28f);

    Microsoft::WRL::ComPtr<ID2D1Factory> fac;
    dc->GetFactory(&fac);
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (!fac || FAILED(fac->CreatePathGeometry(&geo)) || FAILED(geo->Open(&sink))) return;

    float ir = r * 0.16f;
    sink->BeginFigure({ cx, cy - r }, D2D1_FIGURE_BEGIN_FILLED);
    D2D1_POINT_2F pts[7] = {
        { cx + ir, cy - ir }, { cx + r * 1.15f, cy }, { cx + ir, cy + ir },
        { cx, cy + r }, { cx - ir, cy + ir }, { cx - r * 1.15f, cy }, { cx - ir, cy - ir }
    };
    sink->AddLines(pts, 7);
    sink->EndFigure(D2D1_FIGURE_END_CLOSED);
    sink->Close();

    D2D1_COLOR_F body_c = alert ? rgba(238, 154, 146, alpha)
                                : (warm ? rgba(248, 224, 188, alpha) : rgba(200, 228, 250, alpha));
    dc->FillGeometry(geo.Get(), solid(dc, body_c).Get());
    dc->FillEllipse(D2D1::Ellipse({ cx, cy }, std::max(0.75f, r * 0.25f), std::max(0.75f, r * 0.25f)),
                    solid(dc, rgba(255, 252, 246, std::min(1.0f, alpha * 1.04f))).Get());
}

void draw_tilted_orbit_ring(ID2D1DeviceContext2* dc, float cx, float cy, float rx, float ry, D2D1_COLOR_F col, float w) {
    if (!dc) return;
    D2D1::Matrix3x2F prev;
    dc->GetTransform(&prev);
    dc->SetTransform(D2D1::Matrix3x2F::Rotation(-22.0f, { cx, cy }) * prev);
    dc->DrawEllipse(D2D1::Ellipse({ cx, cy }, rx, ry), solid(dc, col).Get(), w);
    dc->SetTransform(prev);
}

void draw_lock_glyph(ID2D1DeviceContext2* dc, float x, float y, D2D1_COLOR_F col) {
    if (!dc) return;
    auto br = solid(dc, col);
    dc->DrawRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x, y + 3.2f, x + 6.4f, y + 8.6f), 1.1f, 1.1f), br.Get(), 0.85f);
    dc->DrawLine({ x + 1.5f, y + 3.2f }, { x + 1.5f, y + 1.4f }, br.Get(), 0.85f);
    dc->DrawLine({ x + 4.9f, y + 3.2f }, { x + 4.9f, y + 1.4f }, br.Get(), 0.85f);
    dc->DrawLine({ x + 1.5f, y + 1.4f }, { x + 4.9f, y + 1.4f }, br.Get(), 0.85f);
}

void draw_bezier_star_filament(ID2D1Factory3* fac, ID2D1DeviceContext2* dc,
                               D2D1_POINT_2F pa, D2D1_POINT_2F pc, D2D1_POINT_2F pb,
                               bool warm, bool alert, float alpha, float width,
                               ID2D1StrokeStyle* dash, float photon_u) {
    if (!fac || !dc || alpha <= 0.01f) return;
    Microsoft::WRL::ComPtr<ID2D1PathGeometry> geo;
    Microsoft::WRL::ComPtr<ID2D1GeometrySink> sink;
    if (FAILED(fac->CreatePathGeometry(&geo)) || FAILED(geo->Open(&sink))) return;
    sink->BeginFigure(pa, D2D1_FIGURE_BEGIN_HOLLOW);
    sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(pc, pb));
    sink->EndFigure(D2D1_FIGURE_END_OPEN);
    sink->Close();

    D2D1_COLOR_F mid_halo = alert ? rgba(232, 138, 132, 0.085f * alpha)
                                  : (warm ? rgba(246, 218, 178, 0.082f * alpha) : rgba(176, 212, 242, 0.072f * alpha));
    D2D1_COLOR_F mid_silk = alert ? rgba(238, 152, 144, 0.56f * alpha)
                                  : (warm ? rgba(250, 230, 196, 0.48f * alpha) : rgba(206, 230, 250, 0.38f * alpha));
    D2D1_COLOR_F end_silk = D2D1::ColorF(mid_silk.r, mid_silk.g, mid_silk.b, 0.015f * alpha);

    D2D1_GRADIENT_STOP hgs[3] = {
        { 0.0f, D2D1::ColorF(mid_halo.r, mid_halo.g, mid_halo.b, 0.0f) },
        { 0.5f, mid_halo },
        { 1.0f, D2D1::ColorF(mid_halo.r, mid_halo.g, mid_halo.b, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> hsc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> hbr;
    if (SUCCEEDED(dc->CreateGradientStopCollection(hgs, 3, &hsc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pa, pb), hsc.Get(), &hbr))) {
        dc->DrawGeometry(geo.Get(), hbr.Get(), std::max(2.2f, width * 3.1f), dash);
    }

    D2D1_GRADIENT_STOP gs[3] = { { 0.0f, end_silk }, { 0.5f, mid_silk }, { 1.0f, end_silk } };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 3, &sc)) &&
        SUCCEEDED(dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(pa, pb), sc.Get(), &br))) {
        dc->DrawGeometry(geo.Get(), br.Get(), width, dash);
    }

    if (photon_u >= 0.0f) {
        float u = std::fmod(photon_u, 1.0f);
        for (int tr = 0; tr < 3; ++tr) {
            float uu = std::max(0.0f, u - tr * 0.022f);
            D2D1_POINT_2F ph = quad_eval(pa, pc, pb, uu);
            if (tr == 0) {
                draw_radial_halo(dc, ph.x, ph.y, 5.6f, D2D1::ColorF(mid_silk.r, mid_silk.g, mid_silk.b, 0.42f * alpha), 0.25f);
                dc->FillEllipse(D2D1::Ellipse(ph, 1.05f, 1.05f), solid(dc, rgba(255, 252, 246, 0.88f * alpha)).Get());
            } else {
                float rr = std::max(0.45f, 0.82f - tr * 0.22f);
                dc->FillEllipse(D2D1::Ellipse(ph, rr, rr), solid(dc, D2D1::ColorF(mid_silk.r, mid_silk.g, mid_silk.b, 0.24f * alpha)).Get());
            }
        }
    }
}

std::string clip_utf8(const std::string& raw, size_t max_chars) {
    std::wstring w = utf8_to_wide(mandate::sanitize_utf8_no_fffd(raw));
    return (w.size() <= max_chars) ? wide_to_utf8(w) : (wide_to_utf8(w.substr(0, max_chars > 1 ? max_chars - 1 : 1)) + "…");
}
std::string clean_title_zh(const std::string& raw) { return mandate::normalize_human_title(raw); }
std::string short_partition_zh(mandate::MandatePartition p, bool compact) {
    if (!compact) return mandate::partition_label_zh(p);
    if (p == mandate::MandatePartition::EngineCore) return "引擎";
    if (p == mandate::MandatePartition::NativeUi) return "界面";
    if (p == mandate::MandatePartition::Toolchain) return "工具";
    return (p == mandate::MandatePartition::DocsRelease) ? "文档" : "全部";
}

#ifdef SHUJI_ENABLE_MANDATE_TAB
std::string compact_health_zh(const mandate::MandateTask& tk) {
    if (tk.is_archived) return "已归档";
    std::string h = mandate::health_label_zh(tk);
    if (h.find("后台长任务") != std::string::npos) return "后台运行";
    if (h.find("返修施工") != std::string::npos) return "返修施工";
    if (h == "待主理人拍板") return "待拍板";
    if (h == "已验收归档") return "已核验";
    if (h == "延后待办") return "延后挂起";
    return h;
}
D2D1_COLOR_F health_tint(const mandate::MandateTask& tk, float alpha) {
    if (tk.is_archived || tk.route_health == "deferred_backlog") return kMist(alpha * 0.85f);
    if (mandate::is_true_alert_task(tk)) return kCoralAlert(alpha);
    if (tk.route_health == "awaiting_producer_signoff" || tk.rework_active) return kChampagne(alpha);
    return (tk.route_health == "completed_verified") ? kGlacier(alpha) : kGlacierBright(alpha * 0.90f);
}
bool is_warm_task(const mandate::MandateTask& tk) {
    return tk.route_health == "awaiting_producer_signoff" || tk.rework_active || mandate::requires_lead_signoff(tk.signoff_tier);
}
std::string extract_req_code(const std::string& s) {
    for (size_t i = 0; i + 4 < s.size(); ++i) {
        if ((s[i] == 'R' || s[i] == 'r') && (s[i + 1] == 'E' || s[i + 1] == 'e') &&
            (s[i + 2] == 'Q' || s[i + 2] == 'q') && s[i + 3] == '-' && s[i + 4] >= '0' && s[i + 4] <= '9') {
            size_t j = i + 4; while (j < s.size() && s[j] >= '0' && s[j] <= '9') ++j;
            return "REQ-" + s.substr(i + 4, j - (i + 4));
        }
    }
    return "";
}
std::string short_event_star_label(const mandate::MandateEvent& ev) {
    std::string rc = extract_req_code(ev.ref_anchor);
    if (rc.empty()) rc = extract_req_code(ev.detail_summary);
    if (ev.event_kind == "UTTERANCE_CREATED") return rc.empty() ? "主理人指令" : ("指令·" + rc);
    if (ev.event_kind == "DECOMPOSED") return "拆卡立项";
    if (ev.event_kind == "KICKED_BACK") return rc.empty() ? "打回返修" : ("返修·" + rc);
    if (ev.event_kind == "GATE_REJECTED") return "门禁拦截";
    if (ev.event_kind == "VERIFIED_SECOND_PARTY") return "异席核验";
    if (ev.event_kind == "SEALED_DESTINATION") return "封签落盘";
    if (ev.event_kind == "STALLED") return "超时休眠";
    if (ev.event_kind == "RESUMED") return "恢复推进";
    const std::pair<const char*, const char*> cues[] = {
        { "白名单", "白名单入库" }, { "棘轮", "棘轮核验" }, { "星轨", "星轨融汇" }, { "观澜", "观澜星盘" }, { "审图", "像素复核" },
        { "实拍", "离屏验收" }, { "盲审", "独立复验" }, { "沙盒", "净室沙盒" }, { "门禁", "门禁校验" }, { "契约", "契约校准" },
        { "提交", "封签提交" }, { "重铸", "原语重铸" }, { "派单", "派单立项" }, { "同步", "多端同步" }, { "返修", "定向返修" },
        { "归档", "结单归档" }, { "修复", "缺陷修复" }, { "插件", "插件实装" }, { "构建", "零警告编译" }, { "双语", "双语适配" }
    };
    for (const auto& kv : cues) if (ev.detail_summary.find(kv.first) != std::string::npos) return kv.second;
    std::string seat = mandate::alias_seat_zh(!ev.to_actor.empty() ? ev.to_actor : ev.from_actor);
    auto cut = seat.find_first_of("/(+ ");
    if (cut != std::string::npos && cut >= 3) seat = seat.substr(0, cut);
    seat = (seat.empty() || seat == "-") ? "主控枢轴" : clip_utf8(seat, 5);
    if (ev.event_kind == "DISPATCHED") return seat + "·接单";
    if (ev.event_kind == "RELAYED" || ev.event_kind == "EXECUTOR_CHANGED") return seat + "·接力";
    return (ev.event_kind == "STEP_UPDATED") ? (seat + "·推进") : seat;
}
int count_non_archived(const mandate::MandateSnapshot& snap, mandate::MandatePartition p) {
    int c = 0;
    for (const auto& t : snap.tasks) if (!t.is_archived && (p == mandate::MandatePartition::All || t.partition == p)) c++;
    return c;
}
int count_archived(const mandate::MandateSnapshot& snap) {
    int c = 0; for (const auto& t : snap.tasks) if (t.is_archived) c++;
    return c;
}
std::vector<const mandate::MandateTask*> filter_tasks(const mandate::MandateSnapshot& snap, const mandate_ui::UiFilterState& flt) {
    std::vector<const mandate::MandateTask*> out;
    std::string q = to_lower_ascii(wide_to_utf8(flt.query_w));
    for (const auto& t : snap.tasks) {
        if (flt.only_archived) { if (!t.is_archived) continue; }
        else {
            if (t.is_archived) continue;
            if (flt.partition != mandate::MandatePartition::All && t.partition != flt.partition) continue;
            if (flt.only_verified && t.checkbox_locked && t.route_health != "completed_verified") continue;
            if (flt.only_producer && t.route_health != "awaiting_producer_signoff") continue;
            if (flt.only_alerts && !mandate::is_true_alert_task(t)) continue;
            if (flt.only_deferred && t.route_health != "deferred_backlog") continue;
        }
        if (!q.empty() && to_lower_ascii(t.mandate_id + " " + t.parent_d_id + " " + t.title + " " + t.dispatched_to + " " + t.actual_executor).find(q) == std::string::npos) continue;
        out.push_back(&t);
    }
    auto rank_of = [](const mandate::MandateTask& t) {
        if (t.is_archived) return 5;
        if (mandate::is_true_alert_task(t)) return 0;
        if (t.route_health == "reopened_kickback") return 1;
        if (t.route_health == "awaiting_producer_signoff") return 2;
        if (t.route_health == "flowing") return 3;
        return (t.route_health == "completed_verified") ? 4 : 5;
    };
    std::stable_sort(out.begin(), out.end(), [&](const mandate::MandateTask* a, const mandate::MandateTask* b) {
        int ra = rank_of(*a), rb = rank_of(*b);
        return (ra != rb) ? (ra < rb) : (a->last_heartbeat_ms > b->last_heartbeat_ms);
    });
    return out;
}
void step_camera_inertia(mandate::MandateMeshCamera& cam, float dt_s) {
    float dt = std::clamp(dt_s, 0.001f, 0.05f);
    if (std::abs(cam.vel_yaw) > 0.0001f || std::abs(cam.vel_pitch) > 0.0001f) {
        cam.mesh_yaw += cam.vel_yaw * dt * 60.0f;
        cam.mesh_pitch = std::clamp(cam.mesh_pitch + cam.vel_pitch * dt * 60.0f, -1.22f, 1.22f);
        float damp = std::exp(-7.5f * dt);
        cam.vel_yaw *= damp; cam.vel_pitch *= damp;
    }
}
const mandate::MandateVizHitRect* hit_test_viz(const std::vector<mandate::MandateVizHitRect>& hits, float x, float y) {
    for (int i = static_cast<int>(hits.size()) - 1; i >= 0; --i) {
        const auto& h = hits[static_cast<size_t>(i)];
        if (x >= h.rc.left && x <= h.rc.right && y >= h.rc.top && y <= h.rc.bottom) return &h;
    }
    return nullptr;
}

#endif // SHUJI_ENABLE_MANDATE_TAB

} // namespace shuji::celestial
