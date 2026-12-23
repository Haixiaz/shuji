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
    if (accounts_.get_settings().tide_companion_enabled) ensure_tide_companion_alive();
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

void ShujiKernel::dispatch_to_seat_async(
    const std::string& target_id, const std::string& plat,
    const std::string& sid, const std::string& repo,
    const std::string& sname, const std::string& prompt,
    bool is_codex_off, int retry_attempt)
{
    std::thread([this, target_id, plat, sid, repo, sname, prompt, is_codex_off, retry_attempt]() {
        Json dr = Json::object();
        if (is_codex_off) {
            dr["ok"] = false;
            dr["error"] = "Codex 已熔断或暂停派单（5H/7D 触顶或 429 冷却中），请点击接棒交由备选引擎隔离续接";
        } else if (sid.empty()) {
            dr["ok"] = false;
            dr["error"] = "该席位尚未绑定真实本地会话 ID（可在左栏星脉接入真实对话）";
        } else if (plat == "AGY") {
            dr = LiveBridge::dispatch_agy_message(sid, prompt);
        } else if (plat == "Codex") {
            dr = LiveBridge::dispatch_codex_message(sid, repo, prompt, false);
        } else if (plat == "DSH") {
            dr = LiveBridge::dispatch_dsh_message(sid, repo, sname, prompt);
        }

        Json rp = Json::array();
        std::string short_sid = sid.substr(0, std::min<size_t>(sid.size(), 10));
        if (dr.get_bool("ok")) {
            std::string pfull = platform_full_name(plat);
            std::string tag = pfull + " · 实机投递成功";
            std::string msg = "已真实投递至 " + pfull + " 会话 `" + short_sid + "`";
            if (retry_attempt > 0) msg += "（网络闪断自动免扣轮重连成功）";
            if (dr.get_bool("kv_config_cloned")) msg += "（保持 KV 前缀缓存）";
            rp.push_back(msg);
            db_.append_message(target_id, "system", "枢机桥接回执", tag, false, "receipt", rp, dr);
        } else {
            std::string err_txt = dr.get_str("error", "目标端未就绪");
            // Check CLI 429 / usage limit cooldown
            Json rl = LiveBridge::record_cli_rate_limit_text(plat, err_txt);
            if (rl.get_bool("tripped", false)) {
                if (plat == "Codex") codex_disabled_.store(true);
                db_.set_engine_off(plat, true);
            } else if (retry_attempt < 3 && is_transient_network_error(err_txt)) {
                static constexpr int kMins[3] = { 1, 3, 10 };
                enqueue_flash_retry({ target_id, plat, sid, repo, sname, prompt, retry_attempt, 0 });
                err_txt += "（已转入原工作区免扣轮闪断重试队列：+" + std::to_string(kMins[retry_attempt]) + " min）";
            }
            rp.push_back("投递未完成（" + platform_full_name(plat) + " / " + short_sid + "）：" + err_txt);
            db_.append_message(target_id, "system", "枢机桥接回执", platform_full_name(plat) + " · 投递受阻", false, "receipt", rp, dr);
        }
    }).detach();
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
        return build_full_snapshot();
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
    db_.append_message(tid, "user", accounts_.get_settings().director_name, exec_mode == "Auto" ? "" : ("模式 · " + exec_mode), false, "text", paras, user_extra);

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

    for (const auto& target_id : targets) {
        Json sinfo = db_.get_seat_info(target_id);
        if (!sinfo.get_bool("ok")) continue;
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

    Json snap = build_full_snapshot();
    snap["exec_mode"] = exec_mode;
    snap["dispatched_targets"] = static_cast<int>(targets.size());
    return snap;
}

void ShujiKernel::refresh_plugins_cache() {
    Json p = LiveBridge::list_local_plugins();
    std::lock_guard<std::mutex> lk(cache_mu_);
    cached_plugins_ = std::move(p);
}

void ShujiKernel::refresh_slow_telemetry() {
    auto kset = accounts_.get_settings();
    if (kset.tide_companion_enabled) ensure_tide_companion_alive();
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
    auto tel = QuotaRelayEngine::probe_live_engines(codex_disabled_.load(), agy_cids, &kv);

    Json t_arr = Json::array();
    int64_t now = now_epoch_ms();
    for (const auto& t : tel) {
        // Vendor-adaptive circuit breaker: AGY/Plus checks 5H+7D; Codex Pro checks 7D; DSH checks balance_cny<=0!
        bool exhausted = (t.cooldown_until_ms > now) ||
                         (t.has_5h && t.quota_5h_pct >= 100) ||
                         (t.has_7d && t.quota_7d_pct >= 100) ||
                         (t.has_balance && t.balance_cny <= 0.0 && t.today_used_cny > 0.0);
        if (t.key == "Codex" && exhausted) {
            codex_disabled_.store(true);
            db_.set_engine_off("Codex", true);
        }
        db_.update_engine_live_stats(t.key, t.quota_5h_pct, t.quota_7d_pct, t.online && !t.disabled && !exhausted, t.kv_hit_pct);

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
        o["online"] = t.online && !t.disabled && !exhausted;
        o["disabled"] = t.disabled || exhausted;
        o["credits_prompt"] = t.credits_prompt;
        o["credits_flow"] = t.credits_flow;
        o["kv_hit_pct"] = t.kv_hit_pct;
        o["cooldown_until_ms"] = t.cooldown_until_ms;
        o["burn_rate_5h_pct_hr"] = t.burn_rate_5h_pct_hr;
        o["burn_rate_7d_pct_hr"] = t.burn_rate_7d_pct_hr;
        o["est_exhaust_min"] = t.est_exhaust_min;
        o["probe_ts_ms"] = t.probe_ts_ms;
        o["freshness"] = t.freshness;
        o["detail"] = t.detail;
        t_arr.push_back(std::move(o));

        bool relay_warn = (!t.disabled) && (
            (t.has_5h && t.quota_5h_pct >= kset.relay_5h_pct) ||
            (t.has_7d && t.quota_7d_pct >= kset.relay_7d_pct) ||
            (t.has_balance && t.balance_cny > 0.0 && t.balance_cny < kset.dsh_low_balance_cny));
        if (relay_warn) {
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

    std::lock_guard<std::mutex> lk(cache_mu_);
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

void ShujiKernel::sync_single_seat(const std::string& sid_key, const std::string& sname,
                                   const std::string& plat, const std::string& sess,
                                   bool is_worker_relay, Json* out_exec_steps) {
    if (sess.empty() || (plat != "AGY" && plat != "Codex" && plat != "DSH")) return;
    Json live = LiveBridge::read_live_session_state(plat, sess, 32);
    if (!live.get_bool("ok")) return;

    const auto& msgs = live.at_or_null("messages");
    if (msgs.is_array() && !msgs.as_array().empty()) {
        for (const auto& m : msgs.as_array()) {
            std::string ext_key = m.get_str("external_key");
            std::string role = m.get_str("role", "agent");
            std::string txt = m.get_str("text");
            if (ext_key.empty() || txt.empty()) continue;
            Json paras = Json::array();
            paras.push_back(txt);
            Json ex = m.at_or_null("extra");
            if (!ex.is_object()) ex = Json::object();
            std::string author = (role == "user") ? accounts_.get_settings().director_name
                : (is_worker_relay ? (sname + " · 小时工续接") : (sname.empty() ? sid_key : sname));
            std::string mdl = m.get_str("model");
            if (GuardHook::is_claude_token(mdl)) mdl = "Antigravity";
            std::string pfull = platform_full_name(plat);
            std::string etag = (role == "user") ? ""
                : ((mdl.empty() || mdl == plat || mdl == pfull) ? (pfull + (is_worker_relay ? " · 潮汐小时工" : " · 实时同步")) : (pfull + " · " + mdl));
            db_.append_message_if_new(ext_key, sid_key, role, author, etag, is_worker_relay, "text",
                                      paras, ex, m.get_str("ts_label"), m.get_int("created_ms", 0));
        }
        db_.purge_demo_stubs_if_synced(sid_key);
    }

    if (out_exec_steps) {
        const auto& steps = live.at_or_null("steps");
        std::string focus = live.get_str("focus");
        if ((steps.is_array() && !steps.as_array().empty()) || !focus.empty()) {
            Json es = Json::object();
            es["thread_id"] = sid_key;
            es["platform"] = plat;
            es["session_id"] = sess;
            es["steps"] = steps;
            es["focus"] = focus;
            es["running"] = live.get_bool("running", false);
            es["started_ms"] = live.get_int("started_ms", 0);
            es["kv_hit_pct"] = live.get_double("kv_hit_pct", 0.0);
            (*out_exec_steps)[sid_key] = std::move(es);
        }
    }
}

void ShujiKernel::refresh_fast_sessions() {
    auto seats = db_.list_bound_seats();
    accounts_.reconcile_host_decided_approvals(seats);
    Json exec_steps = Json::object();

    for (const auto& s : seats) {
        std::string id = s.get_str("id");
        std::string name = s.get_str("name", id);
        std::string plat = s.get_str("platform", "AGY");
        std::string prim = s.get_str("primary_session_id", s.get_str("session_id"));
        std::string worker = s.get_str("active_worker_session_id");
        sync_single_seat(id, name, plat, prim, false, &exec_steps);
        if (!worker.empty() && worker != prim) {
            std::string wplat = (worker.find('-') != std::string::npos) ? "AGY" : plat;
            sync_single_seat(id, name, wplat, worker, true, &exec_steps);
        }
    }

    std::lock_guard<std::mutex> lk(cache_mu_);
    cached_exec_steps_ = std::move(exec_steps);
}

Json ShujiKernel::build_full_snapshot() {
    auto bseats = db_.list_bound_seats();
    accounts_.reconcile_host_decided_approvals(bseats);
    Json snap = db_.get_full_snapshot();
    snap["dag"] = triage_.enrich_dag_and_reviews(snap.at_or_null("dag"), snap.at_or_null("seats"), now_epoch_ms());
    snap["recent_resolved_tasks"] = triage_.read_recent_resolved_tasks(bseats, 10);
    {
        std::lock_guard<std::mutex> lk(cache_mu_);
        snap["telemetry"] = cached_telemetry_.is_array() ? cached_telemetry_ : Json::array();
        snap["codex_disabled"] = codex_disabled_.load();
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

    snap["conpty_streams"] = ConPtyHub::instance().snapshot_json(8, 40);
    snap["pending_events"] = db_.poll_mobile_pushes(0).at_or_null("events");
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
    return snap;
}

} // namespace shuji
