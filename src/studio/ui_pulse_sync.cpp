// ShuJi v1.3.0 Studio State Snapshot Sync, Adaptive Vendor Formatting & Kernel Setting Actions
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include "../kernel/guard_hook.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;

void layout_dag_astrolabe(std::vector<DagNode>& nodes, std::vector<DagEdge>& edges,
                          std::vector<DagNode>& all_tasks, const Json& dag_arr) {
    nodes.clear();
    edges.clear();
    all_tasks.clear();
    if (!dag_arr.is_array() || dag_arr.as_array().empty()) return;

    for (const auto& dj : dag_arr.as_array()) {
        DagNode n;
        n.code = dj.get_str("code");
        if (n.code.empty()) continue;
        n.id = dj.get_str("seat_id", "pm");
        n.label = dj.get_str("label");
        n.full_title = dj.get_str("full_title", n.label);
        n.status = dj.get_str("status", "in_progress");
        n.source = dj.get_str("source", "shuji");
        n.seat_name = dj.get_str("seat_name");
        n.platform = dj.get_str("platform", "AGY");
        n.worktree_path = dj.get_str("worktree_path");
        n.triage_bucket = dj.get_str("triage_bucket", "active");
        n.age_label = dj.get_str("age_label", "实时");
        n.updated_iso = dj.get_str("updated_iso");
        n.director_note = dj.get_str("director_note");
        n.rework_count = static_cast<int>(dj.get_int("rework_count", 0));
        n.is_viewed = dj.get_bool("is_viewed", false);
        n.is_stale_backlog = dj.get_bool("is_stale_backlog", false);
        n.mode = dj.get_str("mode", "live");
        n.binary = dj.get_bool("is_binary", false);
        const Json& da = dj.at_or_null("deps");
        if (da.is_array()) {
            for (const auto& dv : da.as_array()) if (dv.is_string()) n.deps.push_back(dv.as_string());
        }
        const Json& ca = dj.at_or_null("causal_links");
        if (ca.is_array()) {
            for (const auto& cv : ca.as_array()) {
                if (cv.is_string() && std::find(n.deps.begin(), n.deps.end(), cv.as_string()) == n.deps.end()) {
                    n.deps.push_back(cv.as_string());
                }
            }
        }
        all_tasks.push_back(std::move(n));
    }

    std::vector<DagNode> focus_nodes;
    for (const auto& t : all_tasks) {
        if (t.triage_bucket == "active" && focus_nodes.size() < 7) focus_nodes.push_back(t);
    }
    if (focus_nodes.size() < 4) {
        for (const auto& t : all_tasks) {
            if (t.triage_bucket != "active" && !t.is_stale_backlog && focus_nodes.size() < 5) {
                focus_nodes.push_back(t);
            }
        }
    }
    if (focus_nodes.empty()) {
        for (const auto& t : all_tasks) {
            if (focus_nodes.size() < 5) focus_nodes.push_back(t);
        }
    }

    const size_t cnt = focus_nodes.size();
    const float cx = 160.0f, cy = 120.0f;
    std::unordered_map<std::string, size_t> code_idx;
    for (size_t i = 0; i < cnt; ++i) {
        float ang = -1.5707963f + (static_cast<float>(i) / static_cast<float>(std::max<size_t>(1, cnt))) * 6.2831853f;
        if (cnt == 2) ang = (i == 0) ? -2.35619f : -0.78539f;
        else if (cnt == 4) ang = -2.35619f + static_cast<float>(i) * 1.5707963f;
        float rx = (cnt >= 6 && (i % 2 == 1)) ? 84.0f : 98.0f;
        float ry = (cnt >= 6 && (i % 2 == 1)) ? 68.0f : 80.0f;
        focus_nodes[i].x = cx + std::cos(ang) * rx;
        focus_nodes[i].y = cy + std::sin(ang) * ry;
        code_idx[focus_nodes[i].code] = i;
        nodes.push_back(std::move(focus_nodes[i]));
    }

    for (size_t i = 0; i < cnt; ++i) {
        bool has_visible_upstream = false;
        for (const auto& from_code : nodes[i].deps) {
            auto it = code_idx.find(from_code);
            if (it == code_idx.end() || it->second == i) continue;
            has_visible_upstream = true;
            const auto& a = nodes[it->second];
            const auto& b = nodes[i];
            float mx = (a.x + b.x) * 0.5f, my = (a.y + b.y) * 0.5f;
            float vx = mx - cx, vy = my - cy;
            float vlen = std::sqrt(vx * vx + vy * vy);
            if (vlen < 12.0f) { mx += 26.0f; my -= 24.0f; }
            else { mx += (vx / vlen) * 20.0f; my += (vy / vlen) * 18.0f; }
            bool is_warm = (a.status == "review" || b.status == "review");
            edges.push_back({ a.code, b.code, a.x, a.y, mx, my, b.x, b.y, is_warm, false, false, 0.24f });
        }
        if (!has_visible_upstream) {
            const auto& b = nodes[i];
            float mx = (cx + b.x) * 0.5f + (b.y - cy) * 0.14f;
            float my = (cy + b.y) * 0.5f - (b.x - cx) * 0.14f;
            bool is_run = (b.status == "in_progress" || b.status == "running");
            bool is_warm = (b.status == "review");
            edges.push_back({ "__CORE__", b.code, cx, cy, mx, my, b.x, b.y, is_warm, true, true, is_run ? 0.18f : 0.0f });
        }
    }
}

namespace {
void apply_prevent_sleep_state(bool enable) {
    SetThreadExecutionState(enable ? (ES_CONTINUOUS | ES_SYSTEM_REQUIRED) : ES_CONTINUOUS);
}
void terminate_tide_if_running() {
    if (HWND hw = FindWindowW(L"ShuJiTideBarV1", nullptr)) PostMessageW(hw, WM_CLOSE, 0, 0);
}
} // namespace

std::string format_vendor_seat_badge(
    const StudioState& st, const std::string& platform,
    int used_5h, int used_7d, bool is_right_pane)
{
    const bool rem = st.ov.show_remaining_pct;
    if (platform == "DSH") {
        char buf[40];
        std::snprintf(buf, sizeof(buf), "%s¥%.2f", is_right_pane ? "右屏 " : "余额 ", st.ov.dsh_balance_cny);
        return buf;
    }
    if (platform == "Codex") {
        int u7 = (used_7d > 0 || st.codex_7d_pct == 0) ? used_7d : st.codex_7d_pct;
        int r7 = std::clamp(100 - u7, 0, 100);
        if (st.codex_disabled) return st.ov.codex_plan_tier + " 7D熔断";
        char buf[48];
        if (!st.ov.codex_has_5h) {
            std::snprintf(buf, sizeof(buf), "%s 7D %d%%",
                          is_right_pane ? "右屏" : st.ov.codex_plan_tier.c_str(), rem ? r7 : u7);
        } else {
            int u5 = (used_5h > 0 || st.codex_pct == 0) ? used_5h : st.codex_pct;
            int r5 = std::clamp(100 - u5, 0, 100);
            std::snprintf(buf, sizeof(buf), "%s %d%%·%d%%",
                          is_right_pane ? "右屏" : st.ov.codex_plan_tier.c_str(),
                          rem ? r5 : u5, rem ? r7 : u7);
        }
        return buf;
    }
    int u5 = (used_5h > 0 || st.agy_pct == 0) ? used_5h : st.agy_pct;
    int u7 = (used_7d > 0 || st.agy_7d_pct == 0) ? used_7d : st.agy_7d_pct;
    int r5 = std::clamp(100 - u5, 0, 100);
    int r7 = std::clamp(100 - u7, 0, 100);
    char buf[48];
    std::snprintf(buf, sizeof(buf), "%s%d%% · %d%%",
                  is_right_pane ? "右屏 " : "5H/7D ", rem ? r5 : u5, rem ? r7 : u7);
    return buf;
}

void apply_pulse_snapshot_fields(StudioState& st, const Json& snap) {
    if (snap.contains("workspace_only_active")) {
        st.ov.workspace_only_active = snap.get_bool("workspace_only_active", st.ov.workspace_only_active);
        if (!snap.get_str("workspace_only_name").empty()) st.ov.workspace_only_name = snap.get_str("workspace_only_name");
        st.ov.privacy_mask = snap.get_bool("privacy_mask", st.ov.privacy_mask);
    }
    const Json& tel = snap.at_or_null("telemetry");
    if (tel.is_array()) {
        for (const auto& t : tel.as_array()) {
            std::string key = t.get_str("key");
            auto it = st.engine_tel.find(key);
            if (it != st.engine_tel.end()) {
                it->second.quota_mode = t.get_str("quota_mode", "dual_5h_7d");
                it->second.plan_tier = t.get_str("plan_tier");
                it->second.account_name = t.get_str("account_name");
                it->second.account_email = t.get_str("account_email");
                it->second.has_5h = t.get_bool("has_5h", true);
                it->second.has_7d = t.get_bool("has_7d", true);
                it->second.has_balance = t.get_bool("has_balance", false);
                it->second.rem_5h = static_cast<int>(t.get_int("rem_5h_pct", 100 - it->second.quota_5h));
                it->second.rem_7d = static_cast<int>(t.get_int("rem_7d_pct", 100 - it->second.quota_7d));
                it->second.pacing_7d_fast = t.get_bool("pacing_7d_fast", false);
                it->second.balance_cny = t.get_double("balance_cny", 0.0);
                it->second.today_used_cny = t.get_double("today_used_cny", 0.0);
            }
            if (key == "AGY") {
                if (!t.get_str("plan_tier").empty()) st.ov.agy_plan_tier = t.get_str("plan_tier");
                st.ov.agy_rem_5h = static_cast<int>(t.get_int("rem_5h_pct", 100 - st.agy_pct));
                st.ov.agy_rem_7d = static_cast<int>(t.get_int("rem_7d_pct", 100 - st.agy_7d_pct));
                st.ov.agy_pacing_fast = t.get_bool("pacing_7d_fast", false);
            } else if (key == "Codex") {
                if (!t.get_str("plan_tier").empty()) st.ov.codex_plan_tier = t.get_str("plan_tier");
                st.ov.codex_quota_mode = t.get_str("quota_mode", "single_7d");
                st.ov.codex_has_5h = t.get_bool("has_5h", false);
                st.ov.codex_rem_5h = static_cast<int>(t.get_int("rem_5h_pct", 100 - st.codex_pct));
                st.ov.codex_rem_7d = static_cast<int>(t.get_int("rem_7d_pct", 100 - st.codex_7d_pct));
                st.ov.codex_pacing_fast = t.get_bool("pacing_7d_fast", false);
            } else if (key == "DSH") {
                st.ov.dsh_balance_cny = t.get_double("balance_cny", 0.0);
                st.ov.dsh_today_cny = t.get_double("today_used_cny", 0.0);
                st.ov.dsh_low_warn = (st.ov.dsh_balance_cny > 0.0 && st.ov.dsh_balance_cny < st.ov.dsh_low_balance_cny);
            }
        }
    }

    const Json& ks = snap.at_or_null("kernel_settings");
    if (ks.is_object()) {
        st.ov.director_name = ks.get_str("director_name", st.ov.director_name);
        st.ov.director_handle = ks.get_str("director_handle", st.ov.director_handle);
        st.ov.director_email = ks.get_str("director_email", st.ov.director_email);
        st.ov.director_title = ks.get_str("director_title", st.ov.director_title);
        st.ov.show_remaining_pct = (ks.get_str("quota_display_mode", "remaining") != "used");
        st.ov.codex_plan_override = ks.get_str("codex_plan_override", "auto");
        st.ov.dsh_low_balance_cny = ks.get_double("dsh_low_balance_cny", 15.0);
        st.ov.relay_5h_pct = static_cast<int>(ks.get_int("relay_5h_pct", 85));
        st.ov.relay_7d_pct = static_cast<int>(ks.get_int("relay_7d_pct", 95));
        st.ov.send_key_mode = ks.get_str("send_key_mode", "enter");
        st.ov.queue_mode = ks.get_str("queue_mode", "queue");
        st.ov.default_exec_mode = ks.get_str("default_exec_mode", "Auto");
        if (!st.ov.exec_mode_synced_from_kernel) {
            st.exec_mode = st.ov.default_exec_mode;
            st.ov.exec_mode_synced_from_kernel = true;
        }
        st.ov.prevent_sleep = ks.get_bool("prevent_sleep", true);
        st.ov.close_to_tray = ks.get_bool("close_to_tray", true);
        st.ov.tide_companion_enabled = ks.get_bool("tide_companion_enabled", true);
        st.ov.play_intro_on_launch = ks.get_bool("play_intro_on_launch", true);
        std::string lang = ks.get_str("ui_language", "");
        if (lang == "zh-CN" || lang == "en-US") st.ov.ui_language = lang;
        st.ov.guard_ask_enabled = ks.get_bool("guard_ask_enabled", true);
        st.ov.ask_recursive_delete = ks.get_bool("ask_recursive_delete", true);
        st.ov.ask_git_destructive = ks.get_bool("ask_git_destructive", true);
        st.ov.ask_remote_pipe_exec = ks.get_bool("ask_remote_pipe_exec", true);
        st.ov.ask_sys_reg_proc = ks.get_bool("ask_sys_reg_proc", true);
    }

    const Json& accs = snap.at_or_null("accounts");
    if (accs.is_array()) {
        st.ov.accounts.clear();
        for (const auto& aj : accs.as_array()) {
            std::string plat = aj.get_str("platform");
            if (plat != "AGY" && plat != "Codex" && plat != "DSH") continue;
            if (GuardHook::is_claude_token(aj.get_str("plan_tier"))) continue;
            st.ov.accounts.push_back({
                aj.get_str("id"), plat,
                aj.get_str("name", st.ov.director_name),
                aj.get_str("email", st.ov.director_email),
                aj.get_str("plan_tier"),
                aj.get_str("quota_mode", "dual_5h_7d"),
                aj.get_str("avatar_path"),
                aj.get_bool("active", false),
                aj.get_bool("online", true),
                aj.get_bool("disabled", false),
                aj.get_bool("builtin_live", true),
                aj.get_bool("readonly_host_managed", plat == "AGY"),
                aj.get_bool("switchable", plat != "AGY"),
                static_cast<int>(aj.get_int("used_5h_pct", 0)),
                static_cast<int>(aj.get_int("used_7d_pct", 0)),
                static_cast<int>(aj.get_int("rem_5h_pct", 100)),
                static_cast<int>(aj.get_int("rem_7d_pct", 100)),
                aj.get_bool("pacing_7d_fast", false),
                aj.get_double("credits", 0.0),
                aj.get_double("balance_cny", 0.0),
                aj.get_double("today_used_cny", 0.0),
                aj.get_bool("low_balance_warn", false)
            });
        }
    }

    const Json& apprs = snap.at_or_null("pending_approvals");
    if (apprs.is_array()) {
        std::string prev_first = st.ov.pending_approvals.empty() ? "" : st.ov.pending_approvals.front().id;
        st.ov.pending_approvals.clear();
        for (const auto& pj : apprs.as_array()) {
            st.ov.pending_approvals.push_back({
                pj.get_str("id"), pj.get_str("thread_id", "maint"),
                pj.get_str("seat_name", "执行专席"), pj.get_str("platform", "AGY"),
                pj.get_str("action_title"), pj.get_str("rule_id"),
                pj.get_str("rule_label"), pj.get_str("command_preview"),
                pj.get_int("created_ms", 0)
            });
        }
        std::string next_first = st.ov.pending_approvals.empty() ? "" : st.ov.pending_approvals.front().id;
        if (!next_first.empty() && next_first != prev_first) {
            st.ov.approval_choice = 1;
            st.ov.approval_redirect_text.clear();
        }
    }
    apply_collab_snapshot_fields(st, snap);
}

void StudioChrome::push_kernel_setting(StudioState& st, const std::string& key, const Json& val) {
    if (key == "prevent_sleep" && val.is_bool()) { st.ov.prevent_sleep = val.as_bool(); apply_prevent_sleep_state(st.ov.prevent_sleep); }
    else if (key == "close_to_tray" && val.is_bool()) st.ov.close_to_tray = val.as_bool();
    else if (key == "tide_companion_enabled" && val.is_bool()) { st.ov.tide_companion_enabled = val.as_bool(); if (!st.ov.tide_companion_enabled) terminate_tide_if_running(); }
    else if (key == "play_intro_on_launch" && val.is_bool()) st.ov.play_intro_on_launch = val.as_bool();
    else if (key == "ui_language" && val.is_string()) st.ov.ui_language = (val.as_string() == "zh-CN") ? "zh-CN" : "en-US";
    else if (key == "quota_display_mode" && val.is_string()) st.ov.show_remaining_pct = (val.as_string() != "used");
    else if (key == "codex_plan_override" && val.is_string()) st.ov.codex_plan_override = val.as_string();
    else if (key == "dsh_low_balance_cny" && val.is_number()) st.ov.dsh_low_balance_cny = val.as_double();
    else if (key == "send_key_mode" && val.is_string()) st.ov.send_key_mode = val.as_string();
    else if (key == "queue_mode" && val.is_string()) st.ov.queue_mode = val.as_string();
    else if (key == "default_exec_mode" && val.is_string()) { st.ov.default_exec_mode = val.as_string(); st.exec_mode = val.as_string(); }
    else if (key == "relay_5h_pct" && val.is_number()) st.ov.relay_5h_pct = static_cast<int>(val.as_int());
    else if (key == "relay_7d_pct" && val.is_number()) st.ov.relay_7d_pct = static_cast<int>(val.as_int());
    else if (key == "guard_ask_enabled" && val.is_bool()) st.ov.guard_ask_enabled = val.as_bool();
    else if (key == "ask_recursive_delete" && val.is_bool()) st.ov.ask_recursive_delete = val.as_bool();
    else if (key == "ask_git_destructive" && val.is_bool()) st.ov.ask_git_destructive = val.as_bool();
    else if (key == "ask_remote_pipe_exec" && val.is_bool()) st.ov.ask_remote_pipe_exec = val.as_bool();
    else if (key == "ask_sys_reg_proc" && val.is_bool()) st.ov.ask_sys_reg_proc = val.as_bool();
    st.prefs_dirty = true;

    if (pipe_call_) {
        Json p = Json::object();
        p[key] = val;
        Json resp;
        if (pipe_call_("update_kernel_settings", p, resp) && resp.is_object()) {
            if (resp.contains("threads") || resp.contains("telemetry")) apply_daemon_snapshot(st, resp);
        }
    }
}

void StudioChrome::submit_risk_approval(StudioState& st, const std::string& approval_id, const std::string& decision) {
    std::string note = (decision == "deny_redirect") ? wide_to_utf8(st.ov.approval_redirect_text) : "";
    if (pipe_call_) {
        Json p = Json::object();
        p["approval_id"] = approval_id;
        p["decision"] = decision;
        p["redirect_note"] = note;
        p["redispatch"] = false;
        Json resp;
        if (pipe_call_("resolve_approval", p, resp) && resp.is_object()) apply_daemon_snapshot(st, resp);
    } else {
        st.ov.pending_approvals.erase(
            std::remove_if(st.ov.pending_approvals.begin(), st.ov.pending_approvals.end(),
                           [&](const PendingApprovalUiItem& it) { return approval_id.empty() || it.id == approval_id; }),
            st.ov.pending_approvals.end());
    }
    st.ov.approval_redirect_text.clear();
    st.ov.approval_choice = 1;
    st.focus = StudioState::FocusTarget::Composer;
    if (decision == "allow_once") show_toast(st, "已仅本次放行高危指令");
    else if (decision == "deny_redirect") show_toast(st, note.empty() ? "已驳回该高危指令" : ("已驳回高危操作并向席位下发改派指令：" + note));
    else show_toast(st, "已跳过当前风险确认卡");
}

void StudioChrome::hydrate_seat_diff_on_demand(StudioState& st, const std::string& msg_key) {
    if (!pipe_call_) return;
    auto colon = msg_key.find(':');
    std::string tid = (colon != std::string::npos) ? msg_key.substr(0, colon) : msg_key;
    auto tit = st.threads.find(tid);
    if (tit == st.threads.end()) return;
    Json p = Json::object();
    p["seat_id"] = tid;
    Json resp;
    if (!pipe_call_("get_seat_diff", p, resp) || !resp.get_bool("ok", false) || !resp.at_or_null("files").is_array()) return;
    for (auto& mm : tit->second.messages) {
        if (!mm.has_diff) continue;
        mm.diff_files.clear();
        for (const auto& fj : resp.at_or_null("files").as_array()) {
            DiffFileEntry fe;
            fe.file = fj.get_str("file");
            fe.add = static_cast<int>(fj.get_int("add", 0));
            fe.del = static_cast<int>(fj.get_int("del", 0));
            for (const auto& dl : fj.at_or_null("lines").as_array()) {
                fe.lines.push_back({ static_cast<int>(dl.get_int("ln", 0)), dl.get_str("type", "ctx"), dl.get_str("code") });
            }
            if (!fe.lines.empty()) mm.diff_files.push_back(std::move(fe));
        }
        if (!mm.diff_files.empty()) {
            mm.diff_file = mm.diff_files[0].file;
            mm.diff_lines = mm.diff_files[0].lines;
        }
        break;
    }
}

} // namespace shuji
