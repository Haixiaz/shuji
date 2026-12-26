// 枢机静态安检门：全仓公共工具查重、契约比对与变更幅度防线实现
// Enforces:
//   1. DUPLICATE_UTIL_SYMBOL: blocks redefining workspace util/common/shared/base or shared_contracts symbols in business files
//   2. WHOLESALE_REWRITE_SUSPECTED: flags non-initial commits with added>=800, deleted<=5 & >=3 overridden base methods without hub_collab consensus
//   3. SILENT_FALLBACK_MASKING: enforces 0 bare/empty catch blocks & flags empty derived wrapper classes
#include "gatekeeper.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <map>
#include <regex>
#include <set>
#include <sstream>

namespace shuji {

namespace {

std::string norm_rel_slash(std::string p) {
    for (char& c : p) if (c == '\\') c = '/';
    while (p.rfind("./", 0) == 0) p = p.substr(2);
    return to_lower_ascii(p);
}

bool is_code_file_ext(const std::string& ext_lo) {
    return ext_lo == ".js" || ext_lo == ".mjs" || ext_lo == ".cjs" ||
           ext_lo == ".ts" || ext_lo == ".jsx" || ext_lo == ".tsx" ||
           ext_lo == ".py" || ext_lo == ".cpp" || ext_lo == ".hpp" ||
           ext_lo == ".h" || ext_lo == ".java" || ext_lo == ".cs";
}

bool is_util_like_path(const std::string& rel_lo) {
    return rel_lo.find("util") != std::string::npos ||
           rel_lo.find("common") != std::string::npos ||
           rel_lo.find("shared") != std::string::npos ||
           rel_lo.find("helper") != std::string::npos;
}

std::string strip_comments_and_strings_preserve_lines(const std::string& src) {
    std::string out;
    out.reserve(src.size());
    bool in_sq = false, in_dq = false, in_bt = false, in_sl = false, in_ml = false;
    for (size_t i = 0; i < src.size(); ++i) {
        char c = src[i];
        char nx = (i + 1 < src.size()) ? src[i + 1] : '\0';
        if (c == '\n') {
            in_sl = false;
            out.push_back('\n');
            continue;
        }
        if (in_sl) continue;
        if (in_ml) {
            if (c == '*' && nx == '/') { in_ml = false; ++i; }
            continue;
        }
        if (in_sq) {
            if (c == '\\') { ++i; continue; }
            if (c == '\'') in_sq = false;
            continue;
        }
        if (in_dq) {
            if (c == '\\') { ++i; continue; }
            if (c == '"') in_dq = false;
            continue;
        }
        if (in_bt) {
            if (c == '\\') { ++i; continue; }
            if (c == '`') in_bt = false;
            continue;
        }
        if (c == '/' && nx == '/') { in_sl = true; ++i; continue; }
        if (c == '/' && nx == '*') { in_ml = true; ++i; continue; }
        if (c == '\'') { in_sq = true; out.append("\"\""); continue; }
        if (c == '"')  { in_dq = true; out.append("\"\""); continue; }
        if (c == '`')  { in_bt = true; out.append("\"\""); continue; }
        out.push_back(c);
    }
    return out;
}

std::vector<std::pair<std::string, int>> extract_defined_functions_with_lines(const std::string& stripped) {
    static const std::regex re_js_fn(R"(\b(?:export\s+)?(?:async\s+)?function\s+([A-Za-z_$][A-Za-z0-9_$]{2,})\s*\()");
    static const std::regex re_js_arrow(R"(\b(?:export\s+)?(?:const|let|var)\s+([A-Za-z_$][A-Za-z0-9_$]{2,})\s*=\s*(?:async\s*)?(?:\([^)]*\)|[A-Za-z_$][A-Za-z0-9_$]*)\s*=>)");
    static const std::regex re_js_fexpr(R"(\b(?:const|let|var)\s+([A-Za-z_$][A-Za-z0-9_$]{2,})\s*=\s*(?:async\s+)?function\b)");
    static const std::regex re_py_def(R"(^\s*def\s+([A-Za-z_][A-Za-z0-9_]{2,})\s*\()");
    static const std::regex re_cjs_exp(R"((?:module\.)?exports\.([A-Za-z_$][A-Za-z0-9_$]{2,})\s*=\s*(?:function|\())");
    static const std::regex re_cls_meth(R"(^\s*(?:public|private|protected|static|async|\s)*([A-Za-z_][A-Za-z0-9_]{2,})\s*\([^;{}]*\)\s*\{)");
    static const std::set<std::string> kSkip = {
        "if", "for", "while", "switch", "catch", "function", "return", "else", "constructor", "super", "typeof", "delete", "new"
    };

    std::vector<std::pair<std::string, int>> out;
    std::istringstream iss(stripped);
    std::string line;
    int ln = 0;
    while (std::getline(iss, line)) {
        ++ln;
        std::smatch m;
        auto push_if = [&](const std::regex& re) -> bool {
            if (std::regex_search(line, m, re)) {
                std::string nm = m[1].str();
                if (!nm.empty() && !kSkip.count(nm)) {
                    out.push_back({ nm, ln });
                    return true;
                }
            }
            return false;
        };
        if (push_if(re_js_fn)) continue;
        if (push_if(re_js_arrow)) continue;
        if (push_if(re_js_fexpr)) continue;
        if (push_if(re_py_def)) continue;
        if (push_if(re_cjs_exp)) continue;
        push_if(re_cls_meth);
    }
    return out;
}

int line_number_at_offset(const std::string& s, size_t offset) {
    int ln = 1;
    for (size_t i = 0; i < offset && i < s.size(); ++i) if (s[i] == '\n') ++ln;
    return ln;
}

void scan_silent_fallback_masking(const std::string& rel, const std::string& stripped, Json& violations) {
    // 1. Bare / empty catch blocks: catch { } or catch (e) { } or catch (...) { }
    static const std::regex re_empty_catch(R"(\bcatch\s*(?:\([^)]*\))?\s*\{\s*\})");
    {
        auto it = std::sregex_iterator(stripped.begin(), stripped.end(), re_empty_catch);
        auto end = std::sregex_iterator();
        for (; it != end; ++it) {
            Json v = Json::object();
            v["rule_id"] = "SILENT_FALLBACK_MASKING";
            v["kind"] = "bare_catch";
            v["file"] = rel;
            v["line"] = line_number_at_offset(stripped, static_cast<size_t>(it->position()));
            v["message"] = "禁止空 catch 块静默吞错掩盖上游异常";
            violations.push_back(std::move(v));
        }
    }

    // 2. Empty derived wrapper class: class Foo extends Bar { } or only constructor(...) { super(...); }
    static const std::regex re_derived_cls(R"(\bclass\s+([A-Za-z_][A-Za-z0-9_]*)\s+(?:extends|:)\s+([^{;\n]+)\{)");
    auto it = std::sregex_iterator(stripped.begin(), stripped.end(), re_derived_cls);
    auto end = std::sregex_iterator();
    for (; it != end; ++it) {
        std::string cls_name = (*it)[1].str();
        size_t open_brace = static_cast<size_t>(it->position() + it->length() - 1);
        int depth = 0;
        size_t close_brace = std::string::npos;
        for (size_t i = open_brace; i < stripped.size(); ++i) {
            if (stripped[i] == '{') ++depth;
            else if (stripped[i] == '}') {
                --depth;
                if (depth == 0) { close_brace = i; break; }
            }
        }
        if (close_brace == std::string::npos || close_brace <= open_brace) continue;
        std::string body = stripped.substr(open_brace + 1, close_brace - open_brace - 1);
        // Strip trivial super-forwarding constructor and whitespace/semicolons
        static const std::regex re_triv_ctor(R"(\bconstructor\s*\([^)]*\)\s*\{\s*super\s*\([^)]*\)\s*;?\s*\})");
        std::string rem = std::regex_replace(body, re_triv_ctor, "");
        static const std::regex re_pub_kw(R"(\b(?:public|private|protected)\s*:)");
        rem = std::regex_replace(rem, re_pub_kw, "");
        bool has_substantive = false;
        for (char c : rem) {
            if (!std::isspace(static_cast<unsigned char>(c)) && c != ';') { has_substantive = true; break; }
        }
        if (!has_substantive) {
            Json v = Json::object();
            v["rule_id"] = "SILENT_FALLBACK_MASKING";
            v["kind"] = "empty_wrapper_class";
            v["file"] = rel;
            v["class_name"] = cls_name;
            v["line"] = line_number_at_offset(stripped, static_cast<size_t>(it->position()));
            v["message"] = "禁止无实质新增成员/方法的空继承包装类：" + cls_name;
            violations.push_back(std::move(v));
        }
    }
}

std::vector<std::string> detect_changed_code_files(const std::string& repo_dir, int& out_added, int& out_deleted, bool& out_has_history) {
    out_added = 0;
    out_deleted = 0;
    out_has_history = false;
    std::vector<std::string> files;
    if (!Gatekeeper::is_git_worktree(repo_dir)) return files;

    std::wstring git = quote_arg_w(resolve_git_exe());
    std::wstring wdir = utf8_to_wide(repo_dir);

    auto cnt_r = run_headless_process(git + L" --no-optional-locks rev-list --count HEAD", wdir, 4000, false);
    int commit_count = 0;
    if (cnt_r.exit_code == 0) {
        try { commit_count = std::stoi(cnt_r.stdout_str); out_has_history = (commit_count >= 1); } catch (...) { out_has_history = false; }
    }

    std::set<std::string> seen;
    auto st_r = run_headless_process(git + L" --no-optional-locks status --porcelain", wdir, 5000, false);
    if (st_r.exit_code == 0) {
        std::istringstream iss(st_r.stdout_str);
        std::string line;
        while (std::getline(iss, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (line.size() < 4) continue;
            std::string flag = line.substr(0, 2);
            std::string fp = line.substr(3);
            size_t arrow = fp.find(" -> ");
            if (arrow != std::string::npos) fp = fp.substr(arrow + 4);
            if (!fp.empty() && fp.front() == '"' && fp.back() == '"') fp = fp.substr(1, fp.size() - 2);
            std::string ext = to_lower_ascii(wide_to_utf8(std::filesystem::path(utf8_to_wide(fp)).extension().wstring()));
            if (!is_code_file_ext(ext)) continue;
            if (!seen.count(fp)) { seen.insert(fp); files.push_back(fp); }
            if (flag == "??") {
                std::string txt = read_text_file(std::filesystem::path(wdir) / utf8_to_wide(fp), 2 * 1024 * 1024);
                int lines = 0;
                for (char c : txt) if (c == '\n') ++lines;
                if (!txt.empty() && txt.back() != '\n') ++lines;
                out_added += lines;
            }
        }
    }

    auto parse_numstat = [&](const std::string& raw_out) {
        std::istringstream iss(raw_out);
        std::string line;
        while (std::getline(iss, line)) {
            std::istringstream ls(line);
            std::string sa, sd, fp;
            if (!(ls >> sa >> sd)) continue;
            std::getline(ls, fp);
            while (!fp.empty() && (fp.front() == '\t' || fp.front() == ' ')) fp.erase(fp.begin());
            while (!fp.empty() && fp.back() == '\r') fp.pop_back();
            if (sa == "-" || sd == "-") continue;
            try {
                out_added += std::stoi(sa);
                out_deleted += std::stoi(sd);
            } catch (...) {
                continue;
            }
            std::string ext = to_lower_ascii(wide_to_utf8(std::filesystem::path(utf8_to_wide(fp)).extension().wstring()));
            if (is_code_file_ext(ext) && !seen.count(fp)) { seen.insert(fp); files.push_back(fp); }
        }
    };

    auto diff_r = run_headless_process(git + L" --no-optional-locks diff HEAD --numstat", wdir, 5000, false);
    if (diff_r.exit_code == 0) parse_numstat(diff_r.stdout_str);
    if (files.empty() && commit_count >= 2) {
        auto last_r = run_headless_process(git + L" --no-optional-locks diff HEAD~1 HEAD --numstat", wdir, 5000, false);
        if (last_r.exit_code == 0) parse_numstat(last_r.stdout_str);
    }
    return files;
}

} // namespace

Json Gatekeeper::verify_anti_reinvention(
    const std::string& repo_dir,
    const std::vector<std::string>& explicit_files,
    const Json& shared_contracts,
    const std::string& consensus_room_id)
{
    Json out = Json::object();
    Json violations = Json::array();
    std::filesystem::path root(utf8_to_wide(repo_dir));
    std::error_code ec;
    if (repo_dir.empty() || !std::filesystem::exists(root, ec)) {
        out["ok"] = true;
        out["skipped"] = true;
        out["violations"] = std::move(violations);
        return out;
    }

    int added_lines = 0, deleted_lines = 0;
    bool has_history = false;
    std::vector<std::string> targets = detect_changed_code_files(repo_dir, added_lines, deleted_lines, has_history);
    if (!explicit_files.empty()) {
        std::set<std::string> seen(targets.begin(), targets.end());
        for (const auto& ef : explicit_files) {
            if (!seen.count(ef)) { seen.insert(ef); targets.push_back(ef); }
        }
    }

    // Build public util symbol registry & existing base method registry
    std::map<std::string, std::string> util_symbols; // symbol -> defining relative path
    std::set<std::string> base_methods;
    if (shared_contracts.is_array()) {
        for (const auto& sc : shared_contracts.as_array()) {
            std::string mp = sc.get_str("module_path");
            if (sc.at_or_null("exported_symbols").is_array()) {
                for (const auto& s : sc.at_or_null("exported_symbols").as_array()) {
                    if (s.is_string() && !s.as_string().empty()) util_symbols[s.as_string()] = mp;
                }
            }
        }
    }

    std::set<std::string> target_norm_set;
    for (const auto& t : targets) target_norm_set.insert(norm_rel_slash(t));

    static const std::set<std::string> kGenericEntry = {
        "main", "init", "run", "get", "set", "toString", "valueOf"
    };
    std::vector<std::pair<std::filesystem::path, std::string>> util_candidates;
    std::vector<std::pair<std::filesystem::path, std::string>> base_candidates;
    for (auto it = std::filesystem::recursive_directory_iterator(root, std::filesystem::directory_options::skip_permission_denied, ec);
         it != std::filesystem::recursive_directory_iterator(); ++it) {
        std::string fn = to_lower_ascii(wide_to_utf8(it->path().filename().wstring()));
        if (it->is_directory(ec)) {
            if (fn == ".git" || fn == "node_modules" || fn == ".cache" || fn == "dist" ||
                fn == "build" || fn == "bin" || fn == "tests" || fn == "test" || fn == "third_party") {
                it.disable_recursion_pending();
            }
            continue;
        }
        if (it.depth() > 5 || !it->is_regular_file(ec)) continue;
        std::string ext = to_lower_ascii(wide_to_utf8(it->path().extension().wstring()));
        if (!is_code_file_ext(ext)) continue;

        std::string rel = wide_to_utf8(std::filesystem::relative(it->path(), root, ec).wstring());
        std::string rel_lo = norm_rel_slash(rel);
        if (is_util_like_path(rel_lo)) {
            if (util_candidates.size() < 400) util_candidates.push_back({ it->path(), rel });
        } else if (!target_norm_set.count(rel_lo)) {
            if (base_candidates.size() < 800) base_candidates.push_back({ it->path(), rel });
        }
    }

    // 第一遍优先完整扫描公共工具模块（util / common / shared / helper），防止大仓顺序截断漏扫
    for (const auto& [fp, rel] : util_candidates) {
        std::string stripped = strip_comments_and_strings_preserve_lines(read_text_file(fp, 512 * 1024));
        for (const auto& [sym, ln] : extract_defined_functions_with_lines(stripped)) {
            if (!kGenericEntry.count(sym) && !util_symbols.count(sym)) util_symbols[sym] = rel;
        }
    }
    // 第二遍扫描常规基类文件建立既有方法索引，排除通用入口符号误报
    for (const auto& [fp, rel] : base_candidates) {
        std::string stripped = strip_comments_and_strings_preserve_lines(read_text_file(fp, 512 * 1024));
        for (const auto& [sym, ln] : extract_defined_functions_with_lines(stripped)) {
            if (!kGenericEntry.count(sym)) base_methods.insert(sym);
        }
    }

    // Check every changed/added code file against Rule 1, Rule 2 override count, and Rule 3
    std::set<std::string> overridden_methods;
    int checked_files = 0;
    for (const auto& rel_raw : targets) {
        std::filesystem::path fp(utf8_to_wide(rel_raw));
        if (!fp.is_absolute()) fp = root / fp;
        if (!std::filesystem::exists(fp, ec) || !std::filesystem::is_regular_file(fp, ec)) continue;
        std::string rel = wide_to_utf8(std::filesystem::relative(fp, root, ec).wstring());
        std::string rel_lo = norm_rel_slash(rel);
        std::string ext = to_lower_ascii(wide_to_utf8(fp.extension().wstring()));
        if (!is_code_file_ext(ext)) continue;
        ++checked_files;

        std::string stripped = strip_comments_and_strings_preserve_lines(read_text_file(fp, 1024 * 1024));
        auto defs = extract_defined_functions_with_lines(stripped);

        // Rule 1: DUPLICATE_UTIL_SYMBOL (only flag non-util business files redefining util/contract symbols)
        if (!is_util_like_path(rel_lo)) {
            for (const auto& [sym, ln] : defs) {
                auto uit = util_symbols.find(sym);
                if (uit != util_symbols.end() && norm_rel_slash(uit->second) != rel_lo) {
                    Json v = Json::object();
                    v["rule_id"] = "DUPLICATE_UTIL_SYMBOL";
                    v["file"] = rel;
                    v["line"] = ln;
                    v["symbol"] = sym;
                    v["existing_module"] = uit->second;
                    v["message"] = "业务文件重复私造公共工具函数 `" + sym + "`，请直接复用既有模块：" + uit->second;
                    violations.push_back(std::move(v));
                }
            }
        }
        // Track overridden base/existing methods for Rule 2
        for (const auto& [sym, ln] : defs) {
            if (base_methods.count(sym)) overridden_methods.insert(sym);
        }
        // Rule 3: SILENT_FALLBACK_MASKING
        scan_silent_fallback_masking(rel, stripped, violations);
    }

    // Rule 2: WHOLESALE_REWRITE_SUSPECTED
    if (has_history && added_lines >= 800 && deleted_lines <= 5 &&
        static_cast<int>(overridden_methods.size()) >= 3 && consensus_room_id.empty()) {
        Json v = Json::object();
        v["rule_id"] = "WHOLESALE_REWRITE_SUSPECTED";
        v["added_lines"] = added_lines;
        v["deleted_lines"] = deleted_lines;
        Json ov_arr = Json::array();
        for (const auto& m : overridden_methods) ov_arr.push_back(m);
        v["overridden_methods"] = std::move(ov_arr);
        v["message"] = "检测到异常高增删比（+" + std::to_string(added_lines) + "/-" + std::to_string(deleted_lines) +
                       "）且覆盖重写 " + std::to_string(overridden_methods.size()) +
                       " 个既有基类/主壳方法；请复用既有基类或提供 hub_collab 共识房间号 consensus_room_id。";
        violations.push_back(std::move(v));
    }

    out["ok"] = violations.as_array().empty();
    out["checked_files"] = checked_files;
    out["util_symbol_count"] = static_cast<int>(util_symbols.size());
    out["added_lines"] = added_lines;
    out["deleted_lines"] = deleted_lines;
    out["overridden_base_methods"] = static_cast<int>(overridden_methods.size());
    out["violations"] = std::move(violations);
    return out;
}

} // namespace shuji
