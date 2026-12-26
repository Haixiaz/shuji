#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"
#include <mutex>
#include <unordered_map>

namespace shuji {
using namespace lb_detail;

namespace {

struct AgyParsedMsg {
    std::string ext_key;
    std::string role;
    std::string text;
    std::string ts_label;
    int64_t created_ms = 0;
    std::string model;
    Json extra;
};

struct AgyTranscriptWatermark {
    std::filesystem::path file_path;
    int64_t mtime_ns = 0;
    uint64_t file_size = 0;
    uint64_t parsed_offset = 0;
    std::vector<AgyParsedMsg> msgs;
    Json latest_steps = Json::array();
    std::string latest_focus;
    int64_t last_user_ms = 0;
    int64_t last_activity_ms = 0;
    int64_t sum_in = 0;
    int64_t sum_cache = 0;
    std::vector<std::string> pending_edited;
    std::string pending_image;
};

struct CodexSessionCache {
    int64_t db_mtime_ns = 0;
    uint64_t db_size = 0;
    bool was_locked = false;
    Json cached_out;
};

std::mutex g_sess_cache_mu;
std::unordered_map<std::string, AgyTranscriptWatermark> g_agy_wm;
std::unordered_map<std::string, CodexSessionCache> g_cdx_cache;

int64_t file_mtime_ns(const std::filesystem::path& p) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fad)) return 0;
    ULARGE_INTEGER u{};
    u.LowPart = fad.ftLastWriteTime.dwLowDateTime;
    u.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    return static_cast<int64_t>(u.QuadPart) * 100LL;
}

uint64_t file_size_bytes(const std::filesystem::path& p) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fad)) return 0;
    ULARGE_INTEGER u{};
    u.LowPart = fad.nFileSizeLow;
    u.HighPart = fad.nFileSizeHigh;
    return u.QuadPart;
}

void parse_agy_chunk_into_wm(AgyTranscriptWatermark& wm, const std::string& session_id, const std::string& chunk) {
    std::istringstream iss(chunk);
    std::string ln;
    while (std::getline(iss, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.size() < 12 || ln[0] != '{') continue;
        Json j = Json::parse_or_null(ln);
        if (!j.is_object()) continue;
        std::string typ = j.get_str("type");
        int64_t step_idx = j.get_int("step_index", 0);
        int64_t cms = parse_iso8601_to_epoch_ms(j.get_str("created_at"));
        if (cms > wm.last_activity_ms) wm.last_activity_ms = cms;

        if (typ == "USER_INPUT") {
            std::string clean = clean_agy_user_input(j.get_str("content"));
            if (!clean.empty() && clean != "/compact" && clean.find("<CONTEXT_SUMMARY>") == std::string::npos) {
                wm.last_user_ms = cms;
                wm.pending_edited.clear();
                wm.pending_image.clear();
                Json ex = Json::object();
                std::string img = extract_first_existing_image(clean);
                if (!img.empty()) ex["imagePath"] = img;
                wm.msgs.push_back({ "agy:" + session_id + ":" + std::to_string(step_idx),
                                    "user", utf8_truncate(clean, 14000), epoch_ms_to_hhmm(cms), cms, "", std::move(ex) });
            }
        } else if (typ == "PLANNER_RESPONSE") {
            int64_t cr = j.get_int("cache_read_tokens", 0);
            int64_t it = j.get_int("input_tokens", 0);
            if (cr > 0 || it > 0) { wm.sum_cache += cr; wm.sum_in += it; }

            const auto& tcs = j.at_or_null("tool_calls");
            if (tcs.is_array()) {
                for (const auto& tc : tcs.as_array()) {
                    std::string tname = tc.get_str("name");
                    const auto& args = tc.at_or_null("args");
                    if (tname == "update_steps" && args.is_object()) {
                        const auto& sv = args.at_or_null("steps");
                        Json arr = sv.is_string() ? Json::parse_or_null(sv.as_string()) : sv;
                        if (arr.is_array() && !arr.as_array().empty()) wm.latest_steps = arr;
                    } else if (tname == "update_focus" && args.is_object()) {
                        const auto& fv = args.at_or_null("focus");
                        if (fv.is_string()) {
                            std::string rawf = fv.as_string();
                            if (rawf.size() >= 2 && rawf.front() == '"' && rawf.back() == '"') {
                                Json unq = Json::parse_or_null(rawf);
                                if (unq.is_string()) rawf = unq.as_string();
                            }
                            if (!rawf.empty()) wm.latest_focus = rawf;
                        }
                    } else if ((tname == "edit_file" || tname == "write_file" || tname == "replace_file_content" || tname == "multi_replace_file_content") && args.is_object()) {
                        std::string fp = args.get_str("Path", args.get_str("TargetFile"));
                        if (fp.size() >= 2 && fp.front() == '"' && fp.back() == '"') {
                            Json u = Json::parse_or_null(fp);
                            if (u.is_string()) fp = u.as_string();
                        }
                        if (!fp.empty() && std::find(wm.pending_edited.begin(), wm.pending_edited.end(), fp) == wm.pending_edited.end()) {
                            wm.pending_edited.push_back(fp);
                        }
                    } else if (tname == "read_file" && args.is_object()) {
                        std::string fp = args.get_str("Path");
                        if (fp.size() >= 2 && fp.front() == '"' && fp.back() == '"') {
                            Json u = Json::parse_or_null(fp);
                            if (u.is_string()) fp = u.as_string();
                        }
                        std::string img = extract_first_existing_image(fp);
                        if (!img.empty()) wm.pending_image = img;
                    }
                }
            }

            std::string content = trim_ws(j.get_str("content"));
            if (!content.empty()) {
                Json ex = Json::object();
                std::string img = extract_first_existing_image(content);
                if (img.empty()) img = wm.pending_image;
                if (!img.empty()) {
                    ex["imagePath"] = img;
                    ex["imageCaption"] = wide_to_utf8(std::filesystem::path(utf8_to_wide(img)).filename().wstring());
                }
                if (!wm.pending_edited.empty()) {
                    Json ef = Json::array();
                    for (const auto& fpath : wm.pending_edited) {
                        Json fi = Json::object();
                        fi["path"] = fpath;
                        fi["op"] = "edit";
                        ef.push_back(std::move(fi));
                    }
                    ex["editedFiles"] = std::move(ef);
                }
                wm.pending_edited.clear();
                wm.pending_image.clear();
                std::string mdl_raw = j.get_str("model");
                if (GuardHook::is_claude_token(mdl_raw)) mdl_raw = "AGY";
                wm.msgs.push_back({ "agy:" + session_id + ":" + std::to_string(step_idx),
                                    "agent", utf8_truncate(content, 14000), epoch_ms_to_hhmm(cms), cms,
                                    mdl_raw, std::move(ex) });
            }
        }
    }
    if (wm.msgs.size() > 64) {
        wm.msgs.erase(wm.msgs.begin(), wm.msgs.begin() + static_cast<ptrdiff_t>(wm.msgs.size() - 64));
    }
}

Json build_agy_state_json(const AgyTranscriptWatermark& wm, const std::string& session_id, int max_msgs, bool cache_hit) {
    Json out = Json::object();
    out["ok"] = true;
    out["platform"] = "AGY";
    out["session_id"] = session_id;
    out["cache_hit"] = cache_hit;
    size_t start = (wm.msgs.size() > static_cast<size_t>(max_msgs)) ? (wm.msgs.size() - static_cast<size_t>(max_msgs)) : 0;
    Json m_arr = Json::array();
    for (size_t i = start; i < wm.msgs.size(); ++i) {
        Json m = Json::object();
        m["external_key"] = wm.msgs[i].ext_key;
        m["role"] = wm.msgs[i].role;
        m["text"] = wm.msgs[i].text;
        m["ts_label"] = wm.msgs[i].ts_label;
        m["created_ms"] = wm.msgs[i].created_ms;
        m["model"] = wm.msgs[i].model;
        m["extra"] = wm.msgs[i].extra;
        m_arr.push_back(std::move(m));
    }
    bool any_in_prog = false;
    if (wm.latest_steps.is_array()) {
        for (const auto& stp : wm.latest_steps.as_array()) {
            if (stp.get_str("status") == "in_progress") any_in_prog = true;
        }
    }
    bool recent = (now_epoch_ms() - wm.last_activity_ms) < 90000LL;
    out["messages"] = std::move(m_arr);
    out["steps"] = wm.latest_steps;
    out["focus"] = wm.latest_focus;
    out["running"] = any_in_prog || recent;
    out["started_ms"] = (wm.last_user_ms > 0) ? wm.last_user_ms : wm.last_activity_ms;
    out["kv_hit_pct"] = (wm.sum_in + wm.sum_cache > 0)
        ? ((static_cast<double>(wm.sum_cache) / static_cast<double>(wm.sum_in + wm.sum_cache)) * 100.0)
        : 0.0;
    return out;
}

} // namespace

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
        int64_t mt_ns = file_mtime_ns(tr_path);
        uint64_t fsz = file_size_bytes(tr_path);
        if (mt_ns == 0 && fsz == 0) return out;

        std::lock_guard<std::mutex> lk(g_sess_cache_mu);
        auto& wm = g_agy_wm[session_id];
        if (wm.file_path == tr_path && wm.mtime_ns == mt_ns && wm.file_size == fsz) {
            // Zero bytes read, zero JSON parsed when transcript.jsonl is untouched!
            return build_agy_state_json(wm, session_id, max_msgs, true);
        }

        if (wm.file_path == tr_path && wm.parsed_offset > 0 && fsz > wm.parsed_offset && (fsz - wm.parsed_offset) <= 4ULL * 1024ULL * 1024ULL) {
            std::ifstream ifs(tr_path, std::ios::binary);
            if (ifs) {
                ifs.seekg(static_cast<std::streamoff>(wm.parsed_offset), std::ios::beg);
                uint64_t delta = fsz - wm.parsed_offset;
                std::string chunk(static_cast<size_t>(delta), '\0');
                ifs.read(chunk.data(), static_cast<std::streamsize>(delta));
                chunk.resize(static_cast<size_t>(ifs.gcount()));
                size_t last_nl = chunk.rfind('\n');
                if (last_nl != std::string::npos) {
                    std::string complete = chunk.substr(0, last_nl + 1);
                    parse_agy_chunk_into_wm(wm, session_id, complete);
                    wm.parsed_offset += static_cast<uint64_t>(last_nl + 1);
                }
                wm.mtime_ns = mt_ns;
                wm.file_size = fsz;
                return build_agy_state_json(wm, session_id, max_msgs, false);
            }
        }

        // Cold load or rotated/truncated file: read bounded tail once and advance watermark
        wm = AgyTranscriptWatermark{};
        wm.file_path = tr_path;
        wm.mtime_ns = mt_ns;
        wm.file_size = fsz;
        const size_t kMaxInitTail = 2 * 1024 * 1024;
        std::string tail = read_tail_file(tr_path, kMaxInitTail);
        size_t last_nl = tail.rfind('\n');
        if (last_nl != std::string::npos) {
            size_t dropped_tail = tail.size() - (last_nl + 1);
            tail.resize(last_nl + 1);
            wm.parsed_offset = (fsz > dropped_tail) ? (fsz - dropped_tail) : fsz;
        } else {
            wm.parsed_offset = fsz;
        }
        parse_agy_chunk_into_wm(wm, session_id, tail);
        return build_agy_state_json(wm, session_id, max_msgs, false);
    }

    if (platform == "Codex" && !is_blocked_codex_thread(session_id)) {
        auto user_home = std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE")));
        auto th_db = user_home / L".codex" / L"thread_history_1.sqlite";
        auto lk_path = user_home / L".codex" / L"thread-writer-locks" / (utf8_to_wide(session_id) + L".lock");
        int64_t db_mt = file_mtime_ns(th_db);
        uint64_t db_sz = file_size_bytes(th_db);
        bool running = std::filesystem::exists(lk_path);

        {
            std::lock_guard<std::mutex> lk(g_sess_cache_mu);
            auto it = g_cdx_cache.find(session_id);
            if (it != g_cdx_cache.end() && it->second.db_mtime_ns == db_mt &&
                it->second.db_size == db_sz && it->second.was_locked == running && it->second.cached_out.is_object()) {
                Json c = it->second.cached_out;
                c["cache_hit"] = true;
                return c;
            }
        }

        std::vector<Json> rev_msgs;
        int64_t latest_user_ms = 0;
        if (db_sz > 0) {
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
        out["ok"] = !m_arr.as_array().empty() || running;
        out["messages"] = std::move(m_arr);
        out["running"] = running;
        out["started_ms"] = latest_user_ms;
        out["cache_hit"] = false;
        if (running) out["focus"] = "Codex 正在写入工作区并执行本地回归";

        std::lock_guard<std::mutex> lk(g_sess_cache_mu);
        g_cdx_cache[session_id] = { db_mt, db_sz, running, out };
        return out;
    }

    if (platform == "DSH") {
        return read_dsh_live_session_state(session_id, max_msgs);
    }
    return out;
}

} // namespace shuji
