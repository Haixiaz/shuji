#pragma once
// Pure Deterministic 0.0px-Locked 3D Constellation Solver for ShuJi Orbit (Cleanroom, <= 95L, UTF-8 LF)
// Single source of truth consumed identically by populate_gpu_stars() (D3D11 Linear HDR shader)
// and render_orbit_3d_constellation() (Direct2D crisp star core + vendor astrolabe + dual-line epigraphs).
#include "ui_celestial_mandate.hpp"
#include "ui_chrome.hpp"
#include "vendor_icons.hpp"
#include <d2d1_3.h>
#include <string>
#include <vector>

namespace shuji::celestial {

#ifdef SHUJI_ENABLE_MANDATE_TAB

struct OrbitHdrStar {
    std::string id;
    std::string kind;          // "galaxy_mandate" (primary task) | "mesh_active" (focus event companion)
    std::string d_code;        // "[REQ-101]"
    std::string status_zh;     // "待拍板" / "流转中" / "返修"
    std::string title_zh;      // Concise task title (row 2) or milestone word (companion)
    std::string tooltip;
    std::string jump_actor;
    std::string jump_mandate_id;
    icons::VendorKind vendor = icons::VendorKind::Agy;
    float sx = 0.0f;
    float sy = 0.0f;
    float depth = 0.0f;
    float persp = 1.0f;
    float depth_norm = 0.5f;   // [0..1], 0=far, 1=near
    float phase = 0.0f;
    float label_half_w = 78.0f;
    bool is_primary = false;
    bool is_focus = false;
    bool awaiting_prod = false;
    bool running = false;
    bool warm = false;
    bool alert = false;
    bool binary = false;
};

struct OrbitHdrEdge {
    size_t a = 0;
    size_t b = 0;
    bool from_zenith = false;
    bool warm = false;
    bool alert = false;
    bool dashed = false;
    bool is_companion = false;
};

struct OrbitConstellationLayout {
    D2D1_RECT_F sky_rc{};
    D2D1_RECT_F mesh_rc{};
    D2D1_RECT_F planet_rc{};
    D2D1_POINT_2F zenith_pt{};
    float left_inset = 0.0f;
    float right_inset = 0.0f;
    float safe_left = 0.0f;
    float safe_right = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    float zoom = 1.0f;
    const mandate::MandateTask* cur = nullptr;
    std::vector<const mandate::MandateTask*> filtered;
    std::vector<OrbitHdrStar> stars;
    std::vector<OrbitHdrEdge> edges;
    std::vector<size_t> gpu_order; // Up to 16 indices into stars[], priority-ordered for HLSL Linear HDR bloom
};

icons::VendorKind resolve_mandate_vendor(const mandate::MandateTask& tk);
icons::VendorKind resolve_actor_vendor(const std::string& actor);
std::string make_constellation_short_title(const std::string& raw, size_t max_chars = 14);
std::string compact_star_status_zh(const mandate::MandateTask& tk);

OrbitConstellationLayout compute_orbit_hdr_constellation(
    const StudioState& st,
    const mandate::MandateSnapshot& snap,
    const mandate_ui::MandateUiState& uis,
    float W, float H, float t);

#endif // SHUJI_ENABLE_MANDATE_TAB

} // namespace shuji::celestial
