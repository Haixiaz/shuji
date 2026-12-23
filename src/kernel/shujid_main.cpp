// shujid.exe v1.0.0 — Pure Windows Native Headless Microkernel Entrypoint
#include "shujid_kernel.hpp"
#include <shellapi.h>
#include <iostream>

using namespace shuji;

namespace {

std::string read_all_stdin_pipe(size_t max_bytes = 256 * 1024) {
    HANDLE hin = GetStdHandle(STD_INPUT_HANDLE);
    if (!hin || hin == INVALID_HANDLE_VALUE) return {};
    DWORD ftype = GetFileType(hin);
    if (ftype != FILE_TYPE_PIPE && ftype != FILE_TYPE_DISK) return {};
    std::string out;
    char buf[4096];
    DWORD nread = 0;
    while (out.size() < max_bytes && ReadFile(hin, buf, sizeof(buf), &nread, nullptr) && nread > 0) {
        out.append(buf, nread);
    }
    return out;
}

} // namespace

int main(int /*argc*/, char** /*argv*/) {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    int wargc = 0;
    LPWSTR* wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    std::vector<std::string> args;
    if (wargv) {
        args.reserve(static_cast<size_t>(wargc));
        for (int i = 0; i < wargc; ++i) args.push_back(wide_to_utf8(wargv[i]));
        LocalFree(wargv);
    }

    std::string mode = (args.size() >= 2) ? args[1] : "--daemon";

    if (mode == "--mcp") {
        return ShujiMcpStdioServer::run_stdio_loop();
    }

    if (mode == "--skill-doc") {
        std::cout << build_embedded_skill_doc();
        return 0;
    }

    if (mode == "--version") {
        std::cout << kShujiVersion << "\n";
        return 0;
    }

    if (mode == "--status") {
        Json resp;
        if (pipe_rpc_call("get_snapshot", Json::object(), resp, 4000)) {
            std::cout << resp.dump() << "\n";
            return 0;
        }
        std::cout << R"({"ok":false,"error":"shujid daemon not running"})" << "\n";
        return 1;
    }

    if (mode == "--stop") {
        Json resp;
        bool ok = pipe_rpc_call("shutdown", Json::object(), resp, 2000);
        std::cout << (ok ? R"({"ok":true,"stopped":true})" : R"({"ok":false,"stopped":false})") << "\n";
        return ok ? 0 : 1;
    }

    // Supports BOTH Antigravity IDE PreToolUse stdin JSON (args.size() == 2) AND direct CLI arguments!
    if (mode == "--guard-check") {
        if (args.size() == 2) {
            std::string raw_in = read_all_stdin_pipe();
            Json hook_in = Json::parse_or_null(raw_in);
            std::string pm_sid;
            Json ping_r;
            if (pipe_rpc_call("ping", Json::object(), ping_r, 150) && !ping_r.get_str("pm_primary_session_id").empty()) {
                pm_sid = ping_r.get_str("pm_primary_session_id");
            }
            GuardVerdict v = GuardHook::evaluate_pre_tool_use(hook_in, pm_sid);
            if (!v.allowed) {
                Json rep;
                pipe_rpc_call("guard_report_block", Json::object(), rep, 150);
                Json out = Json::object();
                // Antigravity IDE camelCase protojson requires "deny"; snake_case tool_name/tool_input hook contract expects "block"
                out["decision"] = hook_in.contains("toolCall") ? "deny" : "block";
                out["reason"] = "[" + v.rule_id + "] " + v.reason;
                std::cout << out.dump();
                return 0;
            }
            // ShuJi v1.0.0: Evaluate high-risk confirmable actions & sync inline approval card to shuji-studio
            Json ask_req = Json::object();
            ask_req["hook_input"] = hook_in;
            Json ask_resp;
            if (pipe_rpc_call("guard_check_ask", ask_req, ask_resp, 200) && ask_resp.get_bool("ask_required", false)) {
                Json out = Json::object();
                out["decision"] = "ask";
                out["reason"] = "[枢机 GuardHook 风险确认] 命中高危规则「" + ask_resp.get_str("rule_label") + "」，请人工确认";
                std::cout << out.dump();
                return 0;
            }
            std::cout << R"({"decision":"allow","reason":""})";
            return 0;
        }
        std::string kind = (args.size() >= 4) ? args[2] : "command";
        std::string payload = (args.size() >= 4) ? args[3] : args[2];
        GuardVerdict v = (kind == "path") ? GuardHook::check_path(payload)
                       : (kind == "tool") ? GuardHook::check_tool(payload)
                       : (kind == "flow_prompt") ? GuardHook::check_flow_prompt(payload)
                       : (kind == "claude") ? GuardHook::check_claude_wall("cli", payload)
                       : GuardHook::check_command(payload);
        if (!v.allowed) {
            Json rep;
            pipe_rpc_call("guard_report_block", Json::object(), rep, 150);
        }
        std::cout << v.to_json().dump() << "\n";
        return v.allowed ? 0 : 2;
    }

    if (mode == "--heartbeat" && args.size() >= 3) {
        Json p = Json::object();
        if (args.size() == 3) {
            p["session_id"] = args[2];
        } else {
            p["seat_id"] = args[2];
            p["session_id"] = args[3];
            if (args.size() >= 5) p["engine"] = args[4];
            if (args.size() >= 6) p["pinned"] = (args[5] == "1" || args[5] == "true");
        }
        Json resp;
        if (!pipe_rpc_call("heartbeat", p, resp, 1500)) {
            ShujiMcpStdioServer::ensure_daemon_running();
            pipe_rpc_call("heartbeat", p, resp, 2000);
        }
        std::cout << resp.dump() << "\n";
        return 0;
    }

    if (mode == "--hook-heartbeat") {
        std::string raw_in = read_all_stdin_pipe(32768);
        std::string cid;
        Json j;
        if (!raw_in.empty() && Json::parse(raw_in, j) && j.is_object()) {
            cid = j.get_str("conversation_id", j.get_str("conversationId"));
        }
        Json resp;
        if (!pipe_rpc_call("ping", Json::object(), resp, 120)) {
            ShujiMcpStdioServer::ensure_daemon_running();
        }
        if (!cid.empty()) {
            Json p = Json::object();
            p["session_id"] = cid;
            p["engine"] = "AGY";
            pipe_rpc_call("heartbeat", p, resp, 250);
        }
        return 0;
    }

    if (mode == "--e2ee-pair") {
        std::string name = (args.size() >= 3) ? args[2] : "ShuJi Companion Mobile";
        std::string dev_id = (args.size() >= 4) ? args[3] : "";
        std::cout << E2eeDeviceStore::pair_device(name, dev_id).dump() << "\n";
        return 0;
    }

    if (mode == "--e2ee-import" && args.size() >= 4) {
        std::string dev_id = args[2];
        std::string key_b64 = args[3];
        std::string name = (args.size() >= 5) ? args[4] : "ShuJi Companion Mobile";
        std::cout << E2eeDeviceStore::import_device(dev_id, name, key_b64).dump() << "\n";
        return 0;
    }

    if (mode == "--e2ee-unpair" && args.size() >= 3) {
        std::cout << E2eeDeviceStore::unpair_device(args[2]).dump() << "\n";
        return 0;
    }

    if (mode == "--e2ee-selftest") {
        Json paired = E2eeDeviceStore::pair_device("__selftest_tmp__");
        std::string dev_id = paired.get_str("dev_id");
        std::string key_b64 = paired.get_str("master_key_b64");

        Json payload = Json::object();
        payload["method"] = "ping";
        payload["params"] = Json::object();
        Json env;
        bool enc_ok = E2eeCodec::encrypt_envelope(dev_id, key_b64, 1, payload, env);
        Json req_body = Json::object();
        req_body["envelope"] = env;

        int selftest_port = 18792;
        std::string pov = get_env_utf8(L"SHUJI_E2EE_PORT_OVERRIDE");
        if (!pov.empty()) { try { selftest_port = std::stoi(pov); } catch (...) { selftest_port = 18792; } }
        bool live_tcp = (selftest_port > 0) && LiveBridge::probe_localhost_tcp(static_cast<uint16_t>(selftest_port), 300);
        Json out = Json::object();
        out["encrypt_ok"] = enc_ok;
        out["tcp_18792_live"] = live_tcp;
        out["key_in_http_body"] = false;

        bool pass = false;
        if (live_tcp && enc_ok) {
            auto r1 = LiveBridge::winhttp_post_json(L"127.0.0.1", static_cast<uint16_t>(selftest_port), L"/api/e2ee/rpc", req_body, {}, 4000);
            auto r2 = LiveBridge::winhttp_post_json(L"127.0.0.1", static_cast<uint16_t>(selftest_port), L"/api/e2ee/rpc", req_body, {}, 4000);
            bool dec_ok = false;
            std::string daemon_name;
            if (r1.ok && r1.json.get_bool("ok")) {
                Json dec = E2eeCodec::decrypt_envelope(r1.json.at_or_null("envelope"), key_b64, nullptr);
                dec_ok = dec.get_bool("ok");
                daemon_name = dec.at_or_null("payload").get_str("daemon");
            }
            bool replay_blocked = (!r2.ok && r2.json.get_str("reason") == "replay_rejected");
            out["first_http"] = r1.status;
            out["decrypt_response_ok"] = dec_ok;
            out["daemon_echo"] = daemon_name;
            out["replay_http"] = r2.status;
            out["replay_blocked"] = replay_blocked;
            pass = (dec_ok && replay_blocked && daemon_name == "shujid");
        } else if (enc_ok) {
            ReplayGuard rg;
            Json d1 = E2eeCodec::decrypt_envelope(env, key_b64, &rg);
            Json d2 = E2eeCodec::decrypt_envelope(env, key_b64, &rg);
            out["local_codec_ok"] = d1.get_bool("ok");
            out["replay_blocked"] = (!d2.get_bool("ok") && d2.get_str("reason") == "replay_rejected");
            pass = (d1.get_bool("ok") && out.get_bool("replay_blocked"));
        }

        E2eeDeviceStore::unpair_device(dev_id);
        out["ok"] = pass;
        std::cout << out.dump() << "\n";
        return pass ? 0 : 1;
    }

    std::wstring mutex_name = L"Local\\ShuJiKernelDaemonV1";
    std::string pipe_ov = get_env_utf8(L"SHUJI_PIPE_NAME_OVERRIDE");
    if (!pipe_ov.empty()) {
        std::string tag = sha256_hex(pipe_ov.data(), pipe_ov.size()).substr(0, 12);
        mutex_name = L"Local\\ShuJiKernelDaemon_" + utf8_to_wide(tag);
    }
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, mutex_name.c_str());
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    int e2ee_port = 18792;
    std::string port_ov = get_env_utf8(L"SHUJI_E2EE_PORT_OVERRIDE");
    if (!port_ov.empty()) {
        try { e2ee_port = std::stoi(port_ov); } catch (...) { e2ee_port = 18792; }
    }

    ShujiKernel kernel;
    if (!kernel.init()) {
        if (hMutex) CloseHandle(hMutex);
        return 1;
    }
    kernel.start_background();

    NamedPipeRpcServer pipe_srv([&kernel](const std::string& m, const Json& p) {
        return kernel.handle_rpc(m, p);
    });
    NativeE2eeLanServer e2ee_srv([&kernel](const std::string& m, const Json& p, const std::string& dev_id) {
        return kernel.handle_rpc(m, p, dev_id);
    });

    kernel.set_shutdown_cb([&pipe_srv, &e2ee_srv, &kernel]() {
        std::thread([&pipe_srv, &e2ee_srv, &kernel]() {
            Sleep(40);
            kernel.stop_background();
            e2ee_srv.stop();
            pipe_srv.stop();
        }).detach();
    });

    if (e2ee_port > 0) e2ee_srv.start(static_cast<uint16_t>(e2ee_port));
    pipe_srv.run_blocking();
    kernel.stop_background();
    if (e2ee_port > 0) e2ee_srv.stop();

    if (hMutex) CloseHandle(hMutex);
    return 0;
}
