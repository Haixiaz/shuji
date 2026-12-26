#pragma once
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <winhttp.h>
#include <winsqlite/winsqlite3.h>
#include "live_bridge.hpp"
#include "guard_hook.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <regex>
#include <set>
#include <sstream>

namespace shuji::lb_detail {

inline std::string utf8_truncate(const std::string& s, size_t max_bytes) {
    if (s.size() <= max_bytes) return s;
    size_t n = max_bytes;
    while (n > 0 && (static_cast<unsigned char>(s[n]) & 0xC0) == 0x80) --n;
    return s.substr(0, n) + "…";
}

inline std::string trim_ws(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

inline std::string col_text_ro(sqlite3_stmt* st, int idx) {
    const unsigned char* p = sqlite3_column_text(st, idx);
    return p ? reinterpret_cast<const char*>(p) : std::string();
}

inline bool is_blocked_codex_thread(const std::string&) {
    return false;
}

inline std::filesystem::path resolve_gemini_root() {
    std::string env = get_env_utf8(L"SHUJI_GEMINI_HOME");
    if (!env.empty() && std::filesystem::exists(utf8_to_wide(env))) {
        return std::filesystem::path(utf8_to_wide(env));
    }
    return std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE"))) / L".gemini";
}

inline std::filesystem::path resolve_dsh_home() {
    std::string env = get_env_utf8(L"DSH_HOME");
    if (!env.empty() && std::filesystem::exists(utf8_to_wide(env))) {
        return std::filesystem::path(utf8_to_wide(env));
    }
    return std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE"))) / L".dsh";
}

inline std::string clean_agy_user_input(const std::string& raw) {
    std::string s = raw;
    size_t p1 = s.find("<USER_REQUEST>");
    size_t p2 = s.find("</USER_REQUEST>");
    if (p1 != std::string::npos && p2 != std::string::npos && p2 > p1 + 14) {
        s = s.substr(p1 + 14, p2 - (p1 + 14));
    } else {
        size_t meta = s.find("<ADDITIONAL_METADATA>");
        if (meta != std::string::npos) s = s.substr(0, meta);
    }
    return trim_ws(s);
}

inline std::string epoch_ms_to_hhmm(int64_t ms) {
    if (ms <= 0) return now_hhmm();
    std::time_t t = static_cast<std::time_t>(ms / 1000LL);
    std::tm tm_local{};
    localtime_s(&tm_local, &t);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", tm_local.tm_hour, tm_local.tm_min);
    return buf;
}

inline std::string path_to_file_uri(const std::string& win_path) {
    if (win_path.empty()) return {};
    std::string s = win_path;
    for (char& c : s) if (c == '\\') c = '/';
    std::string out = "file:///";
    static const char* H = "0123456789ABCDEF";
    for (unsigned char c : s) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '/' || c == '-' || c == '_' || c == '.' || c == '~') {
            out.push_back(static_cast<char>(c));
        } else {
            out.push_back('%');
            out.push_back(H[(c >> 4) & 0xF]);
            out.push_back(H[c & 0xF]);
        }
    }
    return out;
}

inline std::vector<std::pair<std::wstring, std::wstring>> make_agy_headers(const AgyLsEndpoint& ep) {
    std::vector<std::pair<std::wstring, std::wstring>> hdrs;
    hdrs.push_back({ L"Connect-Protocol-Version", L"1" });
    if (!ep.csrf_token.empty()) {
        std::wstring wcsrf = utf8_to_wide(ep.csrf_token);
        hdrs.push_back({ L"x-codeium-csrf-token", wcsrf });
        hdrs.push_back({ L"x-antigravity-csrf-token", wcsrf });
    }
    return hdrs;
}

inline std::string sanitize_one_line(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool prev_sp = true;
    for (char c : raw) {
        if (c == '\r' || c == '\n' || c == '\t' || c == '#' || c == '*') {
            if (!prev_sp) { out.push_back(' '); prev_sp = true; }
        } else if (c == ' ') {
            if (!prev_sp) { out.push_back(' '); prev_sp = true; }
        } else {
            out.push_back(c);
            prev_sp = false;
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

// Recursively scan AGY RetrieveUserQuotaSummary JSON for quota window fractions & resetTime
inline void extract_quota_windows_ex(const Json& node, std::map<std::string, double>& out_rem,
                                     std::map<std::string, int64_t>* out_reset_ms = nullptr) {
    if (node.is_object()) {
        const auto& obj = node.as_object();
        auto it_rem = obj.find("remainingFraction");
        if (it_rem != obj.end() && it_rem->second.is_number()) {
            double rem = it_rem->second.as_double();
            std::string key = node.get_str("bucketId");
            if (key.empty()) key = node.get_str("windowId");
            if (key.empty()) key = node.get_str("id");
            if (key.empty()) key = node.get_str("quotaId");
            if (key.empty()) key = node.get_str("label");
            if (!key.empty()) {
                std::string lk = to_lower_ascii(key);
                out_rem[lk] = rem;
                if (out_reset_ms) {
                    std::string rt = node.get_str("resetTime", node.get_str("resetsAt"));
                    int64_t rms = parse_iso8601_to_epoch_ms(rt);
                    if (rms > 0) (*out_reset_ms)[lk] = rms;
                }
            }
        }
        for (const auto& [k, v] : obj) {
            extract_quota_windows_ex(v, out_rem, out_reset_ms);
        }
    } else if (node.is_array()) {
        for (const auto& el : node.as_array()) {
            extract_quota_windows_ex(el, out_rem, out_reset_ms);
        }
    }
}

inline void extract_quota_windows(const Json& node, std::map<std::string, double>& out_rem) {
    extract_quota_windows_ex(node, out_rem, nullptr);
}

inline std::string strip_win_verbatim(const std::string& p) {
    if (p.rfind("\\\\?\\", 0) == 0) return p.substr(4);
    return p;
}

inline std::string url_decode_utf8(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    auto hexv = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '%' && i + 2 < in.size()) {
            int hi = hexv(in[i + 1]), lo = hexv(in[i + 2]);
            if (hi >= 0 && lo >= 0) {
                out.push_back(static_cast<char>((hi << 4) | lo));
                i += 2;
                continue;
            }
        }
        out.push_back(in[i]);
    }
    return out;
}

inline std::string file_uri_to_win_path(const std::string& uri) {
    std::string s = uri;
    if (s.rfind("file:///", 0) == 0) s = url_decode_utf8(s.substr(8));
    else if (s.rfind("file://", 0) == 0) s = url_decode_utf8(s.substr(7));
    for (char& c : s) if (c == '/') c = '\\';
    if (s.size() >= 2 && s[1] == ':' && s[0] >= 'a' && s[0] <= 'z') s[0] = static_cast<char>(s[0] - 'a' + 'A');
    return strip_win_verbatim(s);
}

// Extract the first real existing local .png/.jpg/.jpeg path mentioned in message text
inline std::string extract_first_existing_image(const std::string& text) {
    auto try_cand = [](std::string cand) -> std::string {
        cand = trim_ws(cand);
        while (!cand.empty() && (cand.front() == '"' || cand.front() == '\'' || cand.front() == '(' || cand.front() == '[' || cand.front() == '`')) cand.erase(cand.begin());
        while (!cand.empty() && (cand.back() == '"' || cand.back() == '\'' || cand.back() == ')' || cand.back() == ']' || cand.back() == '`' || cand.back() == ',' || cand.back() == ';')) cand.pop_back();
        if (cand.rfind("file://", 0) == 0) cand = file_uri_to_win_path(cand);
        else {
            for (char& c : cand) if (c == '/') c = '\\';
        }
        if (cand.size() < 7 || cand[1] != ':') return {};
        std::string lo = to_lower_ascii(cand);
        bool is_img = (lo.size() > 4 && (lo.substr(lo.size() - 4) == ".png" || lo.substr(lo.size() - 4) == ".jpg")) ||
                      (lo.size() > 5 && lo.substr(lo.size() - 5) == ".jpeg");
        if (!is_img) return {};
        std::error_code ec;
        if (std::filesystem::exists(utf8_to_wide(cand), ec) && std::filesystem::is_regular_file(utf8_to_wide(cand), ec)) {
            return cand;
        }
        return {};
    };

    const char* exts[3] = { ".png", ".jpg", ".jpeg" };
    std::string lo = to_lower_ascii(text);
    for (const char* ext : exts) {
        size_t pos = 0;
        while ((pos = lo.find(ext, pos)) != std::string::npos) {
            size_t end = pos + std::strlen(ext);
            size_t start = pos;
            while (start > 0) {
                unsigned char ch = static_cast<unsigned char>(text[start - 1]);
                if (ch == '\r' || ch == '\n' || ch == '(' || ch == '[' || ch == '"' || ch == '\'' || ch == '`' || ch == '<' || ch == '>' || ch == '|') break;
                if (start >= 8 && text.compare(start - 8, 8, "file:///") == 0) { start -= 8; break; }
                --start;
            }
            // Also trim leading prose before drive letter or file:///
            std::string slice = text.substr(start, end - start);
            size_t fpos = slice.find("file:///");
            if (fpos != std::string::npos) {
                std::string ok = try_cand(slice.substr(fpos));
                if (!ok.empty()) return ok;
            }
            for (size_t k = 0; k + 2 < slice.size(); ++k) {
                if (((slice[k] >= 'C' && slice[k] <= 'Z') || (slice[k] >= 'c' && slice[k] <= 'z')) &&
                    slice[k + 1] == ':' && (slice[k + 2] == '\\' || slice[k + 2] == '/')) {
                    std::string ok = try_cand(slice.substr(k));
                    if (!ok.empty()) return ok;
                }
            }
            pos = end;
        }
    }
    return {};
}


inline std::vector<std::string> extract_task_codes(const std::string& text) {
    std::vector<std::string> out;
    if (text.empty()) return out;
    static const std::regex re_task_code(R"(\b(T-[0-9A-Fa-f]{4})\b)");
    std::set<std::string> seen;
    for (auto it = std::sregex_iterator(text.begin(), text.end(), re_task_code);
         it != std::sregex_iterator(); ++it) {
        std::string code = it->str(1);
        if (seen.insert(code).second) out.push_back(std::move(code));
    }
    return out;
}

inline std::string winhttp_read_response_body(HINTERNET hReq, size_t max_bytes) {
    std::string body;
    DWORD avail = 0;
    while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0 && body.size() < max_bytes) {
        std::string chunk(avail, '\0');
        DWORD got = 0;
        if (!WinHttpReadData(hReq, chunk.data(), avail, &got) || got == 0) break;
        chunk.resize(got);
        body.append(chunk);
    }
    return body;
}

std::filesystem::path find_dsh_session_zstd(const std::string& session_id);
std::vector<std::string> decode_dsh_zstd_tail_lines(const std::filesystem::path& zf, size_t max_tail_bytes = 2600000);
Json read_dsh_live_session_state(const std::string& session_id, int max_msgs);

} // namespace shuji::lb_detail
