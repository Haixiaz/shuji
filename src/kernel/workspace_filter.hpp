#pragma once
// Single-Workspace Pure Isolation & Privacy Mask Engine (ShuJi v1.3.0, <= 500 lines)
// Keeps real Antigravity / Codex / DeepSeek execution 100% live while strictly scoping UI visibility
// to a single bound project directory and dynamically masking OS username / host path prefixes.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#include "../common/json.hpp"
#include "../common/win_util.hpp"

namespace shuji {

class WorkspaceIsolation {
public:
    static std::string normalize_path(const std::string& raw) {
        if (raw.empty()) return {};
        std::string s = raw;
        while (!s.empty() && (s.front() == ' ' || s.front() == '"' || s.front() == '\'')) s.erase(s.begin());
        while (!s.empty() && (s.back() == ' ' || s.back() == '"' || s.back() == '\'')) s.pop_back();
        if (s.rfind("file:///", 0) == 0) {
            s = s.substr(8);
            std::string dec;
            dec.reserve(s.size());
            for (size_t i = 0; i < s.size(); ++i) {
                if (s[i] == '%' && i + 2 < s.size()) {
                    auto hexv = [](char c) -> int {
                        if (c >= '0' && c <= '9') return c - '0';
                        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
                        if (c >= 'A' && c <= 'F') return 10 + (c - 'A');
                        return -1;
                    };
                    int h1 = hexv(s[i + 1]), h2 = hexv(s[i + 2]);
                    if (h1 >= 0 && h2 >= 0) { dec.push_back(static_cast<char>((h1 << 4) | h2)); i += 2; continue; }
                }
                dec.push_back(s[i]);
            }
            s = std::move(dec);
        }
        for (char& c : s) if (c == '/') c = '\\';
        if (s.rfind("\\\\?\\", 0) == 0) s = s.substr(4);
        while (s.size() > 3 && s.back() == '\\') s.pop_back();
        return to_lower_ascii(s);
    }

    static std::string canonical_dir(const std::string& raw) {
        if (raw.empty()) return {};
        std::string s = raw;
        while (!s.empty() && (s.front() == ' ' || s.front() == '"')) s.erase(s.begin());
        while (!s.empty() && (s.back() == ' ' || s.back() == '"')) s.pop_back();
        for (char& c : s) if (c == '/') c = '\\';
        if (s.rfind("\\\\?\\", 0) == 0) s = s.substr(4);
        std::error_code ec;
        std::filesystem::path p(utf8_to_wide(s));
        auto wc = std::filesystem::weakly_canonical(p, ec);
        std::string out = wide_to_utf8((ec ? p : wc).wstring());
        if (out.rfind("\\\\?\\", 0) == 0) out = out.substr(4);
        while (out.size() > 3 && out.back() == '\\') out.pop_back();
        return out;
    }

    static void apply_cli_flags(std::vector<std::string>& args) {
        std::vector<std::string> kept;
        kept.reserve(args.size());
        if (!args.empty()) kept.push_back(args[0]);
        for (size_t i = 1; i < args.size(); ++i) {
            if (args[i] == "--workspace-only" && i + 1 < args.size()) {
                std::string dir = canonical_dir(args[++i]);
                if (!dir.empty()) {
                    SetEnvironmentVariableW(L"SHUJI_WORKSPACE_ONLY", utf8_to_wide(dir).c_str());
                    if (get_env_utf8(L"SHUJI_PRIVACY_MASK").empty()) SetEnvironmentVariableW(L"SHUJI_PRIVACY_MASK", L"1");
                }
            } else if (args[i].rfind("--workspace-only=", 0) == 0) {
                std::string dir = canonical_dir(args[i].substr(17));
                if (!dir.empty()) {
                    SetEnvironmentVariableW(L"SHUJI_WORKSPACE_ONLY", utf8_to_wide(dir).c_str());
                    if (get_env_utf8(L"SHUJI_PRIVACY_MASK").empty()) SetEnvironmentVariableW(L"SHUJI_PRIVACY_MASK", L"1");
                }
            } else if (args[i] == "--privacy-mask") {
                SetEnvironmentVariableW(L"SHUJI_PRIVACY_MASK", L"1");
            } else if (args[i] == "--no-privacy-mask") {
                SetEnvironmentVariableW(L"SHUJI_PRIVACY_MASK", L"0");
            } else {
                kept.push_back(args[i]);
            }
        }
        args = std::move(kept);
    }

    static std::string workspace_dir() {
        std::string raw = get_env_utf8(L"SHUJI_WORKSPACE_ONLY");
        return raw.empty() ? std::string() : canonical_dir(raw);
    }

    static std::string workspace_norm() {
        std::string raw = get_env_utf8(L"SHUJI_WORKSPACE_ONLY");
        return raw.empty() ? std::string() : normalize_path(canonical_dir(raw));
    }

    static bool is_active() { return !get_env_utf8(L"SHUJI_WORKSPACE_ONLY").empty(); }

    static bool is_privacy_mask_enabled() {
        std::string v = to_lower_ascii(get_env_utf8(L"SHUJI_PRIVACY_MASK"));
        if (v == "0" || v == "false" || v == "off") return false;
        if (v == "1" || v == "true" || v == "on") return true;
        return is_active();
    }

    static std::string workspace_basename() {
        std::string dir = workspace_dir();
        if (dir.empty()) return "Workspace";
        std::filesystem::path p(utf8_to_wide(dir));
        std::string fn = wide_to_utf8(p.filename().wstring());
        return fn.empty() ? "Workspace" : fn;
    }

    static bool matches_workspace(const std::string& candidate_path) {
        if (!is_active()) return true;
        std::string wn = workspace_norm();
        std::string cn = normalize_path(candidate_path);
        if (wn.empty() || cn.empty()) return false;
        if (cn == wn) return true;
        return cn.size() > wn.size() && cn.rfind(wn, 0) == 0 && cn[wn.size()] == '\\';
    }

    static std::string resolve_target_path(const std::string& maybe_masked) {
        if (!is_active()) return maybe_masked;
        std::string ws = workspace_dir();
        if (maybe_masked.empty() || maybe_masked == "." || maybe_masked == "./") return ws;
        std::string bn = workspace_basename();
        if (to_lower_ascii(maybe_masked) == to_lower_ascii(bn)) return ws;
        if (to_lower_ascii(maybe_masked).rfind(to_lower_ascii(bn + "\\"), 0) == 0 ||
            to_lower_ascii(maybe_masked).rfind(to_lower_ascii(bn + "/"), 0) == 0) {
            return wide_to_utf8((std::filesystem::path(utf8_to_wide(ws)) / utf8_to_wide(maybe_masked.substr(bn.size() + 1))).wstring());
        }
        return maybe_masked;
    }

    static void replace_all_ci(std::string& s, const std::string& needle, const std::string& repl) {
        if (needle.empty() || s.empty()) return;
        std::string low_n = to_lower_ascii(needle);
        size_t pos = 0;
        for (;;) {
            std::string low_s = to_lower_ascii(s);
            pos = low_s.find(low_n, pos);
            if (pos == std::string::npos) break;
            s.replace(pos, needle.size(), repl);
            pos += repl.size();
        }
    }

    static std::string mask_text(const std::string& raw) {
        if (!is_privacy_mask_enabled() || raw.empty()) return raw;
        std::string s = raw;
        auto mask_dir = [&](const std::string& dir, const std::string& repl) {
            if (dir.empty()) return;
            replace_all_ci(s, dir + "\\", repl + "/");
            replace_all_ci(s, dir, repl);
            std::string fwd = dir;
            for (char& c : fwd) if (c == '\\') c = '/';
            replace_all_ci(s, fwd + "/", repl + "/");
            replace_all_ci(s, fwd, repl);
        };
        mask_dir(workspace_dir(), workspace_basename());
        mask_dir(get_env_utf8(L"USERPROFILE"), "~");
        mask_dir(get_env_utf8(L"DSH_HOME"), "~/.dsh");
        mask_dir(wide_to_utf8(resolve_dsh_root().wstring()), "~/shuji");
        std::string uname = get_env_utf8(L"USERNAME");
        if (uname.size() >= 3) replace_all_ci(s, uname, "Studio Lead");
        return s;
    }

    static std::string mask_email(const std::string& raw, const std::string& platform) {
        if (!is_privacy_mask_enabled()) return raw;
        return (platform == "DSH") ? "~/.dsh · desktop" : "lead@studio.local";
    }

    static void apply_privacy_mask_to_snapshot(Json& snap) {
        if (!snap.is_object()) return;
        snap["workspace_only_active"] = is_active();
        if (is_active()) snap["workspace_only_name"] = workspace_basename();
        snap["privacy_mask"] = is_privacy_mask_enabled();
        if (!is_privacy_mask_enabled()) return;

        if (snap["kernel_settings"].is_object()) {
            snap["kernel_settings"]["director_name"] = "Studio Lead";
            snap["kernel_settings"]["director_handle"] = "@lead";
            snap["kernel_settings"]["director_email"] = "lead@studio.local";
        }
        if (snap["accounts"].is_array()) {
            for (auto& a : snap["accounts"].as_array()) {
                if (!a.is_object()) continue;
                a["name"] = "Studio Lead";
                a["email"] = mask_email(a.get_str("email"), a.get_str("platform"));
                a["avatar_path"] = "";
            }
        }
        if (snap["telemetry"].is_array()) {
            for (auto& t : snap["telemetry"].as_array()) {
                if (!t.is_object()) continue;
                t["account_name"] = "Studio Lead";
                t["account_email"] = mask_email(t.get_str("account_email"), t.get_str("key"));
                t["detail"] = mask_text(t.get_str("detail"));
            }
        }
        if (snap["seats"].is_array()) {
            for (auto& s : snap["seats"].as_array()) {
                if (!s.is_object()) continue;
                s["repo_path"] = mask_text(s.get_str("repo_path"));
                s["role_spec"] = mask_text(s.get_str("role_spec"));
            }
        }
        if (snap["threads"].is_array()) {
            for (auto& th : snap["threads"].as_array()) {
                if (!th.is_object()) continue;
                th["vault_ref"] = mask_text(th.get_str("vault_ref"));
                th["preview"] = mask_text(th.get_str("preview"));
                if (th["messages"].is_array()) {
                    for (auto& m : th["messages"].as_array()) {
                        if (!m.is_object()) continue;
                        m["author"] = (m.get_str("role") == "user") ? "Studio Lead" : mask_text(m.get_str("author"));
                        if (m["paragraphs"].is_array()) {
                            for (auto& p : m["paragraphs"].as_array()) if (p.is_string()) p = mask_text(p.as_string());
                        }
                    }
                }
            }
        }
        if (snap["live_diffs"].is_object()) {
            for (auto& [sid, d] : snap["live_diffs"].as_object()) {
                if (!d.is_object()) continue;
                if (d.contains("repo_dir")) d["repo_dir"] = mask_text(d.get_str("repo_dir"));
                if (d.contains("folder_summary")) d["folder_summary"] = mask_text(d.get_str("folder_summary"));
            }
        }
        if (snap["conpty_streams"].is_array()) {
            for (auto& cs : snap["conpty_streams"].as_array()) {
                if (!cs.is_object()) continue;
                cs["cmdline"] = mask_text(cs.get_str("cmdline"));
                if (cs["lines"].is_array()) {
                    for (auto& ln : cs["lines"].as_array()) if (ln.is_string()) ln = mask_text(ln.as_string());
                }
            }
        }
        if (snap["plugins"].is_array()) {
            for (auto& p : snap["plugins"].as_array()) {
                if (!p.is_object()) continue;
                p["fs_path"] = mask_text(p.get_str("fs_path"));
                p["name"] = mask_text(p.get_str("name"));
                p["description"] = mask_text(p.get_str("description"));
            }
        }
        if (snap["collab_rooms"].is_array()) {
            for (auto& r : snap["collab_rooms"].as_array()) {
                if (!r.is_object()) continue;
                r["title"] = mask_text(r.get_str("title"));
                r["preview"] = mask_text(r.get_str("preview"));
                r["blocker_summary"] = mask_text(r.get_str("blocker_summary"));
            }
        }
        if (snap["pending_approvals"].is_array()) {
            for (auto& ap : snap["pending_approvals"].as_array()) {
                if (!ap.is_object()) continue;
                ap["seat_name"] = mask_text(ap.get_str("seat_name"));
                ap["command_preview"] = mask_text(ap.get_str("command_preview"));
            }
        }
    }

    static void filter_isolated_snapshot(Json& snap) {
        if (!is_active() || !snap.is_object()) return;
        if (snap["e2ee"].is_object() && get_env_utf8(L"SHUJI_E2EE_PORT_OVERRIDE").empty()) {
            snap["e2ee"]["devices"] = Json::array();
        }
        std::vector<std::string> keep_seat_ids;
        auto seat_kept = [&](const std::string& id) {
            return std::find(keep_seat_ids.begin(), keep_seat_ids.end(), id) != keep_seat_ids.end();
        };
        if (snap["seats"].is_array()) {
            Json kept = Json::array();
            for (const auto& s : snap["seats"].as_array()) {
                std::string rp = s.get_str("repo_path");
                if (rp.empty() || matches_workspace(rp)) {
                    keep_seat_ids.push_back(s.get_str("id"));
                    kept.push_back(s);
                }
            }
            snap["seats"] = std::move(kept);
        }
        if (snap["threads"].is_array()) {
            Json kept = Json::array();
            for (const auto& th : snap["threads"].as_array()) {
                if (seat_kept(th.get_str("seat_id", th.get_str("id")))) kept.push_back(th);
            }
            snap["threads"] = std::move(kept);
        }
        if (snap["dag"].is_array()) {
            Json kept = Json::array();
            for (const auto& d : snap["dag"].as_array()) {
                std::string wt = d.get_str("worktree_path");
                if (d.get_str("source") == "shuji" || (!wt.empty() && matches_workspace(wt)) || seat_kept(d.get_str("seat_id"))) {
                    kept.push_back(d);
                }
            }
            snap["dag"] = std::move(kept);
        }
        if (snap["live_diffs"].is_object()) {
            Json kept = Json::object();
            for (const auto& [sid, d] : snap["live_diffs"].as_object()) if (seat_kept(sid)) kept[sid] = d;
            snap["live_diffs"] = std::move(kept);
        }
        if (snap["execution_steps"].is_object()) {
            Json kept = Json::object();
            for (const auto& [sid, es] : snap["execution_steps"].as_object()) if (seat_kept(sid)) kept[sid] = es;
            snap["execution_steps"] = std::move(kept);
        }
        if (snap["collab_rooms"].is_array()) {
            Json kept = Json::array();
            for (const auto& r : snap["collab_rooms"].as_array()) {
                if (r.get_str("ws_id") == "ws_isolated" || matches_workspace(r.get_str("ws_id"))) kept.push_back(r);
            }
            snap["collab_rooms"] = std::move(kept);
        }
        if (get_env_utf8(L"SHUJI_BOARD_PATH_OVERRIDE").empty()) {
            snap["visual_deliverables"] = Json::array();
            snap["file_locks"] = Json::array();
            snap["recent_resolved_tasks"] = Json::array();
        }
    }
};

} // namespace shuji
