#pragma once
// Native OS winsqlite3 (SQLite WAL) Microkernel Store for ShuJi v1.0.0
#include <winsqlite/winsqlite3.h>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>
#include "../common/json.hpp"

namespace shuji {

class ShujiDb {
public:
    ShujiDb() = default;
    ~ShujiDb() { close(); }

    ShujiDb(const ShujiDb&) = delete;
    ShujiDb& operator=(const ShujiDb&) = delete;

    bool open(const std::filesystem::path& db_path, std::string* err = nullptr);
    void close();

    // Full snapshot for shuji-studio.exe and ShuJi Companion.apk E2EE sync
    Json get_full_snapshot();

    // Workspaces (customizable in-place rename, create without dummy seat, delete)
    Json rename_workspace(const std::string& ws_id, const std::string& new_name);
    Json add_custom_workspace(const std::string& name, const std::string& tag);
    Json delete_workspace(const std::string& ws_id);

    // Real local conversation mounting, rebinding & moving across custom categories
    Json bind_existing_conversation(const std::string& ws_id, const std::string& platform,
                                    const std::string& session_id, const std::string& title,
                                    const std::string& cwd, const std::string& target_seat_id = "");
    Json move_thread_to_workspace(const std::string& thread_id, const std::string& new_ws_id);
    Json reorder_thread(const std::string& thread_id, const std::string& new_ws_id, const std::vector<std::string>& ordered_ids);
    Json remove_thread(const std::string& thread_id);
    Json get_seat_info(const std::string& seat_or_thread_id);
    std::string get_pm_primary_session_id();
    std::vector<Json> list_bound_seats();

    // Seats, Heartbeat (supports session_id lookup) & Dual-Session Worker Relay (zero orphan workers)
    Json heartbeat_seat(const std::string& seat_id, const std::string& session_id,
                        const std::string& engine, bool pinned, int quota_pct);
    Json attach_worker_session(const std::string& seat_id, const std::string& worker_sid,
                               const std::string& engine_label, int quota_pct);
    Json complete_worker_handback(const std::string& seat_id);
    Json set_engine_off(const std::string& engine_key, bool disabled);
    Json update_engine_quota(const std::string& engine_key, int quota_pct);
    void update_engine_live_stats(const std::string& engine_key, int quota_5h, int quota_7d,
                                  bool online, double kv_hit_pct);

    // Messages & In-Thread dialogue / annotations / cuts / tidal handoff / live mirroring
    Json append_message(const std::string& thread_id, const std::string& role,
                        const std::string& author, const std::string& engine_tag,
                        bool is_relay, const std::string& kind,
                        const Json& paragraphs, const Json& extra);
    bool append_message_if_new(const std::string& external_key, const std::string& thread_id,
                               const std::string& role, const std::string& author,
                               const std::string& engine_tag, bool is_relay, const std::string& kind,
                               const Json& paragraphs, const Json& extra,
                               const std::string& ts_label, int64_t created_ms);
    void purge_demo_stubs_if_synced(const std::string& thread_id);
    Json set_shot_cut(const std::string& thread_id, const std::string& cut_choice);
    Json update_thread_vault_ref(const std::string& thread_id, const std::string& vault_ref);

    // Bi-directional DAG tasks (shuji.db <-> collab-bus/board.json, preserves real deps[])
    Json upsert_task(const Json& task_obj);
    void sync_collab_tasks_to_dag(const Json& collab_tasks);
    Json pull_for_seat(const std::string& seat_id);
    Json record_handoff(const std::string& seat_id, const std::string& thread_id,
                        const std::string& from_engine, const std::string& to_engine,
                        const std::string& worktree_path, const std::string& sha256,
                        const std::string& ctx_vault_ref, const std::string& summary_md);
    Json increment_rework(const std::string& task_code);

    // SpendLock (atomic idempotent paid-credit lock)
    Json acquire_spend_lock(const std::string& domain_asset, const std::string& shot_or_step,
                            const std::string& take_version, double cost_points,
                            const std::string& seat_id);
    bool has_spend_lock(const std::string& lock_key_or_asset);
    Json list_spend_locks();

    // Gatekeeper TreeHash green tickets & 3-Tier Decision Ledger
    void record_gate_ticket(const std::string& tree_hash, const std::string& repo_path,
                            bool passed, const Json& report);
    bool has_green_gate_ticket(const std::string& tree_hash);
    Json record_decision(int tier, const std::string& title, const std::string& meta,
                         const std::string& status, const std::string& revert_point,
                         const std::string& repo_path);
    Json mark_decision_reverted(const std::string& decision_id, bool reverted);
    Json get_decision(const std::string& decision_id);

    // Mobile :18792 E2EE persistent push queue & offline catch-up
    Json enqueue_mobile_push(const std::string& kind, const std::string& title,
                             const std::string& summary, const Json& payload);
    Json poll_mobile_pushes(int64_t since_id, const std::string& dev_id = "");
    Json ack_mobile_push(int64_t event_id, const std::string& dev_id);

    // Ensure human-editable Markdown roles/*.md stay synchronized and zero-Claude
    void sync_role_markdown_files(const std::filesystem::path& state_dir);

private:
    bool exec_sql(const char* sql, std::string* err = nullptr);
    void run_migrations();
    void seed_initial_state_if_empty();
    void backfill_pinned_bindings();
    void mirror_task_to_collab_board(const std::string& code, const Json& t);

    sqlite3* db_ = nullptr;
    std::mutex mu_;
    std::filesystem::path state_dir_;
};

} // namespace shuji
