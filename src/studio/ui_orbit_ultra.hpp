#pragma once
// Cleanroom ShuJi Star-Arc Orbit Ultra + Mainseat Popover + Observatory Astrolabe State Types (<= 95L, UTF-8 LF)
#include <d2d1_3.h>
#include <wrl/client.h>
#include <string>
#include <vector>

namespace shuji {

inline void draw_ultra_radial_glow(ID2D1DeviceContext2* dc, float x, float y, float r, D2D1_COLOR_F col) {
    if (!dc || r <= 0.5f) return;
    D2D1_GRADIENT_STOP gs[2] = { { 0.0f, col }, { 1.0f, D2D1::ColorF(col.r, col.g, col.b, 0.0f) } };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> br;
    if (SUCCEEDED(dc->CreateGradientStopCollection(gs, 2, &sc)) &&
        SUCCEEDED(dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({ x, y }, { 0, 0 }, r, r), sc.Get(), &br))) {
        dc->FillEllipse(D2D1::Ellipse({ x, y }, r, r), br.Get());
    }
}

struct OrbitHoloHit {
    D2D1_RECT_F rc{};
    std::string id;
    std::string kind; // "pipe_stage" | "route_node" | "pipe_gate"
    std::string tooltip;
    std::string jump_actor;
    std::string jump_mandate_id;
};

struct StudioOrbitUltraState {
    // Module A: Star-Arc Orbit left/right edge hotzone feathered veils + pin + splitters
    bool left_pinned = false;
    bool right_pinned = false;
    bool left_open = false;
    bool right_open = false;
    float left_anim = 0.0f;
    float right_anim = 0.0f;
    float left_w = 312.0f;
    float right_w = 392.0f;
    int dragging_splitter = 0; // 0=none, 1=left_drawer_edge, 2=right_drawer_edge
    float split_drag_sx = 0.0f;
    float split_drag_sw = 0.0f;

    // Central 3D celestial sky camera drag state
    bool dragging_sky_mesh = false;
    bool dragging_sky_pan = false;
    bool sky_drag_moved = false;
    float sky_drag_sx = 0.0f;
    float sky_drag_sy = 0.0f;
    float sky_drag_lx = 0.0f;
    float sky_drag_ly = 0.0f;

    // Live computed layout rects for hit-testing & wheel routing
    D2D1_RECT_F sky_rect{};
    D2D1_RECT_F planet_rect{};
    D2D1_RECT_F left_drawer_rect{};
    D2D1_RECT_F right_drawer_rect{};
    D2D1_RECT_F dock_bar_rect{};

    // Lower blue planet frameless star-rail hit-testing
    std::vector<OrbitHoloHit> holo_hits;
    std::string hovered_holo_id;
    std::string hovered_holo_tip;
    float hovered_holo_x = 0.0f;
    float hovered_holo_y = 0.0f;

    // Module C: Mainseat topbar frameless overview icon -> horizontal single-row obsidian popover
    bool mainseat_pop_open = false;
    float mainseat_pop_anim = 0.0f;
    int mainseat_part_idx = 0; // 0=All, 1=EngineCore, 2=NativeUi, 3=Toolchain, 4=DocsRelease
    float mainseat_scroll_x = 0.0f;
    float mainseat_scroll_target_x = 0.0f;
    float mainseat_max_scroll_x = 0.0f;
    D2D1_RECT_F mainseat_pop_rect{};
    D2D1_RECT_F mainseat_icon_rect{};

    // Module D: Observatory Orbit tab 36-tick astrolabe + dual-track mandate stream
    int obs_part_idx = 0;
    bool obs_show_archived = false;
    bool obs_deferred_expanded = false;
    std::string obs_hovered_mandate_id;
};

} // namespace shuji
