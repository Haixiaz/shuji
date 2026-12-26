#include "shujid_kernel.hpp"
#include <cstdio>

namespace shuji {

bool ShujiKernel::init() {
    auto db_path = resolve_state_dir() / L"shuji.db";
    std::string err;
    if (!db_.open(db_path, &err)) {
        std::fprintf(stderr, "[shujid] Failed to open %s: %s\n",
                     wide_to_utf8(db_path.wstring()).c_str(), err.c_str());
        return false;
    }
    accounts_.init(resolve_state_dir());
    triage_.init(resolve_state_dir());
    bool manual_cdx_off = db_.is_engine_manually_off("Codex");
    codex_manual_disabled_.store(manual_cdx_off);
    codex_auto_disabled_.store(db_.is_engine_auto_off("Codex"));
    codex_disabled_.store(manual_cdx_off || codex_auto_disabled_.load());
    if (!WorkspaceIsolation::is_active()) {
        if (accounts_.get_settings().tide_companion_enabled) ensure_tide_companion_alive();
        else stop_tide_companion_window();
    }
    refresh_slow_telemetry();
    refresh_fast_sessions();
    return true;
}

void ShujiKernel::start_background() {
    bg_stop_.store(false);
    th_slow_ = std::thread([this]() {
        while (!bg_stop_.load()) {
            for (int i = 0; i < 150 && !bg_stop_.load(); ++i) Sleep(100);
            if (!bg_stop_.load()) refresh_slow_telemetry();
        }
    });
    th_fast_ = std::thread([this]() {
        while (!bg_stop_.load()) {
            for (int i = 0; i < 40 && !bg_stop_.load(); ++i) Sleep(100);
            if (!bg_stop_.load()) {
                refresh_fast_sessions();
                tick_flash_retries();
            }
        }
    });
}

void ShujiKernel::stop_background() {
    bg_stop_.store(true);
    if (th_slow_.joinable()) th_slow_.join();
    if (th_fast_.joinable()) th_fast_.join();
}

Json ShujiKernel::handle_send_message(const Json& params) {
    std::string tid = params.get_str("thread_id", "core");
    std::string text = params.get_str("text");
    std::string exec_mode = params.get_str("exec_mode", "Auto");
    bool dry_run = params.get_bool("dry_run", false);
    Json annots = params.at_or_null("annotations");

    std::string full_prompt;
    Json paras = Json::array();
    if (annots.is_array() && !annots.as_array().empty()) {
        std::string joined;
        for (const auto& a : annots.as_array()) {
            if (!joined.empty()) joined += "\n";
            std::string af = a.get_str("file");
            if (!af.empty()) joined += "[" + af + "] ";
            joined += "L" + std::to_string(a.get_int("ln")) + " 批注：" + a.get_str("text");
        }
        paras.push_back(joined);
        full_prompt += joined + "\n";
    }
    if (!text.empty()) {
        paras.push_back(text);
        full_prompt += text;
    }
    if (full_prompt.empty()) return build_full_snapshot();

    auto gv = GuardHook::check_command(full_prompt);
    if (!gv.allowed) {
        guard_blocked_count_.fetch_add(1);
        Json bp = Json::array();
        bp.push_back("[GuardHook " + gv.rule_id + "] 已拦截高危指令：" + gv.reason);
        db_.append_message(tid, "system", "内核守卫", gv.rule_id, false, "text", bp, Json::object());
        Json snap = build_full_snapshot();
        snap["guard_blocked"] = true;
        snap["rule_id"] = gv.rule_id;
        snap["error_code"] = gv.rule_id;
        snap["error"] = "[GuardHook " + gv.rule_id + "] " + gv.reason;
        return snap;
    }
    if (!params.get_bool("bypass_ask", false)) {
        auto ask_m = GuardAskEvaluator::evaluate_command(full_prompt, "", accounts_.get_settings().guard_ask);
        if (ask_m.matched && !accounts_.is_preapproved_command(full_prompt)) {
            Json sinfo = db_.get_seat_info(tid);
            accounts_.enqueue_approval(tid, sinfo.get_str("name", tid), sinfo.get_str("platform", "AGY"), ask_m, "", "composer");
            Json snap = build_full_snapshot();
            snap["approval_required"] = true;
            return snap;
        }
    }

    Json user_extra = Json::object();
    user_extra["exec_mode"] = exec_mode;
    std::string uauth = WorkspaceIsolation::is_privacy_mask_enabled() ? std::string("Studio Lead") : accounts_.get_settings().director_name;
    db_.append_message(tid, "user", uauth, exec_mode == "Auto" ? "" : ("模式 · " + exec_mode), false, "text", paras, user_extra);

    std::string dispatch_prompt = full_prompt;
    if (exec_mode == "Plan") {
        dispatch_prompt = "[枢机执行模式: Plan · 仅输出结构化方案与风险核查，未经总监拍板严禁写盘或改代码]\n" + full_prompt;
    } else if (exec_mode == "Review") {
        dispatch_prompt = "[枢机执行模式: Review · 只读审计模式，仅输出缺陷行号与修复建议，严禁写盘或提交]\n" + full_prompt;
    }

    // Dynamic @ fan-out from ANY thread across ALL bound seats!
    std::vector<std::string> targets;
    std::set<std::string> seen_targets;
    auto push_target = [&](const std::string& id) {
        if (!id.empty() && !seen_targets.count(id)) {
            seen_targets.insert(id);
            targets.push_back(id);
        }
    };
    push_target(tid);

    const std::pair<const char*, const char*> aliases[] = {
        { "@主控", "pm" }, { "@引擎", "core" }, { "@前端", "frontend" },
        { "@2D", "art2d" }, { "@3D", "art3d" }, { "@自媒体", "media" }, { "@维护", "maint" }
    };
    for (const auto& [tag, sid_alias] : aliases) {
        if (full_prompt.find(tag) != std::string::npos) push_target(sid_alias);
    }
    for (const auto& bs : db_.list_bound_seats()) {
        std::string bid = bs.get_str("id");
        std::string bname = bs.get_str("name");
        if (!bid.empty() && full_prompt.find("@" + bid) != std::string::npos) push_target(bid);
        if (!bname.empty() && full_prompt.find("@" + bname) != std::string::npos) push_target(bid);
    }

    if (dry_run) {
        Json snap = build_full_snapshot();
        Json fan = Json::array();
        for (const auto& t : targets) fan.push_back(t);
        snap["dispatch_mode"] = "dry_run";
        snap["exec_mode"] = exec_mode;
        snap["dispatch_prompt"] = dispatch_prompt;
        snap["fanout_targets"] = std::move(fan);
        return snap;
    }

    auto kset_send = accounts_.get_settings();
    bool want_queue = (kset_send.queue_mode == "queue");
    bool force_busy_test = params.get_bool("force_seat_busy", false);
    int queued_total = 0;

    for (const auto& target_id : targets) {
        Json sinfo = db_.get_seat_info(target_id);
        if (!sinfo.get_bool("ok")) continue;
        if (want_queue && (force_busy_test || is_seat_running(target_id))) {
            db_.enqueue_queued_message(target_id, dispatch_prompt, exec_mode);
            ++queued_total;
            Json qp = Json::array();
            qp.push_back("目标席位正在执行中，已按排队策略存入队列，空闲后自动派发。");
            db_.append_message(target_id, "system", "枢机队列", "排队待发", false, "receipt", qp, Json::object());
            continue;
        }
        std::string plat = sinfo.get_str("platform", "AGY");
        std::string active_worker = sinfo.get_str("active_worker_session_id");
        std::string sid = !active_worker.empty() ? active_worker : sinfo.get_str("session_id");
        if (!active_worker.empty() && active_worker.find('-') != std::string::npos) plat = "AGY";
        std::string repo = sinfo.get_str("repo_path");
        std::string sname = sinfo.get_str("name", target_id);
        auto plat_v = GuardHook::check_claude_wall("seat_dispatch", plat + " " + sinfo.get_str("engine"));
        if (!plat_v.allowed || (plat != "AGY" && plat != "Codex" && plat != "DSH")) {
            guard_blocked_count_.fetch_add(1);
            continue;
        }
        bool is_codex_off = (plat == "Codex" && codex_disabled_.load());
        dispatch_to_seat_async(target_id, plat, sid, repo, sname, dispatch_prompt, is_codex_off, 0);
    }

    bump_revision();
    Json snap = build_full_snapshot();
    snap["exec_mode"] = exec_mode;
    snap["dispatched_targets"] = static_cast<int>(targets.size()) - queued_total;
    snap["queued"] = (queued_total > 0);
    snap["queued_count"] = queued_total;
    return snap;
}

void ShujiKernel::refresh_plugins_cache() {
    Json p = LiveBridge::list_local_plugins();
    std::lock_guard<std::mutex> lk(cache_mu_);
    cached_plugins_ = std::move(p);
}

void ShujiKernel::refresh_slow_telemetry() {
    auto kset = accounts_.get_settings();
    if (!WorkspaceIsolation::is_active()) {
        if (kset.tide_companion_enabled) ensure_tide_companion_alive();
        else stop_tide_companion_window();
    }
    auto bound_seats = db_.list_bound_seats();
    std::vector<std::string> agy_cids;
    for (const auto& s : bound_seats) {
        if (s.get_str("platform") == "AGY") {
            std::string p = s.get_str("primary_session_id", s.get_str("session_id"));
            if (!p.empty()) agy_cids.push_back(p);
            std::string w = s.get_str("active_worker_session_id");
            if (!w.empty()) agy_cids.push_back(w);
        }
    }

    double kv = 0.0;
    auto tel = QuotaRelayEngine::probe_live_engines(codex_manual_disabled_.load(), agy_cids, &kv);

    Json t_arr = Json::array();
    int64_t now = now_epoch_ms();
    for (const auto& t : tel) {
        // Vendor-adaptive circuit breaker: distinguish auto-exhaustion vs explicit manual set_engine_off
        bool manual_off = (t.key == "Codex") ? codex_manual_disabled_.load() : db_.is_engine_manually_off(t.key);
        bool exhausted = (t.cooldown_until_ms > now) ||
                         (t.has_5h && t.quota_5h_pct >= 100) ||
                         (t.has_7d && t.quota_7d_pct >= 100) ||
                         (t.has_balance && t.balance_cny <= 0.0 && t.today_used_cny > 0.0);
        bool has_quota_rem = (!t.has_7d || t.rem_7d_pct > 0) &&
                             (!t.has_5h || t.rem_5h_pct > 0) &&
                             (!t.has_balance || t.balance_cny > 0.0 || t.today_used_cny <= 0.0);
        if (t.key == "Codex") {
            if (exhausted) {
                codex_auto_disabled_.store(true);
                codex_disabled_.store(true);
                db_.set_engine_off("Codex", true, false);
            } else if (!manual_off && has_quota_rem) {
                bool was_auto = codex_auto_disabled_.exchange(false);
                codex_disabled_.store(false);
                if (was_auto || db_.is_engine_auto_off("Codex")) db_.set_engine_off("Codex", false, false);
            } else {
                codex_disabled_.store(manual_off);
            }
        }
        bool eff_disabled = manual_off || exhausted;
        bool eff_online = t.online && !eff_disabled;
        db_.update_engine_live_stats(t.key, t.quota_5h_pct, t.quota_7d_pct, eff_online, t.kv_hit_pct, exhausted);

        Json o = Json::object();
        o["key"] = t.key;
        o["quota_mode"] = t.quota_mode;
        o["plan_tier"] = t.plan_tier;
        o["account_name"] = t.account_name;
        o["account_email"] = t.account_email;
        o["has_5h"] = t.has_5h;
        o["has_7d"] = t.has_7d;
        o["has_balance"] = t.has_balance;
        o["quota_5h_pct"] = t.quota_5h_pct;
        o["quota_7d_pct"] = t.quota_7d_pct;
        o["rem_5h_pct"] = t.rem_5h_pct;
        o["rem_7d_pct"] = t.rem_7d_pct;
        o["reset_5h_ms"] = t.reset_5h_ms;
        o["reset_7d_ms"] = t.reset_7d_ms;
        o["pacing_7d_fast"] = t.pacing_7d_fast;
        o["balance_cny"] = t.balance_cny;
        o["today_used_cny"] = t.today_used_cny;
        o["low_balance_warn_cny"] = t.low_balance_warn_cny;
        o["online"] = eff_online;
        o["disabled"] = eff_disabled;
        o["manual_disabled"] = manual_off;
        o["auto_disabled"] = exhausted;
        o["credits_prompt"] = t.credits_prompt;
        o["credits_flow"] = t.credits_flow;
        o["kv_hit_pct"] = t.kv_hit_pct;
        o["cooldown_until_ms"] = t.cooldown_until_ms;
        o["burn_rate_5h_pct_hr"] = t.burn_rate_5h_pct_hr;
        o["burn_rate_7d_pct_hr"] = t.burn_rate_7d_pct_hr;
        o["burn_rate_5h_est"] = t.burn_rate_5h_est;
        o["burn_rate_7d_est"] = t.burn_rate_7d_est;
        o["est_exhaust_min"] = t.est_exhaust_min;
        o["probe_ts_ms"] = t.probe_ts_ms;
        o["freshness"] = t.freshness;
        o["detail"] = t.detail;
        t_arr.push_back(std::move(o));

        bool relay_warn = (!t.disabled) && (
            (t.has_5h && t.quota_5h_pct >= kset.relay_5h_pct) ||
            (t.has_7d && t.quota_7d_pct >= kset.relay_7d_pct) ||
            (t.has_balance && t.balance_cny > 0.0 && t.balance_cny < kset.dsh_low_balance_cny));
        if (relay_warn && !WorkspaceIsolation::is_active()) {
            int64_t last_ho = last_auto_handoff_ms_[t.key];
            if (now - last_ho > 15 * 60 * 1000LL) {
                last_auto_handoff_ms_[t.key] = now;
                std::string seat = (t.key == "Codex") ? "core" : (t.key == "DSH" ? "frontend" : "pm");
                if (exhausted) {
                    QuotaRelayEngine::trigger_in_thread_handoff(
                        db_, seat, t.key, "",
                        t.key + " 水位触顶 (" + t.detail + ")，微内核自动触发潮汐隔离接棒。", false);
                } else {
                    db_.record_handoff(seat, seat, t.key, "standby", "", "", "ctx_vault · 预警锚点",
                        t.key + " 水位预警 (" + t.detail + ")。");
                }
            }
        }
    }
    accounts_.sync_and_list_accounts(tel);

    // Sync full collab-bus snapshot (tasks + VD-* + locks)
    Json bus = LiveBridge::read_collab_bus_snapshot(bound_seats);
    if (bus.at_or_null("tasks").is_array()) {
        db_.sync_collab_tasks_to_dag(bus.at_or_null("tasks"));
    }
    const Json& vds = bus.at_or_null("visual_deliverables");
    if (vds.is_array()) {
        std::lock_guard<std::mutex> lk(cache_mu_);
        for (const auto& vd : vds.as_array()) {
            std::string vid = vd.get_str("id");
            std::string vst = to_lower_ascii(vd.get_str("status"));
            if (!vid.empty() && (vst == "review" || vst == "pending") && !pushed_vd_ids_.count(vid)) {
                pushed_vd_ids_.insert(vid);
                db_.enqueue_mobile_push("vd_review", "星鉴审图单 · " + vid, vd.get_str("title", vid), vd);
            }
        }
    }

    // Refresh Git Repo Diffs AND Non-Git Folder Workspaces across bound seats (zero git fatal!)
    Json diffs = Json::object();
    for (const auto& s : bound_seats) {
        std::string sid = s.get_str("id");
        std::string rpath = s.get_str("repo_path");
        if (sid.empty() || rpath.empty()) continue;
        Json d = LiveBridge::read_repo_diff(rpath, 400);
        if (!d.get_bool("ok")) continue;
        if (d.get_bool("is_git", false)) {
            std::string vref = "HEAD " + d.get_str("head") + " · TreeHash " + d.get_str("tree_hash")
                             + (d.get_int("dirty_files") > 0 ? (" · " + std::to_string(d.get_int("dirty_files")) + " 处未提交") : " · 干净");
            db_.update_thread_vault_ref(sid, vref);
            diffs[sid] = std::move(d);
        } else {
            db_.update_thread_vault_ref(sid, d.get_str("folder_summary", "Folder Workspace"));
        }
    }

    Json vault = LiveBridge::read_ctx_vault_folds();
    Json cues = LiveBridge::read_timeline_review_cues();
    Json plugs = LiveBridge::list_local_plugins();
    Json media = LiveBridge::list_workspace_media(48);

    std::string slow_sig = t_arr.dump() + "|" + std::to_string(diffs.as_object().size()) + "|" +
                           std::to_string(bus.at_or_null("tasks").as_array().size()) + "|" +
                           std::to_string(bus.at_or_null("visual_deliverables").as_array().size());
    std::string slow_hash = sha256_hex(slow_sig.data(), slow_sig.size());
    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(cache_mu_);
        changed = (slow_hash != cached_slow_hash_);
        cached_slow_hash_ = std::move(slow_hash);
        last_probed_tel_ = std::move(tel);
        cached_telemetry_ = std::move(t_arr);
        cached_kv_hit_ = kv;
        cached_live_diffs_ = std::move(diffs);
        cached_ctx_vault_ = std::move(vault);
        cached_timeline_cues_ = std::move(cues);
        cached_plugins_ = std::move(plugs);
        cached_media_ = std::move(media);
        cached_visual_deliverables_ = bus.at_or_null("visual_deliverables");
        cached_file_locks_ = bus.at_or_null("file_locks");
    }
    if (changed) bump_revision();
}

void ShujiKernel::refresh_fast_sessions() {
    auto seats = db_.list_bound_seats();
    int synced_appr = accounts_.reconcile_host_decided_approvals(seats);
    Json exec_steps = Json::object();
    bool any_new = (synced_appr > 0);

    for (const auto& s : seats) {
        std::string id = s.get_str("id");
        std::string name = s.get_str("name", id);
        std::string plat = s.get_str("platform", "AGY");
        std::string prim = s.get_str("primary_session_id", s.get_str("session_id"));
        std::string worker = s.get_str("active_worker_session_id");
        if (sync_single_seat(id, name, plat, prim, false, &exec_steps)) any_new = true;
        if (!worker.empty() && worker != prim) {
            std::string wplat = (worker.find('-') != std::string::npos) ? "AGY" : plat;
            if (sync_single_seat(id, name, wplat, worker, true, &exec_steps)) any_new = true;
        }
    }

    std::string es_dump = exec_steps.dump();
    std::string es_hash = sha256_hex(es_dump.data(), es_dump.size());
    bool es_changed = false;
    {
        std::lock_guard<std::mutex> lk(cache_mu_);
        es_changed = (es_hash != cached_fast_hash_);
        cached_fast_hash_ = std::move(es_hash);
        cached_exec_steps_ = std::move(exec_steps);
    }
    if (any_new || es_changed) bump_revision();
    flush_queued_messages_for_idle_seats();
}

Json ShujiKernel::build_full_snapshot(int64_t since_revision, bool include_full) {
    int64_t cur_rev = snapshot_revision_.load();
    if (since_revision > 0 && since_revision == cur_rev && !include_full) {
        Json tiny = Json::object();
        tiny["ok"] = true;
        tiny["unchanged"] = true;
        tiny["revision"] = cur_rev;
        tiny["version"] = kShujiVersion;
        tiny["ts_ms"] = now_epoch_ms();
        tiny["pending_approvals_count"] = static_cast<int>(accounts_.list_pending_approvals().as_array().size());
        return tiny;
    }

    auto bseats = db_.list_bound_seats();
    accounts_.reconcile_host_decided_approvals(bseats);
    Json snap = db_.get_full_snapshot(include_full ? 36 : 18, !include_full);
    snap["revision"] = cur_rev;
    snap["dag"] = triage_.enrich_dag_and_reviews(snap.at_or_null("dag"), snap.at_or_null("seats"), now_epoch_ms());
    snap["recent_resolved_tasks"] = triage_.read_recent_resolved_tasks(bseats, 10);
    {
        std::lock_guard<std::mutex> lk(cache_mu_);
        snap["telemetry"] = cached_telemetry_.is_array() ? cached_telemetry_ : Json::array();
        snap["codex_disabled"] = codex_disabled_.load();
        snap["codex_manual_disabled"] = codex_manual_disabled_.load();
        snap["codex_auto_disabled"] = codex_auto_disabled_.load();
        snap["ctx_vault"] = cached_ctx_vault_.is_array() ? cached_ctx_vault_ : Json::array();
        snap["live_diffs"] = cached_live_diffs_.is_object() ? cached_live_diffs_ : Json::object();
        snap["shot_cues"] = cached_timeline_cues_.is_object() ? cached_timeline_cues_ : Json::object();
        snap["plugins"] = cached_plugins_.is_array() ? cached_plugins_ : Json::array();
        snap["workspace_media"] = cached_media_.is_array() ? cached_media_ : Json::array();
        snap["execution_steps"] = cached_exec_steps_.is_object() ? cached_exec_steps_ : Json::object();
        snap["visual_deliverables"] = cached_visual_deliverables_.is_array() ? cached_visual_deliverables_ : Json::array();
        snap["file_locks"] = cached_file_locks_.is_array() ? cached_file_locks_ : Json::array();

        Json gs = Json::object();
        gs["blocked_count"] = guard_blocked_count_.load();
        gs["kv_hit_pct"] = cached_kv_hit_;
        gs["d406_armed"] = true;
        gs["pre_tool_use_armed"] = true;
        gs["claude_wall_armed"] = true;
        gs["spend_lock_count"] = static_cast<int>(snap.at_or_null("spend_locks").as_array().size());
        snap["guard_stats"] = std::move(gs);
    }

    snap["conpty_streams"] = ConPtyHub::instance().snapshot_json(6, 20);
    snap["pending_events"] = db_.poll_mobile_pushes(0).at_or_null("events");
    snap["queued_messages"] = db_.list_queued_messages();
    snap["accounts"] = accounts_.list_accounts_cached();
    snap["pending_approvals"] = accounts_.list_pending_approvals();
    snap["kernel_settings"] = accounts_.get_settings().to_json();

    int e2ee_port = 18792;
    std::string port_ov = get_env_utf8(L"SHUJI_E2EE_PORT_OVERRIDE");
    if (!port_ov.empty()) {
        try { e2ee_port = std::stoi(port_ov); } catch (...) { e2ee_port = 18792; }
    }
    Json e2 = Json::object();
    e2["port"] = e2ee_port;
    e2["devices"] = E2eeDeviceStore::list_public_devices();
    snap["e2ee"] = std::move(e2);
    WorkspaceIsolation::filter_isolated_snapshot(snap);
    WorkspaceIsolation::apply_privacy_mask_to_snapshot(snap);
    trim_snapshot_budget(snap, include_full);
    return snap;
}

} // namespace shuji
