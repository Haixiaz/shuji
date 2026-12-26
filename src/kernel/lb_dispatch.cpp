#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"
#include "workspace_filter.hpp"
#include "../common/conpty_runner.hpp"

namespace shuji {
using namespace lb_detail;

Json LiveBridge::dispatch_agy_message(const std::string& cascade_id, const std::string& text, bool steer_interrupt) {
    Json out = Json::object();
    out["platform"] = "AGY";
    out["session_id"] = cascade_id;
    if (cascade_id.empty() || text.empty()) {
        out["ok"] = false; out["error"] = "cascade_id and text required"; return out;
    }
    AgyLsEndpoint ep = discover_agy_ls();
    if (!ep.found) {
        out["ok"] = false; out["error"] = "AGY Language Server offline"; return out;
    }
    auto hdrs = make_agy_headers(ep);

    // Fetch trajectory to clone last userConfig -> preserves 99% KV cache!
    Json cascade_cfg(nullptr);
    {
        Json tr_req = Json::object();
        tr_req["cascadeId"] = cascade_id;
        auto tr = winhttp_post_json(L"127.0.0.1", ep.http_port,
            L"/exa.language_server_pb.LanguageServerService/GetCascadeTrajectory",
            tr_req, hdrs, 6000);
        if (tr.ok && tr.json.is_object()) {
            const auto& steps = tr.json.at_or_null("trajectory").at_or_null("steps");
            if (steps.is_array()) {
                const auto& arr = steps.as_array();
                for (int i = static_cast<int>(arr.size()) - 1; i >= 0; --i) {
                    if (arr[i].get_str("type") == "CORTEX_STEP_TYPE_USER_INPUT") {
                        const auto& uc = arr[i].at_or_null("userInput").at_or_null("userConfig");
                        if (uc.is_object()) { cascade_cfg = uc; break; }
                    }
                }
            }
        }
    }

    // [CLAUDE_FIREWALL_BLOCK] Inspect cloned cascadeConfig before sending — refuse if underlying model targets Claude/Anthropic!
    if (cascade_cfg.is_object()) {
        std::string cfg_dump = cascade_cfg.dump();
        auto cv = GuardHook::check_claude_wall("AGY cascadeConfig", cfg_dump);
        if (!cv.allowed) {
            out["ok"] = false;
            out["rule_id"] = cv.rule_id;
            out["error"] = "引擎硬隔离墙已拦截：目标会话底层模型不在 AGY / Codex / DSH 允许清单，已拒绝投递。";
            return out;
        }
    }

    Json req = Json::object();
    req["cascadeId"] = cascade_id;
    Json items = Json::array();
    Json it = Json::object();
    it["text"] = text;
    items.push_back(std::move(it));
    req["items"] = std::move(items);
    req["clientMessageId"] = generate_uuid_v4();
    req["deliveryStrategy"] = steer_interrupt ? "MESSAGE_DELIVERY_STRATEGY_IMMEDIATE" : "MESSAGE_DELIVERY_STRATEGY_WHEN_IDLE";
    req["continueExecution"] = true;
    if (cascade_cfg.is_object()) req["cascadeConfig"] = cascade_cfg;

    auto sr = winhttp_post_json(L"127.0.0.1", ep.http_port,
        L"/exa.language_server_pb.LanguageServerService/SendUserCascadeMessage",
        req, hdrs, 10000);
    out["ok"] = sr.ok;
    out["http_status"] = sr.status;
    out["delivery_strategy"] = req.get_str("deliveryStrategy");
    out["kv_config_cloned"] = cascade_cfg.is_object();
    if (!sr.ok) out["error"] = utf8_truncate(sr.body, 300);
    return out;
}

int LiveBridge::probe_agy_waiting_step(const std::string& cascade_id, std::string* out_traj_id, int* out_step_idx) {
    if (cascade_id.empty()) return -1;
    AgyLsEndpoint ep = discover_agy_ls();
    if (!ep.found) return -1;
    auto hdrs = make_agy_headers(ep);
    Json req = Json::object();
    req["cascadeId"] = cascade_id;
    auto tr = winhttp_post_json(L"127.0.0.1", ep.http_port,
        L"/exa.language_server_pb.LanguageServerService/GetCascadeTrajectory",
        req, hdrs, 2200);
    if (!tr.ok || !tr.json.is_object()) return -1;
    const Json& traj = tr.json.at_or_null("trajectory");
    const Json& steps = traj.at_or_null("steps");
    if (!steps.is_array() || steps.as_array().empty()) return -1;

    const auto& arr = steps.as_array();
    int start = std::max(0, static_cast<int>(arr.size()) - 12);
    for (int i = static_cast<int>(arr.size()) - 1; i >= start; --i) {
        if (arr[static_cast<size_t>(i)].get_str("status") == "CORTEX_STEP_STATUS_WAITING") {
            if (out_traj_id) *out_traj_id = traj.get_str("trajectoryId");
            if (out_step_idx) *out_step_idx = i;
            return 1;
        }
    }
    return 0;
}

Json LiveBridge::resolve_agy_waiting_approval(const std::string& cascade_id, bool allow) {
    Json out = Json::object();
    out["ok"] = false;
    out["cascade_id"] = cascade_id;
    out["allow"] = allow;
    if (cascade_id.empty()) {
        out["error"] = "missing cascade_id";
        return out;
    }
    std::string traj_id;
    int step_idx = -1;
    int wst = probe_agy_waiting_step(cascade_id, &traj_id, &step_idx);
    if (wst != 1 || step_idx < 0) {
        out["already_resolved"] = (wst == 0);
        out["error"] = (wst == 0) ? "no waiting step (already resolved in host)" : "AGY LS unreachable";
        return out;
    }
    AgyLsEndpoint ep = discover_agy_ls();
    if (!ep.found) {
        out["error"] = "AGY LS offline";
        return out;
    }
    Json perm = Json::object();
    perm["allow"] = allow;
    perm["scope"] = "PERMISSION_SCOPE_ONCE";

    Json inter = Json::object();
    if (!traj_id.empty()) inter["trajectoryId"] = traj_id;
    inter["stepIndex"] = step_idx;
    inter["permission"] = std::move(perm);

    Json req = Json::object();
    req["conversationId"] = cascade_id;
    req["cascadeId"] = cascade_id;
    req["interaction"] = std::move(inter);

    auto hr = winhttp_post_json(L"127.0.0.1", ep.http_port,
        L"/exa.language_server_pb.LanguageServerService/HandleCascadeUserInteraction",
        req, make_agy_headers(ep), 5000);
    out["ok"] = hr.ok;
    out["http_status"] = hr.status;
    out["step_index"] = step_idx;
    if (!hr.ok) out["error"] = utf8_truncate(hr.body, 260);
    return out;
}

Json LiveBridge::spawn_agy_worker(const std::string& title, const std::string& seat_id,
                                  const std::string& workspace_dir, const std::string& prompt) {
    Json out = Json::object();
    AgyLsEndpoint ep = discover_agy_ls();
    if (!ep.found) { out["ok"] = false; out["error"] = "AGY LS offline"; return out; }
    auto hdrs = make_agy_headers(ep);

    std::string project_id;
    if (!workspace_dir.empty()) {
        std::string pid = generate_uuid_v4();
        std::string folder_uri = path_to_file_uri(workspace_dir);
        Json res_item = Json::object();
        std::error_code ec;
        if (std::filesystem::exists(std::filesystem::path(utf8_to_wide(workspace_dir)) / L".git", ec)) {
            Json gf = Json::object(); gf["folderUri"] = folder_uri;
            res_item["gitFolder"] = std::move(gf);
        } else {
            res_item["folderUri"] = folder_uri;
        }
        Json res_arr = Json::array(); res_arr.push_back(std::move(res_item));
        Json proj_res = Json::object(); proj_res["resources"] = std::move(res_arr);
        Json pgrants = Json::object(); pgrants["v2Migrated"] = true;
        Json proj = Json::object();
        proj["id"] = pid;
        proj["name"] = utf8_truncate(title.empty() ? wide_to_utf8(std::filesystem::path(utf8_to_wide(workspace_dir)).filename().wstring()) : title, 40);
        proj["projectResources"] = std::move(proj_res);
        proj["permissionGrants"] = std::move(pgrants);
        proj["settings"] = Json::object();
        proj["isWorkspaceOnly"] = false;
        Json preq = Json::object(); preq["project"] = std::move(proj);
        auto pr = winhttp_post_json(L"127.0.0.1", ep.http_port,
            L"/exa.language_server_pb.LanguageServerService/CreateProject",
            preq, hdrs, 6000);
        if (pr.ok && pr.json.is_object()) {
            project_id = pr.json.at_or_null("project").get_str("id", pid);
        }
    }

    Json req = Json::object();
    if (!project_id.empty()) req["projectId"] = project_id;
    req["title"] = title;
    req["model"] = "pro";
    Json tags = Json::array();
    tags.push_back("shuji-worker");
    if (!seat_id.empty()) tags.push_back(seat_id);
    req["tags"] = std::move(tags);
    if (!prompt.empty()) {
        Json p = Json::array();
        Json item = Json::object(); item["text"] = prompt;
        p.push_back(std::move(item));
        req["prompt"] = std::move(p);
    }
    if (!workspace_dir.empty()) {
        req["workspaceUri"] = path_to_file_uri(workspace_dir);
    }

    auto cr = winhttp_post_json(L"127.0.0.1", ep.http_port,
        L"/product.v1.ConversationService/CreateConversation",
        req, hdrs, 12000);
    out["ok"] = cr.ok;
    out["http_status"] = cr.status;
    if (!project_id.empty()) out["project_id"] = project_id;
    if (cr.ok && cr.json.is_object()) {
        std::string cid = cr.json.get_str("id");
        if (cid.empty()) cid = cr.json.get_str("conversationId");
        if (cid.empty()) cid = cr.json.get_str("cascadeId");
        if (cid.empty()) cid = cr.json.at_or_null("conversation").get_str("id");
        if (cid.empty()) cid = cr.json.at_or_null("conversation").get_str("conversationId");
        out["conversation_id"] = cid;
        if (cid.empty()) { out["ok"] = false; out["error"] = "CreateConversation returned empty id"; }
    } else {
        out["error"] = utf8_truncate(cr.body, 300);
    }
    return out;
}

Json LiveBridge::archive_agy_conversation(const std::string& cascade_id) {
    Json out = Json::object();
    AgyLsEndpoint ep = discover_agy_ls();
    if (!ep.found || cascade_id.empty()) { out["ok"] = false; return out; }
    auto hdrs = make_agy_headers(ep);
    Json req = Json::object();
    req["id"] = cascade_id;
    req["conversationId"] = cascade_id;
    Json ann = Json::object();
    ann["archived"] = true;
    req["annotations"] = std::move(ann);
    auto ur = winhttp_post_json(L"127.0.0.1", ep.http_port,
        L"/product.v1.ConversationService/UpdateConversation",
        req, hdrs, 6000);
    out["ok"] = ur.ok;
    out["http_status"] = ur.status;
    return out;
}

Json LiveBridge::dispatch_codex_message(const std::string& thread_id, const std::string& cwd,
                                        const std::string& prompt, bool is_worker) {
    Json out = Json::object();
    out["platform"] = "Codex";
    out["session_id"] = thread_id;
    if (!thread_id.empty() && is_blocked_codex_thread(thread_id)) {
        out["ok"] = false;
        out["error"] = "BLOCKED_PROTECTED_CODEX_THREAD";
        return out;
    }
    std::wstring codex = resolve_codex_exe();
    std::string def_cwd = WorkspaceIsolation::is_active() ? WorkspaceIsolation::workspace_dir() : wide_to_utf8(resolve_dsh_root().wstring());
    std::wstring wcwd = cwd.empty() ? utf8_to_wide(def_cwd) : utf8_to_wide(cwd);

    // Check if thread writer lock is active -> use `codex queue`, else detached `codex exec resume`
    auto lock_file = std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE")))
                     / L".codex" / L"thread-writer-locks" / (utf8_to_wide(thread_id) + L".lock");
    if (!thread_id.empty() && std::filesystem::exists(lock_file)) {
        std::wstring escaped = utf8_to_wide(prompt);
        for (size_t pos = 0; (pos = escaped.find(L'"', pos)) != std::wstring::npos; pos += 2) {
            escaped.replace(pos, 1, L"\\\"");
        }
        std::wstring cmd = quote_arg_w(codex) + L" queue --thread " + utf8_to_wide(thread_id)
                         + L" --message \"" + escaped + L"\" --resume";
        std::string sid;
        auto pr = ConPtyHub::instance().run_conpty_sync(
            "core", "Codex Queue · " + thread_id.substr(0, std::min<size_t>(thread_id.size(), 8)),
            cmd, wcwd, 12000, is_worker, "", &sid);
        out["ok"] = (pr.exit_code == 0);
        out["mode"] = "codex_queue";
        out["stream_id"] = sid;
        out["exit_code"] = pr.exit_code;
        out["output"] = utf8_truncate(pr.stdout_str, 300);
        return out;
    }

    std::wstring cmd;
    std::string label;
    if (!thread_id.empty()) {
        cmd = quote_arg_w(codex) + L" exec resume --skip-git-repo-check --json " + utf8_to_wide(thread_id) + L" -";
        out["mode"] = "codex_exec_resume";
        label = "Codex CLI · " + thread_id.substr(0, std::min<size_t>(thread_id.size(), 8));
    } else {
        cmd = quote_arg_w(codex) + L" exec --thread-source vscode --skip-git-repo-check --json -C " + quote_arg_w(wcwd) + L" -";
        out["mode"] = "codex_exec_new";
        label = "Codex CLI · New";
    }
    std::string sid = ConPtyHub::instance().spawn_conpty_async("core", label, cmd, wcwd, 300000, is_worker, prompt);
    out["ok"] = !sid.empty();
    out["stream_id"] = sid;
    if (sid.empty()) out["error"] = "ConPTY spawn failed for codex.exe";
    return out;
}

Json LiveBridge::dispatch_dsh_message(const std::string& session_id, const std::string& cwd,
                                      const std::string& title, const std::string& text) {
    Json out = Json::object();
    out["platform"] = "DSH";
    out["session_id"] = session_id;
    std::string use_cwd = !cwd.empty() ? cwd : (WorkspaceIsolation::is_active() ? WorkspaceIsolation::workspace_dir() : wide_to_utf8(resolve_dsh_root().wstring()));
    Json body = Json::object();
    body["sessionId"] = session_id;
    body["createNew"] = session_id.empty();
    body["cwd"] = use_cwd;
    Json ws_arr = Json::array();
    if (!use_cwd.empty()) ws_arr.push_back(use_cwd);
    body["workspaces"] = std::move(ws_arr);
    body["title"] = title;
    body["text"] = text;
    auto hr = winhttp_post_json(L"127.0.0.1", 47833, L"/push-dsh", body, {}, 6000);
    bool resp_ok = hr.ok && (!hr.json.is_object() || hr.json.get_bool("ok", true));
    out["ok"] = resp_ok;
    out["http_status"] = hr.status;
    if (hr.json.is_object() && !hr.json.get_str("sessionId").empty()) {
        out["session_id"] = hr.json.get_str("sessionId");
    }
    if (!resp_ok) {
        std::string err = hr.json.is_object() ? hr.json.get_str("error") : "";
        out["error"] = !err.empty() ? err : (hr.body.empty() ? "DSH :47833 unreachable" : utf8_truncate(hr.body, 250));
    }
    return out;
}

// ---------------------------------------------------------------------------
// 4. Real Local Conversation Discovery across AGY / Codex / DSH (Native Parity)

} // namespace shuji
