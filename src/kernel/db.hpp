#pragma once
// Native OS winsqlite3 (SQLite WAL) Microkernel Store for ShuJi v1.3.0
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

    // Slim snapshot (<=120 KB budget) & on-demand thread history pagination
    Json get_full_snapshot(int msg_limit = 20, bool slim_messages = true);
    Json get_thread_history(const std::string& thread_id, int64_t before_id = 0, int limit = 30);

    // Persistent queued messages when target seat is running and queue_mode == "queue" 
    Json enqueue_queued_message(const std::string& thread_id, const std::string& prompt, const std::string& exec_mode);
    std::vector<Json> pop_queued_messages(const std::string& thread_id);
    Json list_queued_messages(const std::string& thread_id = "");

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
    Json set_engine_off(const std::string& engine_key, bool disabled, bool manual = true);
    bool is_engine_manually_off(const std::string& engine_key);
    bool is_engine_auto_off(const std::string& engine_key);
    Json update_engine_quota(const std::string& engine_key, int quota_pct);
    void update_engine_live_stats(const std::string& engine_key, int quota_5h, int quota_7d,
                                  bool online, double kv_hit_pct, bool exhausted = false);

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

    // ShuJi v1.3.0: Dual-Section Collab Rooms (physically isolated from solo threads)
    Json create_collab_room(const std::string& room_kind, const std::string& ws_id,
                            const std::string& title, const std::string& linked_task_code,
                            const std::string& initiator_seat, const Json& members_arr,
                            int max_auto_turns = 4, const std::string& explicit_room_id = "");
    Json list_collab_rooms(const std::string& kind_filter = "", const std::string& status_filter = "", int limit = 80);
    Json get_collab_room_detail(const std::string& room_id, int msg_limit = 120);
    Json append_collab_room_message(const std::string& room_id, const std::string& role,
                                    const std::string& author_seat, const std::string& platform,
                                    const std::string& body_md, const Json& extra = Json::object());
    Json update_collab_room_turn(const std::string& room_id, int auto_turn_count, const std::string& status = "");
    Json conclude_collab_room(const std::string& room_id, const std::string& plan_md, const Json& division_arr);
    Json mark_collab_room_blocked(const std::string& room_id, const std::string& blocker_summary);
    Json archive_collab_room(const std::string& room_id);
    Json reset_collab_room_turns_by_director(const std::string& room_id);

    // ShuJi v1.3.0: Built-In Pulse Sync (team_events, per-session cursors) & shared_contracts
    Json record_team_event(const std::string& event_uid, const std::string& actor_seat,
                           const std::string& actor_session_id, const std::string& stage,
                           const std::string& task_code, const std::string& room_id,
                           const std::string& summary, const std::string& next_step,
                           const Json& target_mentions = Json::array(), const std::string& ws_id = "");
    int64_t get_latest_team_event_seq();
    Json pull_team_events_for_session(const std::string& session_id, const std::string& platform,
                                      const std::string& seat_id = "", int limit = 24);
    Json list_team_events(int64_t before_seq = 0, int limit = 40,
                          const std::string& seat_filter = "", const std::string& task_filter = "");
    Json upsert_shared_contract(const std::string& ws_id, const std::string& module_path,
                                const Json& exported_symbols, const std::string& invariants_md,
                                const std::string& owner_seat);
    Json list_shared_contracts(const std::string& ws_filter = "", int limit = 40);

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
