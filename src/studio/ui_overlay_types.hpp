#pragma once
// ShuJi v1.1.0 Studio Overlay State: Adaptive Vendor Telemetry, Local 3-Vendor Accounts,
// Inline High-Risk Command Approval Card, Collapsible Workspaces & Flagship Settings Center.
#include <d2d1_3.h>
#include <algorithm>
#include <cstdio>
#include <string>
#include <unordered_set>
#include <vector>
#include "ui_text_edit.hpp"
#include "ui_graph_types.hpp"
#include "ui_orbit_ultra.hpp"

namespace shuji {

inline std::string ui_platform_full_name(const std::string& plat) {
    if (plat == "AGY" || plat == "agy" || plat == "Antigravity") return "Antigravity";
    if (plat == "DSH" || plat == "dsh" || plat == "DeepSeek") return "DeepSeek";
    if (plat == "Codex" || plat == "codex" || plat == "CDX") return "Codex";
    return plat;
}

inline std::string ui_platform_tier_label(const std::string& plat, const std::string& tier) {
    std::string full = ui_platform_full_name(plat);
    if (tier.empty()) return full;
    if (full == "DeepSeek") {
        if (tier == "DeepSeek API") return "DeepSeek · 官方 API";
        if (tier.rfind("DeepSeek ", 0) == 0) return "DeepSeek · " + tier.substr(9);
    }
    return full + " · " + tier;
}

inline std::string expand_tag_vendor(std::string s) {
    if (s.rfind("AGY ", 0) == 0) s.replace(0, 3, "Antigravity");
    else if (s.rfind("DSH ", 0) == 0) s.replace(0, 3, "DeepSeek");
    else if (s == "AGY" || s == "DSH") s = ui_platform_full_name(s);
    return s;
}

struct ResolvedTaskUiItem {
    std::string code;
    std::string title;
    std::string status;
    std::string seat_name;
    std::string platform;
    std::string age_label;
};

struct VendorAccountUiItem {
    std::string id;
    std::string platform;     // "AGY" | "Codex" | "DSH"
    std::string name;         // "Studio Lead"
    std::string email;        // "director@shuji.local"
    std::string plan_tier;    // "Google AI Ultra" | "Pro" | "Plus" | "DeepSeek API"
    std::string quota_mode;   // "dual_5h_7d" | "single_7d" | "balance_only"
    std::string avatar_path;
    bool active = false;
    bool online = true;
    bool disabled = false;
    bool builtin_live = true;
    bool readonly_host_managed = false;
    bool switchable = true;
    int used_5h_pct = 0;
    int used_7d_pct = 0;
    int rem_5h_pct = 100;
    int rem_7d_pct = 100;
    bool pacing_7d_fast = false;
    double credits = 0.0;
    double balance_cny = 0.0;
    double today_used_cny = 0.0;
    bool low_balance_warn = false;
};

struct PendingApprovalUiItem {
    std::string id;
    std::string thread_id;
    std::string seat_name;
    std::string platform;
    std::string action_title;
    std::string rule_id;
    std::string rule_label;
    std::string command_preview;
    int64_t created_ms = 0;
};

struct StudioOverlayState {
    // 1. Collapsible Left Star Vein Workspace Groups (Image 2)
    std::unordered_set<std::string> collapsed_ws_ids;

    // 2. Inline High-Risk Command / Tool Approval Card (Image 1)
    std::vector<PendingApprovalUiItem> pending_approvals;
    int approval_choice = 1; // 1 = 是，仅本次允许; 2 = No (自定义指令)
    std::wstring approval_redirect_text;
    D2D1_RECT_F approval_input_rect{};

    // 3. Bottom-Left Account Capsule & Floating Account Switcher Popover (Images 3, 4, 6)
    std::vector<VendorAccountUiItem> accounts;
    bool account_popover_open = false;
    float account_popover_anim = 0.0f;
    int account_filter_tab = 0; // 0=三端, 1=AGY, 2=Codex, 3=DSH
    float account_popover_scroll = 0.0f;
    float account_popover_max_scroll = 0.0f;

    // 4. Flagship Native Settings Center Modal 「星弧海澜 · 司天仪枢台」 (Images 5, 7)
    bool settings_open = false;
    float settings_anim = 0.0f;
    int settings_tab = 0; // 0=三端账号与额度, 1=个人星籍名片, 2=视界与星脉布局, 3=发令框与快捷键, 4=风险确认与红线, 5=潮汐接棒与门禁, 6=灵汐伴侣与移动网关
    float settings_scroll = 0.0f;
    float settings_scroll_target = 0.0f;
    float settings_max_scroll = 0.0f;
    std::wstring settings_search;
    D2D1_RECT_F settings_search_rect{};

    // Inline profile editing in Settings Tab 1
    std::string editing_profile_key;
    std::wstring editing_profile_val;
    D2D1_RECT_F settings_profile_rect{};

    // Inline local account slot creator in Settings Tab 0
    bool add_account_form_open = false;
    int add_account_plat_idx = 0; // 0=AGY, 1=Codex, 2=DSH
    std::wstring add_acc_name;
    std::wstring add_acc_email;
    std::wstring add_acc_tier;
    D2D1_RECT_F add_acc_rects[3]{};

    // 5. Synced Kernel & UI Settings Preferences
    std::string director_name = "Studio Lead";
    std::string director_handle = "@director";
    std::string director_email = "director@shuji.local";
    std::string director_title = "项目总监 · 主控最高权杖";

    bool show_remaining_pct = true;               // true = 余量%, false = 已用%
    std::string codex_plan_override = "auto";     // "auto" | "pro" | "plus"
    double dsh_low_balance_cny = 15.0;
    int relay_5h_pct = 85;
    int relay_7d_pct = 95;

    std::string send_key_mode = "enter";          // "enter" | "ctrl_enter"
    std::string queue_mode = "queue";             // "queue" | "immediate"
    std::string default_exec_mode = "Auto";       // "Auto" | "Review" | "Plan"
    bool prevent_sleep = true;
    bool close_to_tray = true;
    bool tide_companion_enabled = true;
    bool play_intro_on_launch = true;
    std::string ui_language = "en-US";            // "zh-CN" | "en-US"

    bool guard_ask_enabled = true;
    bool ask_recursive_delete = true;
    bool ask_git_destructive = true;
    bool ask_remote_pipe_exec = true;
    bool ask_sys_reg_proc = true;

    // Live Vendor-Adaptive Summary Cache
    std::string agy_plan_tier = "Google AI Ultra";
    int agy_rem_5h = 100;
    int agy_rem_7d = 100;
    bool agy_pacing_fast = false;

    std::string codex_plan_tier = "Pro";
    std::string codex_quota_mode = "single_7d";
    bool codex_has_5h = false;
    int codex_rem_5h = 100;
    int codex_rem_7d = 100;
    bool codex_pacing_fast = false;

    double dsh_balance_cny = 0.0;
    double dsh_today_cny = 0.0;
    bool dsh_low_warn = false;

    // 6. Full-Spectrum Star-Orbit Review Triage Workbench State (Image 3 overhaul)
    int review_triage_tab = 0; // 0 = 在途与新审, 1 = 已阅暂挂, 2 = 近期已结
    std::string expanded_review_code;
    std::string last_viewed_review_code;
    std::wstring review_note_text;
    D2D1_RECT_F review_note_rect{};
    std::vector<ResolvedTaskUiItem> recent_resolved_tasks;

    // 7. v1.3.0 Cold-start sync & DirectWrite text edit cursors 
    bool exec_mode_synced_from_kernel = false;
    textedit::CursorState cur_composer[2];
    textedit::CursorState cur_ws_edit;
    textedit::CursorState cur_annot;
    textedit::CursorState cur_approval;
    textedit::CursorState cur_review_note;
    textedit::CursorState cur_settings_search;
    textedit::CursorState cur_profile_field;
    textedit::CursorState cur_add_acc[3];

    bool workspace_only_active = false;
    std::string workspace_only_name;
    bool privacy_mask = false;
    bool new_seat_open = false;
    bool new_seat_busy = false;
    int new_seat_plat_idx = 0;
    std::string new_seat_ws_id;
    std::wstring new_seat_name;
    std::wstring new_seat_prompt;
    D2D1_RECT_F new_seat_name_rect{};
    D2D1_RECT_F new_seat_prompt_rect{};
    textedit::CursorState cur_new_seat_name;
    textedit::CursorState cur_new_seat_prompt;
    std::wstring conpty_cmd_text;
    D2D1_RECT_F conpty_cmd_rect{};
    textedit::CursorState cur_conpty_cmd;
    std::vector<std::wstring> conpty_cmd_history;
    int conpty_hist_idx = -1;
    StudioCollabState collab;
    StudioOrbitUltraState ultra;
};

} // namespace shuji
