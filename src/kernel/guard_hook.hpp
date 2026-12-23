#pragma once
// Kernel-level GuardHook & DirectorAuth (ShuJi v1.0.0) — Enforces:
//   1. Unforgeable Host Identity vs Cryptographic HMAC-SHA256 Lock on hub_plan / hub_adopt
//   2. EXT_BROWSER_LOCK: Prevents unprompted external visible browser popups during background runs
//   3. SECRET_KEY_LOCK & PRIVACY_VAULT_LOCK: Protects credential vaults & user-configured protected_paths
//   4. CLAUDE_FIREWALL_BLOCK: Strictly isolates orchestration to Antigravity / Codex / DeepSeek
#include <cctype>
#include <cstring>
#include <string>
#include <vector>
#include "../common/json.hpp"
#include "../common/win_util.hpp"
#include "guard_ask_rules.hpp"

namespace shuji {

struct GuardVerdict {
    bool allowed = true;
    std::string rule_id;
    std::string reason;

    Json to_json() const {
        Json j = Json::object();
        j["allowed"] = allowed;
        j["rule_id"] = rule_id;
        j["reason"] = reason;
        return j;
    }
};

class DirectorAuth {
public:
    static std::filesystem::path key_path() {
        return resolve_state_dir() / L"director_auth.key";
    }

    static std::string ensure_secret_key() {
        auto kp = key_path();
        std::string cur = read_text_file(kp, 256);
        while (!cur.empty() && (cur.back() == '\r' || cur.back() == '\n' || cur.back() == ' ')) cur.pop_back();
        if (cur.size() >= 32) return cur;
        uint8_t raw[32] = {};
        cng_random_bytes(raw, 32);
        std::string hex = bytes_to_hex(raw, 32);
        write_text_file(kp, hex + "\n");
        return hex;
    }

    static std::string issue_hmac_token(const std::string& caller_sid, const std::string& tool_name) {
        std::string secret = ensure_secret_key();
        return hmac_sha256_hex(secret, caller_sid + "|" + tool_name);
    }

    static bool constant_time_eq(const std::string& a, const std::string& b) {
        if (a.empty() || a.size() != b.size()) return false;
        unsigned char diff = 0;
        for (size_t i = 0; i < a.size(); ++i) {
            diff |= static_cast<unsigned char>(a[i] ^ b[i]);
        }
        return diff == 0;
    }

    static bool is_valid_director_token(
        const std::string& director_token,
        const std::string& caller_sid,
        const std::string& pm_primary_sid,
        const std::string& tool_name)
    {
        if (director_token.empty()) return false;
        std::string secret = ensure_secret_key();
        if (constant_time_eq(director_token, secret)) return true;
        if (!caller_sid.empty() && constant_time_eq(director_token, hmac_sha256_hex(secret, caller_sid + "|" + tool_name))) return true;
        if (!pm_primary_sid.empty() && constant_time_eq(director_token, hmac_sha256_hex(secret, pm_primary_sid + "|" + tool_name))) return true;
        if (constant_time_eq(director_token, hmac_sha256_hex(secret, "director|" + tool_name))) return true;
        return false;
    }

    static GuardVerdict verify_caller(
        const std::string& tool_name,
        bool env_is_worker,
        const std::string& caller_sid,
        const std::string& director_token,
        const std::string& pm_primary_sid,
        bool caller_sid_from_trusted_host = false)
    {
        if (tool_name != "hub_plan" && tool_name != "hub_adopt") {
            return { true, "", "" };
        }
        if (env_is_worker) {
            return { false, "SHUJI_WORKER_LOCK",
                     "SHUJI_WORKER=1 内核物理禁令：执行席与接棒会话严禁调用 hub_plan 或 hub_adopt。" };
        }
        if (!caller_sid.empty() && caller_sid.rfind("worker_", 0) == 0) {
            return { false, "CALLER_UNAUTHORIZED_LOCK",
                     "调用方身份硬锁拦截：临时接棒会话严禁调用 " + tool_name + "。" };
        }
        if (caller_sid_from_trusted_host) {
            if (!caller_sid.empty() && !pm_primary_sid.empty() && caller_sid == pm_primary_sid) {
                return { true, "", "" };
            }
            if (is_valid_director_token(director_token, caller_sid, pm_primary_sid, tool_name)) {
                return { true, "", "" };
            }
            return { false, "CALLER_UNAUTHORIZED_LOCK",
                     "调用方身份硬锁拦截：当前宿主会话非主控架构席，越权调用 " + tool_name + " 已被物理拒绝。" };
        }
        if (is_valid_director_token(director_token, caller_sid, pm_primary_sid, tool_name)) {
            return { true, "", "" };
        }
        return { false, "CALLER_UNAUTHORIZED_LOCK",
                 "调用方身份硬锁拦截：--mcp 通道必须提供由 state/director_auth.key 签发的有效 HMAC-SHA256 director_token 权杖。" };
    }
};

class GuardHook {
public:
    static bool contains_cjk(const std::string& utf8) {
        const unsigned char* p = reinterpret_cast<const unsigned char*>(utf8.data());
        size_t n = utf8.size();
        for (size_t i = 0; i < n; ) {
            if (p[i] < 0x80) { ++i; continue; }
            if ((p[i] & 0xE0) == 0xC0 && i + 1 < n) { i += 2; continue; }
            if ((p[i] & 0xF0) == 0xE0 && i + 2 < n) {
                uint32_t cp = ((p[i] & 0x0F) << 12) | ((p[i+1] & 0x3F) << 6) | (p[i+2] & 0x3F);
                if ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF) ||
                    (cp >= 0x3000 && cp <= 0x303F) || (cp >= 0xFF00 && cp <= 0xFFEF)) {
                    return true;
                }
                i += 3;
                continue;
            }
            if ((p[i] & 0xF8) == 0xF0 && i + 3 < n) { i += 4; continue; }
            ++i;
        }
        return false;
    }

    static bool is_claude_token(const std::string& raw) {
        if (raw.empty()) return false;
        std::string lo = to_lower_ascii(raw);
        const char* pats[] = {
            "claude", "cluade", "anthropic", "claude-opus", "claude-sonnet", "claude-haiku",
            "claude_opus", "claude_sonnet", "claude_haiku", "claude-3", "claude-4", "claude-5"
        };
        for (const char* p : pats) {
            if (lo.find(p) != std::string::npos) return true;
        }
        if (lo == "cld" || lo == "3p" || lo == "opus" || lo == "sonnet" || lo == "haiku") return true;
        return false;
    }

    static GuardVerdict check_claude_wall(const std::string& ctx_label, const std::string& value) {
        if (is_claude_token(value)) {
            return { false, "CLAUDE_FIREWALL_BLOCK",
                     "命中引擎防火墙（" + ctx_label + "）：系统硬隔离仅支持 Antigravity / Codex / DeepSeek 三端体系。" };
        }
        return { true, "", "" };
    }

    static std::string sanitize_claude_label(const std::string& raw) {
        if (raw.empty()) return raw;
        std::string out = raw;
        auto repl_ci = [&](const std::string& needle, const std::string& repl) {
            for (;;) {
                std::string lo = to_lower_ascii(out);
                size_t p = lo.find(needle);
                if (p == std::string::npos) break;
                out.replace(p, needle.size(), repl);
            }
        };
        repl_ci("claude-opus", "AGY-Flagship");
        repl_ci("claude-sonnet", "AGY-Standard");
        repl_ci("claude-haiku", "AGY-Fast");
        repl_ci("anthropic", "Blocked");
        repl_ci("claude", "AGY");
        repl_ci("cluade", "AGY");
        return out;
    }

    static GuardVerdict check_tool(const std::string& tool_name, bool is_worker = false) {
        std::string lo = to_lower_ascii(tool_name);
        if (lo.find("open_video_auth_browser") != std::string::npos ||
            lo.find("app_vt_open_auth") != std::string::npos) {
            return { false, "EXT_BROWSER_LOCK",
                     "已启用无干扰后台策略：禁止外部可见浏览器弹窗，请使用客户端内置浏览器子代理。" };
        }
        if (is_worker && (lo == "hub_plan" || lo == "hub_adopt" ||
                          lo.find("hub_plan") != std::string::npos || lo.find("hub_adopt") != std::string::npos)) {
            return { false, "SHUJI_WORKER_LOCK",
                     "SHUJI_WORKER=1 内核物理禁令：执行席严禁调用 hub_plan 或 hub_adopt，杜绝自审过关。" };
        }
        return { true, "", "" };
    }

    static GuardVerdict check_mcp_tool(const std::string& tool_name, bool is_worker) {
        return check_tool(tool_name, is_worker);
    }

    static GuardVerdict check_command(
        const std::string& cmd,
        const std::string& caller_conv_id = "",
        bool caller_conv_trusted = false,
        const std::string& pm_primary_sid = "")
    {
        std::string lo = to_lower_ascii(cmd);
        const char* claude_cmd_tokens[] = {
            "claude.exe", "claude-code", "claude code", "anthropic.com", "api.anthropic",
            "--model claude", "--model=claude", "model: claude", "claude-opus", "claude-sonnet", "claude-haiku"
        };
        for (const char* tok : claude_cmd_tokens) {
            if (lo.find(tok) != std::string::npos) {
                return { false, "CLAUDE_FIREWALL_BLOCK",
                         "命中引擎防火墙：禁止接入、切换或调用非许可引擎。" };
            }
        }
        bool is_headless = (lo.find("--headless") != std::string::npos);
        if (!is_headless) {
            const char* browser_tokens[] = {
                "msedge.exe", "chrome.exe", "firefox.exe", "brave.exe",
                "start chrome", "start msedge", "start firefox", "start brave",
                "start http://", "start https://", "start \"http", "start 'http",
                "chrome http", "msedge http", "firefox http",
                "open_video_auth_browser", "start-process http", "start-process \"http",
                "start-process 'http", "explorer http", "explorer.exe http"
            };
            for (const char* tok : browser_tokens) {
                if (lo.find(tok) != std::string::npos) {
                    return { false, "EXT_BROWSER_LOCK",
                             "命中后台无干扰红线：严禁拉起本地外部可见浏览器，网页访问请走内置侧边栏浏览器。" };
                }
            }
        }
        std::string wipe_reason;
        if (GuardAskEvaluator::is_catastrophic_wipe(cmd, &wipe_reason)) {
            return { false, "CATASTROPHIC_WIPE_LOCK", wipe_reason };
        }
        return check_path(cmd, caller_conv_id, caller_conv_trusted, pm_primary_sid);
    }

    static GuardVerdict check_path(
        const std::string& raw_path,
        const std::string& caller_conv_id = "",
        bool caller_conv_trusted = false,
        const std::string& pm_primary_sid = "")
    {
        std::string lo = to_lower_ascii(raw_path);
        for (char& c : lo) if (c == '/') c = '\\';

        if (lo.find("e2ee_devices.json") != std::string::npos ||
            lo.find("local_account_vault") != std::string::npos ||
            lo.find("\\.ssh\\id_") != std::string::npos) {
            return { false, "SECRET_KEY_LOCK",
                     "命中设备与本地账号凭据库保护锁：严禁直接读取或修改明文密钥快照库。" };
        }
        if (lo.find("director_auth.key") != std::string::npos) {
            bool is_trusted_pm = caller_conv_trusted && !caller_conv_id.empty() &&
                                 !pm_primary_sid.empty() && caller_conv_id == pm_primary_sid;
            if (!is_trusted_pm) {
                return { false, "CALLER_UNAUTHORIZED_LOCK",
                         "调用方身份硬锁拦截：仅主控架构席允许访问 state/director_auth.key。" };
            }
        }

        // User-configurable protected_paths from state/guard_policy.json
        auto pol_p = resolve_state_dir() / L"guard_policy.json";
        std::error_code ec;
        if (std::filesystem::exists(pol_p, ec)) {
            Json pol = Json::parse_or_null(read_text_file(pol_p, 65536));
            const Json& ppaths = pol.at_or_null("protected_paths");
            if (ppaths.is_array()) {
                for (const auto& item : ppaths.as_array()) {
                    if (!item.is_string()) continue;
                    std::string pat = to_lower_ascii(item.as_string());
                    for (char& c : pat) if (c == '/') c = '\\';
                    if (!pat.empty() && lo.find(pat) != std::string::npos) {
                        return { false, "PRIVACY_VAULT_LOCK",
                                 "命中自定义隐私目录保护锁（guard_policy.json）：禁止访问受保护路径 " + item.as_string() };
                    }
                }
            }
        }
        return { true, "", "" };
    }

    static GuardVerdict check_flow_prompt(const std::string& prompt) {
        if (prompt.empty()) return { true, "", "" };
        if (contains_cjk(prompt)) {
            return { false, "FLOW_PROMPT_CJK_BLOCK",
                     "视频生成提示词须使用纯英文描述以避免画面底部产生伪字幕。" };
        }
        std::string lo = to_lower_ascii(prompt);
        const char* sub_words[] = { "subtitle:", "subtitles:", "caption:", "captions:", "on-screen text:" };
        for (const char* w : sub_words) {
            if (lo.find(w) != std::string::npos) {
                return { false, "FLOW_PROMPT_SUBTITLE_BLOCK",
                         "视频生成提示词禁止要求内嵌字幕文本（字幕应由后期独立轨道合成）。" };
            }
        }
        return { true, "", "" };
    }

    static GuardVerdict evaluate_pre_tool_use(const Json& hook_in, const std::string& pm_primary_sid) {
        if (!hook_in.is_object()) return { true, "", "" };
        bool is_worker = (get_env_utf8(L"SHUJI_WORKER") == "1");
        std::string conv_id = hook_in.get_str("conversationId", hook_in.get_str("conversation_id"));
        bool conv_trusted = !conv_id.empty();

        std::string tool_name = hook_in.get_str("tool_name");
        Json tool_input = hook_in.at_or_null("tool_input");
        if (tool_name.empty() && hook_in.at_or_null("toolCall").is_object()) {
            const Json& tc = hook_in.at_or_null("toolCall");
            tool_name = tc.get_str("name", tc.get_str("toolName"));
            tool_input = tc.at_or_null("arguments");
            if (tool_input.is_string()) tool_input = Json::parse_or_null(tool_input.as_string());
        }

        auto tv = check_tool(tool_name, is_worker);
        if (!tv.allowed) return tv;

        std::string lo_tool = to_lower_ascii(tool_name);
        if (lo_tool == "hub_plan" || lo_tool == "hub_adopt" ||
            lo_tool.find("shuji_hub_plan") != std::string::npos ||
            lo_tool.find("shuji_hub_adopt") != std::string::npos) {
            std::string canonical = (lo_tool.find("hub_plan") != std::string::npos) ? "hub_plan" : "hub_adopt";
            std::string dtok = tool_input.is_object() ? tool_input.get_str("director_token") : "";
            auto cv = DirectorAuth::verify_caller(canonical, is_worker, conv_id, dtok, pm_primary_sid, conv_trusted);
            if (!cv.allowed) return cv;
        }

        if (tool_input.is_object()) {
            for (const char* ck : { "CommandLine", "command", "cmd", "script", "Script" }) {
                std::string cmd = tool_input.get_str(ck);
                if (!cmd.empty()) {
                    auto v = check_command(cmd, conv_id, conv_trusted, pm_primary_sid);
                    if (!v.allowed) return v;
                }
            }
            for (const char* pk : { "Path", "path", "TargetFile", "DirectoryPath", "SearchPath", "Cwd", "cwd" }) {
                std::string p = tool_input.get_str(pk);
                if (!p.empty()) {
                    auto v = check_path(p, conv_id, conv_trusted, pm_primary_sid);
                    if (!v.allowed) return v;
                }
            }
            if (tool_input.at_or_null("Arguments").is_object()) {
                std::string raw_args = tool_input.at_or_null("Arguments").dump();
                auto v = check_path(raw_args, conv_id, conv_trusted, pm_primary_sid);
                if (!v.allowed) return v;
            }
        }
        return { true, "", "" };
    }
};

} // namespace shuji
