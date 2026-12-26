#pragma once
// Local Multi-Account Registry (AGY / Codex / DSH ONLY), Kernel Settings & Risk Approval Queue (ShuJi v1.1.0)
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>
#include "../common/json.hpp"
#include "guard_ask_rules.hpp"
#include "live_bridge.hpp"

namespace shuji {

class ShujiDb;

struct KernelSettings {
    // Identity / Director Profile
    std::string director_name = "Studio Lead";
    std::string director_handle = "@director";
    std::string director_email = "director@shuji.local";
    std::string director_title = "项目总监 · 主控最高权杖";

    // Quota & Balance Display / Calibration
    std::string quota_display_mode = "remaining"; // "remaining" (余量%) | "used" (已用%)
    std::string codex_plan_override = "auto";     // "auto" | "pro" (7D only) | "plus" (5H+7D)
    double dsh_low_balance_cny = 15.0;
    int relay_5h_pct = 85;
    int relay_7d_pct = 95;

    // Composer & App Behavior
    std::string send_key_mode = "enter";          // "enter" | "ctrl_enter"
    std::string queue_mode = "queue";             // "queue" | "immediate"
    std::string default_exec_mode = "Auto";       // "Auto" | "Review" | "Plan"
    bool prevent_sleep = true;
    bool close_to_tray = true;
    bool tide_companion_enabled = true;
    bool play_intro_on_launch = true;
    std::string ui_language = "en-US";            // "zh-CN" | "en-US"

    // High-Risk Inline Approval Card Rules
    GuardAskSettings guard_ask;

    Json to_json() const;
    static KernelSettings from_json(const Json& j);
};

struct PendingApprovalRecord {
    std::string id;
    std::string thread_id;
    std::string seat_name;
    std::string platform;
    std::string session_id;
    std::string source = "manual"; // "hook" (PreToolUse) | "manual" (demo/RPC)
    uint64_t initial_transcript_bytes = 0;
    std::string action_title;
    std::string rule_id;
    std::string rule_label;
    std::string command_preview;
    std::string command_hash;
    std::string status = "pending"; // "pending" | "approved" | "rejected" | "skipped" | "synced_host"
    std::string redirect_note;
    int64_t created_ms = 0;
    int64_t resolved_ms = 0;

    Json to_json() const;
};

class LocalAccountManager {
public:
    LocalAccountManager() = default;

    void init(const std::filesystem::path& state_dir);

    KernelSettings get_settings() const;
    Json update_settings(const Json& patch);

    // Syncs live probed AGY/Codex/DSH telemetry into local_accounts.json and returns enriched accounts array
    Json sync_and_list_accounts(const std::vector<LiveEngineQuota>& live_tel);
    Json list_accounts_cached() const;

    // Snapshots active account credentials/metadata or registers a named local account slot (strictly AGY/Codex/DSH)
    Json snapshot_or_add_account(const Json& params, const std::vector<LiveEngineQuota>& live_tel);

    // Switches active local account profile (Plan A: Codex/DSH real atomic swap; AGY HOST_MANAGED_READONLY)
    Json switch_account(const std::string& account_id);
    static Json focus_agy_host_window();

    // Removes a non-active saved local account snapshot
    Json remove_account(const std::string& account_id);

    // High-Risk Inline Approval Queue (Image 1) + Host-IDE Auto-Sync
    Json enqueue_approval(const std::string& thread_id, const std::string& seat_name,
                          const std::string& platform, const GuardAskMatch& match,
                          const std::string& session_id = "", const std::string& source = "manual",
                          uint64_t initial_transcript_bytes = 0);
    int reconcile_host_decided_approvals(const std::vector<Json>& bound_seats);
    bool is_preapproved_command(const std::string& cmd);
    Json list_pending_approvals() const;
    Json resolve_approval(const std::string& approval_id, const std::string& decision,
                          const std::string& redirect_note, PendingApprovalRecord* out_rec = nullptr);
    Json clear_demo_approvals();

private:
    std::filesystem::path settings_path() const { return state_dir_ / L"kernel_settings.json"; }
    std::filesystem::path accounts_path() const { return state_dir_ / L"local_accounts.json"; }
    std::filesystem::path vault_dir() const { return state_dir_ / L"local_account_vault"; }
    std::filesystem::path avatar_dir() const { return state_dir_ / L"avatar_cache"; }
    std::filesystem::path codex_builtin_backup_path() const { return state_dir_ / L"codex_builtin_live_auth.json"; }
    std::filesystem::path dsh_builtin_backup_path() const { return state_dir_ / L"dsh_builtin_live_credentials.yaml"; }
    std::filesystem::path dsh_balance_cache_path() const { return state_dir_ / L"dsh_live_balance_probe.json"; }

    void ensure_builtin_backups_locked() const;
    static std::filesystem::path resolve_codex_live_auth_path();
    static std::filesystem::path resolve_dsh_live_creds_path();
    static bool parse_codex_auth_identity(const std::filesystem::path& p, std::string& out_acc_id, std::string& out_email);
    static std::string extract_dsh_yaml_key(const std::string& yaml_txt);
    static std::string patch_dsh_yaml_key(const std::string& base_yaml, const std::string& new_key);
    static bool probe_dsh_balance_api(const std::string& api_key, double& out_cny, int& out_http, std::string& out_err);

    void load_from_disk_locked();
    void save_settings_locked() const;
    void save_accounts_locked() const;
    std::string cache_data_uri_avatar_locked(const std::string& key_tag, const std::string& data_uri) const;
    std::string resolve_account_avatar_locked(const std::string& key_tag, const std::string& raw_src) const;
    static std::string extract_codex_auth_picture(const std::filesystem::path& auth_file);
    static std::string discover_dsh_profile_avatar(const std::string& profile_name);

    mutable std::mutex mu_;
    std::filesystem::path state_dir_;
    KernelSettings settings_;
    Json accounts_store_;
    std::vector<PendingApprovalRecord> approvals_;
    std::vector<std::pair<std::string, int64_t>> allow_once_hashes_;
};

// Helper utilities for JWT payload, base64 decoding & plan tier resolution
std::vector<uint8_t> decode_base64_any(const std::string& in);
Json decode_jwt_payload_claims(const std::string& jwt_token);
std::string resolve_agy_plan_tier_label(const std::string& email, const std::string& raw_plan);
bool compute_7d_pacing_fast(int used_7d_pct, int64_t reset_7d_ms, int64_t now_ms);

} // namespace shuji
