#include "gatekeeper.hpp"
#include "guard_hook.hpp"
#include "../common/conpty_runner.hpp"
#include "../common/win_util.hpp"
#include <cctype>
#include <fstream>
#include <regex>
#include <sstream>

namespace shuji {

namespace {

std::string trim_line_end(std::string s) {
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) {
        s.pop_back();
    }
    return s;
}

int count_physical_lines(const std::string& src) {
    if (src.empty()) return 0;
    int lines = 1;
    for (size_t i = 0; i < src.size(); ++i) {
        if (src[i] == '\n') {
            if (i + 1 < src.size()) ++lines;
        }
    }
    return lines;
}

// Determines if '/' at current position starts a RegExp literal rather than division
bool can_start_regex_after(const std::string& prev_word, char prev_non_ws) {
    if (prev_non_ws == '\0') return true;
    if (!prev_word.empty()) {
        static const char* kw[] = {
            "return", "throw", "case", "in", "of", "typeof", "instanceof",
            "void", "delete", "new", "else", "do", "yield", "await"
        };
        for (const char* k : kw) {
            if (prev_word == k) return true;
        }
        return false;
    }
    const std::string openers = "([{:;,=!?&|^~+-*%<>";
    return openers.find(prev_non_ws) != std::string::npos;
}

} // namespace

bool Gatekeeper::is_git_worktree(const std::string& dir_path) {
    if (dir_path.empty() || !std::filesystem::exists(utf8_to_wide(dir_path))) return false;
    std::wstring git = quote_arg_w(resolve_git_exe());
    auto r = run_headless_process(git + L" --no-optional-locks rev-parse --is-inside-work-tree",
                                  utf8_to_wide(dir_path), 5000, false);
    return r.exit_code == 0 && trim_line_end(r.stdout_str) == "true";
}

std::string Gatekeeper::compute_git_tree_hash(const std::string& repo_dir, bool include_working_tree) {
    if (!is_git_worktree(repo_dir)) return {};
    std::wstring git = quote_arg_w(resolve_git_exe());
    std::wstring wdir = utf8_to_wide(repo_dir);

    if (!include_working_tree) {
        auto r = run_headless_process(git + L" --no-optional-locks rev-parse HEAD^{tree}", wdir, 6000, false);
        return (r.exit_code == 0) ? trim_line_end(r.stdout_str) : std::string();
    }

    // Copy real git index to %TEMP% so git add -A + write-tree NEVER mutates user's index!
    auto idx_path_r = run_headless_process(git + L" --no-optional-locks rev-parse --git-path index", wdir, 5000, false);
    std::filesystem::path src_idx(utf8_to_wide(trim_line_end(idx_path_r.stdout_str)));
    if (!src_idx.is_absolute()) src_idx = std::filesystem::path(wdir) / src_idx;

    auto tmp_idx = resolve_cache_tmp_dir() / utf8_to_wide("git_idx_" + generate_uuid_v4() + ".idx");
    std::error_code ec;
    if (std::filesystem::exists(src_idx, ec)) {
        std::filesystem::copy_file(src_idx, tmp_idx, std::filesystem::copy_options::overwrite_existing, ec);
    }

    std::vector<std::pair<std::wstring, std::wstring>> env = {
        { L"GIT_INDEX_FILE", tmp_idx.wstring() }
    };
    run_headless_process(git + L" add -A", wdir, 10000, false, env);
    auto wt_r = run_headless_process(git + L" write-tree", wdir, 8000, false, env);
    std::filesystem::remove(tmp_idx, ec);

    if (wt_r.exit_code != 0) return {};
    return trim_line_end(wt_r.stdout_str);
}

Json Gatekeeper::check_file_line_limit(const std::filesystem::path& file_path, int max_lines) {
    Json res = Json::object();
    res["file"] = wide_to_utf8(file_path.wstring());
    if (!std::filesystem::exists(file_path)) {
        res["ok"] = false;
        res["error"] = "FILE_NOT_FOUND";
        return res;
    }
    std::string src = read_text_file(file_path, 4 * 1024 * 1024);
    int lines = count_physical_lines(src);
    res["lines"] = lines;
    res["max_lines"] = max_lines;
    res["ok"] = (lines <= max_lines);
    if (lines > max_lines) {
        res["error"] = "FILE_LENGTH_EXCEEDED";
    }
    return res;
}

Json Gatekeeper::check_pure_es5_file(const std::filesystem::path& js_path, int max_lines) {
    Json res = Json::object();
    res["file"] = wide_to_utf8(js_path.wstring());
    std::string src = read_text_file(js_path, 4 * 1024 * 1024);
    if (src.empty()) {
        res["ok"] = false;
        res["error"] = "empty or unreadable file";
        return res;
    }

    int total_lines = count_physical_lines(src);
    res["lines"] = total_lines;
    Json violations = Json::array();
    if (max_lines > 0 && total_lines > max_lines) {
        Json v = Json::object();
        v["line"] = total_lines;
        v["token"] = "FILE_LENGTH_EXCEEDED(>" + std::to_string(max_lines) + ")";
        violations.push_back(std::move(v));
    }

    // Regex-literal-aware ES5 stripper preserving exact line numbers
    std::string stripped;
    stripped.reserve(src.size());
    bool in_sq = false, in_dq = false, in_sl = false, in_ml = false, in_rx = false, in_rx_cls = false;
    int line = 1;
    char prev_non_ws = '\0';
    std::string prev_word;
    std::string cur_word;

    auto flush_word = [&]() {
        if (!cur_word.empty()) {
            prev_word = cur_word;
            cur_word.clear();
        }
    };

    for (size_t i = 0; i < src.size(); ++i) {
        char c = src[i];
        char nx = (i + 1 < src.size()) ? src[i + 1] : '\0';
        if (c == '\n') {
            ++line;
            in_sl = false;
            in_rx = false;
            in_rx_cls = false;
            flush_word();
            stripped.push_back('\n');
            continue;
        }
        if (in_sl) continue;
        if (in_ml) {
            if (c == '*' && nx == '/') { in_ml = false; ++i; }
            continue;
        }
        if (in_sq) {
            if (c == '\\') {
                if (nx >= '1' && nx <= '7') {
                    Json v = Json::object(); v["line"] = line; v["token"] = "octal_escape";
                    violations.push_back(std::move(v));
                }
                ++i;
            } else if (c == '\'') {
                in_sq = false;
                prev_non_ws = '\'';
                prev_word.clear();
            }
            continue;
        }
        if (in_dq) {
            if (c == '\\') {
                if (nx >= '1' && nx <= '7') {
                    Json v = Json::object(); v["line"] = line; v["token"] = "octal_escape";
                    violations.push_back(std::move(v));
                }
                ++i;
            } else if (c == '"') {
                in_dq = false;
                prev_non_ws = '"';
                prev_word.clear();
            }
            continue;
        }
        if (in_rx) {
            if (c == '\\') { ++i; continue; }
            if (c == '[') { in_rx_cls = true; continue; }
            if (c == ']') { in_rx_cls = false; continue; }
            if (c == '/' && !in_rx_cls) {
                in_rx = false;
                while (i + 1 < src.size() && std::isalpha(static_cast<unsigned char>(src[i + 1]))) {
                    char fl = src[++i];
                    if (fl == 'u' || fl == 'y' || fl == 's' || fl == 'd') {
                        Json v = Json::object(); v["line"] = line; v["token"] = std::string("es6_regex_flag_") + fl;
                        violations.push_back(std::move(v));
                    }
                }
                prev_non_ws = '/';
                prev_word.clear();
                stripped.push_back('0');
            }
            continue;
        }

        if (c == '/' && nx == '/') { flush_word(); in_sl = true; ++i; continue; }
        if (c == '/' && nx == '*') { flush_word(); in_ml = true; ++i; continue; }
        if (c == '\'') { flush_word(); in_sq = true; stripped.push_back('"'); stripped.push_back('"'); continue; }
        if (c == '"')  { flush_word(); in_dq = true; stripped.push_back('"'); stripped.push_back('"'); continue; }
        if (c == '`') {
            flush_word();
            Json v = Json::object(); v["line"] = line; v["token"] = "template_literal(`)";
            violations.push_back(std::move(v));
            continue;
        }
        if (c == '/') {
            flush_word();
            if (can_start_regex_after(prev_word, prev_non_ws)) {
                in_rx = true;
                in_rx_cls = false;
                continue;
            }
        }

        if (std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '$') {
            cur_word.push_back(c);
            prev_non_ws = c;
        } else {
            flush_word();
            if (!std::isspace(static_cast<unsigned char>(c))) {
                prev_non_ws = c;
                prev_word.clear();
            }
        }
        stripped.push_back(c);
    }

    std::istringstream iss(stripped);
    std::string ln_str;
    int ln_no = 0;
    static const std::regex re_es6_kw(R"(\b(const|let|class|async|await|import|export|yield)\b|=>|\.\.\.|0[bBoO][0-9a-fA-F]+)");
    static const std::regex re_for_of(R"(\bfor\s*\([^;)]*\bof\b)");
    static const std::regex re_def_param(R"(\bfunction\b[^(]*\([^)]*=[^=])");

    while (std::getline(iss, ln_str)) {
        ++ln_no;
        std::smatch m;
        if (std::regex_search(ln_str, m, re_es6_kw)) {
            Json v = Json::object(); v["line"] = ln_no; v["token"] = m.str(0);
            violations.push_back(std::move(v));
        }
        if (std::regex_search(ln_str, m, re_for_of)) {
            Json v = Json::object(); v["line"] = ln_no; v["token"] = "for..of";
            violations.push_back(std::move(v));
        }
        if (std::regex_search(ln_str, m, re_def_param)) {
            Json v = Json::object(); v["line"] = ln_no; v["token"] = "default_parameter";
            violations.push_back(std::move(v));
        }
    }

    res["ok"] = violations.as_array().empty();
    res["violations"] = std::move(violations);
    return res;
}

Json Gatekeeper::verify_code_worktree(
    const std::string& repo_dir,
    const std::string& expected_tree_hash,
    const std::vector<std::string>& es5_files,
    const std::string& test_cmd,
    bool run_repo_gate,
    const Json& shared_contracts,
    const std::string& consensus_room_id)
{
    Json out = Json::object();
    if (!is_git_worktree(repo_dir)) {
        out["ok"] = false;
        out["reason"] = "NOT_A_GIT_REPOSITORY";
        out["message"] = "代码门禁拒绝：repo_dir 必须是真实 Git 仓库或 Worktree。";
        return out;
    }

    std::string pre_hash = compute_git_tree_hash(repo_dir, true);
    out["pre_tree_hash"] = pre_hash;
    out["actual_tree_hash"] = pre_hash;
    out["expected_tree_hash"] = expected_tree_hash;

    if (pre_hash.empty()) {
        out["ok"] = false;
        out["reason"] = "TREE_HASH_COMPUTE_FAILED";
        return out;
    }
    if (!expected_tree_hash.empty() && pre_hash.rfind(expected_tree_hash, 0) != 0 && pre_hash != expected_tree_hash) {
        out["ok"] = false;
        out["reason"] = "TREE_HASH_MISMATCH";
        out["message"] = "提审指纹不匹配：当前工作树 TreeHash 与提审指纹不一致。";
        return out;
    }

    Json es5_reports = Json::array();
    bool es5_ok = true;
    for (const auto& f : es5_files) {
        std::filesystem::path fp(utf8_to_wide(f));
        if (!fp.is_absolute()) fp = std::filesystem::path(utf8_to_wide(repo_dir)) / fp;
        auto r = check_pure_es5_file(fp, 500);
        if (!r.get_bool("ok")) es5_ok = false;
        es5_reports.push_back(std::move(r));
    }
    out["es5_ok"] = es5_ok;
    out["es5_reports"] = std::move(es5_reports);

    bool repo_gate_ok = true;
    auto gate_fast = std::filesystem::path(utf8_to_wide(repo_dir)) / L"tools" / L"gate-fast.js";
    if (run_repo_gate && std::filesystem::exists(gate_fast)) {
        std::wstring node_exe = L"node.exe";
        auto gr = ConPtyHub::instance().run_conpty_sync(
            "gatekeeper", "gate-fast.js",
            node_exe + L" \"" + gate_fast.wstring() + L"\"",
            utf8_to_wide(repo_dir), 45000, true);
        repo_gate_ok = (gr.exit_code == 0 && !gr.timed_out);
        out["gate_fast_ran"] = true;
        out["gate_fast_exit_code"] = gr.exit_code;
        out["gate_fast_tail"] = gr.stdout_str.size() > 600
            ? gr.stdout_str.substr(gr.stdout_str.size() - 600) : gr.stdout_str;
    }
    out["gate_fast_ok"] = repo_gate_ok;

    bool test_ok = true;
    if (!test_cmd.empty()) {
        auto g = GuardHook::check_command(test_cmd);
        if (!g.allowed) {
            out["ok"] = false;
            out["reason"] = g.rule_id;
            out["message"] = g.reason;
            return out;
        }
        std::string stream_id;
        auto pr = ConPtyHub::instance().run_conpty_sync(
            "gatekeeper", "verify_code_test",
            utf8_to_wide(test_cmd), utf8_to_wide(repo_dir), 45000, true, "", &stream_id);
        test_ok = (pr.exit_code == 0 && !pr.timed_out);
        out["test_exit_code"] = pr.exit_code;
        out["conpty_stream_id"] = stream_id;
        out["test_output_tail"] = pr.stdout_str.size() > 600
            ? pr.stdout_str.substr(pr.stdout_str.size() - 600) : pr.stdout_str;
    }
    out["test_ok"] = test_ok;

    // Post-test TreeHash invariance check (catches tests that mutate tracked/untracked workspace files!)
    std::string post_hash = compute_git_tree_hash(repo_dir, true);
    out["post_tree_hash"] = post_hash;
    if (post_hash != pre_hash) {
        out["ok"] = false;
        out["reason"] = "POST_TEST_TREE_DRIFT";
        out["message"] = "验后漂移拦截：门禁测试执行前后工作树 TreeHash 发生改变，绿灯票据拒签。";
        return out;
    }

    Json ar = verify_anti_reinvention(repo_dir, es5_files, shared_contracts, consensus_room_id);
    bool ar_ok = ar.get_bool("ok", true);
    out["anti_reinvention"] = std::move(ar);
    out["anti_reinvention_ok"] = ar_ok;

    out["ok"] = (es5_ok && repo_gate_ok && test_ok && ar_ok);
    if (!out.get_bool("ok") && out.get_str("reason").empty()) {
        out["reason"] = !es5_ok ? "ES5_OR_LINE_LIMIT_VIOLATION"
            : (!ar_ok ? "ANTI_REINVENTION_VIOLATION"
            : (!repo_gate_ok ? "GATE_FAST_FAILED" : "TEST_CMD_FAILED"));
    }
    return out;
}

Json Gatekeeper::safe_git_revert(const std::string& repo_dir, const std::string& commit_hash) {
    Json res = Json::object();
    if (repo_dir.empty() || commit_hash.empty()) {
        res["ok"] = false;
        res["error"] = "MISSING_REPO_OR_COMMIT";
        res["message"] = "拒绝假回滚：缺少物理 Git 仓库路径或有效 commit_hash。";
        return res;
    }
    if (!is_git_worktree(repo_dir)) {
        res["ok"] = false;
        res["error"] = "NOT_A_GIT_REPOSITORY";
        return res;
    }
    std::wstring git = quote_arg_w(resolve_git_exe());
    std::wstring wdir = utf8_to_wide(repo_dir);
    auto chk = run_headless_process(git + L" --no-optional-locks cat-file -t " + utf8_to_wide(commit_hash), wdir, 6000, false);
    if (chk.exit_code != 0 || trim_line_end(chk.stdout_str) != "commit") {
        res["ok"] = false;
        res["error"] = "COMMIT_NOT_FOUND";
        res["message"] = "指定提交号在目标仓库不存在或不是 commit 对象：" + commit_hash;
        return res;
    }

    auto pr = run_headless_process(git + L" revert --no-edit -m 1 " + utf8_to_wide(commit_hash), wdir, 20000, false);
    if (pr.exit_code != 0) {
        run_headless_process(git + L" revert --abort", wdir, 6000, false);
        pr = run_headless_process(git + L" revert --no-edit " + utf8_to_wide(commit_hash), wdir, 20000, false);
    }
    if (pr.exit_code != 0) {
        run_headless_process(git + L" revert --abort", wdir, 8000, false);
        res["ok"] = false;
        res["aborted_cleanly"] = true;
        res["error"] = pr.stdout_str;
        return res;
    }
    res["ok"] = true;
    res["reverted_commit"] = commit_hash;
    res["new_head_tree_hash"] = compute_git_tree_hash(repo_dir, true);
    return res;
}

} // namespace shuji
