#pragma once
// Shared UI & Interactive State Types for shuji-studio.exe v1.3.0 (Pure Windows Native C++20)
#include "ui_hits.hpp"
#include "ui_overlay_types.hpp"
#include "../common/json.hpp"
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace shuji {

struct WorkspaceGroup {
    std::string id;
    std::string name;
    std::string tag;
};

struct DiffLine {
    int ln = 0;
    std::string type; // "ctx", "add", "del"
    std::string code;
};

struct DiffFileEntry {
    std::string file;
    int add = 0;
    int del = 0;
    std::vector<DiffLine> lines;
};

struct DelegationItem {
    std::string target;
    std::string seat;
    std::string status;
    std::string desc;
};

struct EditedFileItem {
    std::string path;
    int add = 0;
    int del = 0;
    std::string op;
};

struct MessageItem {
    int64_t msg_id = 0;
    std::string role;
    std::string author;
    std::string engine_tag;
    bool is_relay = false;
    std::string time;
    std::string kind;
    std::vector<std::string> paragraphs;

    bool has_diff = false;
    std::string diff_file;
    std::string tree_hash;
    std::vector<DiffLine> diff_lines;
    std::vector<DiffFileEntry> diff_files;

    bool shot_review = false;
    std::string video_path;

    std::string image_path;
    std::string image_caption;

    std::vector<EditedFileItem> edited_files;
    std::vector<std::string> ask_options;
    std::vector<DelegationItem> delegations;

    std::string worktree;
    std::string sha;
    std::string vault;
};

struct ThreadState {
    std::string id;
    std::string ws_id;
    std::string seat;
    std::string role_spec;
    std::string title;
    std::string engine;
    std::string short_eng;
    int quota = 0;
    int quota_7d = 0;
    bool warn = false;
    bool online = true;
    bool is_custom = false;
    bool has_unread = false;
    size_t last_seen_msg_count = 0;
    int sort_order = 0;
    std::string dot;
    std::string platform;
    std::string session_id;
    std::string active_worker_session_id;
    std::string repo_path;
    std::string vault_ref;
    std::string preview;
    std::vector<MessageItem> messages;
};

struct DagNode {
    std::string id;
    std::string code;
    std::string label;
    std::string full_title;
    std::string status;
    std::string source;
    std::string seat_name;
    std::string platform = "AGY";
    std::string worktree_path;
    std::string triage_bucket = "active"; // "active" | "viewed"
    std::string age_label = "实时";
    std::string updated_iso;
    std::string director_note;
    int rework_count = 0;
    bool is_viewed = false;
    bool is_stale_backlog = false;
    std::vector<std::string> deps;
    float x = 0.0f;
    float y = 0.0f;
    std::string mode;
    bool binary = false;
};

struct DagEdge {
    std::string from;
    std::string to;
    float x0 = 0.0f, y0 = 0.0f, cx = 0.0f, cy = 0.0f, x1 = 0.0f, y1 = 0.0f;
    bool warm = false;
    bool dashed = false;
    bool is_hub_link = false;
    float speed = 0.0f;
};

struct DecisionItem {
    std::string id;
    int tier = 1;
    std::string title;
    std::string meta;
    bool reverted = false;
    std::string status_txt;
    std::string repo_path;
    std::string revert_point;
};

struct PendingAnnotation {
    int ln = 0;
    std::string text;
    std::string file;
};

struct ShotCue {
    double t = 0.0;
    std::string quote;
    std::string act;
};

struct LocalConvItem {
    std::string platform;
    std::string session_id;
    std::string title;
    std::string preview;
    std::string cwd;
    std::string updated_at;
    bool running = false;
    int step_count = 0;
    bool bound = false;
    bool selected = false;
};

struct PluginItem {
    std::string dir;
    std::string name;
    std::string version;
    std::string description;
    std::string mcp_status;
    std::string fs_path;
    bool disabled = false;
    bool has_hooks = false;
    bool has_mcp = false;
    bool mirror_synced = true;
    bool is_protected = false;
    int tool_count = 0;
};

struct VaultFoldItem {
    std::string cid;
    std::string id;
    std::string title;
    std::string step_range;
    std::string summary;
    std::string updated_at;
};

struct MediaGalleryItem {
    std::string path;
    std::string name;
    std::string tag;
    std::string kind;
    int64_t bytes = 0;
};

struct ExecutionStepItem {
    std::string title;
    std::string status;
};

struct ExecutionProgressState {
    std::string thread_id;
    std::string platform;
    std::string session_id;
    std::string focus;
    std::vector<ExecutionStepItem> steps;
    int64_t started_ms = 0;
    bool running = false;
    double kv_hit_pct = 0.0;
};

struct EngineTelemetryItem {
    std::string key;
    std::string quota_mode = "dual_5h_7d";
    std::string plan_tier;
    std::string account_name;
    std::string account_email;
    std::string detail;
    std::string freshness = "fresh";
    bool has_5h = true;
    bool has_7d = true;
    bool has_balance = false;
    int quota_5h = 0;
    int quota_7d = 0;
    int rem_5h = 100;
    int rem_7d = 100;
    bool pacing_7d_fast = false;
    double balance_cny = 0.0;
    double today_used_cny = 0.0;
    int est_exhaust_min = -1;
    double burn_rate_5h = 0.0;
    int64_t cooldown_until_ms = 0;
    bool online = false;
    bool disabled = false;
    int credits_prompt = 0;
    int credits_flow = 0;
    double kv_hit_pct = 0.0;
};

struct ConPtyStreamItem {
    std::string stream_id;
    std::string seat_id;
    std::string label;
    std::string cmdline;
    bool running = false;
    int exit_code = -1;
    std::vector<std::string> lines;
};

struct StudioState {
    std::string active_thread_id = "core";
    std::string split_thread_id = "media";
    int active_pane = 0;
    bool rail_pinned = false;
    bool left_open = false;
    bool right_open = false;
    int lens_tab = 0; // 0=星轨, 1=席位, 2=星历, 3=插件, 4=终端
    bool split_open = false;
    bool split_picker_open = false;
    bool pure_canvas = false;
    bool xray_pinned = false;
    bool xray_alt_held = false;
    bool top_engaged = false;

    float left_anim = 0.0f;
    float right_anim = 0.0f;
    float pure_anim = 0.0f;
    float xray_anim = 0.0f;
    float top_anim = 0.0f;
    float left_prox = 0.16f;
    float right_prox = 0.16f;

    float stream_energy = 0.14f;
    float target_stream = 0.14f;
    float handoff_wave = 0.0f;
    bool handoff_active = false;
    float mouse_nx = 0.0f;
    float mouse_ny = 0.0f;
    float target_mx = 0.0f;
    float target_my = 0.0f;
    float ripple_u = 0.5f;
    float ripple_v = 0.28f;
    float ripple_age = 0.0f;
    bool ripple_active = false;

    bool codex_disabled = false;
    bool handoff_triggered = false;
    bool handoff_expanded = true;
    bool reverted_hash = false;
    std::string selected_cut;
    double shot_time = 3.12;
    double shot_duration = 8.04;
    bool shot_playing = false;
    bool scrubbing = false;
    D2D1_RECT_F active_scrub_rect{};
    std::string active_video_path;

    bool lightbox_open = false;
    std::string lightbox_path;
    std::string lightbox_title;
    std::string lightbox_kind;
    int lightbox_media_idx = -1;
    float lightbox_zoom = 1.0f;
    float lightbox_pan_x = 0.0f;
    float lightbox_pan_y = 0.0f;
    bool lightbox_dragging = false;
    float lightbox_drag_sx = 0.0f;
    float lightbox_drag_sy = 0.0f;
    float lightbox_pan_sx = 0.0f;
    float lightbox_pan_sy = 0.0f;

    bool conv_picker_open = false;
    std::string conv_picker_ws_id;
    int conv_picker_filter = 0;
    float conv_picker_scroll = 0.0f;
    float conv_picker_max_scroll = 0.0f;
    std::vector<LocalConvItem> local_convs;
    bool conv_picker_onboarding = false;
    bool local_convs_loaded = false;
    int unbound_conv_count = 0;
    std::string moving_thread_id;

    int view_mode = kViewStage;
    float sea_anim = 0.0f;
    float orbit_anim = 0.0f;
    float codex_anim = 0.0f;
    uint32_t sea_seed = 0x5A17C0DEu;
    bool onboarded = true;
    bool prefs_dirty = false;

    float cursor_x = -1000.0f;
    float cursor_y = -1000.0f;
    std::string hovered_dag;
    int hovered_hit_idx = -1;

    float msg_scroll = 0.0f;
    float msg_scroll_target = 0.0f;
    float msg_max_scroll = 0.0f;
    float split_scroll = 0.0f;
    float split_scroll_target = 0.0f;
    float split_max_scroll = 0.0f;
    float rail_scroll = 0.0f;
    float rail_scroll_target = 0.0f;
    float rail_max_scroll = 0.0f;
    float lens_scroll = 0.0f;
    float lens_scroll_target = 0.0f;
    float lens_max_scroll = 0.0f;
    float conv_picker_scroll_target = 0.0f;
    int dragging_scrollbar_pane = -1;
    D2D1_RECT_F scrollbar_track[2]{};
    float pane_content_h[2] = { 1.0f, 1.0f };
    float pane_view_h[2] = { 1.0f, 1.0f };

    enum class FocusTarget {
        None, Composer, WsRename, LineAnnot,
        ApprovalInput, SettingsSearch, SettingsProfileField,
        SettingsAddAccName, SettingsAddAccEmail, SettingsAddAccTier,
        ReviewNote, ConPtyInput, NewSeatName, NewSeatPrompt,
        NewRoomTitle, NewRoomTopic, KbQuickDrop, CodexSearch
    };
    FocusTarget focus = FocusTarget::Composer;
    std::wstring composer_text[2];
    std::wstring ime_comp;
    D2D1_RECT_F composer_rect[2]{};
    D2D1_RECT_F ws_edit_rect{};
    D2D1_RECT_F annot_rect{};
    std::string editing_ws_id;
    std::wstring ws_edit_text;
    int active_annot_line = -1;
    int active_annot_pane = 0;
    std::string active_annot_file;
    std::wstring annot_text;
    std::vector<PendingAnnotation> pending_annotations[2];
    bool intent_menu_open = false;
    int intent_mode = 0;
    int intent_pane = 0;

    bool exec_card_expanded = true;
    std::unordered_map<std::string, ExecutionProgressState> exec_progress;

    std::string toast_text;
    float toast_timer = 0.0f;

    std::string drag_press_tid;
    float drag_press_x = 0.0f;
    float drag_press_y = 0.0f;
    float drag_press_s = 0.0f;
    float drag_grab_dy = 28.0f;
    float drag_card_y = 0.0f;
    float drag_lift_anim = 0.0f;
    std::string dragging_thread_id;
    std::string drag_hover_ws_id;
    int drag_insert_idx = -1;
    std::vector<std::pair<std::string, D2D1_RECT_F>> ws_drop_zones;
    std::unordered_map<std::string, float> row_anim_y;
    std::unordered_map<std::string, float> row_target_y;
    std::unordered_map<std::string, float> ws_anim_y;
    std::unordered_map<std::string, float> ws_target_y;
    float rail_list_origin_y = 104.0f;
    float elapsed_s = 0.0f;

    bool intro_active = false;
    float intro_elapsed = 0.0f;
    float intro_duration = 2.40f;
    float intro_speed = 1.0f;
    bool pending_onboarding = false;

    std::vector<TurnAnchor> turn_anchors[2];
    int hovered_minimap_idx = -1;
    float minimap_active_anim = 0.0f;
    bool claude_wall_armed = true;
    std::unordered_set<std::string> expanded_msg_ids;
    std::unordered_set<std::string> expanded_diff_ids;
    std::unordered_map<std::string, int> active_diff_file_idx;
    std::string exec_mode = "Auto";
    std::vector<std::string> composer_attachments;

    bool daemon_connected = false;
    int e2ee_port = 18792;
    int e2ee_device_count = 0;
    int guard_blocked_count = 0;
    int spend_lock_count = 0;
    std::string top_spend_lock;
    int agy_pct = 0;
    int agy_7d_pct = 0;
    bool agy_online = false;
    int codex_pct = 0;
    int codex_7d_pct = 0;
    bool codex_online = false;
    int dsh_pct = 0;
    int dsh_7d_pct = 0;
    bool dsh_online = false;
    std::string kv_hit_pct = "--";
    std::unordered_map<std::string, EngineTelemetryItem> engine_tel;

    std::vector<WorkspaceGroup> workspaces;
    std::vector<std::string> thread_order;
    std::unordered_map<std::string, ThreadState> threads;
    std::vector<DagNode> dag_nodes;
    std::vector<DagEdge> dag_edges;
    std::vector<DagNode> all_dag_tasks;
    std::vector<DecisionItem> decisions;
    std::vector<ShotCue> shot_cues;
    std::vector<PluginItem> plugins;
    std::vector<VaultFoldItem> vault_folds;
    std::vector<MediaGalleryItem> workspace_media;
    std::vector<ConPtyStreamItem> conpty_streams;
    StudioOverlayState ov;

    std::vector<HitRect> hits;

    bool xray_on() const { return xray_pinned && view_mode == kViewStage; }
    const WorkspaceGroup* find_ws(const std::string& id) const {
        for (const auto& w : workspaces) if (w.id == id) return &w;
        return workspaces.empty() ? nullptr : &workspaces[0];
    }
    const std::string& pane_thread_id(int pane_idx) const {
        return (pane_idx == 1 && split_open) ? split_thread_id : active_thread_id;
    }
    ThreadState* pane_thread(int pane_idx) {
        const std::string& tid = pane_thread_id(pane_idx);
        auto it = threads.find(tid);
        if (it != threads.end()) return &it->second;
        return threads.empty() ? nullptr : &threads.begin()->second;
    }
    const ThreadState* pane_thread(int pane_idx) const {
        const std::string& tid = pane_thread_id(pane_idx);
        auto it = threads.find(tid);
        if (it != threads.end()) return &it->second;
        return threads.empty() ? nullptr : &threads.begin()->second;
    }
    ThreadState* active_thread() { return pane_thread(0); }
    const ThreadState* active_thread() const { return pane_thread(0); }
    ThreadState* focused_thread() { return pane_thread(split_open ? active_pane : 0); }
};

void init_default_studio_state(StudioState& st);
void apply_daemon_snapshot(StudioState& st, const Json& snap);
void apply_v12_snapshot_fields(StudioState& st, const Json& snap);
void apply_v14_snapshot_fields(StudioState& st, const Json& snap);
void layout_dag_astrolabe(std::vector<DagNode>& nodes, std::vector<DagEdge>& edges,
                          std::vector<DagNode>& all_tasks, const Json& dag_arr);
std::string format_vendor_seat_badge(const StudioState& st, const std::string& platform,
                                     int used_5h, int used_7d, bool is_right_pane = false);

} // namespace shuji
