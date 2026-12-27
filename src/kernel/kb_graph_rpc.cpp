// Pure C++20 Knowledge Graph v3.0 Error Match, Review Cheat Sheet, Flashcards & RPC Router (<= 280 lines)
#include "kb_graph_bridge.hpp"
#include "shujid_kernel.hpp"
#include "../common/win_util.hpp"
#include <algorithm>

namespace shuji {

namespace {

struct KbReadDb {
    sqlite3* db = nullptr;
    ~KbReadDb() { if (db) sqlite3_close(db); }
};

std::string col_s(sqlite3_stmt* s, int i) {
    const unsigned char* t = sqlite3_column_text(s, i);
    return t ? reinterpret_cast<const char*>(t) : std::string();
}

bool open_ro_db(KbReadDb& h) {
    auto p = KbGraphBridge::resolve_kb_root() / L".kb-index" / L"index.db";
    std::error_code ec;
    if (!std::filesystem::exists(p, ec)) return false;
    if (sqlite3_open_v2(wide_to_utf8(p.wstring()).c_str(), &h.db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_FULLMUTEX, nullptr) != SQLITE_OK) {
        if (h.db) { sqlite3_close(h.db); h.db = nullptr; }
        return false;
    }
    sqlite3_busy_timeout(h.db, 5000);
    return true;
}

bool contains_ci(const std::string& hay, const std::string& needle) {
    return !needle.empty() && to_lower_ascii(hay).find(to_lower_ascii(needle)) != std::string::npos;
}

} // namespace

Json KbGraphBridge::match_error_signatures(const std::string& error_text, const std::string& role,
                                           const std::string& task_title, bool is_rejection) {
    KbReadDb h;
    Json out = Json::object();
    out["ok"] = true; out["matchedCount"] = 0; out["nodes"] = Json::array();
    if (!open_ro_db(h)) return out;
    std::string hay = error_text + " " + task_title;
    struct Hit { int score; Json node; };
    std::vector<Hit> hits;

    sqlite3_stmt* st = nullptr;
    const char* sql = "SELECT node_id,rel_path,title,tier,role_scopes_json,error_signatures_json,pain_points_json,placard_3lines_json,wrong_vs_right_json,canonical_body FROM nodes WHERE searchable=1 AND status='active';";
    if (sqlite3_prepare_v2(h.db, sql, -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            std::string nid = col_s(st, 0), rel = col_s(st, 1), title = col_s(st, 2), tier = col_s(st, 3);
            Json roles = Json::parse_or_null(col_s(st, 4));
            Json sigs = Json::parse_or_null(col_s(st, 5));
            Json pains = Json::parse_or_null(col_s(st, 6));
            int sc = 0;
            Json matched = Json::array();
            if (sigs.is_array()) {
                for (const auto& s : sigs.as_array()) {
                    if (contains_ci(hay, s.as_string())) { sc += 35; matched.push_back(s.as_string()); }
                }
            }
            if (pains.is_array()) {
                for (const auto& p : pains.as_array()) {
                    if (contains_ci(hay, p.as_string())) { sc += 18; matched.push_back(p.as_string()); }
                }
            }
            if (is_rejection && !role.empty() && contains_ci(roles.dump(), role)) sc += 16;
            if (sc <= 0) continue;
            sc += (tier == "Tier-S" ? 30 : 12);
            Json o = Json::object();
            o["id"] = nid; o["relPath"] = rel; o["title"] = title; o["tier"] = tier;
            o["placard3Lines"] = Json::parse_or_null(col_s(st, 7));
            o["wrongVsRight"] = Json::parse_or_null(col_s(st, 8));
            o["canonicalBody"] = col_s(st, 9);
            o["matchedSignatures"] = std::move(matched);
            hits.push_back({ sc, std::move(o) });
        }
        sqlite3_finalize(st);
    }
    std::sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.score > b.score; });
    Json arr = Json::array();
    for (size_t i = 0; i < hits.size() && i < 4; ++i) arr.push_back(std::move(hits[i].node));
    out["matchedCount"] = static_cast<int>(arr.as_array().size());
    out["nodes"] = std::move(arr);
    return out;
}

Json KbGraphBridge::match_review_cheatsheet(const std::string& title, const std::string& summary,
                                            const std::string& group_tag, const std::string& workspace,
                                            const std::string& task_id) {
    std::string role = map_seat_to_role(group_tag, "", title + " " + summary + " " + workspace + " " + task_id);
    Json loc = locate_nodes(title + " " + summary + " " + group_tag, "", "", "", false, 4);
    Json primary(nullptr);
    if (loc.at_or_null("hits").is_array() && !loc.at_or_null("hits").as_array().empty()) {
        primary = loc.at_or_null("hits").as_array()[0];
    } else {
        Json by_role = locate_nodes("", role, "Tier-S", "", false, 2);
        if (by_role.at_or_null("hits").is_array() && !by_role.at_or_null("hits").as_array().empty()) {
            primary = by_role.at_or_null("hits").as_array()[0];
        } else {
            Json any_s = locate_nodes("", "", "Tier-S", "", false, 1);
            if (any_s.at_or_null("hits").is_array() && !any_s.at_or_null("hits").as_array().empty()) {
                primary = any_s.at_or_null("hits").as_array()[0];
            }
        }
    }
    Json out = Json::object();
    out["ok"] = true; out["matchedRole"] = role; out["primaryNode"] = primary;
    out["placard3Lines"] = primary.is_object() ? primary.at_or_null("placard3Lines") : Json::array();
    out["wrongVsRight"] = primary.is_object() ? primary.at_or_null("wrongVsRight") : Json(nullptr);
    return out;
}

Json KbGraphBridge::get_flashcards(int limit) {
    int cap = std::clamp(limit, 1, 8);
    Json loc = locate_nodes("", "", "", "", false, 16);
    Json cards = Json::array();
    if (loc.at_or_null("hits").is_array()) {
        for (const auto& h : loc.at_or_null("hits").as_array()) {
            if (static_cast<int>(cards.as_array().size()) >= cap) break;
            Json c = Json::object();
            for (const char* k : { "id", "relPath", "title", "displayTitle", "shortTitle", "category", "shelfName", "tier", "depthLayer", "roleScopes", "placard3Lines", "wrongVsRight", "painPoints" }) {
                c[k] = h.at_or_null(k);
            }
            cards.push_back(std::move(c));
        }
    }
    Json out = Json::object();
    out["ok"] = true; out["count"] = static_cast<int>(cards.as_array().size()); out["flashcards"] = std::move(cards);
    return out;
}

Json KbGraphBridge::get_graph_overview(bool include_superseded, const std::string& role, const std::string& depth_layer) {
    Json loc = locate_nodes("", role, "", depth_layer, include_superseded, 50);
    Json nodes = loc.at_or_null("hits");
    Json edges = Json::array();
    KbReadDb h;
    if (open_ro_db(h)) {
        sqlite3_stmt* st = nullptr;
        if (sqlite3_prepare_v2(h.db, "SELECT from_node_id, edge_type, to_target, note FROM edges LIMIT 120;", -1, &st, nullptr) == SQLITE_OK) {
            while (sqlite3_step(st) == SQLITE_ROW) {
                std::string et = col_s(st, 1);
                if (!include_superseded && et == "superseded_by") continue;
                Json e = Json::object();
                e["source"] = col_s(st, 0); e["type"] = et; e["target"] = col_s(st, 2); e["note"] = col_s(st, 3);
                edges.push_back(std::move(e));
            }
            sqlite3_finalize(st);
        }
    }
    Json out = Json::object();
    out["ok"] = true; out["includeSuperseded"] = include_superseded;
    out["nodeCount"] = nodes.is_array() ? static_cast<int>(nodes.as_array().size()) : 0;
    out["edgeCount"] = static_cast<int>(edges.as_array().size());
    out["nodes"] = std::move(nodes); out["edges"] = std::move(edges);
    return out;
}

Json KbGraphBridge::build_lightweight_summary() {
    Json s = Json::object();
    KbReadDb h;
    if (!open_ro_db(h)) {
        s["active_nodes"] = 0; s["tier_s_count"] = 0; s["pending_conflicts"] = Json::array(); s["flashcards"] = Json::array(); return s;
    }
    auto cnt_q = [&](const char* sql) -> int {
        sqlite3_stmt* q = nullptr;
        int v = 0;
        if (sqlite3_prepare_v2(h.db, sql, -1, &q, nullptr) == SQLITE_OK) {
            if (sqlite3_step(q) == SQLITE_ROW) v = sqlite3_column_int(q, 0);
            sqlite3_finalize(q);
        }
        return v;
    };
    s["active_nodes"] = cnt_q("SELECT COUNT(*) FROM nodes WHERE searchable=1 AND status='active';");
    s["tier_s_count"] = cnt_q("SELECT COUNT(*) FROM nodes WHERE tier='Tier-S' AND status='active';");
    s["superseded_count"] = cnt_q("SELECT COUNT(*) FROM nodes WHERE status='superseded';");
    s["raw_core_count"] = cnt_q("SELECT COUNT(*) FROM nodes WHERE raw_core_only=1;");
    s["pending_conflicts"] = list_pending_conflicts();
    s["flashcards"] = get_flashcards(3).at_or_null("flashcards");
    return s;
}

Json ShujiKernel::handle_kb_rpc(const std::string& method, const Json& params) {
    if (method == "kb_query" || method == "kb_graph_locate") {
        Json r = KbGraphBridge::locate_nodes(
            params.get_str("query"), params.get_str("role"), params.get_str("tier"),
            params.get_str("depthLayer", params.get_str("depth_layer")),
            params.get_bool("includeSuperseded", params.get_bool("include_superseded", false)),
            static_cast<int>(params.get_int("limit", 15)));
        r["items"] = r.at_or_null("hits");
        return r;
    }
    if (method == "kb_read" || method == "kb_expand_node") {
        std::string target = params.get_str("nodeIdOrPath", params.get_str("node_id", params.get_str("path", params.get_str("relPath"))));
        return KbGraphBridge::expand_node(target);
    }
    if (method == "kb_get_envelope") {
        return KbGraphBridge::build_envelope(
            params.at_or_null("nodeIds"), params.get_str("role"),
            params.get_str("platform", "antigravity"),
            params.get_bool("isTurnZero", params.get_bool("is_turn_zero", true)),
            static_cast<int>(params.get_int("limit", 5)));
    }
    if (method == "kb_fenjue_preflight") {
        return KbGraphBridge::fenjue_preflight(
            params.get_str("domain"), params.get_str("step"),
            params.get_str("role"), params.get_str("query"));
    }
    if (method == "kb_match_error") {
        return KbGraphBridge::match_error_signatures(
            params.get_str("errorText", params.get_str("error")),
            params.get_str("role"), params.get_str("taskTitle"),
            params.get_bool("isRejection", false));
    }
    if (method == "kb_review_cheatsheet") {
        return KbGraphBridge::match_review_cheatsheet(
            params.get_str("title"), params.get_str("summary"),
            params.get_str("groupTag", params.get_str("group_tag")),
            params.get_str("workspace"), params.get_str("taskId", params.get_str("task_id")));
    }
    if (method == "get_kb_flashcards") return KbGraphBridge::get_flashcards(static_cast<int>(params.get_int("limit", 3)));
    if (method == "kb_graph_overview") {
        return KbGraphBridge::get_graph_overview(
            params.get_bool("includeSuperseded", params.get_bool("include_superseded", false)),
            params.get_str("role"), params.get_str("depthLayer"));
    }
    if (method == "kb_quick_drop") {
        Json r = KbGraphBridge::quick_drop(
            params.get_str("input", params.get_str("thought")),
            params.get_str("title"), params.get_str("category"),
            params.get_str("sourcePath", params.get_str("source_path")));
        if (r.get_bool("ok")) bump_revision();
        return r;
    }
    if (method == "kb_write_node") {
        Json r = KbGraphBridge::governed_write_node(params);
        if (r.get_bool("fused")) db_.enqueue_mobile_push("kb_conflict", "Tier-S 知识冲突待裁决", r.get_str("reason"), r);
        bump_revision();
        return r;
    }
    if (method == "kb_list_conflicts") {
        Json out = Json::object(); out["ok"] = true; out["pending"] = KbGraphBridge::list_pending_conflicts(); return out;
    }
    if (method == "kb_resolve_conflict") {
        Json r = KbGraphBridge::resolve_conflict_decision(
            params.get_str("decisionId", params.get_str("decision_id")),
            params.get_str("choice", "keep_tier_s"), params.get_str("actor", "director"));
        if (r.get_bool("ok")) bump_revision();
        return r;
    }
    if (method == "kb_govern_candidates") {
        return KbGraphBridge::govern_candidates(
            params.get_str("action", "list"), params.get_str("candidateId", params.get_str("candidate_id")),
            params.get_str("targetCategory", "01-软件工程与架构"), params.get_str("title"));
    }
    if (method == "kb_capture_tier_b") {
        return KbGraphBridge::capture_tier_b_candidate(
            params.get_str("title"), params.get_str("triggerScene"),
            params.get_str("rootCause"), params.get_str("lesson"),
            params.get_str("role"), params.at_or_null("errorSignatures"),
            params.get_str("taskId"), params.get_str("source", "rpc"));
    }
    return Json(nullptr);
}

} // namespace shuji
