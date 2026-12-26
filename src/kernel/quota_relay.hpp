#pragma once
// Live 3-Vendor (AGY / Codex / DSH) 5H+7D Dual-Pool Telemetry Relay + Cooldown Circuit Breaker
// + Seat-Scoped ctx_vault Anchor + Real Git Worktree Isolation + Zero-Orphan Worker Session Relay (ShuJi v1.1.0)
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>
#include "../common/json.hpp"
#include "../common/win_util.hpp"
#include "db.hpp"
#include "gatekeeper.hpp"
#include "live_bridge.hpp"

namespace shuji {

class QuotaRelayEngine {
public:
    static std::vector<LiveEngineQuota> probe_live_engines(
        bool codex_disabled,
        const std::vector<std::string>& active_agy_cids = {},
        double* out_kv_hit = nullptr)
    {
        return LiveBridge::probe_all_engines(codex_disabled, active_agy_cids, out_kv_hit);
    }

    static Json list_ctx_vault_anchors() {
        return LiveBridge::read_ctx_vault_folds();
    }

    // checks BOTH 5H (<90%) AND 7D (<100%) AND cooldown_until_ms <= now_ms!
    static std::string select_failover_engine(
        const std::vector<std::string>& required_caps,
        const std::vector<std::string>& failover_order,
        const std::string& exhausted_engine,
        const std::vector<LiveEngineQuota>& telemetry)
    {
        bool needs_agy_only = false;
        for (const auto& c : required_caps) {
            if (c == "agy_sidepane_flow" || c == "image_gen_2d" || c == "ortho_2a2c30") needs_agy_only = true;
        }
        int64_t now = now_epoch_ms();
        auto is_healthy = [&](const LiveEngineQuota& t, bool require_online) -> bool {
            if (t.disabled) return false;
            if (require_online && !t.online) return false;
            if (t.quota_5h_pct >= 90 || t.quota_7d_pct >= 100) return false;
            if (t.cooldown_until_ms > now) return false;
            return true;
        };

        for (const auto& cand : failover_order) {
            if (cand == exhausted_engine) continue;
            if (needs_agy_only && cand != "AGY") continue;
            for (const auto& t : telemetry) {
                if (t.key == cand && is_healthy(t, true)) return cand;
            }
        }
        for (const auto& cand : failover_order) {
            if (cand == exhausted_engine) continue;
            if (needs_agy_only && cand != "AGY") continue;
            for (const auto& t : telemetry) {
                if (t.key == cand && is_healthy(t, false)) return cand;
            }
        }
        if (needs_agy_only) return "";
        for (const auto& t : telemetry) {
            if (t.key != exhausted_engine && is_healthy(t, false)) return t.key;
        }
        return "";
    }

    // Real headless Git Worktree isolation under %LOCALAPPDATA%\ShuJi\.cache\worktrees\<seat_id>
    static Json ensure_headless_worktree(const std::string& main_repo, const std::string& branch_name,
                                         const std::string& worktree_dir) {
        Json out = Json::object();
        if (main_repo.empty() || worktree_dir.empty()) {
            out["ok"] = false; out["error"] = "main_repo and worktree_dir required"; return out;
        }
        if (!Gatekeeper::is_git_worktree(main_repo)) {
            out["ok"] = false;
            out["is_git"] = false;
            out["error"] = "FOLDER_WORKSPACE_NO_GIT";
            out["worktree_dir"] = main_repo;
            return out;
        }
        if (std::filesystem::exists(utf8_to_wide(worktree_dir)) && Gatekeeper::is_git_worktree(worktree_dir)) {
            out["ok"] = true; out["reused"] = true; out["is_git"] = true; out["worktree_dir"] = worktree_dir;
            return out;
        }
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(utf8_to_wide(worktree_dir)).parent_path(), ec);
        std::wstring git = quote_arg_w(resolve_git_exe());
        run_headless_process(git + L" worktree prune", utf8_to_wide(main_repo), 8000, false);
        std::wstring cmd = git + L" worktree add -B \"" + utf8_to_wide(branch_name) + L"\" \"" + utf8_to_wide(worktree_dir) + L"\"";
        auto pr = run_headless_process(cmd, utf8_to_wide(main_repo), 25000, true);
        out["ok"] = (pr.exit_code == 0);
        out["is_git"] = true;
        out["reused"] = false;
        out["exit_code"] = pr.exit_code;
        out["output"] = pr.stdout_str;
        out["worktree_dir"] = (pr.exit_code == 0) ? worktree_dir : main_repo;
        return out;
    }

    // Dynamic seat, seat-filtered ctx_vault, real git worktree isolation, dual-session attach & mobile push!
    static Json trigger_in_thread_handoff(ShujiDb& db, const std::string& requested_seat_id,
                                          const std::string& requested_from_engine,
                                          const std::string& explicit_worktree_dir,
                                          const std::string& summary_md, bool spawn_real_worker = true) {
        std::string seat_id = requested_seat_id.empty() ? "core" : requested_seat_id;
        Json seat_info = db.get_seat_info(seat_id);
        std::string from_engine = requested_from_engine.empty()
            ? seat_info.get_str("platform", seat_info.get_str("short_eng", "Codex"))
            : requested_from_engine;

        auto tel = probe_live_engines(false);
        std::vector<std::string> caps;
        if (seat_info.at_or_null("capabilities").is_array()) {
            for (const auto& c : seat_info.at_or_null("capabilities").as_array()) caps.push_back(c.as_string());
        } else if (seat_id == "media") {
            caps = { "agy_sidepane_flow" };
        } else {
            caps = { "git_es5_write" };
        }
        std::vector<std::string> order;
        if (seat_info.at_or_null("failover").is_array()) {
            for (const auto& f : seat_info.at_or_null("failover").as_array()) order.push_back(f.as_string());
        } else {
            order = (seat_id == "media") ? std::vector<std::string>{ "AGY" }
                                         : std::vector<std::string>{ "AGY", "DSH", "Codex" };
        }

        std::string target = select_failover_engine(caps, order, from_engine, tel);
        if (target.empty()) {
            Json err = Json::object();
            err["ok"] = false;
            err["error"] = "NO_CAPABLE_FAILOVER_ENGINE";
            err["message"] = "能力与额度硬保护：当前席位所需能力无健康可用备选引擎（5H<90% 且 7D<100% 且未处于 429 冷却）。";
            return err;
        }

        std::string repo_dir = seat_info.get_str("repo_path");
        if (repo_dir.empty() || !std::filesystem::exists(utf8_to_wide(repo_dir))) {
            repo_dir = wide_to_utf8(resolve_dsh_root().wstring());
        }

        // Real Git Worktree isolation for Git code seats!
        std::string wt = explicit_worktree_dir;
        Json wt_info = Json::object();
        if (wt.empty()) {
            if (Gatekeeper::is_git_worktree(repo_dir)) {
                auto wt_path = resolve_dsh_root() / L".cache" / L"worktrees" / utf8_to_wide(seat_id);
                wt_info = ensure_headless_worktree(repo_dir, "shuji-relay-" + seat_id, wide_to_utf8(wt_path.wstring()));
                wt = wt_info.get_str("worktree_dir", repo_dir);
            } else {
                wt = repo_dir;
                wt_info["ok"] = true;
                wt_info["is_git"] = false;
                wt_info["workspace_kind"] = "folder";
                wt_info["worktree_dir"] = wt;
            }
        } else {
            wt_info = ensure_headless_worktree(repo_dir, "shuji-relay-" + seat_id, wt);
            if (!wt_info.get_bool("ok")) wt = explicit_worktree_dir;
        }

        std::string tree_hash = Gatekeeper::compute_git_tree_hash(wt, true);
        std::string sha = !tree_hash.empty()
            ? tree_hash.substr(0, std::min<size_t>(tree_hash.size(), 12))
            : sha256_hex((seat_id + ":" + wt).data(), seat_id.size() + wt.size()).substr(0, 12);

        // Strictly filter ctx_vault by current seat's primary_session_id / session_id (NEVER cross-pollinate art3d -> core!)
        std::string prim_sid = seat_info.get_str("primary_session_id", seat_info.get_str("session_id"));
        std::string short_prim = prim_sid.substr(0, std::min<size_t>(prim_sid.size(), 8));
        std::string vault_ref = "ctx_vault · 本席无历史折叠锚点（冷启动干净接力）";
        Json folds = list_ctx_vault_anchors();
        if (!short_prim.empty() && folds.is_array()) {
            for (auto it = folds.as_array().rbegin(); it != folds.as_array().rend(); ++it) {
                std::string f_full = it->get_str("full_cid");
                std::string f_short = it->get_str("cid");
                if ((!f_full.empty() && f_full == prim_sid) || (!f_short.empty() && f_short == short_prim)) {
                    vault_ref = "ctx_vault#" + f_short + " · " + it->get_str("step_range", "live");
                    break;
                }
            }
        }

        std::string final_summary = summary_md.empty()
            ? ("席位 `" + seat_id + "` (" + from_engine + " -> " + target + ") 触发潮汐接棒，已锁定隔离副本 `" + wt + "` 与指纹 `" + sha + "`。")
            : summary_md;

        Json ho = db.record_handoff(seat_id, seat_id, from_engine, target, wt, sha, vault_ref, final_summary);

        // Archive any previous active worker on this seat before attaching a new one (zero orphan leakage!)
        std::string old_worker = seat_info.get_str("active_worker_session_id");
        if (!old_worker.empty() && old_worker.find('-') != std::string::npos) {
            LiveBridge::archive_agy_conversation(old_worker);
        }

        Json spawn_res = Json::object();
        std::string worker_sid = "worker_" + target + "_" + std::to_string(now_epoch_ms());
        if (spawn_real_worker) {
            std::string worker_prompt =
                "[SHUJI_WORKER=1 · HandoffCard " + ho.get_str("handoff_id") + "]\n"
                "Seat: " + seat_id + " (" + from_engine + " -> " + target + ")\n"
                "Worktree: " + wt + " | TreeHash: " + sha + " | Anchor: " + vault_ref + "\n"
                "Task Summary: " + final_summary + "\n"
                "Read " + ho.get_str("md_path") + " and continue in this isolated worktree without modifying unrelated directories.";
            if (target == "AGY") {
                spawn_res = LiveBridge::spawn_agy_worker("ShuJi Worker · " + seat_id, seat_id, wt, worker_prompt);
                if (spawn_res.get_bool("ok") && !spawn_res.get_str("conversation_id").empty()) {
                    worker_sid = spawn_res.get_str("conversation_id");
                }
            } else if (target == "Codex") {
                spawn_res = LiveBridge::dispatch_codex_message("", wt, worker_prompt, true);
            } else if (target == "DSH") {
                spawn_res = LiveBridge::dispatch_dsh_message("", wt, "ShuJi Worker · " + seat_id, worker_prompt);
            }
        }

        int target_q = 0;
        for (const auto& t : tel) if (t.key == target) target_q = t.quota_5h_pct;
        db.attach_worker_session(seat_id, worker_sid, target + " 小时工 · 隔离续接", target_q);
        if (from_engine == "Codex") db.set_engine_off("Codex", true, false);

        Json ho_extra = Json::object();
        ho_extra["worktree"] = wt;
        ho_extra["sha"] = "TreeHash " + sha;
        ho_extra["vault"] = vault_ref;
        ho_extra["handoff_id"] = ho.get_str("handoff_id");
        ho_extra["worker_session"] = worker_sid;
        ho_extra["primary_session"] = prim_sid;
        ho_extra["worker_spawned"] = spawn_res.get_bool("ok", false);
        db.append_message(seat_id, "system", "枢机微内核", "", true, "handoff", Json::array(), ho_extra);

        // Push encrypted tidal_handoff event to :18792 mobile queue!
        db.enqueue_mobile_push("tidal_handoff",
            "潮汐接棒 · " + seat_id + " (" + from_engine + " → " + target + ")",
            final_summary, ho_extra);

        Json res = Json::object();
        res["ok"] = true;
        res["seat_id"] = seat_id;
        res["from_engine"] = from_engine;
        res["to_engine"] = target;
        res["handoff_id"] = ho.get_str("handoff_id");
        res["md_path"] = ho.get_str("md_path");
        res["worktree"] = wt;
        res["worktree_info"] = std::move(wt_info);
        res["tree_hash"] = sha;
        res["vault_ref"] = vault_ref;
        res["primary_session_id"] = prim_sid;
        res["worker_session"] = worker_sid;
        res["spawn_result"] = std::move(spawn_res);
        return res;
    }
};

} // namespace shuji
