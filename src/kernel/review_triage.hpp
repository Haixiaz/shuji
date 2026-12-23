#pragma once
// ShuJi v1.0.0 Director Review Triage Lifecycle, Causal DAG Dependency Enrichment & Host Approval Sync
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "../common/json.hpp"

namespace shuji {

class ShujiDb;

inline std::string platform_full_name(const std::string& plat) {
    if (plat == "AGY" || plat == "agy" || plat == "Antigravity") return "Antigravity";
    if (plat == "DSH" || plat == "dsh" || plat == "DeepSeek") return "DeepSeek";
    if (plat == "Codex" || plat == "codex" || plat == "CDX") return "Codex";
    return plat;
}

inline std::string format_platform_tier_full(const std::string& plat, const std::string& tier) {
    std::string full = platform_full_name(plat);
    if (tier.empty()) return full;
    if (full == "DeepSeek") {
        if (tier == "DeepSeek API") return "DeepSeek · 官方 API";
        if (tier.rfind("DeepSeek ", 0) == 0) return "DeepSeek · " + tier.substr(9);
    }
    return full + " · " + tier;
}

struct TaskTriageEntry {
    int64_t viewed_ms = 0;
    bool folded_viewed = false;
    std::string seen_updated_at;
    std::string last_note;
};

class ReviewTriageManager {
public:
    void init(const std::filesystem::path& state_dir);

    // Enriches DAG array with causal cross-reference edges, triage_bucket ("active" | "viewed"),
    // unread state, human-readable age_label, seat display metadata, and recent resolved tasks.
    Json enrich_dag_and_reviews(const Json& raw_dag, const Json& seats_arr, int64_t now_ms) const;

    // Reads recent done/archived tasks from collab-bus/board.json for the "近期已结" tab
    Json read_recent_resolved_tasks(const std::vector<Json>& bound_seats, int limit = 12) const;

    // Full-spectrum director review actions:
    // "mark_viewed" | "fold_viewed" | "reopen_review" | "approve_done" |
    // "request_changes" | "archive_dismiss" | "batch_archive_stale"
    Json execute_triage_action(ShujiDb& db, const Json& params);

    // Deterministic host-IDE transcript byte-growth probe for auto-syncing PreToolUse approvals
    static uint64_t probe_session_transcript_bytes(const std::string& platform, const std::string& session_id);

private:
    std::filesystem::path store_path() const { return state_dir_ / L"review_triage.json"; }
    void load_locked();
    void save_locked() const;
    static bool update_collab_board_status(const std::string& code, const std::string& new_status);

    mutable std::mutex mu_;
    std::filesystem::path state_dir_;
    std::unordered_map<std::string, TaskTriageEntry> entries_;
};

} // namespace shuji
