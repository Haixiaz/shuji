#pragma once
// Pure Windows Native Live Engine Bridge for ShuJi v1.3.0
// Zero WebView/Node/JS: WinHTTP + winsqlite3 (RO) + Winsock2 + CreateProcessW / ConPTY
#include <cstdint>
#include <string>
#include <utility>
#include <vector>
#include "../common/json.hpp"

namespace shuji {

struct AgyLsEndpoint {
    bool found = false;
    int http_port = 0;
    int pid = 0;
    std::string csrf_token;
    std::string ls_version;
};

struct LiveEngineQuota {
    std::string key;         // AGY | Codex | DSH
    std::string quota_mode = "dual_5h_7d"; // "dual_5h_7d" | "single_7d" | "balance_only"
    std::string plan_tier;   // Google AI Ultra | Google AI Pro | Pro | Plus | DeepSeek API
    std::string account_name;
    std::string account_email;
    bool has_5h = true;
    bool has_7d = true;
    bool has_balance = false;
    int quota_5h_pct = 0;    // Used %
    int quota_7d_pct = 0;    // Used %
    int rem_5h_pct = 100;    // Remaining %
    int rem_7d_pct = 100;    // Remaining %
    int64_t reset_5h_ms = 0;
    int64_t reset_7d_ms = 0;
    bool pacing_7d_fast = false;
    double balance_cny = 0.0;
    double today_used_cny = 0.0;
    double low_balance_warn_cny = 15.0;
    bool online = false;
    bool disabled = false;
    double credits_prompt = 0.0;
    double credits_flow = 0.0;
    double kv_hit_pct = 0.0;
    int64_t cooldown_until_ms = 0;
    double burn_rate_5h_pct_hr = 0.0;
    double burn_rate_7d_pct_hr = 0.0;
    bool burn_rate_5h_est = true;
    bool burn_rate_7d_est = true;
    int est_exhaust_min = -1;
    int64_t probe_ts_ms = 0;
    std::string freshness = "fresh"; // "fresh" (<30m) | "old" (30m..2h) | "expired" (>2h)
    std::string detail;
};

struct LiveHttpResult {
    bool ok = false;
    int status = 0;
    std::string body;
    Json json;
};

class LiveBridge {
public:
    static LiveHttpResult winhttp_post_json(
        const std::wstring& host, int port, const std::wstring& path,
        const Json& body, const std::vector<std::pair<std::wstring, std::wstring>>& extra_headers = {},
        int timeout_ms = 5000);

    static bool probe_localhost_tcp(uint16_t port, int timeout_ms = 220);

    // 1. Engine Discovery, 5H+7D Dual-Pool Telemetry, Cooldown Parser & Burn Rate
    static AgyLsEndpoint discover_agy_ls();
    static std::wstring resolve_codex_exe();
    static int64_t parse_rate_limit_cooldown_ms(const std::string& err_text, int64_t now_ms = 0);
    static Json record_cli_rate_limit_text(const std::string& engine_key, const std::string& raw_err_text);
    static int64_t read_persisted_cooldown_ms(const std::string& engine_key);

    static std::vector<LiveEngineQuota> probe_all_engines(
        bool codex_disabled,
        const std::vector<std::string>& active_agy_cids,
        double* out_global_kv_hit = nullptr);

    static std::vector<LiveEngineQuota> probe_all_engines(
        bool codex_disabled,
        double* out_global_kv_hit = nullptr)
    {
        return probe_all_engines(codex_disabled, {}, out_global_kv_hit);
    }

    // 2. Real Live Message Dispatch & Bidirectional Approval Interaction (zero fake replies, preserves KV cache)
    static Json dispatch_agy_message(const std::string& cascade_id, const std::string& text, bool steer_interrupt = false);
    static int probe_agy_waiting_step(const std::string& cascade_id, std::string* out_traj_id = nullptr, int* out_step_idx = nullptr);
    static Json resolve_agy_waiting_approval(const std::string& cascade_id, bool allow);
    static Json spawn_agy_worker(const std::string& title, const std::string& seat_id,
                                 const std::string& workspace_dir, const std::string& prompt);
    static Json archive_agy_conversation(const std::string& cascade_id);

    static Json dispatch_codex_message(const std::string& thread_id, const std::string& cwd,
                                       const std::string& prompt, bool is_worker = false);
    static Json dispatch_dsh_message(const std::string& session_id, const std::string& cwd,
                                     const std::string& title, const std::string& text);

    // 3. Real Local Conversation Discovery across AGY / Codex / DSH
    static Json list_local_conversations();

    // 4. Real Live Session Mirror (messages + update_steps/update_focus + elapsed timer + KV hit)
    static Json read_live_session_state(const std::string& platform, const std::string& session_id, int max_msgs = 14);

    // 5. Bi-directional Cross-Platform-Bridge Snapshot (all tasks + real deps + VD-* + file locks)
    static Json read_collab_bus_snapshot(const std::vector<Json>& bound_seats = {});
    static Json read_collab_bus_tasks(int max_tasks = 256, const std::vector<Json>& bound_seats = {});

    // 6. Real Context Vault Folds (with full_cid + 8-char cid for seat-exact filtering)
    static Json read_ctx_vault_folds();

    // 7. Real Git Multi-File Diff OR Non-Git Folder Workspace Summary (zero git fatal!)
    static Json read_repo_diff(const std::string& repo_dir, int max_lines_per_file = 400);

    // 8. Dynamic Review Cues
    static Json read_timeline_review_cues();

    // 9. Real Local Plugin Inventory, Toggle & 3-Mirror Sync
    static Json list_local_plugins();
    static Json toggle_local_plugin(const std::string& dir_name, bool enable);
    static Json sync_plugin_mirrors(const std::string& dir_name = "");

    // 10. Dynamic Multi-Root Workspace Media Gallery Scanner
    static Json list_workspace_media(int max_items = 48);
};

} // namespace shuji
