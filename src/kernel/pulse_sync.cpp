// 枢机内置无感脉搏增量同步引擎与跨席公共契约提取模块
#include <winsock2.h>
#include <ws2tcpip.h>
#include "shujid_kernel.hpp"
#include "lb_internal.hpp"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <regex>
#include <set>

namespace shuji {

namespace {

bool is_util_module_name(const std::string& rel_lo) {
    return rel_lo.find("util") != std::string::npos ||
           rel_lo.find("common") != std::string::npos ||
           rel_lo.find("shared") != std::string::npos ||
           rel_lo.find("base") != std::string::npos;
}

bool is_source_ext_lo(const std::string& ext_lo) {
    return ext_lo == ".js" || ext_lo == ".mjs" || ext_lo == ".cjs" ||
           ext_lo == ".ts" || ext_lo == ".jsx" || ext_lo == ".tsx" ||
           ext_lo == ".py" || ext_lo == ".cpp" || ext_lo == ".hpp" ||
           ext_lo == ".h" || ext_lo == ".java";
}

std::vector<std::string> extract_exported_symbols_from_text(const std::string& src) {
    static const std::regex re_js_exp(R"(\bexport\s+(?:async\s+)?(?:function|const|let|var|class)\s+([A-Za-z_$][A-Za-z0-9_$]{2,}))");
    static const std::regex re_cjs_exp(R"((?:module\.)?exports\.([A-Za-z_$][A-Za-z0-9_$]{2,})\s*=)");
    static const std::regex re_fn_def(R"(\bfunction\s+([A-Za-z_$][A-Za-z0-9_$]{2,})\s*\()");
    static const std::regex re_py_def(R"(^def\s+([A-Za-z_][A-Za-z0-9_]{2,})\s*\()");
    static const std::regex re_cpp_fn(R"(\b(?:static|inline)\s+[A-Za-z0-9_:<>]+\s+([A-Za-z_][A-Za-z0-9_]{3,})\s*\()");
    static const std::set<std::string> kIgnore = {
        "main", "init", "run", "get", "set", "close", "open", "start", "stop",
        "render", "update", "constructor", "toString", "valueOf", "default"
    };
    std::vector<std::string> syms;
    std::set<std::string> seen;
    auto scan = [&](const std::regex& re) {
        auto it = std::sregex_iterator(src.begin(), src.end(), re);
        auto end = std::sregex_iterator();
        for (; it != end && syms.size() < 24; ++it) {
            std::string nm = (*it)[1].str();
            if (!nm.empty() && !kIgnore.count(nm) && !seen.count(nm)) {
                seen.insert(nm);
                syms.push_back(nm);
            }
        }
    };
    scan(re_js_exp);
    scan(re_cjs_exp);
    scan(re_py_def);
    scan(re_cpp_fn);
    if (syms.empty()) scan(re_fn_def);
    return syms;
}

bool event_mentions_target(const Json& ev, const std::string& seat_id, const std::string& session_id, const std::string& platform) {
    std::string sl = to_lower_ascii(seat_id);
    std::string sil = to_lower_ascii(session_id);
    std::string pl = to_lower_ascii(platform);
    if (ev.at_or_null("target_mentions").is_array()) {
        for (const auto& m : ev.at_or_null("target_mentions").as_array()) {
            std::string ml = to_lower_ascii(m.as_string());
            if ((!sl.empty() && ml.find(sl) != std::string::npos) ||
                (!sil.empty() && ml.find(sil) != std::string::npos) ||
                (!pl.empty() && ml == pl)) return true;
        }
    }
    std::string body = to_lower_ascii(ev.get_str("summary") + " " + ev.get_str("next_step"));
    if (!sl.empty() && body.find("@" + sl) != std::string::npos) return true;
    return false;
}

std::string format_pulse_sync_block(
    int64_t prev_seq, int64_t latest_seq,
    const Json& events, const Json& contracts,
    const std::string& seat_id, const std::string& session_id, const std::string& platform)
{
    if (!events.is_array() || events.as_array().empty()) return {};

    std::vector<const Json*> prio;
    std::vector<const Json*> rest;
    for (const auto& ev : events.as_array()) {
        if (event_mentions_target(ev, seat_id, session_id, platform)) prio.push_back(&ev);
        else rest.push_back(&ev);
    }
    std::vector<const Json*> picked;
    for (const Json* e : prio) {
        if (picked.size() >= 8) break;
        picked.push_back(e);
    }
    for (int i = static_cast<int>(rest.size()) - 1; i >= 0 && picked.size() < 8; --i) {
        picked.push_back(rest[static_cast<size_t>(i)]);
    }
    std::sort(picked.begin(), picked.end(), [](const Json* a, const Json* b) {
        return a->get_int("seq") < b->get_int("seq");
    });

    bool has_contracts = contracts.is_array() && !contracts.as_array().empty();
    size_t max_event_lines = has_contracts ? 6 : 10;
    if (picked.size() > max_event_lines) {
        picked.erase(picked.begin(), picked.end() - static_cast<ptrdiff_t>(max_event_lines));
    }

    std::string out = "[枢机 Pulse 全队增量同步 · seq " + std::to_string(prev_seq) + "->" + std::to_string(latest_seq) + "]\n";
    for (const Json* ev : picked) {
        std::string st = ev->get_str("stage", "进展");
        std::string actor = ev->get_str("actor_seat", "team");
        std::string ref = !ev->get_str("task_code").empty() ? ev->get_str("task_code") : ev->get_str("room_id");
        std::string sum = lb_detail::utf8_truncate(lb_detail::sanitize_one_line(ev->get_str("summary")), 88);
        std::string nxt = lb_detail::utf8_truncate(lb_detail::sanitize_one_line(ev->get_str("next_step")), 44);
        out += "- [" + st + "] " + actor + (ref.empty() ? "" : ("(" + ref + ")")) + ": " + sum;
        if (!nxt.empty()) out += " | 下步: " + nxt;
        out += "\n";
    }

    if (has_contracts) {
        out += "[公共底座与上游不变量速查 · 严禁重写覆盖/重复造util/静默兜底，需改基座请调 hub_collab]\n";
        int shown = 0;
        for (const auto& c : contracts.as_array()) {
            if (shown >= 3) break;
            std::string mp = c.get_str("module_path");
            std::string sym_str;
            if (c.at_or_null("exported_symbols").is_array()) {
                int sc = 0;
                for (const auto& s : c.at_or_null("exported_symbols").as_array()) {
                    if (sc >= 6) break;
                    if (!sym_str.empty()) sym_str += ",";
                    sym_str += s.as_string();
                    ++sc;
                }
            }
            std::string inv = lb_detail::utf8_truncate(lb_detail::sanitize_one_line(c.get_str("invariants_md")), 72);
            out += "- " + mp;
            if (!sym_str.empty()) out += " [" + sym_str + "]";
            if (!inv.empty()) out += " :: " + inv;
            out += "\n";
            ++shown;
        }
    }
    return out;
}

} // namespace

void ShujiKernel::auto_extract_workspace_contracts(const std::string& repo_dir, const std::string& owner_seat) {
    if (repo_dir.empty() || !GuardHook::check_path(repo_dir).allowed) return;
    std::error_code ec;
    std::filesystem::path root(utf8_to_wide(repo_dir));
    if (!std::filesystem::exists(root, ec) || !std::filesystem::is_directory(root, ec)) return;

    int scanned = 0;
    for (auto it = std::filesystem::recursive_directory_iterator(root, std::filesystem::directory_options::skip_permission_denied, ec);
         it != std::filesystem::recursive_directory_iterator() && scanned < 24; ++it) {
        std::string fn = wide_to_utf8(it->path().filename().wstring());
        if (it->is_directory(ec)) {
            if (fn == ".git" || fn == "node_modules" || fn == ".cache" || fn == "dist" || fn == "build" || fn == "bin") {
                it.disable_recursion_pending();
            }
            continue;
        }
        if (it.depth() > 3 || !it->is_regular_file(ec)) continue;
        std::string ext = to_lower_ascii(wide_to_utf8(it->path().extension().wstring()));
        if (!is_source_ext_lo(ext)) continue;
        std::string rel = wide_to_utf8(std::filesystem::relative(it->path(), root, ec).wstring());
        for (char& c : rel) if (c == '\\') c = '/';
        if (!is_util_module_name(to_lower_ascii(rel))) continue;
        ++scanned;

        std::string src = read_text_file(it->path(), 128 * 1024);
        auto syms = extract_exported_symbols_from_text(src);
        if (syms.empty()) continue;
        Json sym_arr = Json::array();
        for (const auto& s : syms) sym_arr.push_back(s);
        db_.upsert_shared_contract(repo_dir, rel, sym_arr, "公共工具/基座模块（优先复用，严禁业务层重复定义同名函数）", owner_seat);
    }
}

void ShujiKernel::ingest_external_pulse_sources(bool force) {
    int64_t now = now_epoch_ms();
    if (!force && (now - last_pulse_ingest_ms_.load() < 2500)) return;
    last_pulse_ingest_ms_.store(now);

    bool iso_active = WorkspaceIsolation::is_active();
    std::error_code ec;

    // 1. Ingest collab-bus/board.json progressNote & 【全员动态】 messages
    if (!iso_active || !get_env_utf8(L"SHUJI_BOARD_PATH_OVERRIDE").empty()) {
        auto bp = resolve_collab_board_path();
        if (std::filesystem::exists(bp, ec)) {
            uint64_t sz = std::filesystem::file_size(bp, ec);
            auto mt = std::filesystem::last_write_time(bp, ec).time_since_epoch().count();
            std::string sig = std::to_string(sz) + ":" + std::to_string(mt);
            bool changed = false;
            {
                std::lock_guard<std::mutex> lk(pulse_mu_);
                if (sig != last_board_pulse_sig_) { last_board_pulse_sig_ = sig; changed = true; }
            }
            if (changed) {
                Json b = Json::parse_or_null(read_text_file(bp, 8 * 1024 * 1024));
                if (b.is_object()) {
                    if (b.at_or_null("tasks").is_array()) {
                        const auto& tasks = b.at_or_null("tasks").as_array();
                        size_t start = tasks.size() > 40 ? tasks.size() - 40 : 0;
                        for (size_t i = start; i < tasks.size(); ++i) {
                            const auto& t = tasks[i];
                            std::string pn = lb_detail::trim_ws(t.get_str("progressNote", t.get_str("note")));
                            if (pn.empty()) continue;
                            std::string tid = t.get_str("id");
                            std::string upd = t.get_str("updatedAt");
                            db_.record_team_event("board_prog:" + tid + ":" + upd,
                                t.get_str("assignee", t.get_str("owner", "board")), "",
                                t.get_str("status", "进展"), tid, "",
                                t.get_str("title", tid) + " · " + lb_detail::utf8_truncate(pn, 120),
                                "", Json::array(), "");
                        }
                    }
                    if (b.at_or_null("messages").is_array()) {
                        const auto& msgs = b.at_or_null("messages").as_array();
                        size_t start = msgs.size() > 40 ? msgs.size() - 40 : 0;
                        for (size_t i = start; i < msgs.size(); ++i) {
                            const auto& m = msgs[i];
                            std::string subj = m.get_str("subject", m.get_str("title"));
                            std::string body = m.get_str("body", m.get_str("content"));
                            if (subj.find("全员动态") == std::string::npos && body.find("【全员动态】") == std::string::npos) continue;
                            std::string mid = m.get_str("id");
                            if (mid.empty()) continue;
                            db_.record_team_event("board_dyn:" + mid,
                                m.get_str("from", m.get_str("sender", "team")), "",
                                "全员动态", m.get_str("taskId"), "",
                                lb_detail::utf8_truncate(lb_detail::sanitize_one_line(subj + " " + body), 150),
                                "", Json::array(), "");
                        }
                    }
                }
            }
        }
    }

    // 2. Optional read-only incremental ingestion of an external board JSON when explicitly configured
    if (!get_env_utf8(L"SHUJI_CODEX_BOARD_PATH_OVERRIDE").empty()) {
        std::string ov = get_env_utf8(L"SHUJI_CODEX_BOARD_PATH_OVERRIDE");
        std::filesystem::path kp = std::filesystem::path(utf8_to_wide(ov));
        if (std::filesystem::exists(kp, ec)) {
            uint64_t sz = std::filesystem::file_size(kp, ec);
            auto mt = std::filesystem::last_write_time(kp, ec).time_since_epoch().count();
            std::string sig = std::to_string(sz) + ":" + std::to_string(mt);
            bool changed = false;
            {
                std::lock_guard<std::mutex> lk(pulse_mu_);
                if (sig != last_ext_board_sig_) { last_ext_board_sig_ = sig; changed = true; }
            }
            if (changed) {
                Json kb = Json::parse_or_null(read_text_file(kp, 4 * 1024 * 1024));
                const Json& secs = kb.at_or_null("sections");
                if (secs.is_array()) {
                    for (const auto& sec : secs.as_array()) {
                        if (!sec.is_array()) continue;
                        size_t start = sec.as_array().size() > 12 ? sec.as_array().size() - 12 : 0;
                        for (size_t i = start; i < sec.as_array().size(); ++i) {
                            const auto& item = sec.as_array()[i];
                            if (!item.is_object()) continue;
                            std::string id = item.get_str("id");
                            std::string at = item.get_str("at");
                            std::string work = item.get_str("work");
                            if (id.empty() || work.empty()) continue;
                            db_.record_team_event("codex_kb:" + id + ":" + at,
                                item.get_str("seat", "Codex"), "",
                                item.get_str("stage", "进展"), id, "",
                                lb_detail::utf8_truncate(work, 140),
                                lb_detail::utf8_truncate(item.get_str("next"), 80),
                                Json::array(), "");
                        }
                    }
                }
            }
        }
    }
}

Json ShujiKernel::handle_hook_sync_pull(const Json& params) {
    if (params.get_bool("ingest_external", true)) ingest_external_pulse_sources(false);
    std::string plat = params.get_str("platform", "AGY");
    std::string sid = params.get_str("session_id");
    std::string seat = params.get_str("seat_id");
    std::string ws = params.get_str("workspace");

    if (seat.empty() && !sid.empty()) {
        for (const auto& s : db_.list_bound_seats()) {
            if (s.get_str("primary_session_id") == sid || s.get_str("session_id") == sid ||
                s.get_str("active_worker_session_id") == sid) {
                seat = s.get_str("id");
                if (ws.empty()) ws = s.get_str("repo_path");
                break;
            }
        }
    }
    if (sid.empty()) sid = (!seat.empty() ? (plat + ":" + seat) : (plat + ":default"));

    Json pulled = db_.pull_team_events_for_session(sid, plat, seat, 24);
    const Json& events = pulled.at_or_null("events");
    bool cold_start = pulled.get_bool("cold_start", false);
    bool has_events = events.is_array() && !events.as_array().empty();
    Json contracts = (has_events || cold_start) ? db_.list_shared_contracts(ws, 12) : Json::array();
    if ((has_events || cold_start) && contracts.as_array().empty() && !ws.empty()) {
        contracts = db_.list_shared_contracts("", 6);
    }
    std::string text;
    if (has_events) {
        text = format_pulse_sync_block(pulled.get_int("prev_seq"), pulled.get_int("latest_seq"),
                                       events, contracts, seat, sid, plat);
    } else if (cold_start && contracts.is_array() && !contracts.as_array().empty()) {
        text = "[枢机公共契约速查 · 已锚定游标 seq=" + std::to_string(pulled.get_int("latest_seq")) + "]\n";
        int shown = 0;
        for (const auto& sc : contracts.as_array()) {
            if (shown >= 3) break;
            std::string syms;
            if (sc.at_or_null("exported_symbols").is_array()) {
                for (const auto& s : sc.at_or_null("exported_symbols").as_array()) {
                    if (!syms.empty()) syms += ", ";
                    syms += s.as_string();
                }
            }
            text += "- " + sc.get_str("module_path") + (syms.empty() ? "" : (" [" + syms + "]")) + "\n";
            ++shown;
        }
    }

    Json out = Json::object();
    out["ok"] = true;
    out["cold_start"] = cold_start;
    out["has_updates"] = !text.empty();
    out["session_id"] = sid;
    out["platform"] = plat;
    out["seat_id"] = seat;
    out["prev_seq"] = pulled.get_int("prev_seq");
    out["latest_seq"] = pulled.get_int("latest_seq");
    out["event_count"] = has_events ? static_cast<int>(events.as_array().size()) : 0;
    out["contracts_count"] = contracts.is_array() ? static_cast<int>(contracts.as_array().size()) : 0;
    out["text"] = std::move(text);
    return out;
}

int run_cli_hook_sync(const std::vector<std::string>& args, const std::string& stdin_raw) {
    std::string platform = "AGY";
    std::string session_id;
    std::string seat_id;
    std::string workspace;
    bool json_mode = false;
    bool ingest_ext = true;

    for (size_t i = 2; i < args.size(); ++i) {
        if ((args[i] == "--platform" || args[i] == "-p") && i + 1 < args.size()) platform = args[++i];
        else if ((args[i] == "--session-id" || args[i] == "-s") && i + 1 < args.size()) session_id = args[++i];
        else if (args[i] == "--seat-id" && i + 1 < args.size()) seat_id = args[++i];
        else if ((args[i] == "--workspace" || args[i] == "-w") && i + 1 < args.size()) workspace = args[++i];
        else if (args[i] == "--json") json_mode = true;
        else if (args[i] == "--no-external") ingest_ext = false;
    }

    if (!stdin_raw.empty()) {
        Json j;
        if (Json::parse(stdin_raw, j) && j.is_object()) {
            if (session_id.empty()) {
                session_id = j.get_str("session_id", j.get_str("conversationId", j.get_str("conversation_id")));
            }
            if (workspace.empty()) workspace = j.get_str("cwd", j.get_str("workspace"));
            if (seat_id.empty()) seat_id = j.get_str("seat_id");
        }
    }

    Json req = Json::object();
    req["platform"] = platform;
    req["session_id"] = session_id;
    req["seat_id"] = seat_id;
    req["workspace"] = workspace;
    req["ingest_external"] = ingest_ext;

    Json resp;
    if (!pipe_rpc_call("hook_sync_pull", req, resp, 600)) {
        // Ultra-fast local SQLite WAL fallback (< 15ms) when daemon is offline
        ShujiDb local_db;
        if (!local_db.open(resolve_state_dir() / L"shuji.db")) return 0;
        std::string sid = session_id.empty() ? (platform + ":default") : session_id;
        Json pulled = local_db.pull_team_events_for_session(sid, platform, seat_id, 24);
        const Json& evs = pulled.at_or_null("events");
        bool has_up = evs.is_array() && !evs.as_array().empty();
        Json contracts = has_up ? local_db.list_shared_contracts(workspace, 8) : Json::array();
        if (has_up && contracts.as_array().empty() && !workspace.empty()) contracts = local_db.list_shared_contracts("", 6);
        std::string txt = has_up ? format_pulse_sync_block(pulled.get_int("prev_seq"), pulled.get_int("latest_seq"),
                                                           evs, contracts, seat_id, sid, platform) : std::string();
        resp = Json::object();
        resp["ok"] = true;
        resp["has_updates"] = !txt.empty();
        resp["prev_seq"] = pulled.get_int("prev_seq");
        resp["latest_seq"] = pulled.get_int("latest_seq");
        resp["text"] = std::move(txt);
    }

    if (json_mode) {
        std::cout << resp.dump() << "\n";
        return 0;
    }
    std::string out_txt = resp.get_str("text");
    if (!out_txt.empty()) std::cout << out_txt;
    return 0;
}

} // namespace shuji
