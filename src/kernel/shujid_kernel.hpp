#pragma once
// ShuJi Microkernel Core Class Declaration (ShuJi v1.3.0 modular split <= 500 lines)
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <atomic>
#include <deque>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>
#include "../common/conpty_runner.hpp"
#include "../common/ipc_pipe.hpp"
#include "../common/json.hpp"
#include "../common/win_util.hpp"
#include "db.hpp"
#include "e2ee_server.hpp"
#include "gatekeeper.hpp"
#include "guard_hook.hpp"
#include "live_bridge.hpp"
#include "local_accounts.hpp"
#include "mcp_server.hpp"
#include "quota_relay.hpp"
#include "review_triage.hpp"
#include "skill_doc.hpp"
#include "workspace_filter.hpp"
#include "kb_graph_bridge.hpp"

namespace shuji {

struct FlashRetryJob {
    std::string target_id;
    std::string platform;
    std::string session_id;
    std::string repo_path;
    std::string seat_name;
    std::string prompt;
    int attempt = 0;           // 0 -> +1m, 1 -> +3m, 2 -> +10m
    int64_t next_try_ms = 0;
};

class ShujiKernel {
public:
    bool init();
    void start_background();
    void stop_background();

    Json handle_rpc(const std::string& method, const Json& params, const std::string& e2ee_dev_id = "");
    Json handle_v12_rpc(const std::string& method, const Json& params);
    Json handle_v14_rpc(const std::string& method, const Json& params, const std::string& e2ee_dev_id = "");
    Json handle_v14_util_rpc(const std::string& method, const Json& params);
    Json handle_kb_rpc(const std::string& method, const Json& params);
    Json handle_mobile_and_ext_rpc(const std::string& method, const Json& params, const std::string& e2ee_dev_id);
    Json handle_mobile_media_rpc(const std::string& method, const Json& params);
    Json handle_mcp_tool(const std::string& tool, const Json& args, bool is_worker);
    Json handle_hub_collab(const Json& args);
    Json handle_hook_sync_pull(const Json& params);
    Json handle_plan_upsert_and_fanout(const Json& args);
    Json handle_create_role_seat(const Json& params);
    Json handle_conpty_exec(const Json& params);
    Json handle_run_conpty_cmd(const Json& params);
    void set_shutdown_cb(std::function<void()> cb) { on_shutdown_ = std::move(cb); }

private:
    int64_t bump_revision() { return snapshot_revision_.fetch_add(1) + 1; }
    bool is_seat_running(const std::string& tid);
    void flush_queued_messages_for_idle_seats();
    static void stop_tide_companion_window();
    static void trim_snapshot_budget(Json& snap, bool include_full);
    void push_blocker_alert(const std::string& room_id, const std::string& title, const std::string& summary);
    void ingest_external_pulse_sources(bool force = false);
    void auto_extract_workspace_contracts(const std::string& repo_dir, const std::string& owner_seat);

    Json handle_send_message(const Json& params);
    void dispatch_to_seat_async(const std::string& target_id, const std::string& plat,
                                const std::string& sid, const std::string& repo,
                                const std::string& sname, const std::string& prompt,
                                bool is_codex_off, int retry_attempt = 0, bool steer_interrupt = false);
    void enqueue_flash_retry(const FlashRetryJob& job);
    void tick_flash_retries();

    void refresh_plugins_cache();
    void refresh_slow_telemetry();
    bool sync_single_seat(const std::string& sid_key, const std::string& sname,
                          const std::string& plat, const std::string& sess,
                          bool is_worker_relay, Json* out_exec_steps = nullptr);
    void refresh_fast_sessions();
    Json build_full_snapshot(int64_t since_revision = 0, bool include_full = false);

    static bool is_transient_network_error(const std::string& err);

    ShujiDb db_;
    LocalAccountManager accounts_;
    ReviewTriageManager triage_;
    std::vector<LiveEngineQuota> last_probed_tel_;
    std::atomic<bool> codex_disabled_{ false };
    std::atomic<bool> codex_manual_disabled_{ false };
    std::atomic<bool> codex_auto_disabled_{ false };
    std::atomic<int> guard_blocked_count_{ 0 };
    std::atomic<int64_t> snapshot_revision_{ 1 };
    std::atomic<bool> screen_privacy_on_{ false };
    std::atomic<bool> bg_stop_{ false };
    std::thread th_slow_;
    std::thread th_fast_;
    std::function<void()> on_shutdown_;

    std::mutex cache_mu_;
    std::string cached_slow_hash_;
    std::string cached_fast_hash_;
    Json cached_telemetry_;
    double cached_kv_hit_ = 0.0;
    Json cached_live_diffs_;
    Json cached_ctx_vault_;
    Json cached_timeline_cues_;
    Json cached_plugins_;
    Json cached_media_;
    Json cached_exec_steps_;
    Json cached_visual_deliverables_;
    Json cached_file_locks_;
    Json cached_blocker_alerts_;
    std::set<std::string> pushed_vd_ids_;
    std::map<std::string, int64_t> last_auto_handoff_ms_;

    std::mutex pulse_mu_;
    std::atomic<int64_t> last_pulse_ingest_ms_{ 0 };
    std::string last_board_pulse_sig_;
    std::string last_codex_kb_sig_;

    std::mutex retry_mu_;
    std::deque<FlashRetryJob> retry_queue_;

    std::mutex dispatch_lock_mu_;
    std::set<std::string> dispatched_plan_keys_;
    bool dispatch_locks_loaded_ = false;
    bool try_acquire_plan_dispatch_lock(const std::string& lock_key);
    void mark_seat_running_pulse(const std::string& seat_id, const std::string& plat,
                                 const std::string& sid, const std::string& focus_text);
};

int run_cli_hook_sync(const std::vector<std::string>& args, const std::string& stdin_raw);

} // namespace shuji
