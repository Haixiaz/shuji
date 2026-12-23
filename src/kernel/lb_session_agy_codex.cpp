#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"

namespace shuji {
using namespace lb_detail;

Json LiveBridge::read_live_session_state(const std::string& platform, const std::string& session_id, int max_msgs) {
    Json out = Json::object();
    out["ok"] = false;
    out["platform"] = platform;
    out["session_id"] = session_id;
    out["messages"] = Json::array();
    out["steps"] = Json::array();
    out["focus"] = "";
    out["running"] = false;
    out["started_ms"] = static_cast<int64_t>(0);
    out["kv_hit_pct"] = 0.0;
    if (session_id.empty()) return out;

    if (platform == "AGY") {
        auto tr_path = resolve_gemini_root() / L"antigravity" / L"brain"
                       / utf8_to_wide(session_id) / L".system_generated" / L"logs" / L"transcript.jsonl";
        if (!std::filesystem::exists(tr_path)) return out;

        std::string tail = read_tail_file(tr_path, 4 * 1024 * 1024);
        std::istringstream iss(tail);
        std::string ln;

        struct ParsedMsg {
            std::string ext_key;
            std::string role;
            std::string text;
            std::string ts_label;
            int64_t created_ms = 0;
            std::string model;
            Json extra;
        };
        std::vector<ParsedMsg> msgs;
        Json latest_steps = Json::array();
        std::string latest_focus;
        int64_t last_user_ms = 0;
        int64_t last_activity_ms = 0;
        int64_t sum_in = 0, sum_cache = 0;
        std::vector<std::string> pending_edited;
        std::string pending_image;

        while (std::getline(iss, ln)) {
            if (ln.size() < 12 || ln[0] != '{') continue;
            Json j = Json::parse_or_null(ln);
            if (!j.is_object()) continue;
            std::string typ = j.get_str("type");
            int64_t step_idx = j.get_int("step_index", 0);
            int64_t cms = parse_iso8601_to_epoch_ms(j.get_str("created_at"));
            if (cms > last_activity_ms) last_activity_ms = cms;

            if (typ == "USER_INPUT") {
                std::string clean = clean_agy_user_input(j.get_str("content"));
                if (!clean.empty() && clean != "/compact" && clean.find("<CONTEXT_SUMMARY>") == std::string::npos) {
                    last_user_ms = cms;
                    pending_edited.clear();
                    pending_image.clear();
                    Json ex = Json::object();
                    std::string img = extract_first_existing_image(clean);
                    if (!img.empty()) ex["imagePath"] = img;
                    msgs.push_back({ "agy:" + session_id + ":" + std::to_string(step_idx),
                                     "user", utf8_truncate(clean, 14000), epoch_ms_to_hhmm(cms), cms, "", std::move(ex) });
                }
            } else if (typ == "PLANNER_RESPONSE") {
                int64_t cr = j.get_int("cache_read_tokens", 0);
                int64_t it = j.get_int("input_tokens", 0);
                if (cr > 0 || it > 0) { sum_cache += cr; sum_in += it; }

                const auto& tcs = j.at_or_null("tool_calls");
                if (tcs.is_array()) {
                    for (const auto& tc : tcs.as_array()) {
                        std::string tname = tc.get_str("name");
                        const auto& args = tc.at_or_null("args");
                        if (tname == "update_steps" && args.is_object()) {
                            const auto& sv = args.at_or_null("steps");
                            Json arr = sv.is_string() ? Json::parse_or_null(sv.as_string()) : sv;
                            if (arr.is_array() && !arr.as_array().empty()) latest_steps = arr;
                        } else if (tname == "update_focus" && args.is_object()) {
                            const auto& fv = args.at_or_null("focus");
                            if (fv.is_string()) {
                                std::string rawf = fv.as_string();
                                if (rawf.size() >= 2 && rawf.front() == '"' && rawf.back() == '"') {
                                    Json unq = Json::parse_or_null(rawf);
                                    if (unq.is_string()) rawf = unq.as_string();
                                }
                                if (!rawf.empty()) latest_focus = rawf;
                            }
                        } else if ((tname == "edit_file" || tname == "write_file" || tname == "replace_file_content" || tname == "multi_replace_file_content") && args.is_object()) {
                            std::string fp = args.get_str("Path", args.get_str("TargetFile"));
                            if (fp.size() >= 2 && fp.front() == '"' && fp.back() == '"') {
                                Json u = Json::parse_or_null(fp);
                                if (u.is_string()) fp = u.as_string();
                            }
                            if (!fp.empty() && std::find(pending_edited.begin(), pending_edited.end(), fp) == pending_edited.end()) {
                                pending_edited.push_back(fp);
                            }
                        } else if (tname == "read_file" && args.is_object()) {
                            std::string fp = args.get_str("Path");
                            if (fp.size() >= 2 && fp.front() == '"' && fp.back() == '"') {
                                Json u = Json::parse_or_null(fp);
                                if (u.is_string()) fp = u.as_string();
                            }
                            std::string img = extract_first_existing_image(fp);
                            if (!img.empty()) pending_image = img;
                        }
                    }
                }

                std::string content = trim_ws(j.get_str("content"));
                if (!content.empty()) {
                    Json ex = Json::object();
                    std::string img = extract_first_existing_image(content);
                    if (img.empty()) img = pending_image;
                    if (!img.empty()) {
                        ex["imagePath"] = img;
                        ex["imageCaption"] = wide_to_utf8(std::filesystem::path(utf8_to_wide(img)).filename().wstring());
                    }
                    if (!pending_edited.empty()) {
                        Json ef = Json::array();
                        for (const auto& fpath : pending_edited) {
                            Json fi = Json::object();
                            fi["path"] = fpath;
                            fi["op"] = "edit";
                            ef.push_back(std::move(fi));
                        }
                        ex["editedFiles"] = std::move(ef);
                    }
                    pending_edited.clear();
                    pending_image.clear();
                    std::string mdl_raw = j.get_str("model");
                    if (GuardHook::is_claude_token(mdl_raw)) mdl_raw = "AGY";
                    msgs.push_back({ "agy:" + session_id + ":" + std::to_string(step_idx),
                                     "agent", utf8_truncate(content, 14000), epoch_ms_to_hhmm(cms), cms,
                                     mdl_raw, std::move(ex) });
                }
            }
        }

        size_t start = (msgs.size() > static_cast<size_t>(max_msgs)) ? (msgs.size() - static_cast<size_t>(max_msgs)) : 0;
        Json m_arr = Json::array();
        for (size_t i = start; i < msgs.size(); ++i) {
            Json m = Json::object();
            m["external_key"] = msgs[i].ext_key;
            m["role"] = msgs[i].role;
            m["text"] = msgs[i].text;
            m["ts_label"] = msgs[i].ts_label;
            m["created_ms"] = msgs[i].created_ms;
            m["model"] = msgs[i].model;
            m["extra"] = msgs[i].extra;
            m_arr.push_back(std::move(m));
        }

        bool any_in_prog = false;
        if (latest_steps.is_array()) {
            for (const auto& stp : latest_steps.as_array()) {
                if (stp.get_str("status") == "in_progress") any_in_prog = true;
            }
        }
        bool recent = (now_epoch_ms() - last_activity_ms) < 90000LL;
        out["ok"] = true;
        out["messages"] = std::move(m_arr);
        out["steps"] = std::move(latest_steps);
        out["focus"] = latest_focus;
        out["running"] = any_in_prog || recent;
        out["started_ms"] = (last_user_ms > 0) ? last_user_ms : last_activity_ms;
        if (sum_in + sum_cache > 0) {
            out["kv_hit_pct"] = (static_cast<double>(sum_cache) / static_cast<double>(sum_in + sum_cache)) * 100.0;
        }
        return out;
    }

    if (platform == "Codex" && !is_blocked_codex_thread(session_id)) {
        auto th_db = std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE"))) / L".codex" / L"thread_history_1.sqlite";
        std::vector<Json> rev_msgs;
        int64_t latest_user_ms = 0;

        if (std::filesystem::exists(th_db)) {
            sqlite3* ro = nullptr;
            if (sqlite3_open_v2(wide_to_utf8(th_db.wstring()).c_str(), &ro, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK) {
                sqlite3_busy_timeout(ro, 150);
                sqlite3_stmt* st = nullptr;
                const char* sql =
                    "SELECT item_id, item_type, item_json, created_at_ms FROM thread_items "
                    "WHERE thread_id=? AND item_type IN ('userMessage','agentMessage','fileChange') AND length(item_json) < 400000 "
                    "ORDER BY rollout_ordinal DESC LIMIT ?;";
                struct RawItem { std::string iid, ityp; Json ij; int64_t cms; };
                std::vector<RawItem> raw;
                if (sqlite3_prepare_v2(ro, sql, -1, &st, nullptr) == SQLITE_OK) {
                    sqlite3_bind_text(st, 1, session_id.c_str(), -1, SQLITE_TRANSIENT);
                    sqlite3_bind_int(st, 2, max_msgs * 3);
                    while (sqlite3_step(st) == SQLITE_ROW) {
                        raw.push_back({ col_text_ro(st, 0), col_text_ro(st, 1), Json::parse_or_null(col_text_ro(st, 2)), sqlite3_column_int64(st, 3) });
                    }
                    sqlite3_finalize(st);
                }
                sqlite3_close(ro);

                // Chronological pass to attach fileChange items cleanly onto the turn's agentMessage
                std::reverse(raw.begin(), raw.end());
                Json pending_ef = Json::array();
                std::vector<Json> chron;
                for (const auto& ri : raw) {
                    if (ri.ityp == "fileChange") {
                        const auto& changes = ri.ij.at_or_null("changes");
                        if (changes.is_array()) {
                            for (const auto& ch : changes.as_array()) {
                                std::string fp = ch.get_str("path");
                                if (!fp.empty()) {
                                    Json fi = Json::object();
                                    fi["path"] = strip_win_verbatim(fp);
                                    fi["op"] = ch.at_or_null("kind").get_str("type", "edit");
                                    pending_ef.push_back(std::move(fi));
                                }
                            }
                        }
                        continue;
                    }
                    std::string txt = ri.ij.get_str("text");
                    if (txt.empty() && ri.ij.at_or_null("content").is_array()) {
                        for (const auto& part : ri.ij.at_or_null("content").as_array()) {
                            std::string t = part.get_str("text");
                            if (!t.empty()) {
                                if (!txt.empty()) txt += "\n";
                                txt += t;
                            }
                        }
                    }
                    txt = trim_ws(txt);
                    if (txt.empty()) continue;

                    Json ex = Json::object();
                    std::string img = extract_first_existing_image(txt);
                    if (!img.empty()) {
                        ex["imagePath"] = img;
                        ex["imageCaption"] = wide_to_utf8(std::filesystem::path(utf8_to_wide(img)).filename().wstring());
                    }
                    if (ri.ityp == "agentMessage" && !pending_ef.as_array().empty()) {
                        ex["editedFiles"] = pending_ef;
                        pending_ef = Json::array();
                    } else if (ri.ityp == "userMessage") {
                        pending_ef = Json::array();
                    }

                    Json m = Json::object();
                    m["external_key"] = "cdx:" + session_id + ":" + ri.iid;
                    m["role"] = (ri.ityp == "userMessage") ? "user" : "agent";
                    m["text"] = utf8_truncate(txt, 14000);
                    m["ts_label"] = epoch_ms_to_hhmm(ri.cms);
                    m["created_ms"] = ri.cms;
                    m["model"] = "Codex";
                    m["extra"] = std::move(ex);
                    if (ri.ityp == "userMessage" && ri.cms > latest_user_ms) latest_user_ms = ri.cms;
                    chron.push_back(std::move(m));
                }
                size_t st_i = (chron.size() > static_cast<size_t>(max_msgs)) ? (chron.size() - static_cast<size_t>(max_msgs)) : 0;
                for (size_t i = st_i; i < chron.size(); ++i) rev_msgs.push_back(std::move(chron[i]));
            }
        }

        Json m_arr = Json::array();
        for (auto& m : rev_msgs) m_arr.push_back(std::move(m));
        auto lk = std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE")))
                  / L".codex" / L"thread-writer-locks" / (utf8_to_wide(session_id) + L".lock");
        bool running = std::filesystem::exists(lk);
        out["ok"] = !m_arr.as_array().empty() || running;
        out["messages"] = std::move(m_arr);
        out["running"] = running;
        out["started_ms"] = latest_user_ms;
        if (running) out["focus"] = "Codex 正在写入工作区并执行本地回归";
        return out;
    }

    if (platform == "DSH") {
        return read_dsh_live_session_state(session_id, max_msgs);
    }
    return out;
}

} // namespace shuji
