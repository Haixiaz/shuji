#pragma once
// Flagship De-Plasticized 「星弧海澜」 Optical UI Renderer & Interaction Engine v1.1 (Direct2D 1.3 + DirectWrite 3 + WIC)
// Zero thick neon tubes, zero dark opaque boxes, zero fake 2D waves, zero explicit capsules.
#include "gpu_renderer.hpp"
#include "media_scrub.hpp"
#include "ui_types.hpp"
#include <shellapi.h>
#include <functional>
#include <unordered_map>

namespace shuji {
namespace mandate {
class MandateSyncBus;
struct MandateSnapshot;
struct MandateTask;
}
namespace mandate_ui {
class MandateBoardView;
struct MandateUiState;
}

class StudioChrome {
public:
    using PipeCallFn = std::function<bool(const std::string& method, const Json& params, Json& resp)>;

    StudioChrome() = default;

    void set_pipe_callback(PipeCallFn fn) { pipe_call_ = std::move(fn); }
    void set_mandate_bridge(mandate_ui::MandateBoardView* view, mandate::MandateSyncBus* bus) {
        mandate_view_ = view;
        mandate_bus_ = bus;
    }
    mandate_ui::MandateBoardView* mandate_view() const { return mandate_view_; }
    void set_window_callbacks(std::function<void()> on_min, std::function<void()> on_max, std::function<void()> on_close) {
        on_min_ = std::move(on_min);
        on_max_ = std::move(on_max);
        on_close_ = std::move(on_close);
    }

    // Must be called before GPU resize/shutdown to release cached D2D WIC bitmaps
    void release_gpu_resources();

    // Advance animations & video playback smoothly
    void tick(StudioState& st, float dt, float elapsed_s);

    // Populate linear-HDR GPU interactive stars & breathing alerts before GpuRenderer::begin_frame()
    void populate_gpu_stars(const StudioState& st, float W, float H, float t, ShaderParams& out_sp) const;

    // Master Direct2D 1.3 optical frame render
    void render(GpuRenderer& gpu, MediaScrubber& media, StudioState& st, float elapsed_s);

    // Mouse & keyboard interactions
    void on_mouse_move(StudioState& st, float x, float y, float w, float h);
    void on_mouse_down(StudioState& st, float x, float y, float w, float h);
    void on_mouse_up(StudioState& st);
    void on_double_click(StudioState& st, float x, float y, float w, float h);
    void on_mouse_wheel(StudioState& st, float x, float y, float delta, float w, float h);
    void on_char(StudioState& st, wchar_t ch);
    void on_key_down(StudioState& st, WPARAM vk, bool shift, bool ctrl);
    void on_key_up(StudioState& st, WPARAM vk);
    void on_ime_composition(StudioState& st, const std::wstring& comp, bool finalized);
    HCURSOR get_cursor(const StudioState& st) const;

    // Actions (100% synced to shujid.exe when connected)
    void select_thread(StudioState& st, const std::string& tid);
    void trigger_handoff(StudioState& st);
    void toggle_codex(StudioState& st);
    void toggle_revert(StudioState& st, const std::string& decision_id = "");
    void choose_cut(StudioState& st, const std::string& cut);
    void commit_ws_rename(StudioState& st, bool cancel);
    void add_custom_workspace(StudioState& st);
    void delete_custom_workspace(StudioState& st, const std::string& ws_id);
    void open_conv_picker(StudioState& st, const std::string& ws_id);
    void open_conv_picker_onboarding(StudioState& st);
    void ingest_local_convs(StudioState& st, const Json& resp);
    void bind_selected_convs(StudioState& st);
    void close_conv_picker(StudioState& st);
    void set_view_mode(StudioState& st, int mode);
    void move_thread_to_ws(StudioState& st, const std::string& tid, const std::string& ws_id);
    void reorder_thread_to_slot(StudioState& st, const std::string& tid, const std::string& ws_id, int insert_idx);
    void remove_custom_thread(StudioState& st, const std::string& tid);
    void send_composer_message(StudioState& st, int pane_idx);
    void toggle_plugin(StudioState& st, const std::string& dir, bool enable);
    void sync_all_plugin_mirrors(StudioState& st);
    void open_in_explorer(StudioState& st, const std::string& path);
    void open_lightbox(StudioState& st, const std::string& path, const std::string& title, const std::string& kind);
    void step_lightbox_media(StudioState& st, int delta);
    void launch_conpty_probe(StudioState& st);
    void show_toast(StudioState& st, const std::string& msg);
    void trigger_intro(StudioState& st, float duration_s = 0.0f);

    // v1.2.0 Risk Approval, Multi-Account Popover & Flagship Settings Center
    const PendingApprovalUiItem* active_pane_approval(const StudioState& st, int pane_idx) const;
    float measure_risk_approval_height(GpuRenderer& gpu, const StudioState& st, int pane_idx, float col_w) const;
    void render_risk_approval_card(GpuRenderer& gpu, StudioState& st, const PendingApprovalUiItem& ap,
                                   float x0, float x1, float y_bottom, int pane_idx, float t);
    void render_left_account_footer(GpuRenderer& gpu, StudioState& st, float xoff, float dw, float fy, float foot_h);
    void render_account_switcher_popover(GpuRenderer& gpu, StudioState& st, float W, float H);
    void render_settings_modal(GpuRenderer& gpu, StudioState& st, float W, float H, float t);
    void render_settings_page_content(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F body_rc, float& y, float t);
    void render_settings_guard_pages(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F body_rc, float& y, float t);
    bool handle_workspace_mouse_down(StudioState& st, const HitRect& hr, float x, float y);
    bool handle_workspace_key_down(StudioState& st, WPARAM vk, bool shift, bool ctrl);
    bool handle_workspace_char(StudioState& st, wchar_t ch);
    bool handle_workspace_ime(StudioState& st, const std::wstring& comp, bool finalized);
    void submit_risk_approval(StudioState& st, const std::string& approval_id, const std::string& decision);
    void push_kernel_setting(StudioState& st, const std::string& key, const Json& val);
    void open_settings_modal(StudioState& st, int tab = 0);
    void render_lens_orbit_and_reviews(GpuRenderer& gpu, StudioState& st, float pad_l, float pad_r, float& y, float t);
    void execute_review_triage(StudioState& st, const std::string& code, const std::string& action, const std::string& note = "");
    void hydrate_seat_diff_on_demand(StudioState& st, const std::string& msg_key);

    // v1.3.2 New Role Seat Modal, Empty Isolated Stage & Interactive ConPTY Command Bar
    void open_new_seat_modal(StudioState& st, const std::string& ws_id = "");
    void submit_create_role_seat(StudioState& st);
    void render_new_seat_modal(GpuRenderer& gpu, StudioState& st, float W, float H, float t);
    void render_empty_workspace_stage(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F stage_rc);
    void render_conpty_command_bar(GpuRenderer& gpu, StudioState& st, float pad_l, float pad_r, float bar_top, float bar_bot, float t);
    void submit_conpty_command(StudioState& st);
    bool handle_v132_mouse_down(StudioState& st, const HitRect& hr);
    bool handle_v132_key_down(StudioState& st, WPARAM vk, bool shift, bool ctrl);

    // v1.4.0 Dual-Section Collab Rooms, Blocker Strip, Best-of-3 Composer & Pulse Sync
    float render_left_section_switcher(GpuRenderer& gpu, StudioState& st, float xoff, float dw, float y);
    void render_left_collab_rooms_body(GpuRenderer& gpu, StudioState& st, float xoff, float dw, D2D1_RECT_F scroll_rc);
    void render_new_room_modal(GpuRenderer& gpu, StudioState& st, float W, float H, float t);
    void render_global_blocker_strip(GpuRenderer& gpu, StudioState& st, float W, float left_pad);
    void render_collab_room_stage(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F stage_rc, float t);
    void render_lens_pulse_timeline(GpuRenderer& gpu, StudioState& st, float pad_l, float pad_r, float& y, float t);
    float measure_composer_box_height(GpuRenderer& gpu, StudioState& st, int pane_idx, float inner_w);
    void render_collab_composer_chips(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F box, int pane_idx, bool interactive, float& iy);
    void render_collab_intent_popover(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F box, int pane_idx);
    void load_composer_drafts(StudioState& st);
    void save_composer_drafts(StudioState& st);
    void sync_composer_draft_target(StudioState& st, int pane_idx, const std::string& next_key);
    void persist_active_composer_draft(StudioState& st, int pane_idx);
    bool paste_clipboard_image_if_present(StudioState& st);
    void handle_dropped_files(StudioState& st, HDROP hdrop);
    void jump_to_collab_room(StudioState& st, const std::string& room_id);
    void refresh_active_room_detail(StudioState& st);
    void archive_active_room(StudioState& st, const std::string& room_id);
    void refresh_pulse_events(StudioState& st);
    void refresh_workspace_files_cache(StudioState& st);
    void submit_new_collab_room(StudioState& st);
    bool try_send_collab_room_message(StudioState& st, int pane_idx);
    void execute_collab_slash_command(StudioState& st, int pane_idx, const std::string& cmd);
    bool handle_collab_mouse_down(StudioState& st, const HitRect& hr);
    bool handle_collab_key_down(StudioState& st, WPARAM vk, bool shift, bool ctrl);
    bool handle_collab_char(StudioState& st, wchar_t ch);
    bool handle_collab_ime(StudioState& st, const std::wstring& comp, bool finalized);

    // v1.5.0 Star-Arc Orbit Ultra, Mainseat Popover & Observatory Astrolabe
    void tick_orbit_ultra(StudioState& st, float dt, float elapsed_s);
    void open_mandate_in_orbit(StudioState& st, const std::string& mandate_id);
    void jump_to_mandate_actor(StudioState& st, const std::string& actor, const std::string& mandate_id);
    bool handle_ultra_mouse_move(StudioState& st, float x, float y, float w, float h);
    bool handle_ultra_mouse_down(StudioState& st, float x, float y, float w, float h, bool right_btn, bool shift);
    bool handle_ultra_mouse_up(StudioState& st);
    bool handle_ultra_double_click(StudioState& st, float x, float y);
    bool handle_ultra_mouse_wheel(StudioState& st, float x, float y, float delta, float w, float h);
    bool handle_ultra_key_down(StudioState& st, WPARAM vk, bool shift, bool ctrl);
    bool handle_ultra_char(StudioState& st, wchar_t ch);
    bool handle_ultra_ime(StudioState& st, const std::wstring& comp, bool finalized);
    bool handle_ultra_hit(StudioState& st, const HitRect& hr);
    HCURSOR get_ultra_cursor(const StudioState& st) const;

private:
    // Native Windows WIC image decoder & GPU bitmap cache
    ID2D1Bitmap1* load_wic_bitmap(const std::string& utf8_path, ID2D1DeviceContext* dc);

    // Atomic optical vector primitives (razor-crisp, zero plastic)
    void draw_airy_star(ID2D1DeviceContext2* dc, float x, float y, float scale, bool warm, float alpha);
    void draw_star_sigil(ID2D1DeviceContext2* dc, float cx, float cy, float size, const std::string& mode);
    void draw_mini_star(ID2D1DeviceContext2* dc, float cx, float cy, float radius, bool warm, float alpha = 0.88f);
    void draw_brand_emblem(ID2D1DeviceContext2* dc, float cx, float cy, float radius, int view_mode = 1, float alpha = 1.0f);
    void draw_hair_meter(ID2D1DeviceContext2* dc, float x, float y, float w, int pct, bool warm);
    void draw_curved_star_arc(ID2D1DeviceContext2* dc, float x0, float x1, float y_base, float arch, float stroke_w, bool warm_right, float star_alpha);
    void draw_horiz_fade_line(ID2D1DeviceContext2* dc, float x0, float x1, float y, D2D1_COLOR_F mid_col, float w = 1.0f);

    // Major UI regions
    void render_top_spectrum(GpuRenderer& gpu, const StudioState& st, float W);
    void render_stage(GpuRenderer& gpu, MediaScrubber& media, StudioState& st, float W, float H, float t);
    void render_thread_pane(GpuRenderer& gpu, MediaScrubber& media, StudioState& st,
                            const ThreadState& th, D2D1_RECT_F pane_rc, int pane_idx, float t);
    void render_message_attachments(GpuRenderer& gpu, MediaScrubber& media, StudioState& st,
                                    const ThreadState& th, const MessageItem& m, size_t mi,
                                    D2D1_RECT_F msg_area, float text_x0, float col_x1,
                                    int pane_idx, bool interactive, float& y);
    float measure_exec_progress_height(const StudioState& st, const ExecutionProgressState* ep) const;
    const ExecutionProgressState* resolve_pane_exec_progress(const StudioState& st, const std::string& tid, int pane_idx) const;
    void render_execution_progress(GpuRenderer& gpu, StudioState& st, const ExecutionProgressState& ep,
                                   float x0, float x1, float y_bottom, float t);
    void render_composer_floor(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F pane_rc, int pane_idx, float t);
    void render_left_veil(GpuRenderer& gpu, StudioState& st, float W, float H);
    void render_orbit_ultra(GpuRenderer& gpu, StudioState& st, float W, float H, float t);
    void render_orbit_3d_constellation(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F sky_rc,
                                       const mandate::MandateSnapshot& snap, const mandate::MandateTask* cur,
                                       mandate_ui::MandateUiState& uis, float t);
    void render_orbit_planet_holo(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F bounds,
                                  const mandate::MandateTask& task, float t);
    void render_orbit_right_scroll(GpuRenderer& gpu, StudioState& st, float W, float H, float rw,
                                   const mandate::MandateSnapshot& snap, const mandate::MandateTask* cur,
                                   mandate_ui::MandateUiState& uis, float t);
    void render_mainseat_mandate_icon(GpuRenderer& gpu, StudioState& st, float& rx, float bar_top, bool interactive, float t);
    void render_mainseat_mandate_popover(GpuRenderer& gpu, StudioState& st, float W, float H, float t);
    bool render_lens_orbit_mandate(GpuRenderer& gpu, StudioState& st, float pad_l, float pad_r, float& y, float t);
    void render_right_lens(GpuRenderer& gpu, StudioState& st, float W, float H, float t);
    void render_dag_astrolabe(GpuRenderer& gpu, StudioState& st, float ox, float oy, float w, float t);
    void render_four_horizon_tide(GpuRenderer& gpu, const StudioState& st, float ox, float oy, float w, float t);
    void render_crown_and_corners(GpuRenderer& gpu, StudioState& st, float W, float H);
    void render_conv_picker_modal(GpuRenderer& gpu, StudioState& st, float W, float H);
    void render_mode_switcher(GpuRenderer& gpu, StudioState& st, float W, float alpha);
    void render_sea_mode(GpuRenderer& gpu, StudioState& st, float W, float H, float t);
    void render_orbit_mode(GpuRenderer& gpu, StudioState& st, float W, float H, float t);
    void render_lightbox_modal(GpuRenderer& gpu, MediaScrubber& media, StudioState& st, float W, float H, float t);
    void render_pure_whisper(GpuRenderer& gpu, const StudioState& st, float W, float H);
    void render_xray_astrolabe(GpuRenderer& gpu, const StudioState& st, float W, float H);
    void render_intro_cinema(GpuRenderer& gpu, const StudioState& st, float W, float H);
    void render_intro_sea(GpuRenderer& gpu, const StudioState& st, float W, float H, float p);
    void render_intro_stage(GpuRenderer& gpu, const StudioState& st, float W, float H, float p);
    void render_intro_orbit(GpuRenderer& gpu, const StudioState& st, float W, float H, float p);
    void render_toast(GpuRenderer& gpu, const StudioState& st, float W);

    void add_hit(StudioState& st, D2D1_RECT_F r, HitKind kind, const std::string& sarg = "", int iarg = 0, bool ibeam = false, bool ew = false);
    void update_intent_menu(StudioState& st, int pane_idx);
    void apply_scrub_x(StudioState& st, float x);
    void apply_scrollbar_y(StudioState& st, int pane_idx, float y);
    void refresh_snapshot_now(StudioState& st);

    PipeCallFn pipe_call_;
    mandate_ui::MandateBoardView* mandate_view_ = nullptr;
    mandate::MandateSyncBus* mandate_bus_ = nullptr;
    std::function<void()> on_min_, on_max_, on_close_;
    Microsoft::WRL::ComPtr<IWICImagingFactory> wic_factory_;
    std::unordered_map<std::wstring, Microsoft::WRL::ComPtr<ID2D1Bitmap1>> wic_cache_;
};

} // namespace shuji
