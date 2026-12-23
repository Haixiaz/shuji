#pragma once
// High-Risk Confirmable Command & Tool Rules (ShuJi v1.0.0 Inline Approval Card Layer)
// Note: Kernel hard locks (PRIVACY_VAULT_LOCK, EXT_BROWSER_LOCK, CLAUDE_FIREWALL_BLOCK, SECRET_KEY_LOCK) remain fail-closed.
//       CALLER_UNAUTHORIZED_LOCK) remain 100% unconditional deny/block in GuardHook.
//       This layer handles destructive-but-confirmable actions that surface an inline approval card.
#include <regex>
#include <string>
#include "../common/json.hpp"
#include "../common/win_util.hpp"

namespace shuji {

struct GuardAskMatch {
    bool matched = false;
    std::string rule_id;
    std::string rule_label;
    std::string action_title;
    std::string command_preview;

    Json to_json() const {
        Json j = Json::object();
        j["matched"] = matched;
        j["rule_id"] = rule_id;
        j["rule_label"] = rule_label;
        j["action_title"] = action_title;
        j["command_preview"] = command_preview;
        return j;
    }
};

struct GuardAskSettings {
    bool enabled = true;
    bool ask_recursive_delete = true;
    bool ask_git_destructive = true;
    bool ask_remote_pipe_exec = true;
    bool ask_sys_reg_proc = true;
};

class GuardAskEvaluator {
public:
    // Hard disk/root wipe patterns that must ALWAYS be unconditionally denied
    static bool is_catastrophic_wipe(const std::string& cmd, std::string* out_reason = nullptr) {
        if (cmd.empty()) return false;
        static const std::regex re_disk(
            R"((?:^|[\s;|&])(?:format\s+[a-z]:|diskpart\b|cipher\s+/w|dd\s+if=|mkfs\b))",
            std::regex::icase);
        static const std::regex re_root(
            R"((?:rm\s+-[a-z]*r[a-z]*f[a-z]*\s+(?:/|[a-z]:\\?\s*$)|rd\s+/s\s+/q\s+[a-z]:\\\s*$|Remove-Item\b.*[a-z]:\\["']?\s+.*-Recurse))",
            std::regex::icase);
        if (std::regex_search(cmd, re_disk) || std::regex_search(cmd, re_root)) {
            if (out_reason) {
                *out_reason = "磁盘格式化或盘符根目录递归清空属于毁灭性红线操作，已被物理拒绝。";
            }
            return true;
        }
        return false;
    }

    static std::string summarize_action(const std::string& tool_summary, const std::string& cmd) {
        if (!tool_summary.empty()) return tool_summary;
        std::string one;
        for (char c : cmd) {
            if (c == '\r' || c == '\n') {
                if (!one.empty()) break;
                continue;
            }
            one.push_back(c);
        }
        size_t a = 0;
        while (a < one.size() && (one[a] == ' ' || one[a] == '\t')) ++a;
        one = one.substr(a);
        if (one.size() > 72) {
            size_t n = 72;
            while (n > 0 && (static_cast<unsigned char>(one[n]) & 0xC0) == 0x80) --n;
            one = one.substr(0, n) + "…";
        }
        return one.empty() ? "执行高危终端命令" : one;
    }

    static GuardAskMatch evaluate_command(
        const std::string& cmd,
        const std::string& tool_summary = "",
        const GuardAskSettings& cfg = {})
    {
        GuardAskMatch res;
        if (!cfg.enabled || cmd.empty()) return res;

        if (cfg.ask_recursive_delete) {
            static const std::regex re_del(
                R"((\brm\s+-[a-z]*[rf]|\bRemove-Item\b[^\r\n;|&]*(?:-Recurse|\*[^\r\n;|&]*-Force|-Force[^\r\n;|&]*\*)|\brd\s+/s|\brmdir\s+/s|\bdel\s+/[sfq]))",
                std::regex::icase);
            if (std::regex_search(cmd, re_del)) {
                res.matched = true;
                res.rule_id = "ASK_RECURSIVE_DELETE";
                res.rule_label = "递归或强制删除文件/目录 (rm -rf / Remove-Item -Recurse / rd /s)";
                res.action_title = summarize_action(tool_summary, cmd);
                res.command_preview = cmd;
                return res;
            }
        }

        if (cfg.ask_git_destructive) {
            static const std::regex re_git(
                R"(\bgit\s+(?:push\b[^\r\n]*(?:--force|-f\b|--force-with-lease)|reset\s+--hard|clean\s+-[a-z]*f|branch\s+-D|checkout\s+--\s+\.))",
                std::regex::icase);
            if (std::regex_search(cmd, re_git)) {
                res.matched = true;
                res.rule_id = "ASK_GIT_DESTRUCTIVE";
                res.rule_label = "高危 Git 覆写或清理 (push --force / reset --hard / clean -f / branch -D)";
                res.action_title = summarize_action(tool_summary, cmd);
                res.command_preview = cmd;
                return res;
            }
        }

        if (cfg.ask_remote_pipe_exec) {
            static const std::regex re_pipe(
                R"(\b(?:irm|Invoke-RestMethod|Invoke-WebRequest|curl|wget)\b[^\r\n]*\|\s*(?:iex|Invoke-Expression|bash|sh|pwsh|powershell)\b)",
                std::regex::icase);
            if (std::regex_search(cmd, re_pipe)) {
                res.matched = true;
                res.rule_id = "ASK_REMOTE_PIPE_EXEC";
                res.rule_label = "远程脚本下载并直接管道执行 (irm/curl/wget | iex/sh)";
                res.action_title = summarize_action(tool_summary, cmd);
                res.command_preview = cmd;
                return res;
            }
        }

        if (cfg.ask_sys_reg_proc) {
            static const std::regex re_sys(
                R"((\breg\s+(?:add|delete|import)\b|\btaskkill\s+/f\b|\bStop-Process\b[^\r\n]*-Force|\bsc(?:\.exe)?\s+(?:delete|stop|config)\b|\bshutdown\b|\bbcdedit\b|\bnetsh\s+(?:int|interface|winsock|advfirewall)\b))",
                std::regex::icase);
            if (std::regex_search(cmd, re_sys)) {
                res.matched = true;
                res.rule_id = "ASK_SYS_REG_PROC";
                res.rule_label = "系统注册表/强杀进程/网络服务变更 (reg / taskkill /f / Stop-Process -Force / netsh)";
                res.action_title = summarize_action(tool_summary, cmd);
                res.command_preview = cmd;
                return res;
            }
        }
        return res;
    }

    static GuardAskMatch evaluate_hook_payload(const Json& hook_in, const GuardAskSettings& cfg = {}) {
        if (!hook_in.is_object() || !cfg.enabled) return {};
        const Json& tc = hook_in.at_or_null("toolCall");
        Json args = tc.is_object()
            ? (tc.contains("args") ? tc.at_or_null("args") : tc.at_or_null("arguments"))
            : (hook_in.contains("tool_input") ? hook_in.at_or_null("tool_input") : hook_in.at_or_null("arguments"));
        if (!args.is_object()) return {};

        std::string summary = args.get_str("toolSummary", args.get_str("description"));
        for (const char* ck : { "CommandLine", "command", "cmd" }) {
            std::string cmd = args.get_str(ck);
            if (!cmd.empty()) {
                auto m = evaluate_command(cmd, summary, cfg);
                if (m.matched) return m;
            }
        }
        return {};
    }
};

} // namespace shuji
