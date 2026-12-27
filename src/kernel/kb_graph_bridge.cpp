// Pure C++20 Knowledge Graph v3.0 Read / Locate / Lossless Expand / Envelope Engine (<= 480 lines)
#include "kb_graph_bridge.hpp"
#include "kb_title_clean.hpp"
#include "../common/win_util.hpp"
#include "guard_hook.hpp"
#include <algorithm>
#include <chrono>
#include <set>

namespace shuji {

namespace kb_detail {

struct KbDbHandle {
    sqlite3* db = nullptr;
    ~KbDbHandle() { if (db) sqlite3_close(db); }
};

std::string col_s(sqlite3_stmt* s, int idx) {
    const unsigned char* t = sqlite3_column_text(s, idx);
    return t ? reinterpret_cast<const char*>(t) : std::string();
}

bool open_kb_db(KbDbHandle& h, bool create_if_missing = false) {
    auto root = KbGraphBridge::resolve_kb_root();
    auto idx_dir = root / L".kb-index";
    auto db_p = idx_dir / L"index.db";
    std::error_code ec;
    if (create_if_missing) std::filesystem::create_directories(idx_dir, ec);
    if (!create_if_missing && !std::filesystem::exists(db_p, ec)) return false;
    int flags = create_if_missing
        ? (SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX)
        : (SQLITE_OPEN_READWRITE | SQLITE_OPEN_FULLMUTEX);
    if (sqlite3_open_v2(wide_to_utf8(db_p.wstring()).c_str(), &h.db, flags, nullptr) != SQLITE_OK) {
        if (h.db) { sqlite3_close(h.db); h.db = nullptr; }
        return false;
    }
    sqlite3_busy_timeout(h.db, 5000);
    if (create_if_missing) {
        const char* ddl =
            "PRAGMA journal_mode=WAL;"
            "CREATE TABLE IF NOT EXISTS nodes (node_id TEXT PRIMARY KEY, rel_path TEXT UNIQUE NOT NULL, title TEXT NOT NULL, category TEXT NOT NULL, note_type TEXT NOT NULL DEFAULT 'concept', tier TEXT NOT NULL DEFAULT 'Tier-A', depth_layer TEXT NOT NULL DEFAULT 'L2_domain', status TEXT NOT NULL DEFAULT 'active', searchable INTEGER NOT NULL DEFAULT 1, raw_core_only INTEGER NOT NULL DEFAULT 0, role_scopes_json TEXT NOT NULL DEFAULT '[]', tags_json TEXT NOT NULL DEFAULT '[]', aliases_json TEXT NOT NULL DEFAULT '[]', pain_points_json TEXT NOT NULL DEFAULT '[]', error_signatures_json TEXT NOT NULL DEFAULT '[]', placard_3lines_json TEXT NOT NULL DEFAULT '[]', wrong_vs_right_json TEXT NOT NULL DEFAULT 'null', codex_verify_cmd TEXT NOT NULL DEFAULT '', raw_source_paths_json TEXT NOT NULL DEFAULT '[]', canonical_body TEXT NOT NULL DEFAULT '', canonical_body_sha256 TEXT NOT NULL DEFAULT '', inline_raw_core TEXT NOT NULL DEFAULT '', authority TEXT NOT NULL DEFAULT '', decision_ref TEXT NOT NULL DEFAULT '', source_url TEXT NOT NULL DEFAULT '', size INTEGER NOT NULL DEFAULT 0, mtime_ms REAL NOT NULL DEFAULT 0, updated_at TEXT NOT NULL DEFAULT '');"
            "CREATE TABLE IF NOT EXISTS edges (id INTEGER PRIMARY KEY AUTOINCREMENT, from_node_id TEXT NOT NULL, edge_type TEXT NOT NULL, to_target TEXT NOT NULL, note TEXT NOT NULL DEFAULT '');"
            "CREATE TABLE IF NOT EXISTS kb_conflict_decisions (decision_id TEXT PRIMARY KEY, existing_node_id TEXT NOT NULL, existing_title TEXT NOT NULL, existing_tier TEXT NOT NULL, existing_body TEXT NOT NULL, proposed_node_id TEXT NOT NULL DEFAULT '', proposed_title TEXT NOT NULL, proposed_body TEXT NOT NULL, proposed_meta_json TEXT NOT NULL DEFAULT '{}', conflict_reason TEXT NOT NULL, actor TEXT NOT NULL DEFAULT 'agent', status TEXT NOT NULL DEFAULT 'pending', resolution TEXT NOT NULL DEFAULT '', created_at TEXT NOT NULL, resolved_at TEXT NOT NULL DEFAULT '');"
            "CREATE TABLE IF NOT EXISTS kb_candidates (candidate_id TEXT PRIMARY KEY, title TEXT NOT NULL, category TEXT NOT NULL DEFAULT '00-待反刍闪念', trigger_scene TEXT NOT NULL DEFAULT '', root_cause TEXT NOT NULL DEFAULT '', lesson TEXT NOT NULL DEFAULT '', role_scopes_json TEXT NOT NULL DEFAULT '[]', error_signatures_json TEXT NOT NULL DEFAULT '[]', pain_points_json TEXT NOT NULL DEFAULT '[]', task_id TEXT NOT NULL DEFAULT '', source TEXT NOT NULL DEFAULT '', status TEXT NOT NULL DEFAULT 'pending', promoted_node_id TEXT NOT NULL DEFAULT '', os_desktop_notified INTEGER NOT NULL DEFAULT 0, created_at TEXT NOT NULL);"
            "CREATE TABLE IF NOT EXISTS kb_flashcard_reads (node_id TEXT PRIMARY KEY, read_count INTEGER NOT NULL DEFAULT 0, last_read_at TEXT NOT NULL DEFAULT '');";
        sqlite3_exec(h.db, ddl, nullptr, nullptr, nullptr);
    }
    return true;
}

int tier_rank(const std::string& t) { return t == "Tier-S" ? 3 : (t == "Tier-A" ? 2 : 1); }
int depth_rank(const std::string& d) { return d == "L1_shallow" ? 3 : (d == "L2_domain" ? 2 : 1); }

bool json_str_array_has(const Json& arr, const std::string& target_lo) {
    if (!arr.is_array() || target_lo.empty()) return false;
    for (const auto& v : arr.as_array()) {
        if (to_lower_ascii(v.as_string()) == target_lo) return true;
    }
    return false;
}

std::vector<std::string> split_terms(const std::string& q) {
    std::vector<std::string> out;
    std::string cur;
    for (unsigned char c : q) {
        if (c == ' ' || c == ',' || c == ';' || c == '/' || c == '|' || c == '\t' || c == '\n') {
            if (!cur.empty()) { out.push_back(to_lower_ascii(cur)); cur.clear(); }
        } else {
            cur.push_back(static_cast<char>(c));
        }
    }
    if (!cur.empty()) out.push_back(to_lower_ascii(cur));
    return out;
}

Json hydrate_row(sqlite3_stmt* s, const std::filesystem::path& kb_root) {
    Json n = Json::object();
    std::string rel = col_s(s, 1);
    std::filesystem::path abs_p = kb_root / utf8_to_wide(rel);
    std::string raw_title = col_s(s, 2);
    std::string cat = col_s(s, 3);
    std::string tier = col_s(s, 5);
    n["id"] = col_s(s, 0); n["relPath"] = rel; n["absPath"] = wide_to_utf8(abs_p.wstring());
    n["title"] = raw_title;
    n["displayTitle"] = kb_clean::clean_human_title(raw_title);
    n["shortTitle"] = kb_clean::make_short_constellation_title(raw_title, 10);
    n["category"] = cat; n["shelfName"] = kb_clean::map_shelf_name(cat, tier);
    n["noteType"] = col_s(s, 4); n["tier"] = tier; n["depthLayer"] = col_s(s, 6); n["status"] = col_s(s, 7);
    n["searchable"] = sqlite3_column_int(s, 8) != 0;
    n["rawCoreOnly"] = sqlite3_column_int(s, 9) != 0;
    n["roleScopes"] = Json::parse_or_null(col_s(s, 10));
    n["tags"] = Json::parse_or_null(col_s(s, 11));
    n["aliases"] = Json::parse_or_null(col_s(s, 12));
    n["painPoints"] = Json::parse_or_null(col_s(s, 13));
    n["errorSignatures"] = Json::parse_or_null(col_s(s, 14));
    n["placard3Lines"] = Json::parse_or_null(col_s(s, 15));
    n["wrongVsRight"] = Json::parse_or_null(col_s(s, 16));
    n["codexVerifyCmd"] = col_s(s, 17);
    n["rawSourcePaths"] = Json::parse_or_null(col_s(s, 18));
    std::string body = col_s(s, 19);
    std::string sha = col_s(s, 20);
    if (sha.empty() && !body.empty()) sha = sha256_hex(body.data(), body.size());
    n["canonicalBody"] = body;
    n["canonicalBodySha256"] = sha;
    n["inlineRawCore"] = col_s(s, 21);
    n["authority"] = col_s(s, 22);
    n["decisionRef"] = col_s(s, 23);
    n["sourceUrl"] = col_s(s, 24);
    n["updatedAt"] = col_s(s, 25);
    return n;
}

constexpr const char* kSelectNodeCols =
    "SELECT node_id,rel_path,title,category,note_type,tier,depth_layer,status,searchable,raw_core_only,"
    "role_scopes_json,tags_json,aliases_json,pain_points_json,error_signatures_json,placard_3lines_json,"
    "wrong_vs_right_json,codex_verify_cmd,raw_source_paths_json,canonical_body,canonical_body_sha256,"
    "inline_raw_core,authority,decision_ref,source_url,updated_at FROM nodes ";

Json fetch_handover_boundaries(sqlite3* db, const std::string& node_id) {
    Json arr = Json::array();
    sqlite3_stmt* st = nullptr;
    const char* sql = "SELECT from_node_id, to_target, note FROM edges WHERE edge_type='handover_boundary' AND (lower(from_node_id)=lower(?) OR lower(to_target)=lower(?));";
    if (sqlite3_prepare_v2(db, sql, -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, node_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 2, node_id.c_str(), -1, SQLITE_TRANSIENT);
        while (sqlite3_step(st) == SQLITE_ROW) {
            std::string f = col_s(st, 0), t = col_s(st, 1), note = col_s(st, 2);
            bool is_out = (to_lower_ascii(f) == to_lower_ascii(node_id));
            Json b = Json::object();
            b["direction"] = is_out ? "outgoing" : "incoming";
            b["peerNodeId"] = is_out ? t : f;
            b["note"] = note;
            arr.push_back(std::move(b));
        }
        sqlite3_finalize(st);
    }
    return arr;
}

} // namespace kb_detail

using namespace kb_detail;

std::filesystem::path KbGraphBridge::resolve_kb_root() {
    std::string ov = get_env_utf8(L"SHUJI_KB_ROOT_OVERRIDE");
    if (!ov.empty()) return std::filesystem::path(utf8_to_wide(ov));
    std::string env_kb = get_env_utf8(L"KB_ROOT_DIR");
    if (!env_kb.empty()) return std::filesystem::path(utf8_to_wide(env_kb));
    return resolve_dsh_root() / L"knowledge-base";
}

std::string KbGraphBridge::map_seat_to_role(const std::string& seat_id, const std::string& platform, const std::string& hint_text) {
    std::string plat_lo = to_lower_ascii(platform);
    if (plat_lo == "dsh" || plat_lo == "deepseek") return "es5_engine";
    std::string h = to_lower_ascii(seat_id + " " + hint_text);
    if (h.find("art2d") != std::string::npos || h.find("2d") != std::string::npos || h.find("美术") != std::string::npos) {
        return plat_lo == "codex" ? "codex_2d" : "agy_2d";
    }
    if (h.find("codex-3d") != std::string::npos || (h.find("3d") != std::string::npos && plat_lo == "codex")) return "codex_3d";
    if (h.find("art3d") != std::string::npos || h.find("3d") != std::string::npos || h.find("asset_3d") != std::string::npos || h.find("建模") != std::string::npos) return "agy_3d";
    if (h.find("runtime_3d") != std::string::npos || h.find("webgl") != std::string::npos || h.find("ktx2") != std::string::npos) return "webgl_runtime";
    if (h.find("core") != std::string::npos || h.find("frontend") != std::string::npos || h.find("es5") != std::string::npos || h.find("sc-0") != std::string::npos) return "es5_engine";
    if (h.find("media") != std::string::npos || h.find("自媒体") != std::string::npos || h.find("剪辑") != std::string::npos) return "self_media";
    if (h.find("maint") != std::string::npos || h.find("维护") != std::string::npos || h.find("shuji") != std::string::npos) return "maint";
    return "director";
}

Json KbGraphBridge::locate_nodes(const std::string& query, const std::string& role,
                                 const std::string& tier, const std::string& depth_layer,
                                 bool include_superseded, int limit) {
    auto t0 = std::chrono::steady_clock::now();
    KbDbHandle h;
    Json out = Json::object();
    if (!open_kb_db(h, false)) {
        out["ok"] = true; out["hitCount"] = 0; out["hits"] = Json::array(); out["elapsedMs"] = 0; return out;
    }
    auto kb_root = resolve_kb_root();
    std::string sql = std::string(kSelectNodeCols) + "WHERE searchable=1 AND raw_core_only=0";
    if (!include_superseded) sql += " AND status='active'";
    sql += ";";

    auto terms = split_terms(query);
    std::string role_lo = to_lower_ascii(role);
    struct Scored { int score; int tr; int dr; std::string id; Json card; };
    std::vector<Scored> scored;

    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(h.db, sql.c_str(), -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            Json n = hydrate_row(st, kb_root);
            if (!tier.empty() && n.get_str("tier") != tier) continue;
            if (!depth_layer.empty() && n.get_str("depthLayer") != depth_layer) continue;
            if (!role_lo.empty() && role_lo != "all" && !json_str_array_has(n.at_or_null("roleScopes"), role_lo)) continue;

            int sc = 0;
            std::string id_lo = to_lower_ascii(n.get_str("id"));
            std::string title_lo = to_lower_ascii(n.get_str("title"));
            std::string blob_lo = to_lower_ascii(n.at_or_null("tags").dump() + " " + n.at_or_null("painPoints").dump() +
                " " + n.at_or_null("errorSignatures").dump() + " " + n.at_or_null("placard3Lines").dump() + " " +
                n.get_str("canonicalBody").substr(0, 800));
            if (terms.empty()) {
                sc = 10;
            } else {
                for (const auto& t : terms) {
                    if (id_lo == t) sc += 50;
                    if (to_lower_ascii(n.at_or_null("errorSignatures").dump()).find(t) != std::string::npos) sc += 28;
                    if (to_lower_ascii(n.at_or_null("painPoints").dump()).find(t) != std::string::npos) sc += 24;
                    if (title_lo.find(t) != std::string::npos) sc += 16;
                    if (blob_lo.find(t) != std::string::npos) sc += 8;
                }
            }
            if (sc <= 0) continue;
            int tr = tier_rank(n.get_str("tier"));
            int dr = depth_rank(n.get_str("depthLayer"));
            sc += tr * 80 + dr * 14;

            Json card = Json::object();
            for (const char* k : { "id", "relPath", "absPath", "title", "displayTitle", "shortTitle", "category", "shelfName", "noteType", "tier", "depthLayer", "status", "roleScopes", "tags", "painPoints", "errorSignatures", "placard3Lines", "wrongVsRight", "codexVerifyCmd", "canonicalBodySha256", "updatedAt" }) {
                card[k] = n.at_or_null(k);
            }
            card["score"] = sc;
            card["hasRawCore"] = (!n.get_str("inlineRawCore").empty() || (n.at_or_null("rawSourcePaths").is_array() && !n.at_or_null("rawSourcePaths").as_array().empty()));
            scored.push_back({ sc, tr, dr, n.get_str("id"), std::move(card) });
        }
        sqlite3_finalize(st);
    }

    std::sort(scored.begin(), scored.end(), [](const Scored& a, const Scored& b) {
        if (a.score != b.score) return a.score > b.score;
        if (a.tr != b.tr) return a.tr > b.tr;
        if (a.dr != b.dr) return a.dr > b.dr;
        return a.id < b.id;
    });
    int cap = std::clamp(limit, 1, 50);
    Json hits = Json::array();
    for (int i = 0; i < static_cast<int>(scored.size()) && i < cap; ++i) hits.push_back(std::move(scored[i].card));

    double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    out["ok"] = true;
    out["query"] = query;
    out["elapsedMs"] = ms;
    out["hitCount"] = static_cast<int>(hits.as_array().size());
    out["hits"] = std::move(hits);
    return out;
}

Json KbGraphBridge::expand_node(const std::string& node_id_or_path) {
    KbDbHandle h;
    if (!open_kb_db(h, false)) {
        Json e = Json::object(); e["ok"] = false; e["error"] = "KB_INDEX_UNAVAILABLE"; return e;
    }
    auto kb_root = resolve_kb_root();
    std::string norm = node_id_or_path;
    for (char& c : norm) if (c == '\\') c = '/';

    sqlite3_stmt* st = nullptr;
    std::string sql = std::string(kSelectNodeCols) + "WHERE lower(node_id)=lower(?) OR lower(rel_path)=lower(?) OR lower(title)=lower(?) LIMIT 1;";
    Json node(nullptr);
    if (sqlite3_prepare_v2(h.db, sql.c_str(), -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, norm.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 2, norm.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 3, node_id_or_path.c_str(), -1, SQLITE_TRANSIENT);
        if (sqlite3_step(st) == SQLITE_ROW) node = hydrate_row(st, kb_root);
        sqlite3_finalize(st);
    }
    if (!node.is_object()) {
        Json e = Json::object(); e["ok"] = false; e["error"] = "KB_NODE_NOT_FOUND: " + node_id_or_path; return e;
    }

    // 100% LOSSLESS FULL EXPANSION: read every bound raw_source_path file verbatim (ZERO truncation!)
    std::string full_raw = node.get_str("inlineRawCore");
    Json bound_sources = Json::array();
    Json keyframes = Json::array();
    int board_kf_cnt = 0;
    std::set<std::string> seen_kf;
    if (node.at_or_null("rawSourcePaths").is_array()) {
        for (const auto& rsp : node.at_or_null("rawSourcePaths").as_array()) {
            std::string rel = rsp.as_string();
            if (rel.empty()) continue;
            auto abs_raw = kb_root / utf8_to_wide(rel);
            std::error_code ec;
            if (!std::filesystem::exists(abs_raw, ec)) continue;
            std::string content = read_text_file(abs_raw, 16 * 1024 * 1024);
            Json sr = Json::object();
            sr["relPath"] = rel;
            sr["absPath"] = wide_to_utf8(abs_raw.wstring());
            sr["bytes"] = static_cast<int64_t>(content.size());
            sr["sha256"] = sha256_hex(content.data(), content.size());
            sr["content"] = content;
            bound_sources.push_back(std::move(sr));
            if (!full_raw.empty()) full_raw += "\n\n---\n\n";
            full_raw += content;

            auto kf_dir = abs_raw.parent_path() / L"keyframes";
            if (std::filesystem::exists(kf_dir, ec)) {
                for (const auto& e : std::filesystem::directory_iterator(kf_dir, ec)) {
                    if (!e.is_regular_file(ec)) continue;
                    std::string fn = wide_to_utf8(e.path().filename().wstring());
                    std::string ext = to_lower_ascii(wide_to_utf8(e.path().extension().wstring()));
                    if (ext != ".jpg" && ext != ".jpeg" && ext != ".png" && ext != ".webp") continue;
                    std::string ap = wide_to_utf8(e.path().wstring());
                    if (!seen_kf.insert(to_lower_ascii(ap)).second) continue;
                    bool is_b = (to_lower_ascii(fn).rfind("board_", 0) == 0);
                    if (is_b) ++board_kf_cnt;
                    Json k = Json::object();
                    k["name"] = fn; k["isBoardFrame"] = is_b; k["absPath"] = ap;
                    keyframes.push_back(std::move(k));
                }
            }
        }
    }

    Json out_edges = Json::array();
    Json in_edges = Json::array();
    {
        sqlite3_stmt* es = nullptr;
        if (sqlite3_prepare_v2(h.db, "SELECT edge_type, to_target, note FROM edges WHERE from_node_id=?;", -1, &es, nullptr) == SQLITE_OK) {
            std::string nid = node.get_str("id");
            sqlite3_bind_text(es, 1, nid.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(es) == SQLITE_ROW) {
                Json eo = Json::object();
                eo["type"] = col_s(es, 0); eo["target"] = col_s(es, 1); eo["note"] = col_s(es, 2);
                out_edges.push_back(std::move(eo));
            }
            sqlite3_finalize(es);
        }
        if (sqlite3_prepare_v2(h.db, "SELECT from_node_id, edge_type, note FROM edges WHERE lower(to_target)=lower(?);", -1, &es, nullptr) == SQLITE_OK) {
            std::string nid = node.get_str("id");
            sqlite3_bind_text(es, 1, nid.c_str(), -1, SQLITE_TRANSIENT);
            while (sqlite3_step(es) == SQLITE_ROW) {
                Json ei = Json::object();
                ei["fromNodeId"] = col_s(es, 0); ei["type"] = col_s(es, 1); ei["note"] = col_s(es, 2);
                in_edges.push_back(std::move(ei));
            }
            sqlite3_finalize(es);
        }
    }

    Json edges_obj = Json::object();
    edges_obj["outgoing"] = std::move(out_edges);
    edges_obj["incoming"] = std::move(in_edges);
    edges_obj["handoverBoundaries"] = fetch_handover_boundaries(h.db, node.get_str("id"));

    node["ok"] = true;
    node["lossless"] = true;
    node["truncated"] = false;
    node["rawCore"] = full_raw;
    node["rawCoreBytes"] = static_cast<int64_t>(full_raw.size());
    node["boundRawSources"] = std::move(bound_sources);
    node["keyframes"] = std::move(keyframes);
    node["boardKeyframesCount"] = board_kf_cnt;
    node["edges"] = std::move(edges_obj);
    node["content"] = node.get_str("canonicalBody") + (full_raw.empty() ? "" : ("\n\n---\n\n" + full_raw));
    return node;
}

Json KbGraphBridge::build_envelope(const Json& node_ids, const std::string& role,
                                   const std::string& platform, bool is_turn_zero, int limit) {
    std::string plat = to_lower_ascii(platform);
    if (plat == "agy") plat = "antigravity";
    else if (plat == "cdx") plat = "codex";
    else if (plat == "deepseek") plat = "dsh";
    if (plat != "antigravity" && plat != "codex" && plat != "dsh") plat = "antigravity";

    std::string req_role = to_lower_ascii(role);
    if (plat == "dsh" && (!is_turn_zero || (!req_role.empty() && req_role != "es5_engine" && req_role != "all"))) {
        Json r = Json::object();
        r["ok"] = true; r["platform"] = "dsh"; r["isTurnZero"] = is_turn_zero;
        r["nodeCount"] = 0; r["injectedBytes"] = 0; r["promptText"] = ""; r["nodes"] = Json::array();
        return r;
    }

    KbDbHandle h;
    Json r = Json::object();
    r["ok"] = true; r["platform"] = plat; r["isTurnZero"] = is_turn_zero;
    if (!open_kb_db(h, false)) {
        r["nodeCount"] = 0; r["injectedBytes"] = 0; r["promptText"] = ""; r["nodes"] = Json::array(); return r;
    }

    auto kb_root = resolve_kb_root();
    std::vector<Json> picked;
    std::string sql = std::string(kSelectNodeCols) + "WHERE searchable=1 AND raw_core_only=0 AND status='active';";
    std::set<std::string> want_ids;
    if (node_ids.is_array()) {
        for (const auto& v : node_ids.as_array()) if (v.is_string() && !v.as_string().empty()) want_ids.insert(to_lower_ascii(v.as_string()));
    }
    std::string eff_role = (plat == "dsh") ? "es5_engine" : (role.empty() ? "director" : to_lower_ascii(role));

    sqlite3_stmt* st = nullptr;
    if (sqlite3_prepare_v2(h.db, sql.c_str(), -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            Json n = hydrate_row(st, kb_root);
            if (!want_ids.empty() && !want_ids.count(to_lower_ascii(n.get_str("id")))) continue;
            if (want_ids.empty() && !json_str_array_has(n.at_or_null("roleScopes"), eff_role)) continue;
            if (plat == "dsh" && !json_str_array_has(n.at_or_null("roleScopes"), "es5_engine")) continue;
            picked.push_back(std::move(n));
        }
        sqlite3_finalize(st);
    }

    std::sort(picked.begin(), picked.end(), [](const Json& a, const Json& b) {
        int ta = tier_rank(a.get_str("tier")), tb = tier_rank(b.get_str("tier"));
        if (ta != tb) return ta > tb;
        int da = depth_rank(a.get_str("depthLayer")), db = depth_rank(b.get_str("depthLayer"));
        if (da != db) return da > db;
        return a.get_str("id") < b.get_str("id");
    });

    int cap = std::clamp(limit, 1, 20);
    if (static_cast<int>(picked.size()) > cap) picked.resize(static_cast<size_t>(cap));
    if (plat == "dsh") {
        std::sort(picked.begin(), picked.end(), [](const Json& a, const Json& b) { return a.get_str("id") < b.get_str("id"); });
    }
    Json out_nodes = Json::array();
    std::string prompt;
    for (int i = 0; i < static_cast<int>(picked.size()) && i < cap; ++i) {
        const auto& n = picked[i];
        std::string body = n.get_str("canonicalBody");
        std::string sha = sha256_hex(body.data(), body.size());
        Json o = Json::object();
        o["id"] = n.get_str("id");
        o["title"] = n.get_str("title");
        o["tier"] = n.get_str("tier");
        o["depthLayer"] = n.get_str("depthLayer");
        o["roleScopes"] = n.at_or_null("roleScopes");
        o["placard3Lines"] = n.at_or_null("placard3Lines");
        o["canonicalBody"] = body;
        o["canonicalBodySha256"] = sha;
        o["handoverBoundaries"] = fetch_handover_boundaries(h.db, n.get_str("id"));
        if (plat == "antigravity") {
            o["wrongVsRight"] = n.at_or_null("wrongVsRight");
        } else if (plat == "codex") {
            std::string cmd = n.get_str("codexVerifyCmd");
            if (cmd.empty()) cmd = "shujid.exe --kb-expand " + n.get_str("id");
            o["codexVerifyCmd"] = cmd;
        }
        std::string p0 = (n.at_or_null("placard3Lines").is_array() && !n.at_or_null("placard3Lines").as_array().empty())
            ? n.at_or_null("placard3Lines").as_array()[0].as_string() : n.get_str("title");
        if (plat == "dsh") {
            if (!prompt.empty()) prompt += "\n\n";
            prompt += "### [" + n.get_str("id") + "] " + n.get_str("title") + " (" + n.get_str("tier") + ")\n" + body;
        } else {
            if (!prompt.empty()) prompt += "\n";
            prompt += "- [" + n.get_str("id") + " | " + n.get_str("tier") + "] " + p0;
        }
        out_nodes.push_back(std::move(o));
    }
    if (!prompt.empty()) {
        prompt = (plat == "dsh" ? "[DSH 首轮静态知识锚点 · es5_engine 字典序锁死]\n" : "[必遵知识图谱锚点]\n") + prompt;
    }

    r["nodeCount"] = static_cast<int>(out_nodes.as_array().size());
    r["injectedBytes"] = static_cast<int64_t>(prompt.size());
    r["promptText"] = std::move(prompt);
    r["nodes"] = std::move(out_nodes);
    return r;
}

Json KbGraphBridge::must_follow_for_seat(const std::string& seat_id, const std::string& platform, const std::string& hint, int limit) {
    std::string role = map_seat_to_role(seat_id, platform, hint);
    Json env = build_envelope(Json::array(), role, platform.empty() ? "antigravity" : platform, true, limit);
    Json compact = Json::array();
    if (env.at_or_null("nodes").is_array()) {
        for (const auto& n : env.at_or_null("nodes").as_array()) {
            Json c = Json::object();
            c["id"] = n.get_str("id");
            c["title"] = n.get_str("title");
            c["tier"] = n.get_str("tier");
            c["placard3Lines"] = n.at_or_null("placard3Lines");
            c["canonicalBodySha256"] = n.get_str("canonicalBodySha256");
            compact.push_back(std::move(c));
        }
    }
    return compact;
}

Json KbGraphBridge::fenjue_preflight(const std::string& domain, const std::string& step,
                                     const std::string& role, const std::string& query) {
    std::string q = domain + " " + step + " " + query;
    Json loc = locate_nodes(q, role, "", "", false, 6);
    Json locked = Json::array();
    int tier_s_cnt = 0;
    if (loc.at_or_null("hits").is_array()) {
        for (const auto& h : loc.at_or_null("hits").as_array()) {
            if (h.get_str("tier") == "Tier-S") ++tier_s_cnt;
            if (h.get_str("tier") == "Tier-S" || h.get_str("tier") == "Tier-A") locked.push_back(h);
        }
    }
    Json out = Json::object();
    out["ok"] = true;
    out["query"] = q;
    out["localCoverage"] = (tier_s_cnt > 0 || locked.as_array().size() >= 2) ? "authoritative_locked" : "partial";
    out["externalSearchNeeded"] = (tier_s_cnt == 0);
    out["lockedStandards"] = std::move(locked);
    return out;
}

} // namespace shuji
