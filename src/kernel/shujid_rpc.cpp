#include "shujid_kernel.hpp"
#include <shellapi.h>

namespace shuji {

Json ShujiKernel::handle_rpc(const std::string& method, const Json& params, const std::string& e2ee_dev_id) {
    if (method == "ping") {
        Json r = Json::object();
        r["ok"] = true;
        r["daemon"] = "shujid";
        r["version"] = kShujiVersion;
        r["pid"] = static_cast<int>(GetCurrentProcessId());
        r["pm_primary_session_id"] = db_.get_pm_primary_session_id();
        r["workspace_only_active"] = WorkspaceIsolation::is_active();
        if (WorkspaceIsolation::is_active()) r["workspace_only_name"] = WorkspaceIsolation::workspace_basename();
        return r;
    }
    if (method == "shutdown") {
        if (on_shutdown_) on_shutdown_();
        Json r = Json::object(); r["ok"] = true; return r;
    }
    if (method == "get_snapshot") {
        return build_full_snapshot(params.get_int("since_revision", 0), params.get_bool("full", false));
    }
    if (method == "poll_events") {
        int64_t since = params.get_int("since_id", 0);
        std::string dev = e2ee_dev_id.empty() ? params.get_str("dev_id") : e2ee_dev_id;
        return db_.poll_mobile_pushes(since, dev);
    }
    if (method == "ack_event") {
        std::string dev = e2ee_dev_id.empty() ? params.get_str("dev_id") : e2ee_dev_id;
        return db_.ack_mobile_push(params.get_int("event_id", 0), dev);
    }
    if (method == "guard_report_block") {
        int next = guard_blocked_count_.fetch_add(1) + 1;
        Json r = Json::object();
        r["ok"] = true;
        r["blocked_count"] = next;
        return r;
    }
    if (method == "record_rate_limit") {
        std::string eng = params.get_str("engine", "Codex");
        Json r = LiveBridge::record_cli_rate_limit_text(eng, params.get_str("error_text"));
        if (r.get_bool("tripped", false)) {
            if (eng == "Codex") { codex_auto_disabled_.store(true); codex_disabled_.store(true); }
            db_.set_engine_off(eng, true, false);
            refresh_slow_telemetry();
        }
        return r;
    }
    if (method == "conpty_exec") return handle_conpty_exec(params);
    if (method == "conpty_kill") {
        Json r = ConPtyHub::instance().kill_session(params.get_str("stream_id"));
        if (r.get_bool("ok")) bump_revision();
        return r;
    }
    if (method == "create_role_seat") return handle_create_role_seat(params);
    if (method == "run_conpty_cmd") return handle_run_conpty_cmd(params);
    if (method == "rename_workspace") { bump_revision(); return db_.rename_workspace(params.get_str("ws_id"), params.get_str("name")); }
    if (method == "add_workspace") { bump_revision(); return db_.add_custom_workspace(params.get_str("name"), params.get_str("tag", "Custom Domain")); }
    if (method == "delete_workspace") { bump_revision(); return db_.delete_workspace(params.get_str("ws_id")); }
    if (method == "list_local_conversations") {
        Json out = Json::object();
        out["ok"] = true;
        out["conversations"] = LiveBridge::list_local_conversations();
        return out;
    }
    if (method == "bind_conversation") {
        auto cv = GuardHook::check_claude_wall("bind_conversation",
            params.get_str("platform") + " " + params.get_str("session_id") + " " + params.get_str("title"));
        if (!cv.allowed) {
            guard_blocked_count_.fetch_add(1);
            Json e = cv.to_json(); e["ok"] = false; e["error"] = cv.reason; return e;
        }
        std::string plat = params.get_str("platform", "AGY");
        if (plat != "AGY" && plat != "Codex" && plat != "DSH") {
            guard_blocked_count_.fetch_add(1);
            Json e = Json::object();
            e["ok"] = false; e["rule_id"] = "CLAUDE_FIREWALL_BLOCK";
            e["error"] = "仅允许接入 AGY / Codex / DSH 三端";
            return e;
        }
        Json r = db_.bind_existing_conversation(
            params.get_str("ws_id", WorkspaceIsolation::is_active() ? "ws_isolated" : "ws_core"), plat, params.get_str("session_id"),
            params.get_str("title"), WorkspaceIsolation::resolve_target_path(params.get_str("cwd")), params.get_str("target_seat_id"));
        if (r.get_bool("ok")) {
            sync_single_seat(r.get_str("thread_id"), params.get_str("title"), plat, params.get_str("session_id"), false);
        }
        return r;
    }
    if (method == "move_thread_workspace") {
        return db_.move_thread_to_workspace(params.get_str("thread_id"), params.get_str("ws_id"));
    }
    if (method == "reorder_thread") {
        std::vector<std::string> ids;
        const auto& arr = params.at_or_null("ordered_ids");
        if (arr.is_array()) {
            for (const auto& v : arr.as_array()) if (v.is_string()) ids.push_back(v.as_string());
        }
        return db_.reorder_thread(params.get_str("thread_id"), params.get_str("ws_id"), ids);
    }
    if (method == "remove_thread") {
        return db_.remove_thread(params.get_str("thread_id"));
    }
    if (method == "send_message") {
        return handle_send_message(params);
    }
    if (method == "answer_ask") {
        std::string tid = params.get_str("thread_id", "pm");
        Json p = Json::object();
        p["thread_id"] = tid;
        p["text"] = "【总监裁决】采纳选项：" + params.get_str("choice");
        p["exec_mode"] = params.get_str("exec_mode", "Auto");
        p["dry_run"] = params.get_bool("dry_run", false);
        return handle_send_message(p);
    }
    if (method == "set_shot_cut") {
        return db_.set_shot_cut(params.get_str("thread_id", "media"), params.get_str("cut", "A"));
    }
    if (method == "toggle_codex") {
        bool next = params.contains("disabled") ? params.get_bool("disabled") : !codex_disabled_.load();
        codex_manual_disabled_.store(next);
        if (!next) codex_auto_disabled_.store(false);
        codex_disabled_.store(next);
        Json r = db_.set_engine_off("Codex", next, true);
        std::thread([this]() { refresh_slow_telemetry(); }).detach();
        return r;
    }
    if (method == "trigger_handoff") {
        auto cv = GuardHook::check_claude_wall("trigger_handoff",
            params.get_str("from_engine") + " " + params.get_str("to_engine") + " " + params.get_str("summary"));
        if (!cv.allowed) {
            guard_blocked_count_.fetch_add(1);
            Json e = cv.to_json(); e["ok"] = false; e["error"] = cv.reason; return e;
        }
        std::string seat = params.get_str("seat_id");
        if (seat.empty()) {
            Json e = Json::object(); e["ok"] = false; e["error"] = "MISSING_SEAT_ID"; return e;
        }
        Json sinfo = db_.get_seat_info(seat);
        std::string from_eng = params.get_str("from_engine", sinfo.get_str("platform", sinfo.get_str("short_eng", "Codex")));
        if (from_eng == "Codex") { codex_auto_disabled_.store(true); codex_disabled_.store(true); }
        return QuotaRelayEngine::trigger_in_thread_handoff(
            db_, seat, from_eng, params.get_str("worktree_path"),
            params.get_str("summary"), params.get_bool("spawn_worker", true));
    }
    if (method == "complete_worker_handback") {
        std::string seat = params.get_str("seat_id");
        Json r = db_.complete_worker_handback(seat);
        std::string wsid = r.get_str("archived_worker_session_id");
        if (!wsid.empty() && wsid.find('-') != std::string::npos) {
            r["agy_archive"] = LiveBridge::archive_agy_conversation(wsid);
        }
        return r;
    }
    if (method == "revert_decision") {
        std::string did = params.get_str("decision_id");
        if (did.empty() && !params.get_str("repo_dir").empty() && !params.get_str("commit_hash").empty()) {
            return Gatekeeper::safe_git_revert(params.get_str("repo_dir"), params.get_str("commit_hash"));
        }
        Json d = db_.get_decision(did);
        if (!d.get_bool("ok")) return d;
        bool cur = d.get_bool("reverted");
        if (!cur) {
            Json rv = Gatekeeper::safe_git_revert(d.get_str("repo_path"), d.get_str("revert_point"));
            if (!rv.get_bool("ok")) return rv;
        }
        return db_.mark_decision_reverted(did, !cur);
    }
    if (method == "get_repo_diff") {
        std::string repo = WorkspaceIsolation::resolve_target_path(params.get_str("repo_dir"));
        if (repo.empty()) {
            auto info = db_.get_seat_info(params.get_str("seat_id", "core"));
            repo = WorkspaceIsolation::resolve_target_path(info.get_str("repo_path"));
        }
        return LiveBridge::read_repo_diff(repo, static_cast<int>(params.get_int("max_lines", 400)));
    }
    if (method == "list_plugins") {
        Json out = Json::object(); out["ok"] = true; out["plugins"] = LiveBridge::list_local_plugins(); return out;
    }
    if (method == "toggle_plugin") {
        Json r = LiveBridge::toggle_local_plugin(params.get_str("dir"), params.get_bool("enable", true));
        refresh_plugins_cache();
        return r;
    }
    if (method == "sync_plugin_mirrors") {
        Json r = LiveBridge::sync_plugin_mirrors(params.get_str("dir"));
        refresh_plugins_cache();
        return r;
    }
    if (method == "list_workspace_media") {
        Json out = Json::object(); out["ok"] = true; out["media"] = LiveBridge::list_workspace_media(48); return out;
    }
    if (method == "open_path_in_explorer") {
        std::string path = WorkspaceIsolation::resolve_target_path(params.get_str("path"));
        Json out = Json::object();
        auto pg = GuardHook::check_path(path);
        if (!pg.allowed) { guard_blocked_count_.fetch_add(1); out["ok"] = false; out["error"] = pg.reason; return out; }
        if (!path.empty() && std::filesystem::exists(utf8_to_wide(path))) {
            std::wstring arg = std::filesystem::is_directory(utf8_to_wide(path))
                ? (L"\"" + utf8_to_wide(path) + L"\"") : (L"/select,\"" + utf8_to_wide(path) + L"\"");
            ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL);
            out["ok"] = true;
        } else {
            out["ok"] = false; out["error"] = "path not found";
        }
        return out;
    }
    if (method == "e2ee_pair") {
        return E2eeDeviceStore::pair_device(params.get_str("name", "ShuJi Companion Mobile"), params.get_str("dev_id"));
    }
    if (method == "e2ee_import") {
        return E2eeDeviceStore::import_device(
            params.get_str("dev_id"), params.get_str("name", "ShuJi Companion Mobile"),
            params.get_str("master_key_b64"), params.get_str("paired_at"), params.get_str("migrated_from", ":18790"));
    }
    if (method == "e2ee_unpair") {
        return E2eeDeviceStore::unpair_device(params.get_str("dev_id"));
    }
    if (method == "heartbeat") {
        return db_.heartbeat_seat(
            params.get_str("seat_id"), params.get_str("session_id"),
            params.get_str("engine"), params.get_bool("pinned", false),
            static_cast<int>(params.get_int("quota_pct", -1)));
    }
    if (method == "guard_check") {
        std::string kind = params.get_str("kind", "command");
        std::string payload = params.get_str("payload");
        GuardVerdict v = (kind == "path") ? GuardHook::check_path(payload)
                       : (kind == "tool") ? GuardHook::check_tool(payload, params.get_bool("is_worker", false))
                       : (kind == "flow_prompt") ? GuardHook::check_flow_prompt(payload)
                       : (kind == "claude") ? GuardHook::check_claude_wall("rpc", payload)
                       : (kind == "pre_tool_use") ? GuardHook::evaluate_pre_tool_use(params.at_or_null("hook_input"), db_.get_pm_primary_session_id())
                       : GuardHook::check_command(payload);
        if (!v.allowed) guard_blocked_count_.fetch_add(1);
        return v.to_json();
    }
    if (method == "acquire_spend_lock") {
        return db_.acquire_spend_lock(
            params.get_str("domain_asset"), params.get_str("shot_or_step"),
            params.get_str("take_version"), params.get_double("cost_points", 0.0),
            params.get_str("seat_id", "media"));
    }
    if (method == "issue_director_token") {
        std::string caller = params.get_str("caller_session_id");
        std::string secret_in = params.get_str("auth_secret", params.get_str("director_token"));
        std::string pm_sid = db_.get_pm_primary_session_id();
        if (caller.empty() || caller != pm_sid || !DirectorAuth::constant_time_eq(secret_in, DirectorAuth::ensure_secret_key())) {
            guard_blocked_count_.fetch_add(1);
            Json e = Json::object(); e["ok"] = false; e["rule_id"] = "CALLER_UNAUTHORIZED_LOCK"; return e;
        }
        Json out = Json::object();
        out["ok"] = true;
        out["hub_plan_token"] = DirectorAuth::issue_hmac_token(caller, "hub_plan");
        out["hub_adopt_token"] = DirectorAuth::issue_hmac_token(caller, "hub_adopt");
        return out;
    }
    if (method == "mcp_tool") {
        return handle_mcp_tool(params.get_str("tool"), params.at_or_null("args"), params.get_bool("is_worker", false));
    }
    Json v14 = handle_v14_rpc(method, params, e2ee_dev_id);
    if (!v14.is_null()) return v14;
    if (method == "list_accounts" || method == "refresh_accounts" || method == "snapshot_account" ||
        method == "switch_account" || method == "remove_account" || method == "get_kernel_settings" ||
        method == "update_kernel_settings" || method == "list_approvals" || method == "enqueue_approval" ||
        method == "resolve_approval" || method == "clear_demo_approvals" || method == "guard_check_ask" ||
        method == "triage_task") return handle_v12_rpc(method, params);
    if (method.rfind("kb_", 0) == 0 || method == "get_kb_flashcards") {
        Json kr = handle_kb_rpc(method, params);
        if (!kr.is_null()) return kr;
    }
    return handle_mobile_and_ext_rpc(method, params, e2ee_dev_id);
}

Json ShujiKernel::handle_mcp_tool(const std::string& tool, const Json& args, bool is_worker) {
    auto tool_v = GuardHook::check_tool(tool, is_worker);
    if (!tool_v.allowed) {
        guard_blocked_count_.fetch_add(1);
        Json e = tool_v.to_json();
        e["ok"] = false;
        e["error"] = tool_v.reason;
        return e;
    }
    // Over --mcp / Named Pipe, caller_sid_from_trusted_host is strictly false (HMAC director_token required!)
    std::string caller_sid = args.get_str("caller_session_id", args.get_str("callerSessionId"));
    std::string dir_token = args.get_str("director_token", args.get_str("directorToken"));
    auto auth_v = DirectorAuth::verify_caller(tool, is_worker, caller_sid, dir_token, db_.get_pm_primary_session_id(), false);
    if (!auth_v.allowed) {
        guard_blocked_count_.fetch_add(1);
        Json e = auth_v.to_json();
        e["ok"] = false;
        e["error"] = auth_v.reason;
        return e;
    }

    if (tool == "hub_pull") {
        std::string seat = args.get_str("seat_id", "all");
        Json res = db_.pull_for_seat(seat);
        std::string kb_role = KbGraphBridge::map_seat_to_role(seat, "", "");
        res["must_follow_kb_nodes"] = KbGraphBridge::build_envelope(Json::array(), kb_role, "antigravity", true, 4).at_or_null("nodes");
        return res;
    }
    if (tool == "hub_collab") return handle_hub_collab(args);
    if (tool == "hub_ask") {
        std::string tid = args.get_str("thread_id", "pm");
        std::string author = args.get_str("author", "执行席");
        std::string q = args.get_str("question");
        Json paras = Json::array();
        paras.push_back(q);
        Json extra = args.at_or_null("extra");
        if (!extra.is_object()) extra = Json::object();
        Json opts = Json::array();
        if (args.at_or_null("options").is_array()) {
            const auto& in_opts = args.at_or_null("options").as_array();
            for (size_t i = 0; i < in_opts.size() && i < 3; ++i) opts.push_back(in_opts[i]);
            extra["options"] = opts;
        }
        Json msg_res = db_.append_message(tid, "agent", author, "hub_ask · 待拍板", false, "ask", paras, extra);

        // Enqueue encrypted mobile push event for :18792 companion!
        Json push_pl = Json::object();
        push_pl["thread_id"] = tid;
        push_pl["author"] = author;
        push_pl["question"] = q;
        push_pl["options"] = opts;
        push_pl["message_id"] = msg_res.get_int("message_id", 0);
        Json push_res = db_.enqueue_mobile_push("hub_ask", author + " · 待总监拍板", q, push_pl);
        msg_res["mobile_push_event_id"] = push_res.get_int("event_id", 0);
        return msg_res;
    }
    if (tool == "hub_submit") {
        std::string seat = args.get_str("seat_id", "core");
        std::string tid = args.get_str("thread_id", seat);
        std::string art_path = args.get_str("artifact_path");
        std::string summary = args.get_str("summary");
        std::string flow_prompt = args.get_str("flow_prompt");

        if (!art_path.empty()) {
            auto pg = GuardHook::check_path(art_path);
            if (!pg.allowed) { guard_blocked_count_.fetch_add(1); Json e = pg.to_json(); e["ok"] = false; return e; }
        }
        if (!flow_prompt.empty()) {
            auto fg = GuardHook::check_flow_prompt(flow_prompt);
            if (!fg.allowed) { guard_blocked_count_.fetch_add(1); Json e = fg.to_json(); e["ok"] = false; return e; }
        }

        Json res = Json::object();
        res["ok"] = true;
        if (args.at_or_null("spend_lock").is_object()) {
            const auto& sl = args.at_or_null("spend_lock");
            Json lr = db_.acquire_spend_lock(
                sl.get_str("domain_asset"), sl.get_str("shot_or_step"),
                sl.get_str("take_version"), sl.get_double("cost_points", 0.0), seat);
            res["spend_lock"] = lr;
            if (!lr.get_bool("acquired")) { res["ok"] = false; return res; }
        }

        std::string sha = (!art_path.empty() && std::filesystem::exists(utf8_to_wide(art_path)))
            ? sha256_file_hex(std::filesystem::path(utf8_to_wide(art_path)))
            : sha256_hex(summary.data(), summary.size());
        res["sha256"] = sha;
        res["handoff"] = db_.record_handoff(seat, tid, seat, "gatekeeper", art_path, sha, "ctx_vault", summary);

        Json paras = Json::array();
        paras.push_back("[hub_submit] " + summary + " (SHA-256: " + sha.substr(0, 12) + ")");
        Json extra = Json::object();
        if (!art_path.empty()) {
            std::string lo = to_lower_ascii(art_path);
            if (lo.size() > 4 && (lo.substr(lo.size() - 4) == ".png" || lo.substr(lo.size() - 4) == ".jpg")) {
                extra["imagePath"] = art_path;
                extra["imageCaption"] = summary;
            }
        }
        db_.append_message(tid, "agent", seat, "hub_submit · 待门禁", false, "text", paras, extra);
        db_.record_team_event("", seat, "", "提交待验", args.get_str("task_code"), "", summary, "待主控门禁验收", Json::array(), "");
        if (!art_path.empty() && std::filesystem::exists(utf8_to_wide(art_path))) {
            auto p = std::filesystem::path(utf8_to_wide(art_path));
            auto_extract_workspace_contracts(wide_to_utf8((std::filesystem::is_directory(p) ? p : p.parent_path()).wstring()), seat);
        }
        return res;
    }
    if (tool == "hub_plan") {
        std::string act = args.get_str("action");
        if (act == "upsert_task") return handle_plan_upsert_and_fanout(args);
        auto cv = GuardHook::check_claude_wall("hub_plan", args.get_str("engine") + " " + args.get_str("brief_400"));
        if (!cv.allowed) { guard_blocked_count_.fetch_add(1); Json e = cv.to_json(); e["ok"] = false; return e; }

        if (act == "trigger_handoff") {
            std::string seat = args.get_str("seat_id", "core");
            Json sinfo = db_.get_seat_info(seat);
            std::string from_eng = args.get_str("engine", sinfo.get_str("platform", "Codex"));
            if (from_eng == "Codex") { codex_auto_disabled_.store(true); codex_disabled_.store(true); }
            return QuotaRelayEngine::trigger_in_thread_handoff(
                db_, seat, from_eng, args.get_str("worktree_path"),
                args.get_str("brief_400"), args.get_bool("spawn_worker", true));
        }
        if (act == "complete_worker_handback") {
            return handle_rpc("complete_worker_handback", args);
        }
        if (act == "set_engine_off") {
            bool off = args.get_bool("disabled", true);
            std::string eng = args.get_str("engine", "Codex");
            if (eng == "Codex") {
                codex_manual_disabled_.store(off);
                if (!off) codex_auto_disabled_.store(false);
                codex_disabled_.store(off);
            }
            Json r = db_.set_engine_off(eng, off, true);
            refresh_slow_telemetry();
            return r;
        }
        if (act == "emergency_room") {
            std::string brief = args.get_str("brief_400");
            if (brief.size() > 1200) brief = brief.substr(0, 1200);
            Json paras = Json::array();
            paras.push_back("【应急短会简报】" + brief);
            return db_.append_message("pm", "system", "枢机应急会议室", "按需拉起", false, "emergency", paras, Json::object());
        }
        Json e = Json::object(); e["ok"] = false; e["error"] = "unknown hub_plan action"; return e;
    }
    if (tool == "hub_adopt") {
        std::string mode = args.get_str("mode");
        if (mode == "revert") return handle_rpc("revert_decision", args);
        if (mode == "code") {
            std::string repo_dir = args.get_str("repo_dir");
            std::string exp_hash = args.get_str("expected_tree_hash");
            if (args.get_bool("adopt_ticket_only", false)) {
                std::string cur_hash = Gatekeeper::compute_git_tree_hash(repo_dir, true);
                if (cur_hash.empty() || (!exp_hash.empty() && cur_hash != exp_hash) || !db_.has_green_gate_ticket(cur_hash)) {
                    Json e = Json::object();
                    e["ok"] = false;
                    e["reason"] = "MISSING_GREEN_TREEHASH_TICKET";
                    e["actual_tree_hash"] = cur_hash;
                    return e;
                }
            }
            std::vector<std::string> es5_files;
            for (const auto& f : args.at_or_null("es5_files").as_array()) es5_files.push_back(f.as_string());
            Json contracts = db_.list_shared_contracts(repo_dir, 60);
            Json gv = Gatekeeper::verify_code_worktree(
                repo_dir, exp_hash, es5_files, args.get_str("test_cmd"), args.get_bool("run_repo_gate", true),
                contracts, args.get_str("consensus_room_id"));
            db_.record_gate_ticket(gv.get_str("actual_tree_hash"), repo_dir, gv.get_bool("ok"), gv);
            if (gv.get_bool("ok") && db_.has_green_gate_ticket(gv.get_str("actual_tree_hash"))) {
                auto_extract_workspace_contracts(repo_dir, "pm");
                db_.record_team_event("", "pm", "", "门禁通过", args.get_str("task_code"), "",
                    args.get_str("title", "代码门禁通过合入"), "已签名绿灯票据", Json::array(), repo_dir);
                std::string rev_commit = args.get_str("commit_hash", gv.get_str("actual_tree_hash"));
                gv["decision"] = db_.record_decision(
                    static_cast<int>(args.get_int("tier", 2)),
                    args.get_str("title", "二级 · 代码门禁通过合入"),
                    now_hhmm() + " · TreeHash " + gv.get_str("actual_tree_hash").substr(0, 12),
                    "git revert", rev_commit, repo_dir);
            }
            return gv;
        }
        if (mode == "art2d") {
            Json gv = Gatekeeper::verify_2d_ortho_image(
                std::filesystem::path(utf8_to_wide(args.get_str("artifact_path"))),
                args.get_str("ocr_clean_receipt", "verified_zero_text"),
                args.get_bool("require_ocr_receipt", false));
            if (gv.get_bool("ok")) {
                gv["decision"] = db_.record_decision(1, args.get_str("title", "一级 · 2D 正交 #2A2C30 预检"),
                    now_hhmm() + " · #2A2C30 零伪字通过", "通过", "", "");
            }
            return gv;
        }
        if (mode == "art3d") {
            std::string sl_key = args.get_str("spend_lock_key");
            bool require_sl = args.get_bool("require_spend_lock", !sl_key.empty());
            bool sl_ok = !require_sl || db_.has_spend_lock(sl_key);
            int max_tris = static_cast<int>(args.get_int("max_tris", 250000));
            return Gatekeeper::verify_3d_asset(
                std::filesystem::path(utf8_to_wide(args.get_str("artifact_path"))),
                sl_ok, max_tris, args.get_bool("require_ktx2", false));
        }
        if (mode == "media") {
            return Gatekeeper::verify_media_shot(
                std::filesystem::path(utf8_to_wide(args.get_str("artifact_path"))),
                args.get_str("flow_prompt"), args.get_bool("allow_silent", false));
        }
        Json e = Json::object(); e["ok"] = false; e["error"] = "unknown hub_adopt mode"; return e;
    }

    Json e = Json::object(); e["ok"] = false; e["error"] = "unknown tool"; return e;
}

} // namespace shuji
