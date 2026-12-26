#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"
#include "workspace_filter.hpp"

namespace shuji {
using namespace lb_detail;

Json LiveBridge::list_local_conversations() {
    Json out = Json::array();
    const bool ws_only = WorkspaceIsolation::is_active();
    const bool pmask = WorkspaceIsolation::is_privacy_mask_enabled();

    // A. AGY top-level conversations from RO conversation_summaries.db (zero subagents/workers/probes)
    {
        auto cs_db = resolve_gemini_root() / L"antigravity" / L"conversation_summaries.db";
        if (std::filesystem::exists(cs_db)) {
            sqlite3* ro = nullptr;
            if (sqlite3_open_v2(wide_to_utf8(cs_db.wstring()).c_str(), &ro, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK) {
                sqlite3_busy_timeout(ro, 150);
                sqlite3_stmt* st = nullptr;
                const char* sql = ws_only
                    ? "SELECT conversation_id, title, preview, step_count, status, last_modified_time, workspace_uris, not_fully_idle "
                      "FROM conversation_summaries "
                      "WHERE killed=0 AND COALESCE(parent_conversation_id,'')='' AND COALESCE(nesting_depth,0)=0 "
                      "  AND title NOT LIKE 'worker-tkt_%' AND title != '[ShuJi E2E Probe]' "
                      "ORDER BY last_modified_time DESC LIMIT 256;"
                    : "SELECT conversation_id, title, preview, step_count, status, last_modified_time, workspace_uris, not_fully_idle "
                      "FROM conversation_summaries "
                      "WHERE killed=0 AND COALESCE(parent_conversation_id,'')='' AND COALESCE(nesting_depth,0)=0 "
                      "  AND step_count > 0 AND COALESCE(title,'') != '' "
                      "  AND title NOT LIKE 'worker-tkt_%' AND title != '[ShuJi E2E Probe]' "
                      "ORDER BY last_modified_time DESC LIMIT 32;";
                if (sqlite3_prepare_v2(ro, sql, -1, &st, nullptr) == SQLITE_OK) {
                    while (sqlite3_step(st) == SQLITE_ROW) {
                        std::string cwd;
                        bool any_ws_match = false;
                        bool any_ws_outside = false;
                        Json warr = Json::parse_or_null(col_text_ro(st, 6));
                        if (warr.is_array() && !warr.as_array().empty()) {
                            cwd = file_uri_to_win_path(warr.as_array()[0].as_string());
                            for (const auto& wu : warr.as_array()) {
                                std::string wp = file_uri_to_win_path(wu.as_string());
                                if (WorkspaceIsolation::matches_workspace(wp)) { any_ws_match = true; if (cwd.empty()) cwd = wp; }
                                else if (!wp.empty()) any_ws_outside = true;
                            }
                        }
                        if (ws_only && (!any_ws_match || any_ws_outside)) continue;
                        Json c = Json::object();
                        c["platform"] = "AGY";
                        c["session_id"] = col_text_ro(st, 0);
                        std::string title = trim_ws(col_text_ro(st, 1));
                        if (title.empty()) title = ws_only ? ("AGY " + c.get_str("session_id").substr(0, 8)) : "";
                        if (title.empty()) continue;
                        if (GuardHook::is_claude_token(title) || GuardHook::is_claude_token(col_text_ro(st, 0))) continue;
                        c["title"] = utf8_truncate(pmask ? WorkspaceIsolation::mask_text(title) : title, 88);
                        std::string prev = sanitize_one_line(col_text_ro(st, 2));
                        c["preview"] = utf8_truncate(pmask ? WorkspaceIsolation::mask_text(prev) : prev, 96);
                        c["step_count"] = sqlite3_column_int(st, 3);
                        std::string raw_st = col_text_ro(st, 4);
                        bool running = (raw_st.find("RUNNING") != std::string::npos || sqlite3_column_int(st, 7) != 0);
                        c["running"] = running;
                        c["status"] = running ? "running" : "idle";
                        c["updated_at"] = col_text_ro(st, 5);
                        c["updated_ms"] = parse_iso8601_to_epoch_ms(c.get_str("updated_at"));
                        c["cwd"] = pmask ? WorkspaceIsolation::mask_text(cwd) : cwd;
                        out.push_back(std::move(c));
                    }
                    sqlite3_finalize(st);
                }
                sqlite3_close(ro);
            }
        }
    }

    // B. Codex top-level conversations from RO state_5.sqlite (exact `name` column, zero subagents/Guardian reviews)
    {
        auto codex_db = std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE"))) / L".codex" / L"state_5.sqlite";
        if (std::filesystem::exists(codex_db)) {
            sqlite3* ro = nullptr;
            if (sqlite3_open_v2(wide_to_utf8(codex_db.wstring()).c_str(), &ro, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK) {
                sqlite3_busy_timeout(ro, 150);
                sqlite3_stmt* st = nullptr;
                const char* sql = ws_only
                    ? "SELECT id, COALESCE(NULLIF(name,''), title) AS disp_name, title, cwd, model, tokens_used, updated_at, is_pinned "
                      "FROM threads "
                      "WHERE archived=0 AND COALESCE(attached_thread_parent_id,'')='' "
                      "  AND COALESCE(agent_role,'')='' AND COALESCE(source,'') NOT LIKE '{\"subagent\"%' "
                      "  AND COALESCE(title,'') != 'Guardian review' "
                      "ORDER BY updated_at DESC LIMIT 256;"
                    : "SELECT id, COALESCE(NULLIF(name,''), title) AS disp_name, title, cwd, model, tokens_used, updated_at, is_pinned "
                      "FROM threads "
                      "WHERE archived=0 AND COALESCE(attached_thread_parent_id,'')='' "
                      "  AND COALESCE(agent_role,'')='' AND COALESCE(source,'') NOT LIKE '{\"subagent\"%' "
                      "  AND COALESCE(title,'') != 'Guardian review' "
                      "ORDER BY (CASE WHEN COALESCE(name,'')!='' THEN 0 ELSE 1 END), is_pinned DESC, updated_at DESC LIMIT 32;";
                if (sqlite3_prepare_v2(ro, sql, -1, &st, nullptr) == SQLITE_OK) {
                    while (sqlite3_step(st) == SQLITE_ROW) {
                        std::string cwd = strip_win_verbatim(col_text_ro(st, 3));
                        if (ws_only && !WorkspaceIsolation::matches_workspace(cwd)) continue;
                        std::string tid = col_text_ro(st, 0);
                        auto lk = std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE")))
                                  / L".codex" / L"thread-writer-locks" / (utf8_to_wide(tid) + L".lock");
                        bool running = std::filesystem::exists(lk);
                        Json c = Json::object();
                        c["platform"] = "Codex";
                        c["session_id"] = tid;
                        std::string title = trim_ws(sanitize_one_line(col_text_ro(st, 1)));
                        if (title.empty()) title = "Codex " + tid.substr(0, 8);
                        std::string model = col_text_ro(st, 4);
                        if (GuardHook::is_claude_token(model) || GuardHook::is_claude_token(title)) continue;
                        std::string disp_cwd = pmask ? WorkspaceIsolation::mask_text(cwd) : cwd;
                        c["title"] = utf8_truncate(pmask ? WorkspaceIsolation::mask_text(title) : title, 88);
                        c["cwd"] = disp_cwd;
                        c["model"] = model;
                        c["tokens_used"] = sqlite3_column_int64(st, 5);
                        int64_t ums = sqlite3_column_int64(st, 6) * 1000LL;
                        c["updated_ms"] = ums;
                        c["updated_at"] = epoch_ms_to_hhmm(ums);
                        c["running"] = running;
                        c["status"] = running ? "running" : "idle";
                        c["pinned"] = sqlite3_column_int(st, 7) != 0;
                        c["preview"] = (model.empty() ? "Codex" : model) + (disp_cwd.empty() ? "" : (" · " + disp_cwd));
                        out.push_back(std::move(c));
                    }
                    sqlite3_finalize(st);
                }
                sqlite3_close(ro);
            }
        }
    }

    // C. DSH conversations: authoritative workspace.json order first, zero subagent UUIDs or 0-turn empty shells
    {
        auto dsh_root = resolve_dsh_home();
        auto ws_path = dsh_root / L"storages" / L"workspace.json";
        auto sdir = dsh_root / L"storages" / L"session_projcache" / L"sessions";

        std::set<std::string> archived;
        std::set<std::string> emitted;

        auto load_dsh_entry = [&](const std::string& sid, const std::string& ws_title, int min_turns) -> bool {
            if (sid.empty() || emitted.count(sid) || archived.count(sid)) return false;
            if (sid.rfind("session-", 0) != 0) return false; // skip bare UUID subagents!
            auto fp = sdir / utf8_to_wide(sid + ".json");
            if (!std::filesystem::exists(fp)) return false;
            Json j = Json::parse_or_null(read_text_file(fp, 512 * 1024));
            if (!j.is_object()) return false;
            const auto& rec = j.at_or_null("record");
            const auto& rows = rec.at_or_null("rows");
            if (rows.at_or_null("sessionListMetadata").at_or_null("val").get_bool("blank", false)) return false;
            std::string title = trim_ws(rows.at_or_null("title").get_str("val"));
            int last_turn = static_cast<int>(rows.at_or_null("sessionStats").at_or_null("val").get_int("lastTurn", 0));
            if (last_turn <= 0) last_turn = static_cast<int>(rows.at_or_null("sessionStats").at_or_null("val").get_int("turns", 0));
            if (last_turn <= 0) last_turn = static_cast<int>(rows.at_or_null("turnBoundary").at_or_null("val").get_int("lastTurn", 0));
            if (last_turn <= 0) last_turn = static_cast<int>(rows.at_or_null("lastTurn").get_int("val", 0));
            if (last_turn <= 0 && rows.at_or_null("turnOutline").at_or_null("val").at_or_null("turns").is_array()) {
                last_turn = static_cast<int>(rows.at_or_null("turnOutline").at_or_null("val").at_or_null("turns").as_array().size());
            }
            if (title.empty() || (!ws_only && last_turn < min_turns)) return false;
            if (GuardHook::is_claude_token(title) || GuardHook::is_claude_token(ws_title)) return false;
            std::string cwd = strip_win_verbatim(rows.at_or_null("workingDirectory").get_str("val"));
            if (cwd.empty()) cwd = strip_win_verbatim(rec.at_or_null("identity").get_str("cwd"));
            if (ws_only && !WorkspaceIsolation::matches_workspace(cwd)) return false;
            int64_t created_ms = rows.at_or_null("sessionListMetadata").at_or_null("val").get_int("lastPromptAt", 0);
            if (created_ms <= 0) created_ms = rec.at_or_null("identity").get_int("createdAt", 0);

            // Check live zstd mtime for true recency
            auto zf = find_dsh_session_zstd(sid);
            bool running = false;
            int64_t upd_ms = created_ms;
            if (!zf.empty()) {
                std::error_code ec;
                auto fsz = std::filesystem::file_size(zf, ec);
                (void)fsz;
                WIN32_FILE_ATTRIBUTE_DATA fad{};
                if (GetFileAttributesExW(zf.c_str(), GetFileExInfoStandard, &fad)) {
                    ULARGE_INTEGER ui{};
                    ui.LowPart = fad.ftLastWriteTime.dwLowDateTime;
                    ui.HighPart = fad.ftLastWriteTime.dwHighDateTime;
                    int64_t ms = static_cast<int64_t>((ui.QuadPart - 116444736000000000ULL) / 10000ULL);
                    if (ms > upd_ms) upd_ms = ms;
                    running = (now_epoch_ms() - ms) < 45000LL;
                }
            }

            std::string disp_cwd = pmask ? WorkspaceIsolation::mask_text(cwd) : cwd;
            Json c = Json::object();
            c["platform"] = "DSH";
            c["session_id"] = sid;
            c["title"] = utf8_truncate(pmask ? WorkspaceIsolation::mask_text(title) : title, 88);
            c["cwd"] = disp_cwd;
            c["step_count"] = last_turn;
            c["preview"] = (ws_title.empty() ? "DSH" : ws_title) + " · " + std::to_string(last_turn) + " 轮" + (disp_cwd.empty() ? "" : (" · " + disp_cwd));
            c["running"] = running;
            c["status"] = running ? "running" : "idle";
            c["updated_ms"] = upd_ms > 0 ? upd_ms : now_epoch_ms();
            c["updated_at"] = epoch_ms_to_hhmm(c.get_int("updated_ms", 0));
            out.push_back(std::move(c));
            emitted.insert(sid);
            return true;
        };

        if (std::filesystem::exists(ws_path)) {
            Json wj = Json::parse_or_null(read_text_file(ws_path, 256 * 1024));
            const auto& arch = wj.at_or_null("global").at_or_null("archivedSessionIds");
            if (arch.is_array()) {
                for (const auto& a : arch.as_array()) if (a.is_string()) archived.insert(a.as_string());
            }
            const auto& ws_ids = wj.at_or_null("global").at_or_null("workspaceIds");
            const auto& ws_tbl = wj.at_or_null("tables").at_or_null("workspaces");
            if (ws_ids.is_array() && ws_tbl.is_object()) {
                for (const auto& wid_v : ws_ids.as_array()) {
                    const auto& wobj = ws_tbl.at_or_null(wid_v.as_string());
                    std::string wtitle = wobj.get_str("title");
                    const auto& sids = wobj.at_or_null("sessionIds");
                    if (sids.is_array()) {
                        for (const auto& sv : sids.as_array()) {
                            load_dsh_entry(sv.as_string(), wtitle, 1);
                        }
                    }
                }
            }
        }

        // Supplement with any other non-archived multi-turn top-level session-* (excluding subagents & 1-turn noise)
        if (std::filesystem::exists(sdir)) {
            struct DshFile { std::filesystem::path p; std::filesystem::file_time_type mt; };
            std::vector<DshFile> files;
            std::error_code ec;
            for (const auto& ent : std::filesystem::directory_iterator(sdir, ec)) {
                if (!ent.is_regular_file() || ent.path().extension() != L".json") continue;
                std::string stem = wide_to_utf8(ent.path().stem().wstring());
                if (stem.rfind("session-", 0) != 0) continue;
                files.push_back({ ent.path(), ent.last_write_time(ec) });
            }
            std::sort(files.begin(), files.end(), [](const DshFile& a, const DshFile& b) { return a.mt > b.mt; });
            int extra = 0;
            for (const auto& df : files) {
                if (!ws_only && extra >= 8) break;
                if (load_dsh_entry(wide_to_utf8(df.p.stem().wstring()), ws_only ? "Workspace" : "DSH 历史", ws_only ? 0 : 4)) ++extra;
            }
        }
    }

    return out;
}

} // namespace shuji
