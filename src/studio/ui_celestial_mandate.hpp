#pragma once
// Shared ShuJi Native Celestial Optical Primitives for Orbit, Observatory & Mainseat Popover (<= 95L, UTF-8 LF)
// 100% Star-Arc Hailan frameless palette (Pearl x Champagne Gold x Glacier Silver x Restrained Coral Alert).
#include "gpu_renderer.hpp"
#include "ui_draw_util.hpp"
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "../mandate_core/mandate_db.hpp"
#include "../mandate_ui/mandate_ui_types.hpp"
#endif
#include <d2d1_3.h>
#include <string>
#include <vector>

namespace shuji::celestial {

inline D2D1_COLOR_F kPearl(float a = 0.96f)          { return uidraw::rgba(250, 246, 238, a); }
inline D2D1_COLOR_F kChampagne(float a = 0.94f)      { return uidraw::rgba(244, 214, 174, a); }
inline D2D1_COLOR_F kChampagneBright(float a = 0.98f){ return uidraw::rgba(252, 236, 206, a); }
inline D2D1_COLOR_F kGlacier(float a = 0.88f)        { return uidraw::rgba(182, 210, 238, a); }
inline D2D1_COLOR_F kGlacierBright(float a = 0.96f)  { return uidraw::rgba(222, 238, 252, a); }
inline D2D1_COLOR_F kMist(float a = 0.64f)           { return uidraw::rgba(156, 188, 218, a); }
inline D2D1_COLOR_F kCoralAlert(float a = 0.92f)     { return uidraw::rgba(232, 138, 132, a); }

void draw_fade_hline(ID2D1DeviceContext2* dc, float x0, float x1, float y, D2D1_COLOR_F mid_col, float w = 0.75f);
void draw_fade_vline(ID2D1DeviceContext2* dc, float x, float y0, float y1, D2D1_COLOR_F mid_col, float w = 0.75f);
void draw_radial_halo(ID2D1DeviceContext2* dc, float x, float y, float r, D2D1_COLOR_F core, float mid_ratio = 0.24f);
void draw_cross_star(ID2D1DeviceContext2* dc, float cx, float cy, float r, bool warm, bool alert, float alpha = 0.94f);
void draw_tilted_orbit_ring(ID2D1DeviceContext2* dc, float cx, float cy, float rx, float ry, D2D1_COLOR_F col, float w = 0.75f);
void draw_lock_glyph(ID2D1DeviceContext2* dc, float x, float y, D2D1_COLOR_F col);
void draw_bezier_star_filament(ID2D1Factory3* fac, ID2D1DeviceContext2* dc,
                               D2D1_POINT_2F pa, D2D1_POINT_2F pc, D2D1_POINT_2F pb,
                               bool warm, bool alert, float alpha, float width,
                               ID2D1StrokeStyle* dash, float photon_u);

std::string clip_utf8(const std::string& raw, size_t max_chars);
std::string clean_title_zh(const std::string& raw);
std::string short_partition_zh(mandate::MandatePartition p, bool compact = false);

#ifdef SHUJI_ENABLE_MANDATE_TAB
std::string compact_health_zh(const mandate::MandateTask& tk);
D2D1_COLOR_F health_tint(const mandate::MandateTask& tk, float alpha = 0.92f);
bool is_warm_task(const mandate::MandateTask& tk);
std::string short_event_star_label(const mandate::MandateEvent& ev);

int count_non_archived(const mandate::MandateSnapshot& snap, mandate::MandatePartition p);
int count_archived(const mandate::MandateSnapshot& snap);
std::vector<const mandate::MandateTask*> filter_tasks(const mandate::MandateSnapshot& snap, const mandate_ui::UiFilterState& flt);

void step_camera_inertia(mandate::MandateMeshCamera& cam, float dt_s);
const mandate::MandateVizHitRect* hit_test_viz(const std::vector<mandate::MandateVizHitRect>& hits, float x, float y);

float measure_progress_filament_height(const mandate::MandateTask& tk, bool steps_expanded, bool show_steps_line);
float draw_shuji_celestial_progress_filament(
    GpuRenderer& gpu, const mandate::MandateTask& tk,
    float x0, float x1, float y,
    bool steps_expanded, bool show_steps_line, float cursor_x, float cursor_y, float t,
    D2D1_RECT_F* out_steps_toggle_rc = nullptr);

struct NativeMandateRowResult {
    float height = 0.0f;
    D2D1_RECT_F row_rc{};
    D2D1_RECT_F steps_toggle_rc{};
    D2D1_RECT_F jump_conv_rc{};
    D2D1_RECT_F open_orbit_rc{};
};

float measure_shuji_native_mandate_row(
    GpuRenderer& gpu, const mandate::MandateTask& tk,
    float inner_w, bool steps_expanded, bool show_footer_actions);

NativeMandateRowResult render_shuji_native_mandate_row(
    GpuRenderer& gpu, const mandate::MandateTask& tk,
    float x0, float x1, float y,
    bool selected, bool hovered, bool steps_expanded, bool show_footer_actions,
    float cursor_x, float cursor_y, float t);
#endif

} // namespace shuji::celestial
