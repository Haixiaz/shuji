// ShuJi v1.3.1 Modular Extension: hub_plan Auto-Dispatch Fan-Out & Idempotent Dispatch Locks
#include <winsock2.h>
#include <ws2tcpip.h>
#include "shujid_kernel.hpp"
#include "lb_internal.hpp"
#include <algorithm>
#include <chrono>
#include <regex>

namespace shuji {

namespace v132_detail {

std::string resolve_effective_workspace_dir(const std::string& explicit_dir, const std::string& seat_repo) {
    if (!explicit_dir.empty()) return WorkspaceIsolation::resolve_target_path(explicit_dir);
    if (WorkspaceIsolation::is_active()) return WorkspaceIsolation::workspace_dir();
    if (!seat_repo.empty()) return seat_repo;
    return wide_to_utf8(resolve_dsh_root().wstring());
}

std::string poll_codex_thread_id_from_stream(const std::string& stream_id, const std::string& cwd, int max_wait_ms) {
    static const std::regex re_codex_thread_id(R"(\"thread_id\"\s*:\s*\"([0-9a-fA-F\-]{16,64})\")");
    int waited = 0;
    while (waited < max_wait_ms) {
        Json snaps = ConPtyHub::instance().snapshot_json(8, 30);
        if (snaps.is_array()) {
            for (const auto& s : snaps.as_array()) {
                if (s.get_str("stream_id") != stream_id) continue;
                const Json& lns = s.at_or_null("lines");
                if (lns.is_array()) {
                    for (const auto& l : lns.as_array()) {
                        if (!l.is_string()) continue;
                        std::smatch m;
                        std::string txt = l.as_string();
                        if (std::regex_search(txt, m, re_codex_thread_id)) return m.str(1);
                    }
                }
                if (!s.get_bool("running", true)) break;
            }
        }
        Sleep(150);
        waited += 150;
    }
    std::string norm_cwd = WorkspaceIsolation::normalize_path(cwd);
    auto codex_db = std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE"))) / L".codex" / L"state_5.sqlite";
    if (!norm_cwd.empty() && std::filesystem::exists(codex_db)) {
        sqlite3* ro = nullptr;
        if (sqlite3_open_v2(wide_to_utf8(codex_db.wstring()).c_str(), &ro, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK) {
            sqlite3_busy_timeout(ro, 150);
            sqlite3_stmt* st = nullptr;
            if (sqlite3_prepare_v2(ro, "SELECT id, cwd FROM threads WHERE archived=0 ORDER BY updated_at DESC LIMIT 12;", -1, &st, nullptr) == SQLITE_OK) {
                while (sqlite3_step(st) == SQLITE_ROW) {
                    const char* p0 = reinterpret_cast<const char*>(sqlite3_column_text(st, 0));
                    const char* p1 = reinterpret_cast<const char*>(sqlite3_column_text(st, 1));
                    std::string id = p0 ? p0 : "";
                    std::string tc = p1 ? p1 : "";
                    if (!id.empty() && WorkspaceIsolation::normalize_path(tc) == norm_cwd) {
                        sqlite3_finalize(st);
                        sqlite3_close(ro);
                        return id;
                    }
                }
                sqlite3_finalize(st);
            }
            sqlite3_close(ro);
        }
    }
    return {};
}

} // namespace v132_detail

namespace {
bool is_task_done_status(const std::string& st) {
    std::string lo = to_lower_ascii(st);
    return lo == "done" || lo == "completed" || lo == "passed";
}
} // namespace

bool ShujiKernel::try_acquire_plan_dispatch_lock(const std::string& lock_key) {
    if (lock_key.empty()) return true;
    std::lock_guard<std::mutex> lk(dispatch_lock_mu_);
    auto lp = resolve_state_dir() / L"plan_dispatch_locks.json";
    if (!dispatch_locks_loaded_) {
        dispatch_locks_loaded_ = true;
        if (std::filesystem::exists(lp)) {
            Json j = Json::parse_or_null(read_text_file(lp, 256 * 1024));
            if (j.at_or_null("keys").is_array()) {
                for (const auto& k : j.at_or_null("keys").as_array()) {
                    if (k.is_string() && !k.as_string().empty()) dispatched_plan_keys_.insert(k.as_string());
                }
            }
        }
    }
    if (dispatched_plan_keys_.count(lock_key)) return false;
    dispatched_plan_keys_.insert(lock_key);
    Json out = Json::object();
    Json arr = Json::array();
    for (const auto& k : dispatched_plan_keys_) arr.push_back(k);
    out["keys"] = std::move(arr);
    out["updated_ms"] = now_epoch_ms();
    write_text_file(lp, out.dump() + "\n");
    return true;
}

void ShujiKernel::mark_seat_running_pulse(
    const std::string& seat_id, const std::string& plat,
    const std::string& sid, const std::string& focus_text)
{
    if (seat_id.empty()) return;
    std::lock_guard<std::mutex> lk(cache_mu_);
    if (!cached_exec_steps_.is_object()) cached_exec_steps_ = Json::object();
    Json es = Json::object();
    es["thread_id"] = seat_id;
    es["platform"] = plat;
    es["session_id"] = sid;
    es["focus"] = focus_text;
    es["running"] = true;
    es["started_ms"] = now_epoch_ms();
    es["kv_hit_pct"] = cached_kv_hit_;
    es["steps"] = Json::array();
    cached_exec_steps_[seat_id] = std::move(es);
}

Json ShujiKernel::handle_plan_upsert_and_fanout(const Json& args) {
    bool top_auto = args.get_bool("auto_dispatch", false);
    bool dry_run = args.get_bool("dry_run", false);

    std::vector<Json> task_list;
    bool batch_mode = false;
    if (args.at_or_null("tasks").is_array() && !args.at_or_null("tasks").as_array().empty()) {
        batch_mode = true;
        for (const auto& t : args.at_or_null("tasks").as_array()) {
            if (t.is_object()) task_list.push_back(t);
        }
    } else if (args.at_or_null("task").is_object()) {
        task_list.push_back(args.at_or_null("task"));
    }
    if (task_list.empty()) {
        Json e = Json::object(); e["ok"] = false; e["error"] = "MISSING_TASK_PAYLOAD"; return e;
    }

    std::vector<Json> upsert_res;
    upsert_res.reserve(task_list.size());
    for (auto& t : task_list) {
        if (WorkspaceIsolation::is_active() && t.get_str("worktree_path").empty()) {
            t["worktree_path"] = WorkspaceIsolation::workspace_dir();
        }
        Json ur = db_.upsert_task(t);
        t["code"] = ur.get_str("code", t.get_str("code"));
        db_.record_team_event("", t.get_str("seat_id", "pm"), "", "任务编排", t.get_str("code"), "",
            t.get_str("label", t.get_str("code")), "等待或已派发执行", Json::array(), t.get_str("worktree_path"));
        upsert_res.push_back(std::move(ur));
    }

    std::map<std::string, std::string> dag_status;
    Json cur_dag = db_.get_full_snapshot(4, true).at_or_null("dag");
    if (cur_dag.is_array()) {
        for (const auto& d : cur_dag.as_array()) dag_status[d.get_str("code")] = d.get_str("status");
    }

    struct FanoutJob {
        size_t idx = 0;
        std::string code;
        std::string seat_id;
        std::string label;
        std::string plat;
        std::string sid;
        std::string ws_dir;
        std::string prompt;
        std::string lock_key;
        Json task_obj;
    };

    std::vector<Json> dispatch_results(task_list.size(), Json::object());
    std::vector<FanoutJob> ready_jobs;
    auto bound_seats = db_.list_bound_seats();

    for (size_t i = 0; i < task_list.size(); ++i) {
        const Json& t = task_list[i];
        std::string code = t.get_str("code");
        bool want = top_auto || t.get_bool("auto_dispatch", false);
        Json dr = Json::object();
        dr["task_code"] = code;
        dr["auto_dispatch"] = want;
        dr["dispatched"] = false;
        if (!want) {
            dr["ok"] = true;
            dr["skipped_reason"] = "AUTO_DISPATCH_FALSE";
            dispatch_results[i] = std::move(dr);
            continue;
        }

        Json pending_deps = Json::array();
        if (t.at_or_null("deps").is_array()) {
            for (const auto& dv : t.at_or_null("deps").as_array()) {
                if (!dv.is_string() || dv.as_string().empty()) continue;
                auto it = dag_status.find(dv.as_string());
                if (it == dag_status.end() || !is_task_done_status(it->second)) pending_deps.push_back(dv.as_string());
            }
        }
        if (!pending_deps.as_array().empty()) {
            dr["ok"] = true;
            dr["skipped_reason"] = "WAITING_ON_DEPS";
            dr["pending_deps"] = std::move(pending_deps);
            dispatch_results[i] = std::move(dr);
            continue;
        }

        std::string seat_id = t.get_str("seat_id");
        std::string explicit_sid = t.get_str("target_session_id");
        Json sinfo = !seat_id.empty() ? db_.get_seat_info(seat_id) : Json::object();
        if (!sinfo.get_bool("ok") && (!explicit_sid.empty() || !seat_id.empty())) {
            for (const auto& bs : bound_seats) {
                if ((!explicit_sid.empty() && (bs.get_str("primary_session_id") == explicit_sid || bs.get_str("session_id") == explicit_sid)) ||
                    (!seat_id.empty() && to_lower_ascii(bs.get_str("name")) == to_lower_ascii(seat_id))) {
                    seat_id = bs.get_str("id");
                    sinfo = db_.get_seat_info(seat_id);
                    break;
                }
            }
        }

        std::string plat = t.get_str("target_platform", sinfo.get_bool("ok") ? sinfo.get_str("platform", "AGY") : "AGY");
        if (plat == "Antigravity" || plat == "agy") plat = "AGY";
        else if (plat == "DeepSeek" || plat == "dsh") plat = "DSH";
        else if (plat == "codex") plat = "Codex";

        std::string sid = explicit_sid;
        if (sid.empty() && sinfo.get_bool("ok")) {
            std::string aw = sinfo.get_str("active_worker_session_id");
            sid = !aw.empty() ? aw : sinfo.get_str("primary_session_id", sinfo.get_str("session_id"));
            if (!aw.empty() && aw.find('-') != std::string::npos) plat = "AGY";
        }
        std::string ws_dir = v132_detail::resolve_effective_workspace_dir(t.get_str("worktree_path"), sinfo.get_str("repo_path"));
        std::string label = t.get_str("label", code);
        std::string prompt = t.get_str("dispatch_prompt", t.get_str("prompt"));
        if (prompt.empty()) prompt = "[" + code + "] " + label;

        auto cw = GuardHook::check_claude_wall("hub_plan.auto_dispatch", plat + " " + sid + " " + prompt);
        if (!cw.allowed || (plat != "AGY" && plat != "Codex" && plat != "DSH")) {
            guard_blocked_count_.fetch_add(1);
            dr["ok"] = false; dr["blocked"] = true; dr["rule_id"] = "CLAUDE_FIREWALL_BLOCK"; dr["error"] = cw.reason;
            dispatch_results[i] = std::move(dr);
            continue;
        }
        auto cg = GuardHook::check_command(prompt);
        if (!cg.allowed) {
            guard_blocked_count_.fetch_add(1);
            dr["ok"] = false; dr["blocked"] = true; dr["rule_id"] = cg.rule_id; dr["error"] = cg.reason;
            dispatch_results[i] = std::move(dr);
            continue;
        }
        auto pg = GuardHook::check_path(ws_dir);
        if (!pg.allowed) {
            guard_blocked_count_.fetch_add(1);
            dr["ok"] = false; dr["blocked"] = true; dr["rule_id"] = pg.rule_id; dr["error"] = pg.reason;
            dispatch_results[i] = std::move(dr);
            continue;
        }
        if (plat == "Codex" && !sid.empty() && lb_detail::is_blocked_codex_thread(sid)) {
            guard_blocked_count_.fetch_add(1);
            dr["ok"] = false; dr["blocked"] = true; dr["rule_id"] = "BLOCKED_PROTECTED_CODEX_THREAD";
            dr["error"] = "目标 Codex 会话受保护禁入";
            dispatch_results[i] = std::move(dr);
            continue;
        }
        if (plat == "Codex" && codex_disabled_.load()) {
            dr["ok"] = false; dr["blocked"] = true; dr["rule_id"] = "CODEX_DISABLED";
            dr["error"] = "Codex 已熔断或手动停用，跳过自动扇出";
            dispatch_results[i] = std::move(dr);
            continue;
        }

        std::string rev = t.get_str("rev");
        if (rev.empty()) {
            std::string sig = code + "|" + plat + "|" + sid + "|" + prompt;
            rev = "r_" + sha256_hex(sig.data(), sig.size()).substr(0, 10);
        }
        std::string lock_key = code + ":" + rev;
        if (!try_acquire_plan_dispatch_lock(lock_key)) {
            dr["ok"] = true;
            dr["idempotent_skip"] = true;
            dr["skipped_reason"] = "ALREADY_DISPATCHED_REV";
            dr["lock_key"] = lock_key;
            dispatch_results[i] = std::move(dr);
            continue;
        }

        ready_jobs.push_back({ i, code, seat_id, label, plat, sid, ws_dir, prompt, lock_key, t });
    }

    std::vector<std::thread> workers;
    workers.reserve(ready_jobs.size());
    for (size_t ji = 0; ji < ready_jobs.size(); ++ji) {
        workers.emplace_back([this, &ready_jobs, &dispatch_results, ji, dry_run]() {
            const auto& job = ready_jobs[ji];
            auto t0 = std::chrono::steady_clock::now();

            Json run_t = job.task_obj;
            run_t["status"] = "running";
            run_t["mode"] = "live";
            db_.upsert_task(run_t);
            mark_seat_running_pulse(job.seat_id, job.plat, job.sid, job.code + " · " + job.label);
            bump_revision();

            Json raw_res = Json::object();
            std::string used_sid = job.sid;
            std::string used_seat = job.seat_id;
            bool created_new = false;

            if (dry_run) {
                if (used_sid.empty()) { used_sid = "dry_" + generate_uuid_v4().substr(0, 8); created_new = true; }
                raw_res["ok"] = true;
                raw_res["dry_run"] = true;
            } else if (used_sid.empty()) {
                created_new = true;
                if (job.plat == "AGY") {
                    raw_res = LiveBridge::spawn_agy_worker(job.label, job.seat_id, job.ws_dir, job.prompt);
                    used_sid = raw_res.get_str("conversation_id");
                } else if (job.plat == "Codex") {
                    raw_res = LiveBridge::dispatch_codex_message("", job.ws_dir, job.prompt, false);
                    if (raw_res.get_bool("ok")) {
                        used_sid = v132_detail::poll_codex_thread_id_from_stream(raw_res.get_str("stream_id"), job.ws_dir, 3500);
                        if (used_sid.empty()) used_sid = "cdx_" + raw_res.get_str("stream_id");
                    }
                } else if (job.plat == "DSH") {
                    raw_res = LiveBridge::dispatch_dsh_message("", job.ws_dir, job.label, job.prompt);
                    used_sid = raw_res.get_str("session_id");
                }
                if (raw_res.get_bool("ok") && !used_sid.empty()) {
                    std::string ws_id = WorkspaceIsolation::is_active() ? "ws_isolated" : "ws_core";
                    std::string bind_target = db_.get_seat_info(job.seat_id).get_bool("ok") ? job.seat_id : "";
                    Json br = db_.bind_existing_conversation(ws_id, job.plat, used_sid, job.label, job.ws_dir, bind_target);
                    if (br.get_bool("ok") && !br.get_str("thread_id").empty()) {
                        used_seat = br.get_str("thread_id");
                        run_t["seat_id"] = used_seat;
                        db_.upsert_task(run_t);
                        mark_seat_running_pulse(used_seat, job.plat, used_sid, job.code + " · " + job.label);
                    }
                }
            } else {
                if (job.plat == "AGY") raw_res = LiveBridge::dispatch_agy_message(used_sid, job.prompt);
                else if (job.plat == "Codex") raw_res = LiveBridge::dispatch_codex_message(used_sid, job.ws_dir, job.prompt, false);
                else if (job.plat == "DSH") raw_res = LiveBridge::dispatch_dsh_message(used_sid, job.ws_dir, job.label, job.prompt);
            }

            int64_t elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
            bool ok = raw_res.get_bool("ok", false);
            if (!used_seat.empty()) {
                Json rp = Json::array();
                rp.push_back((ok ? "[hub_plan 自动扇出] " : "[hub_plan 扇出受阻] ") + job.code + " · " + job.label +
                             " (" + platform_full_name(job.plat) + " · " + std::to_string(elapsed) + "ms)");
                db_.append_message(used_seat, "system", "枢机调度器", ok ? "running" : "dispatch_error", false, "receipt", rp, raw_res);
            }
            if (!ok) {
                run_t["status"] = "blocked";
                run_t["mode"] = "warm";
                db_.upsert_task(run_t);
            }

            Json r = Json::object();
            r["ok"] = ok;
            r["task_code"] = job.code;
            r["seat_id"] = used_seat;
            r["platform"] = job.plat;
            r["session_id"] = used_sid;
            r["dispatched"] = ok;
            r["created_new_session"] = created_new;
            r["status"] = ok ? "running" : "blocked";
            r["lock_key"] = job.lock_key;
            r["elapsed_ms"] = elapsed;
            if (!ok) r["error"] = raw_res.get_str("error", "dispatch failed");
            if (dry_run) r["dry_run"] = true;
            dispatch_results[job.idx] = std::move(r);
        });
    }
    for (auto& w : workers) if (w.joinable()) w.join();
    bump_revision();

    Json dr_arr = Json::array();
    Json codes_arr = Json::array();
    for (size_t i = 0; i < task_list.size(); ++i) {
        codes_arr.push_back(task_list[i].get_str("code"));
        dr_arr.push_back(dispatch_results[i]);
    }

    if (!batch_mode) {
        Json out = upsert_res[0];
        out["auto_dispatch"] = top_auto || task_list[0].get_bool("auto_dispatch", false);
        out["dispatch_result"] = dispatch_results[0];
        out["dispatch_results"] = std::move(dr_arr);
        return out;
    }
    Json out = Json::object();
    out["ok"] = true;
    out["count"] = static_cast<int>(task_list.size());
    out["codes"] = std::move(codes_arr);
    out["auto_dispatch"] = top_auto;
    out["dispatch_results"] = std::move(dr_arr);
    return out;
}

} // namespace shuji
