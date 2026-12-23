#include "shujid_kernel.hpp"

namespace shuji {

bool ShujiKernel::is_transient_network_error(const std::string& err) {
    std::string lo = to_lower_ascii(err);
    const char* net_pats[] = {
        "econnreset", "etimedout", "econnrefused", "socket hang up",
        "network", "timeout", "10061", "12002", "stream disconnected"
    };
    for (const char* p : net_pats) {
        if (lo.find(p) != std::string::npos) return true;
    }
    return false;
}

void ShujiKernel::enqueue_flash_retry(const FlashRetryJob& job) {
    if (job.attempt >= 3) return;
    static constexpr int64_t kBackoffMin[3] = { 1, 3, 10 };
    FlashRetryJob next = job;
    next.next_try_ms = now_epoch_ms() + kBackoffMin[job.attempt] * 60 * 1000LL;
    std::lock_guard<std::mutex> lk(retry_mu_);
    if (retry_queue_.size() < 24) retry_queue_.push_back(std::move(next));
}

void ShujiKernel::tick_flash_retries() {
    std::vector<FlashRetryJob> due;
    int64_t now = now_epoch_ms();
    {
        std::lock_guard<std::mutex> lk(retry_mu_);
        for (auto it = retry_queue_.begin(); it != retry_queue_.end(); ) {
            if (it->next_try_ms <= now) {
                due.push_back(*it);
                it = retry_queue_.erase(it);
            } else {
                ++it;
            }
        }
    }
    for (const auto& j : due) {
        bool off = (j.platform == "Codex" && codex_disabled_.load());
        dispatch_to_seat_async(j.target_id, j.platform, j.session_id, j.repo_path,
                               j.seat_name, j.prompt, off, j.attempt + 1);
    }
}

Json ShujiKernel::handle_v12_rpc(const std::string& method, const Json& params) {
    if (method == "list_accounts") {
        Json out = Json::object();
        out["ok"] = true;
        out["accounts"] = accounts_.list_accounts_cached();
        return out;
    }
    if (method == "refresh_accounts") {
        refresh_slow_telemetry();
        return build_full_snapshot();
    }
    if (method == "snapshot_account") {
        std::vector<LiveEngineQuota> tel_copy;
        {
            std::lock_guard<std::mutex> lk(cache_mu_);
            tel_copy = last_probed_tel_;
        }
        Json r = accounts_.snapshot_or_add_account(params, tel_copy);
        if (!r.get_bool("ok")) {
            if (r.get_str("rule_id") == "CLAUDE_FIREWALL_BLOCK") guard_blocked_count_.fetch_add(1);
            return r;
        }
        accounts_.sync_and_list_accounts(tel_copy);
        Json snap = build_full_snapshot();
        snap["added_account"] = r.at_or_null("account");
        return snap;
    }
    if (method == "switch_account") {
        Json r = accounts_.switch_account(params.get_str("account_id"));
        if (!r.get_bool("ok")) return r;
        refresh_slow_telemetry();
        return build_full_snapshot();
    }
    if (method == "remove_account") {
        Json r = accounts_.remove_account(params.get_str("account_id"));
        std::vector<LiveEngineQuota> tel_copy;
        {
            std::lock_guard<std::mutex> lk(cache_mu_);
            tel_copy = last_probed_tel_;
        }
        accounts_.sync_and_list_accounts(tel_copy);
        Json snap = build_full_snapshot();
        snap["removed"] = r.get_bool("ok");
        return snap;
    }
    if (method == "get_kernel_settings") {
        Json out = accounts_.get_settings().to_json();
        out["ok"] = true;
        return out;
    }
    if (method == "update_kernel_settings") {
        Json r = accounts_.update_settings(params);
        if (!r.get_bool("ok")) {
            if (r.get_str("rule_id") == "CLAUDE_FIREWALL_BLOCK") guard_blocked_count_.fetch_add(1);
            return r;
        }
        if (params.contains("codex_plan_override") || params.contains("dsh_low_balance_cny") ||
            params.contains("director_name") || params.contains("director_email")) {
            refresh_slow_telemetry();
        }
        return build_full_snapshot();
    }
    if (method == "list_approvals") {
        Json out = Json::object();
        out["ok"] = true;
        out["pending_approvals"] = accounts_.list_pending_approvals();
        return out;
    }
    if (method == "enqueue_approval") {
        std::string tid = params.get_str("thread_id", "maint");
        Json sinfo = db_.get_seat_info(tid);
        std::string seat = params.get_str("seat_name", sinfo.get_str("name", tid));
        std::string plat = params.get_str("platform", sinfo.get_str("platform", "AGY"));
        GuardAskMatch m;
        std::string cmd = params.get_str("command_preview", params.get_str("command"));
        if (!params.get_str("rule_id").empty()) {
            m.matched = true;
            m.rule_id = params.get_str("rule_id");
            m.rule_label = params.get_str("rule_label", m.rule_id);
            m.action_title = params.get_str("action_title", GuardAskEvaluator::summarize_action("", cmd));
            m.command_preview = cmd;
        } else {
            m = GuardAskEvaluator::evaluate_command(cmd, params.get_str("action_title"), GuardAskSettings{});
            if (!m.matched) {
                m.matched = true;
                m.rule_id = "ASK_MANUAL_REVIEW";
                m.rule_label = "高危终端或文件操作人工确认";
                m.action_title = GuardAskEvaluator::summarize_action(params.get_str("action_title"), cmd);
                m.command_preview = cmd;
            }
        }
        accounts_.enqueue_approval(tid, seat, plat, m);
        return build_full_snapshot();
    }
    if (method == "resolve_approval") {
        std::string aid = params.get_str("approval_id");
        std::string dec = params.get_str("decision", "skip");
        std::string note = params.get_str("redirect_note");
        bool dry_run = params.get_bool("dry_run", false);
        PendingApprovalRecord rec;
        Json r = accounts_.resolve_approval(aid, dec, note, &rec);
        if (!r.get_bool("ok")) return r;

        // Bidirectional sync: if this card originated from Antigravity's PreToolUse hook,
        // drive Antigravity LS HandleCascadeUserInteraction directly so IDE unblocks immediately!
        Json host_sync(nullptr);
        if (!dry_run && rec.source == "hook" &&
            (rec.platform == "AGY" || rec.platform == "Antigravity") && !rec.session_id.empty()) {
            host_sync = LiveBridge::resolve_agy_waiting_approval(rec.session_id, dec == "allow_once");
        }

        if (dec == "allow_once") {
            Json paras = Json::array();
            paras.push_back("[GuardHook 风险确认放行] 已仅本次授权操作：" + rec.action_title);
            db_.append_message(rec.thread_id, "system", "枢机 GuardHook", "仅本次允许", false, "receipt", paras, Json::object());
            // Only dispatch text if the user typed a high-risk prompt in ShuJi's own composer;
            // NEVER echo raw shell scripts from PreToolUse hooks into Antigravity's message queue!
            if (rec.source == "composer" && !rec.command_preview.empty()) {
                Json sp = Json::object();
                sp["thread_id"] = rec.thread_id;
                sp["text"] = rec.command_preview;
                sp["bypass_ask"] = true;
                sp["dry_run"] = dry_run;
                return handle_send_message(sp);
            }
        } else if (dec == "deny_redirect") {
            guard_blocked_count_.fetch_add(1);
            if (!note.empty()) {
                Json sp = Json::object();
                sp["thread_id"] = rec.thread_id;
                sp["text"] = "【总监高危操作驳回与改派】禁止执行原高危命令（" + rec.action_title + "），请改为执行：" + note;
                sp["bypass_ask"] = true;
                sp["dry_run"] = dry_run;
                return handle_send_message(sp);
            } else {
                Json paras = Json::array();
                paras.push_back("[GuardHook 风险确认驳回] 总监已拒绝执行高危操作：" + rec.action_title);
                db_.append_message(rec.thread_id, "system", "枢机 GuardHook", "人工驳回", false, "receipt", paras, Json::object());
            }
        }
        Json snap = build_full_snapshot();
        if (host_sync.is_object()) snap["host_interaction_sync"] = std::move(host_sync);
        return snap;
    }
    if (method == "clear_demo_approvals") {
        accounts_.clear_demo_approvals();
        return build_full_snapshot();
    }
    if (method == "guard_check_ask") {
        const Json& hook_in = params.at_or_null("hook_input");
        auto kset = accounts_.get_settings();
        auto m = GuardAskEvaluator::evaluate_hook_payload(hook_in, kset.guard_ask);
        Json out = Json::object();
        out["ok"] = true;
        if (!m.matched || accounts_.is_preapproved_command(m.command_preview)) {
            out["ask_required"] = false;
            return out;
        }
        std::string cid = hook_in.get_str("conversationId", hook_in.get_str("conversation_id"));
        std::string tid = "maint";
        std::string sname = "执行专席";
        std::string plat = "AGY";
        auto bseats = db_.list_bound_seats();
        accounts_.reconcile_host_decided_approvals(bseats);
        for (const auto& s : bseats) {
            std::string p = s.get_str("primary_session_id", s.get_str("session_id"));
            std::string w = s.get_str("active_worker_session_id");
            if (!cid.empty() && (cid == p || cid == w)) {
                tid = s.get_str("id", tid);
                sname = s.get_str("name", sname);
                plat = s.get_str("platform", plat);
                break;
            }
        }
        if (cid.empty()) {
            for (const auto& s : bseats) {
                if (s.get_str("id") == tid) {
                    std::string w = s.get_str("active_worker_session_id");
                    cid = !w.empty() ? w : s.get_str("primary_session_id", s.get_str("session_id"));
                    break;
                }
            }
        }
        uint64_t init_bytes = ReviewTriageManager::probe_session_transcript_bytes(plat, cid);
        accounts_.enqueue_approval(tid, sname, plat, m, cid, "hook", init_bytes);
        out["ask_required"] = true;
        out["rule_id"] = m.rule_id;
        out["rule_label"] = m.rule_label;
        out["action_title"] = m.action_title;
        return out;
    }
    if (method == "triage_task") {
        Json tr = triage_.execute_triage_action(db_, params);
        if (!tr.get_bool("ok")) return tr;
        if (params.get_str("action") == "batch_archive_stale" ||
            params.get_str("action") == "approve_done" ||
            params.get_str("action") == "archive_dismiss" ||
            params.get_str("action") == "request_changes" ||
            params.get_str("action") == "reopen_review") {
            auto bseats = db_.list_bound_seats();
            Json bus = LiveBridge::read_collab_bus_snapshot(bseats);
            if (bus.at_or_null("tasks").is_array()) db_.sync_collab_tasks_to_dag(bus.at_or_null("tasks"));
        }
        if (tr.get_bool("dispatch_revision", false) && !params.get_bool("dry_run", false)) {
            Json sp = Json::object();
            sp["thread_id"] = tr.get_str("seat_id", "pm");
            sp["text"] = tr.get_str("revision_prompt");
            sp["bypass_ask"] = true;
            Json snap = handle_send_message(sp);
            snap["triage_result"] = tr;
            return snap;
        }
        Json snap = build_full_snapshot();
        snap["triage_result"] = tr;
        return snap;
    }

    Json err = Json::object();
    err["ok"] = false;
    err["error"] = "unknown v1.2 RPC";
    return err;
}

} // namespace shuji
