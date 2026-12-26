#pragma once
// Pure Native C++ stdio JSON-RPC 2.0 MCP Server exposing strictly 6 ShuJi v1.3.0 Unified Tools:
//   Execution seats (all): hub_pull, hub_ask, hub_submit, hub_collab
//   PM / Director seat (Caller Identity + HMAC hard lock): hub_plan, hub_adopt
#include <iostream>
#include <string>
#include "../common/ipc_pipe.hpp"
#include "../common/json.hpp"
#include "../common/win_util.hpp"
#include "guard_hook.hpp"
#include "skill_doc.hpp"

namespace shuji {

class ShujiMcpStdioServer {
public:
    static Json build_tool_list(bool is_worker) {
        Json tools = Json::array();

        auto make_tool = [](const char* name, const char* desc, const char* schema_json) {
            Json t = Json::object();
            t["name"] = name;
            t["description"] = desc;
            t["inputSchema"] = Json::parse_or_null(schema_json);
            return t;
        };

        tools.push_back(make_tool(
            "hub_pull",
            "拉取指定席位的当前双向同步任务 DAG（保留真实前置依赖 deps）、最新 HandoffCard 交接卡、席位职责 Markdown 与已登记 SpendLock 防重扣点锁。",
            R"JSON({"type":"object","properties":{"seat_id":{"type":"string","description":"席位ID (pm/core/frontend/art2d/art3d/media/maint/all)"}},"required":["seat_id"]})JSON"));

        tools.push_back(make_tool(
            "hub_ask",
            "向当前席位对话流插入不超过3项的结构化拍板选项卡片，并实时加密推送至 :18792 已配对手机客户端（支持离线补拉）。",
            R"JSON({"type":"object","properties":{"thread_id":{"type":"string"},"author":{"type":"string"},"question":{"type":"string"},"options":{"type":"array","items":{"type":"string"},"maxItems":3},"extra":{"type":"object"}},"required":["thread_id","question"]})JSON"));

        tools.push_back(make_tool(
            "hub_submit",
            "提交产物文件 SHA-256、自检回执、可选 SpendLock 原子防重扣点登记以及结构化 HandoffCard 交接摘要。",
            R"JSON({"type":"object","properties":{"seat_id":{"type":"string"},"thread_id":{"type":"string"},"task_code":{"type":"string"},"artifact_path":{"type":"string"},"summary":{"type":"string"},"spend_lock":{"type":"object","properties":{"domain_asset":{"type":"string"},"shot_or_step":{"type":"string"},"take_version":{"type":"string"},"cost_points":{"type":"number"}}},"flow_prompt":{"type":"string"}},"required":["seat_id","summary"]})JSON"));

        tools.push_back(make_tool(
            "hub_collab",
            "多 Agent 内部协同讨论室（全席位可用）：支持 open_room 拉跨端组员带完整上下文进房协商、post_turn 自动轮次接力（4 轮上限防烧额度硬熔断并弹 Windows 右下角系统通知）、conclude_plan 敲定最终方案与分工卡（免拍板立即落地，全记录留存待总监手动归档）与 report_blocker 重大阻碍高优上报。",
            R"JSON({"type":"object","properties":{"action":{"type":"string","enum":["open_room","post_turn","conclude_plan","report_blocker"]},"room_id":{"type":"string"},"room_kind":{"type":"string","enum":["temp_discuss","task_long"]},"title":{"type":"string"},"ws_id":{"type":"string"},"linked_task_code":{"type":"string"},"initiator_seat":{"type":"string"},"author_seat":{"type":"string"},"participants":{"type":"array","items":{"type":"string"}},"next_speaker":{"type":"string"},"message":{"type":"string"},"plan_summary":{"type":"string"},"division":{"type":"array","items":{"type":"object","properties":{"seat":{"type":"string"},"task":{"type":"string"}}}},"blocker_summary":{"type":"string"},"shared_contracts":{"type":"array","items":{"type":"object"}},"dry_run":{"type":"boolean"}},"required":["action"]})JSON"));

        if (!is_worker) {
            tools.push_back(make_tool(
                "hub_plan",
                "主控席专用（带外身份 + HMAC 权杖硬锁 CALLER_UNAUTHORIZED_LOCK，--mcp 调用必须传有效 director_token，严禁仅传 caller_session_id）：双向同步更新任务依赖图 DAG（支持 auto_dispatch 自动并发扇出唤醒真实席位与 tasks 批量拆单）、动态潮汐接棒（真实 git worktree）、归档小时工或拉起应急会议室。",
                R"JSON({"type":"object","properties":{"caller_session_id":{"type":"string","description":"主控席会话 UUID"},"director_token":{"type":"string","description":"必填主控 HMAC-SHA256 权杖（由 state/director_auth.key 签发）"},"action":{"type":"string","enum":["upsert_task","trigger_handoff","complete_worker_handback","set_engine_off","emergency_room"]},"auto_dispatch":{"type":"boolean","description":"为 true 且任务前置 deps 满足时，微内核通过 LiveBridge 并发自动唤醒目标真实 AI 席位并点亮星轨 running 态"},"dry_run":{"type":"boolean"},"task":{"type":"object","properties":{"code":{"type":"string"},"seat_id":{"type":"string"},"label":{"type":"string"},"deps":{"type":"array","items":{"type":"string"}},"status":{"type":"string"},"worktree_path":{"type":"string"},"target_session_id":{"type":"string"},"target_platform":{"type":"string","enum":["AGY","Codex","DSH"]},"dispatch_prompt":{"type":"string"},"auto_dispatch":{"type":"boolean"},"rev":{"type":"string"}}},"tasks":{"type":"array","items":{"type":"object"},"description":"可选：一次性写入并并发扇出多个子任务"},"seat_id":{"type":"string"},"engine":{"type":"string"},"worktree_path":{"type":"string"},"spawn_worker":{"type":"boolean"},"disabled":{"type":"boolean"},"brief_400":{"type":"string"}},"required":["action"]})JSON"));

            tools.push_back(make_tool(
                "hub_adopt",
                "主控席专用（带外身份 + HMAC 权杖硬锁 + 前后 TreeHash 一致性硬锁，--mcp 调用必须传有效 director_token）：执行四大真物理门禁（code: TreeHash+<=500行+repo gate / art2d: #2A2C30+无水印+OCR回执 / art3d: SpendLock+Blender洁净几何+KTX2 / media: 24fps+-14LUFS/-1dBTP+零字幕）或安全真实 git revert。",
                R"JSON({"type":"object","properties":{"caller_session_id":{"type":"string","description":"主控席会话 UUID"},"director_token":{"type":"string","description":"必填主控 HMAC-SHA256 权杖（由 state/director_auth.key 签发）"},"mode":{"type":"string","enum":["code","art2d","art3d","media","revert"]},"repo_dir":{"type":"string"},"expected_tree_hash":{"type":"string"},"es5_files":{"type":"array","items":{"type":"string"}},"test_cmd":{"type":"string"},"run_repo_gate":{"type":"boolean"},"artifact_path":{"type":"string"},"spend_lock_key":{"type":"string"},"require_ktx2":{"type":"boolean"},"max_tris":{"type":"integer"},"ocr_clean_receipt":{"type":"string"},"flow_prompt":{"type":"string"},"decision_id":{"type":"string"},"title":{"type":"string"},"tier":{"type":"integer"}},"required":["mode"]})JSON"));
        }

        Json res = Json::object();
        res["tools"] = std::move(tools);
        return res;
    }

    static void ensure_daemon_running() {
        Json ping_resp;
        if (pipe_rpc_call("ping", Json::object(), ping_resp, 300)) return;

        wchar_t exePath[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        std::wstring cmd = std::wstring(L"\"") + exePath + L"\" --daemon";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESHOWWINDOW;
        si.wShowWindow = SW_HIDE;
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                           CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr, nullptr, &si, &pi)) {
            CloseHandle(pi.hProcess);
            CloseHandle(pi.hThread);
            for (int i = 0; i < 20; ++i) {
                Sleep(75);
                if (pipe_rpc_call("ping", Json::object(), ping_resp, 250)) break;
            }
        }
    }

    static int run_stdio_loop() {
        bool is_worker = (get_env_utf8(L"SHUJI_WORKER") == "1");
        std::string env_caller = get_env_utf8(L"SHUJI_CALLER_SESSION_ID");
        std::string env_dir_tok = get_env_utf8(L"SHUJI_DIRECTOR_TOKEN");
        ensure_daemon_running();

        std::string line;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.empty()) continue;

            Json req;
            if (!Json::parse(line, req) || !req.is_object()) continue;

            std::string method = req.get_str("method");
            const Json& id = req.at_or_null("id");
            const Json& params = req.at_or_null("params");

            if (id.is_null() && method.rfind("notifications/", 0) == 0) continue;

            Json resp = Json::object();
            resp["jsonrpc"] = "2.0";
            resp["id"] = id;

            if (method == "initialize") {
                Json result = Json::object();
                result["protocolVersion"] = "2024-11-05";
                Json caps = Json::object();
                caps["tools"] = Json::object();
                result["capabilities"] = std::move(caps);
                Json info = Json::object();
                info["name"] = "shuji-native";
                info["version"] = kShujiVersion;
                result["serverInfo"] = std::move(info);
                resp["result"] = std::move(result);
            } else if (method == "tools/list") {
                resp["result"] = build_tool_list(is_worker);
            } else if (method == "tools/call") {
                std::string tool_name = params.get_str("name");
                Json args = params.at_or_null("arguments");
                if (!args.is_object()) args = Json::object();
                if (args.get_str("caller_session_id").empty() && !env_caller.empty()) {
                    args["caller_session_id"] = env_caller;
                }
                if (args.get_str("director_token").empty() && !env_dir_tok.empty()) {
                    args["director_token"] = env_dir_tok;
                }

                auto verdict = GuardHook::check_tool(tool_name, is_worker);
                Json tool_out;
                bool is_err = false;
                if (!verdict.allowed) {
                    tool_out = verdict.to_json();
                    tool_out["ok"] = false;
                    is_err = true;
                } else {
                    Json rpc_params = Json::object();
                    rpc_params["tool"] = tool_name;
                    rpc_params["args"] = args;
                    rpc_params["is_worker"] = is_worker;
                    if (!pipe_rpc_call("mcp_tool", rpc_params, tool_out, 60000)) {
                        tool_out = Json::object();
                        tool_out["ok"] = false;
                        tool_out["error"] = "shujid Named Pipe unreachable";
                        is_err = true;
                    } else {
                        is_err = !tool_out.get_bool("ok", true);
                    }
                }

                Json content = Json::array();
                Json block = Json::object();
                block["type"] = "text";
                block["text"] = tool_out.dump();
                content.push_back(std::move(block));

                Json result = Json::object();
                result["content"] = std::move(content);
                result["isError"] = is_err;
                resp["result"] = std::move(result);
            } else if (method == "ping") {
                resp["result"] = Json::object();
            } else {
                Json err = Json::object();
                err["code"] = -32601;
                err["message"] = "Method not found: " + method;
                resp["error"] = std::move(err);
            }

            std::cout << resp.dump() << "\n" << std::flush;
        }
        return 0;
    }
};

} // namespace shuji
