// Pure C++20 Knowledge Graph v3.0 3-Tier Governance, Silent Tier-B Catcher & TIER_S_CONFLICT_FUSED Hard Fuse (<= 350 lines)
#include "kb_graph_bridge.hpp"
#include "shujid_kernel.hpp"
#include "../common/win_util.hpp"
#include <fstream>

namespace shuji {

namespace {

struct KbGovDb {
    sqlite3* db = nullptr;
    ~KbGovDb() { if (db) sqlite3_close(db); }
};

std::string col_s(sqlite3_stmt* s, int i) {
    const unsigned char* t = sqlite3_column_text(s, i);
    return t ? reinterpret_cast<const char*>(t) : std::string();
}

bool open_gov_db(KbGovDb& h, bool create_rw = true) {
    auto root = KbGraphBridge::resolve_kb_root();
    auto idx = root / L".kb-index";
    auto p = idx / L"index.db";
    std::error_code ec;
    if (create_rw) std::filesystem::create_directories(idx, ec);
    if (!create_rw && !std::filesystem::exists(p, ec)) return false;
    int fl = create_rw ? (SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX)
                       : (SQLITE_OPEN_READWRITE | SQLITE_OPEN_FULLMUTEX);
    if (sqlite3_open_v2(wide_to_utf8(p.wstring()).c_str(), &h.db, fl, nullptr) != SQLITE_OK) {
        if (h.db) { sqlite3_close(h.db); h.db = nullptr; }
        return false;
    }
    sqlite3_busy_timeout(h.db, 5000);
    return true;
}

bool detect_redline_conflict(const std::string& blob, std::string& out_node_id, std::string& out_reason) {
    std::string lo = to_lower_ascii(blob);
    if (lo.find("disable_security_guard") != std::string::npos || lo.find("bypass_treehash_gate") != std::string::npos) {
        out_node_id = "KB-S-CODE-GATE";
        out_reason = "Conflicts with active Tier-S rule: disabling workspace security guards or TreeHash gates is forbidden.";
        return true;
    }
    if (lo.find("launch_external_browser") != std::string::npos || lo.find("start-process http") != std::string::npos) {
        out_node_id = "KB-S-BROWSER-LOCK";
        out_reason = "Conflicts with active Tier-S rule: unsolicited external browser popups are forbidden.";
        return true;
    }
    return false;
}

} // namespace

Json KbGraphBridge::list_pending_conflicts() {
    KbGovDb h;
    Json arr = Json::array();
    if (!open_gov_db(h, false)) return arr;
    sqlite3_stmt* st = nullptr;
    const char* sql = "SELECT decision_id,existing_node_id,existing_title,existing_tier,existing_body,proposed_title,proposed_body,conflict_reason,actor,created_at FROM kb_conflict_decisions WHERE status='pending' ORDER BY created_at DESC LIMIT 20;";
    if (sqlite3_prepare_v2(h.db, sql, -1, &st, nullptr) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            Json c = Json::object();
            c["decision_id"] = col_s(st, 0); c["existing_node_id"] = col_s(st, 1);
            c["existing_title"] = col_s(st, 2); c["existing_tier"] = col_s(st, 3);
            c["existing_body"] = col_s(st, 4).substr(0, 320); c["proposed_title"] = col_s(st, 5);
            c["proposed_body"] = col_s(st, 6).substr(0, 320); c["conflict_reason"] = col_s(st, 7);
            c["actor"] = col_s(st, 8); c["created_at"] = col_s(st, 9);
            arr.push_back(std::move(c));
        }
        sqlite3_finalize(st);
    }
    return arr;
}

Json KbGraphBridge::capture_tier_b_candidate(const std::string& title, const std::string& trigger_scene,
                                             const std::string& root_cause, const std::string& lesson,
                                             const std::string& role, const Json& error_sigs,
                                             const std::string& task_id, const std::string& source) {
    KbGovDb h;
    Json out = Json::object();
    if (!open_gov_db(h, true)) { out["ok"] = false; out["os_desktop_notified"] = false; return out; }
    std::string cid = "KBCAND-" + generate_uuid_v4().substr(0, 6);
    std::string iso = now_iso8601();
    Json roles = Json::array();
    roles.push_back(role.empty() ? "maint" : role);
    sqlite3_stmt* st = nullptr;
    const char* sql = "INSERT INTO kb_candidates(candidate_id,title,category,trigger_scene,root_cause,lesson,role_scopes_json,error_signatures_json,pain_points_json,task_id,source,status,os_desktop_notified,created_at) VALUES(?,?,'00-待反刍闪念',?,?,?,?,?,'[]',?,?,'pending',0,?);";
    if (sqlite3_prepare_v2(h.db, sql, -1, &st, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(st, 1, cid.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 2, title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 3, trigger_scene.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 4, root_cause.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 5, lesson.c_str(), -1, SQLITE_TRANSIENT);
        std::string rj = roles.dump();
        std::string ej = error_sigs.is_array() ? error_sigs.dump() : "[]";
        sqlite3_bind_text(st, 6, rj.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 7, ej.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 8, task_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 9, source.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(st, 10, iso.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(st);
        sqlite3_finalize(st);
    }
    out["ok"] = true; out["candidateId"] = cid; out["tier"] = "Tier-B";
    out["status"] = "pending"; out["os_desktop_notified"] = false;
    return out;
}

Json KbGraphBridge::governed_write_node(const Json& params) {
    KbGovDb h;
    if (!open_gov_db(h, true)) { Json e = Json::object(); e["ok"] = false; e["error"] = "KB_DB_OPEN_FAILED"; return e; }
    bool is_dir = (params.get_str("authority") == "director_ruling");
    std::string req_id = params.get_str("id");
    std::string title = params.get_str("title", req_id.empty() ? "未命名节点" : req_id);
    std::string content = params.get_str("content");
    std::string actor = params.get_str("actor", "agent");

    if (!is_dir) {
        std::string hit_id, hit_title, hit_body, reason;
        if (!req_id.empty()) {
            sqlite3_stmt* q = nullptr;
            if (sqlite3_prepare_v2(h.db, "SELECT node_id,title,canonical_body FROM nodes WHERE lower(node_id)=lower(?) AND tier='Tier-S' AND status='active' LIMIT 1;", -1, &q, nullptr) == SQLITE_OK) {
                sqlite3_bind_text(q, 1, req_id.c_str(), -1, SQLITE_TRANSIENT);
                if (sqlite3_step(q) == SQLITE_ROW) {
                    hit_id = col_s(q, 0); hit_title = col_s(q, 1); hit_body = col_s(q, 2);
                    reason = "非总监权限禁止覆写现役 Tier-S 铁律节点 [" + hit_id + "]";
                }
                sqlite3_finalize(q);
            }
        }
        if (hit_id.empty()) {
            std::string red_id, red_reason;
            if (detect_redline_conflict(title + "\n" + content, red_id, red_reason)) {
                sqlite3_stmt* q = nullptr;
                if (sqlite3_prepare_v2(h.db, "SELECT node_id,title,canonical_body FROM nodes WHERE node_id=? AND tier='Tier-S' AND status='active' LIMIT 1;", -1, &q, nullptr) == SQLITE_OK) {
                    sqlite3_bind_text(q, 1, red_id.c_str(), -1, SQLITE_TRANSIENT);
                    if (sqlite3_step(q) == SQLITE_ROW) {
                        hit_id = col_s(q, 0); hit_title = col_s(q, 1); hit_body = col_s(q, 2); reason = red_reason;
                    }
                    sqlite3_finalize(q);
                }
            }
        }
        if (!hit_id.empty()) {
            std::string dec_id = "KBC-" + generate_uuid_v4().substr(0, 6);
            std::string iso = now_iso8601();
            sqlite3_stmt* ins = nullptr;
            const char* sql = "INSERT INTO kb_conflict_decisions(decision_id,existing_node_id,existing_title,existing_tier,existing_body,proposed_node_id,proposed_title,proposed_body,proposed_meta_json,conflict_reason,actor,status,created_at) VALUES(?,?,?,'Tier-S',?,?,?,?,?,?,?,'pending',?);";
            if (sqlite3_prepare_v2(h.db, sql, -1, &ins, nullptr) == SQLITE_OK) {
                sqlite3_bind_text(ins, 1, dec_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 2, hit_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 3, hit_title.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 4, hit_body.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 5, req_id.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 6, title.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 7, content.c_str(), -1, SQLITE_TRANSIENT);
                std::string pm = params.dump();
                sqlite3_bind_text(ins, 8, pm.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 9, reason.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 10, actor.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_bind_text(ins, 11, iso.c_str(), -1, SQLITE_TRANSIENT);
                sqlite3_step(ins);
                sqlite3_finalize(ins);
            }
            Json r = Json::object();
            r["ok"] = false; r["fused"] = true; r["errorCode"] = "TIER_S_CONFLICT_FUSED";
            r["conflictDecisionId"] = dec_id; r["existingNodeId"] = hit_id;
            r["existingTitle"] = hit_title; r["reason"] = reason; r["os_desktop_notified"] = false;
            return r;
        }
    }

    auto kb_root = resolve_kb_root();
    std::string nid = req_id.empty() ? ("KB-" + generate_uuid_v4().substr(0, 6)) : req_id;
    std::string cat = params.get_str("category", "01-软件工程与架构");
    std::string tier = is_dir ? params.get_str("tier", "Tier-S") : "Tier-A";
    std::string depth = (tier == "Tier-S") ? "L1_shallow" : params.get_str("depthLayer", "L2_domain");
    std::string rel = cat + "/" + nid + ".md";
    auto dst = kb_root / utf8_to_wide(rel);
    std::error_code ec;
    std::filesystem::create_directories(dst.parent_path(), ec);
    std::string md = "---\nid: " + nid + "\ntitle: \"" + title + "\"\ncategory: \"" + cat + "\"\ntier: \"" + tier +
        "\"\ndepth_layer: \"" + depth + "\"\nstatus: \"active\"\nsearchable: true\n---\n\n# " + title + "\n\n## 权威正文\n\n" + content + "\n";
    write_text_file(dst, md);

    std::string sha = sha256_hex(content.data(), content.size());
    std::string iso = now_iso8601();
    Json pl = params.at_or_null("placard3Lines").is_array() ? params.at_or_null("placard3Lines") : Json::array();
    if (pl.as_array().empty()) { pl.push_back(title); pl.push_back(content.substr(0, 80)); }
    std::string roles_j = params.at_or_null("roleScopes").is_array() ? params.at_or_null("roleScopes").dump() : "[\"director\"]";
    sqlite3_stmt* up = nullptr;
    const char* sql = "INSERT OR REPLACE INTO nodes(node_id,rel_path,title,category,note_type,tier,depth_layer,status,searchable,raw_core_only,role_scopes_json,placard_3lines_json,canonical_body,canonical_body_sha256,inline_raw_core,authority,updated_at) VALUES(?,?,?,?,'concept',?,?,'active',1,0,?,?,?,?,?,?,?);";
    if (sqlite3_prepare_v2(h.db, sql, -1, &up, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(up, 1, nid.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(up, 2, rel.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(up, 3, title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(up, 4, cat.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(up, 5, tier.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(up, 6, depth.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(up, 7, roles_j.c_str(), -1, SQLITE_TRANSIENT);
        std::string pj = pl.dump();
        sqlite3_bind_text(up, 8, pj.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(up, 9, content.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(up, 10, sha.c_str(), -1, SQLITE_TRANSIENT);
        std::string rc = params.get_str("rawCore");
        sqlite3_bind_text(up, 11, rc.c_str(), -1, SQLITE_TRANSIENT);
        std::string au = params.get_str("authority");
        sqlite3_bind_text(up, 12, au.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(up, 13, iso.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(up);
        sqlite3_finalize(up);
    }
    Json out = Json::object();
    out["ok"] = true; out["id"] = nid; out["relPath"] = rel; out["tier"] = tier;
    out["canonicalBodySha256"] = sha; out["os_desktop_notified"] = false;
    return out;
}

Json KbGraphBridge::resolve_conflict_decision(const std::string& decision_id, const std::string& choice, const std::string& actor) {
    KbGovDb h;
    if (!open_gov_db(h, true)) { Json e = Json::object(); e["ok"] = false; e["error"] = "KB_DB_OPEN_FAILED"; return e; }
    std::string ex_id, prop_title, prop_body;
    {
        sqlite3_stmt* q = nullptr;
        if (sqlite3_prepare_v2(h.db, "SELECT existing_node_id,proposed_title,proposed_body FROM kb_conflict_decisions WHERE decision_id=?;", -1, &q, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(q, 1, decision_id.c_str(), -1, SQLITE_TRANSIENT);
            if (sqlite3_step(q) == SQLITE_ROW) { ex_id = col_s(q, 0); prop_title = col_s(q, 1); prop_body = col_s(q, 2); }
            sqlite3_finalize(q);
        }
    }
    if (ex_id.empty()) { Json e = Json::object(); e["ok"] = false; e["error"] = "CONFLICT_NOT_FOUND"; return e; }
    if (choice == "approve_new_rule") {
        sqlite3_stmt* u = nullptr;
        if (sqlite3_prepare_v2(h.db, "UPDATE nodes SET status='superseded', depth_layer='L3_cold' WHERE node_id=?;", -1, &u, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(u, 1, ex_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(u); sqlite3_finalize(u);
        }
        Json wp = Json::object();
        wp["title"] = prop_title; wp["content"] = prop_body; wp["tier"] = "Tier-S"; wp["authority"] = "director_ruling";
        governed_write_node(wp);
    }
    sqlite3_stmt* r = nullptr;
    std::string iso = now_iso8601(), res_str = choice + ":" + actor;
    if (sqlite3_prepare_v2(h.db, "UPDATE kb_conflict_decisions SET status='resolved', resolution=?, resolved_at=? WHERE decision_id=?;", -1, &r, nullptr) == SQLITE_OK) {
        sqlite3_bind_text(r, 1, res_str.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(r, 2, iso.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(r, 3, decision_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(r); sqlite3_finalize(r);
    }
    Json out = Json::object();
    out["ok"] = true; out["decisionId"] = decision_id; out["choice"] = choice; out["existingNodeId"] = ex_id;
    return out;
}

Json KbGraphBridge::govern_candidates(const std::string& action, const std::string& candidate_id,
                                      const std::string& target_category, const std::string& title) {
    KbGovDb h;
    if (!open_gov_db(h, true)) { Json e = Json::object(); e["ok"] = false; return e; }
    if (action == "list") {
        Json arr = Json::array();
        sqlite3_stmt* q = nullptr;
        if (sqlite3_prepare_v2(h.db, "SELECT candidate_id,title,lesson,task_id,source,created_at FROM kb_candidates WHERE status='pending' ORDER BY created_at DESC LIMIT 40;", -1, &q, nullptr) == SQLITE_OK) {
            while (sqlite3_step(q) == SQLITE_ROW) {
                Json c = Json::object();
                c["candidate_id"] = col_s(q, 0); c["title"] = col_s(q, 1); c["lesson"] = col_s(q, 2);
                c["task_id"] = col_s(q, 3); c["source"] = col_s(q, 4); c["created_at"] = col_s(q, 5);
                arr.push_back(std::move(c));
            }
            sqlite3_finalize(q);
        }
        Json out = Json::object(); out["ok"] = true; out["candidates"] = std::move(arr); return out;
    }
    if (action == "archive") {
        sqlite3_stmt* u = nullptr;
        if (sqlite3_prepare_v2(h.db, "UPDATE kb_candidates SET status='archived' WHERE candidate_id=?;", -1, &u, nullptr) == SQLITE_OK) {
            sqlite3_bind_text(u, 1, candidate_id.c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_step(u); sqlite3_finalize(u);
        }
        Json out = Json::object(); out["ok"] = true; out["action"] = "archive"; out["candidateId"] = candidate_id; return out;
    }
    Json wp = Json::object();
    wp["title"] = title.empty() ? candidate_id : title;
    wp["category"] = target_category; wp["content"] = "已由双总监查重合并升格: " + candidate_id; wp["tier"] = "Tier-A";
    Json wr = governed_write_node(wp);
    if (!wr.get_bool("ok")) return wr;
    sqlite3_stmt* u = nullptr;
    if (sqlite3_prepare_v2(h.db, "UPDATE kb_candidates SET status='promoted', promoted_node_id=? WHERE candidate_id=?;", -1, &u, nullptr) == SQLITE_OK) {
        std::string pid = wr.get_str("id");
        sqlite3_bind_text(u, 1, pid.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(u, 2, candidate_id.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_step(u); sqlite3_finalize(u);
    }
    Json out = Json::object(); out["ok"] = true; out["action"] = "merge_promote"; out["promotedNode"] = std::move(wr);
    return out;
}

Json KbGraphBridge::quick_drop(const std::string& input, const std::string& title,
                               const std::string& category, const std::string& source_path) {
    Json wp = Json::object();
    wp["title"] = title.empty() ? input.substr(0, 42) : title;
    wp["category"] = category.empty() ? "01-软件工程与架构" : category;
    wp["content"] = input.empty() ? source_path : input;
    wp["rawCore"] = source_path.empty() ? input : ("源路径: " + source_path + "\n\n" + input);
    wp["tier"] = "Tier-A";
    wp["actor"] = "quick_drop";
    Json r = governed_write_node(wp);
    r["externalBrowserUsed"] = false;
    return r;
}

void KbGraphBridge::enrich_gate_failure(Json& gv, const Json& args, ShujiDb& db) {
    Json m = match_error_signatures(gv.dump(), "es5_engine", args.get_str("title"), true);
    gv["kb_troubleshooting_nodes"] = m.at_or_null("nodes");
    gv["tier_b_candidate"] = capture_tier_b_candidate(
        "门禁拦阻 · " + args.get_str("title", "code"), gv.dump().substr(0, 280),
        gv.get_str("reason", "gate_failed"), "门禁失败触发排障拍脸", "es5_engine",
        Json::array(), args.get_str("task_code"), "hub_adopt");
    db.record_team_event("", "pm", "", "门禁拦阻", args.get_str("task_code"), "",
        "门禁失败: " + gv.get_str("reason", gv.dump().substr(0, 120)), "请按知识图谱排障卡修正",
        Json::array(), args.get_str("repo_dir"));
}

} // namespace shuji
