// ShuJi v1.2.0 Modular Extension: Dynamic Role Seat Creation & Guarded Interactive ConPTY Exec
#include <winsock2.h>
#include <ws2tcpip.h>
#include "shujid_kernel.hpp"
#include "lb_internal.hpp"
#include <algorithm>

namespace shuji {

namespace v132_detail {
std::string resolve_effective_workspace_dir(const std::string& explicit_dir, const std::string& seat_repo);
std::string poll_codex_thread_id_from_stream(const std::string& stream_id, const std::string& cwd, int max_wait_ms);
} // namespace v132_detail

namespace {

std::wstring build_conpty_exec_cmdline(const std::string& raw_cmd) {
    std::string trimmed = lb_detail::trim_ws(raw_cmd);
    std::string lo = to_lower_ascii(trimmed);
    if (lo.rfind("cmd.exe", 0) == 0 || lo.rfind("cmd ", 0) == 0 ||
        lo.rfind("powershell", 0) == 0 || lo.rfind("pwsh", 0) == 0) {
        return utf8_to_wide(trimmed);
    }
    const char* ps_markers[] = {
        "get-", "set-", "remove-", "test-", "write-", "new-", "copy-", "move-",
        "$env:", "$lastexitcode", "select-object", "where-object", "foreach-object"
    };
    bool looks_ps = false;
    for (const char* m : ps_markers) {
        if (lo.find(m) != std::string::npos) { looks_ps = true; break; }
    }
    if (looks_ps) {
        std::string esc = trimmed;
        for (size_t pos = 0; (pos = esc.find('"', pos)) != std::string::npos; pos += 2) esc.replace(pos, 1, "\\\"");
        return L"powershell.exe -NoProfile -NonInteractive -Command \"" + utf8_to_wide(esc) + L"\"";
    }
    return L"cmd.exe /d /s /c \"" + utf8_to_wide(trimmed) + L"\"";
}

} // namespace

Json ShujiKernel::handle_create_role_seat(const Json& params) {
    std::string plat = params.get_str("platform", "AGY");
    if (plat == "Antigravity" || plat == "agy") plat = "AGY";
    else if (plat == "DeepSeek" || plat == "dsh") plat = "DSH";
    else if (plat == "codex") plat = "Codex";

    std::string role_name = lb_detail::trim_ws(params.get_str("role_name", params.get_str("title")));
    std::string init_prompt = lb_detail::trim_ws(params.get_str("initial_prompt", params.get_str("prompt")));
    std::string ws_dir = v132_detail::resolve_effective_workspace_dir(params.get_str("workspace_dir", params.get_str("cwd")), "");
    std::string ws_id = params.get_str("ws_id");
    bool dry_run = params.get_bool("dry_run", false);
    bool skip_init = params.get_bool("skip_initial_prompt", false);

    if (role_name.empty()) role_name = plat + " Role Seat";
    auto cw = GuardHook::check_claude_wall("create_role_seat", plat + " " + role_name + " " + init_prompt);
    if (!cw.allowed || (plat != "AGY" && plat != "Codex" && plat != "DSH")) {
        guard_blocked_count_.fetch_add(1);
        Json e = Json::object();
        e["ok"] = false;
        e["rule_id"] = "CLAUDE_FIREWALL_BLOCK";
        e["error"] = "仅允许创建 Antigravity / Codex / DeepSeek 三端合法席位";
        return e;
    }
    auto pg = GuardHook::check_path(ws_dir);
    if (!pg.allowed) {
        guard_blocked_count_.fetch_add(1);
        Json e = pg.to_json(); e["ok"] = false; e["error"] = pg.reason; return e;
    }
    if (!init_prompt.empty()) {
        auto cg = GuardHook::check_command(init_prompt);
        if (!cg.allowed) {
            guard_blocked_count_.fetch_add(1);
            Json e = cg.to_json(); e["ok"] = false; e["error"] = cg.reason; return e;
        }
    }

    if (ws_id.empty()) {
        Json snap = db_.get_full_snapshot(4, true);
        const Json& ws_arr = snap.at_or_null("workspaces");
        if (ws_arr.is_array() && !ws_arr.as_array().empty()) ws_id = ws_arr.as_array()[0].get_str("id");
        else ws_id = WorkspaceIsolation::is_active() ? "ws_isolated" : "ws_core";
    }

    std::error_code ec;
    if (!ws_dir.empty()) std::filesystem::create_directories(utf8_to_wide(ws_dir), ec);

    std::string ws_label = wide_to_utf8(std::filesystem::path(utf8_to_wide(ws_dir)).filename().wstring());
    if (init_prompt.empty() && !skip_init) {
        init_prompt = "[ShuJi Role Seat: " + role_name + "] Workspace: " + (ws_label.empty() ? ws_dir : ws_label) +
                      ". Confirm you are ready in one concise sentence and await tasks.";
    }

    Json spawn_res = Json::object();
    std::string new_sid;
    if (dry_run) {
        new_sid = (plat == "DSH" ? "session-" : "") + generate_uuid_v4();
        spawn_res["ok"] = true;
        spawn_res["dry_run"] = true;
        spawn_res["session_id"] = new_sid;
    } else if (plat == "AGY") {
        spawn_res = LiveBridge::spawn_agy_worker(role_name, "", ws_dir, init_prompt);
        new_sid = spawn_res.get_str("conversation_id");
    } else if (plat == "Codex") {
        if (codex_disabled_.load()) {
            Json e = Json::object();
            e["ok"] = false; e["error_code"] = "CODEX_DISABLED";
            e["error"] = "Codex 当前处于停用或额度冷却状态，无法新建席位";
            return e;
        }
        spawn_res = LiveBridge::dispatch_codex_message("", ws_dir, init_prompt, false);
        if (spawn_res.get_bool("ok")) {
            new_sid = v132_detail::poll_codex_thread_id_from_stream(spawn_res.get_str("stream_id"), ws_dir, 4000);
            if (new_sid.empty()) new_sid = "cdx_" + spawn_res.get_str("stream_id");
        }
    } else if (plat == "DSH") {
        spawn_res = LiveBridge::dispatch_dsh_message("", ws_dir, role_name, init_prompt);
        new_sid = spawn_res.get_str("session_id");
    }

    if (!spawn_res.get_bool("ok") || new_sid.empty()) {
        Json e = Json::object();
        e["ok"] = false;
        e["platform"] = plat;
        e["error"] = spawn_res.get_str("error", "目标引擎未能返回有效新会话 ID");
        e["spawn_result"] = std::move(spawn_res);
        return e;
    }

    std::string target_seat = params.get_str("seat_id");
    if (!target_seat.empty() && !db_.get_seat_info(target_seat).get_bool("ok")) {
        target_seat.clear();
    }
    Json bind_r = db_.bind_existing_conversation(ws_id, plat, new_sid, role_name, ws_dir, target_seat);
    std::string thread_id = bind_r.get_str("thread_id");
    if (!thread_id.empty()) {
        Json rp = Json::array();
        rp.push_back("已创建并接入真实 " + platform_full_name(plat) + " 角色席位「" + role_name + "」(" +
                     new_sid.substr(0, std::min<size_t>(new_sid.size(), 12)) + ")。");
        db_.append_message(thread_id, "system", "枢机微内核", platform_full_name(plat) + " · 新席就绪", false, "receipt", rp, Json::object());
        if (!dry_run) sync_single_seat(thread_id, role_name, plat, new_sid, false);
    }
    bump_revision();

    Json out = Json::object();
    out["ok"] = bind_r.get_bool("ok");
    out["thread_id"] = thread_id;
    out["seat_id"] = thread_id;
    out["role_name"] = role_name;
    out["platform"] = plat;
    out["session_id"] = new_sid;
    out["ws_id"] = ws_id;
    out["workspace_dir"] = WorkspaceIsolation::is_privacy_mask_enabled() ? WorkspaceIsolation::mask_text(ws_dir) : ws_dir;
    out["spawn_result"] = std::move(spawn_res);
    return out;
}

Json ShujiKernel::handle_conpty_exec(const Json& params) {
    std::string raw_cmd = lb_detail::trim_ws(params.get_str("cmd"));
    if (raw_cmd.empty()) {
        Json e = Json::object(); e["ok"] = false; e["error"] = "EMPTY_COMMAND"; return e;
    }
    std::string seat = params.get_str("seat_id", "maint");
    Json sinfo = db_.get_seat_info(seat);
    std::string cwd = v132_detail::resolve_effective_workspace_dir(params.get_str("cwd"), sinfo.get_str("repo_path"));
    std::string label = params.get_str("label");
    if (label.empty()) label = lb_detail::utf8_truncate(raw_cmd, 42);

    auto gv = GuardHook::check_command(raw_cmd);
    if (!gv.allowed) {
        guard_blocked_count_.fetch_add(1);
        Json e = gv.to_json();
        e["ok"] = false;
        e["guard_blocked"] = true;
        e["error"] = "[GuardHook " + gv.rule_id + "] " + gv.reason;
        return e;
    }
    auto pg = GuardHook::check_path(cwd);
    if (!pg.allowed) {
        guard_blocked_count_.fetch_add(1);
        Json e = pg.to_json();
        e["ok"] = false;
        e["guard_blocked"] = true;
        e["error"] = "[GuardHook " + pg.rule_id + "] " + pg.reason;
        return e;
    }

    if (!params.get_bool("bypass_ask", false)) {
        auto ask_m = GuardAskEvaluator::evaluate_command(raw_cmd, label, accounts_.get_settings().guard_ask);
        if (ask_m.matched && !accounts_.is_preapproved_command(raw_cmd)) {
            guard_blocked_count_.fetch_add(1);
            std::string sname = sinfo.get_bool("ok") ? sinfo.get_str("name", seat) : "ConPTY 终端";
            std::string plat = sinfo.get_bool("ok") ? sinfo.get_str("platform", "AGY") : "AGY";
            Json appr = accounts_.enqueue_approval(seat, sname, plat, ask_m, cwd, "conpty_exec");
            bump_revision();
            Json e = Json::object();
            e["ok"] = false;
            e["guard_blocked"] = true;
            e["approval_required"] = true;
            e["rule_id"] = ask_m.rule_id;
            e["rule_label"] = ask_m.rule_label;
            e["action_title"] = ask_m.action_title;
            e["approval_id"] = appr.get_str("id");
            e["error"] = "[GuardHook 风险确认] 命中高危规则「" + ask_m.rule_label + "」，已弹出内联确认卡";
            return e;
        }
    }

    std::wstring wcmd = build_conpty_exec_cmdline(raw_cmd);
    std::wstring wcwd = utf8_to_wide(cwd);
    bool is_async = params.get_bool("async", true);
    DWORD timeout_ms = static_cast<DWORD>(std::clamp<int64_t>(params.get_int("timeout_ms", 60000), 1000, 600000));

    if (is_async) {
        std::string sid = ConPtyHub::instance().spawn_conpty_async(seat, label, wcmd, wcwd, timeout_ms, true);
        bump_revision();
        Json out = Json::object();
        out["ok"] = !sid.empty();
        out["stream_id"] = sid;
        out["async"] = true;
        out["cwd"] = WorkspaceIsolation::is_privacy_mask_enabled() ? WorkspaceIsolation::mask_text(cwd) : cwd;
        return out;
    }

    std::string sid;
    auto pr = ConPtyHub::instance().run_conpty_sync(seat, label, wcmd, wcwd, timeout_ms, true, "", &sid);
    bump_revision();
    Json out = Json::object();
    out["ok"] = (pr.exit_code == 0 && !pr.timed_out);
    out["stream_id"] = sid;
    out["exit_code"] = pr.exit_code;
    out["timed_out"] = pr.timed_out;
    out["stdout"] = WorkspaceIsolation::is_privacy_mask_enabled() ? WorkspaceIsolation::mask_text(pr.stdout_str) : pr.stdout_str;
    out["cwd"] = WorkspaceIsolation::is_privacy_mask_enabled() ? WorkspaceIsolation::mask_text(cwd) : cwd;
    return out;
}

} // namespace shuji
