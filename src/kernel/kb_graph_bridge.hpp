#pragma once
// Native C++20 Knowledge Graph v3.0 Bridge (winsqlite3 WAL <-> knowledge-base\.kb-index\index.db)
#include <winsock2.h>
#include <windows.h>
#include <winsqlite/winsqlite3.h>
#include <filesystem>
#include <string>
#include <vector>
#include "../common/json.hpp"

namespace shuji {

class KbGraphBridge {
public:
    static std::filesystem::path resolve_kb_root();
    static std::string map_seat_to_role(const std::string& seat_id, const std::string& platform = "",
                                        const std::string& hint_text = "");

    static Json locate_nodes(const std::string& query, const std::string& role = "",
                             const std::string& tier = "", const std::string& depth_layer = "",
                             bool include_superseded = false, int limit = 15);
    static Json expand_node(const std::string& node_id_or_path);
    static Json build_envelope(const Json& node_ids, const std::string& role,
                               const std::string& platform, bool is_turn_zero, int limit = 5);
    static Json fenjue_preflight(const std::string& domain, const std::string& step,
                                 const std::string& role, const std::string& query);
    static Json match_error_signatures(const std::string& error_text, const std::string& role = "",
                                       const std::string& task_title = "", bool is_rejection = false);
    static Json match_review_cheatsheet(const std::string& title, const std::string& summary = "",
                                        const std::string& group_tag = "", const std::string& workspace = "",
                                        const std::string& task_id = "");
    static Json get_flashcards(int limit = 3);
    static Json get_graph_overview(bool include_superseded = false, const std::string& role = "",
                                   const std::string& depth_layer = "");
    static Json must_follow_for_seat(const std::string& seat_id, const std::string& platform = "",
                                     const std::string& hint = "", int limit = 5);

    // 3-Tier Governance, Silent Tier-B Catcher & TIER_S_CONFLICT_FUSED Hard Fuse
    static Json list_pending_conflicts();
    static Json capture_tier_b_candidate(const std::string& title, const std::string& trigger_scene,
                                         const std::string& root_cause, const std::string& lesson,
                                         const std::string& role, const Json& error_sigs,
                                         const std::string& task_id, const std::string& source);
    static Json governed_write_node(const Json& params);
    static Json resolve_conflict_decision(const std::string& decision_id, const std::string& choice,
                                          const std::string& actor = "director");
    static Json govern_candidates(const std::string& action, const std::string& candidate_id = "",
                                  const std::string& target_category = "01-软件工程与架构",
                                  const std::string& title = "");
    static Json quick_drop(const std::string& input, const std::string& title = "",
                           const std::string& category = "01-软件工程与架构",
                           const std::string& source_path = "");

    // Compact snapshot summary (< 2 KB) for get_snapshot without bloating polling payloads
    static Json build_lightweight_summary();
    static void enrich_gate_failure(Json& gv, const Json& args, class ShujiDb& db);
};

} // namespace shuji
