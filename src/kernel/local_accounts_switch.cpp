#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#include "local_accounts.hpp"
#include "lb_internal.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <regex>
#include <sstream>

namespace shuji {

std::filesystem::path LocalAccountManager::resolve_codex_live_auth_path() {
    std::string ov = get_env_utf8(L"SHUJI_CODEX_AUTH_PATH");
    if (!ov.empty()) return std::filesystem::path(utf8_to_wide(ov));
    if (get_env_utf8(L"SHUJI_ISOLATED_DEMO") == "1") return resolve_state_dir() / L"demo_codex_auth.json";
    return std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE"))) / L".codex" / L"auth.json";
}

std::filesystem::path LocalAccountManager::resolve_dsh_live_creds_path() {
    std::string ov = get_env_utf8(L"SHUJI_DSH_CREDENTIALS_PATH");
    if (!ov.empty()) return std::filesystem::path(utf8_to_wide(ov));
    if (get_env_utf8(L"SHUJI_ISOLATED_DEMO") == "1") return resolve_state_dir() / L"demo_dsh_credentials.yaml";
    auto home = lb_detail::resolve_dsh_home();
    std::error_code ec;
    auto sub_creds = home / L".dsh" / L"credentials.yaml";
    if (std::filesystem::exists(sub_creds, ec)) return sub_creds;
    auto root_creds = home / L".credentials.yaml";
    if (std::filesystem::exists(root_creds, ec)) return root_creds;
    return sub_creds;
}

void LocalAccountManager::ensure_builtin_backups_locked() const {
    if (state_dir_.empty()) return;
    std::error_code ec;
    auto cdx_live = resolve_codex_live_auth_path();
    auto cdx_bak = codex_builtin_backup_path();
    if (std::filesystem::exists(cdx_live, ec) && !std::filesystem::exists(cdx_bak, ec)) {
        std::string raw = read_text_file(cdx_live, 256 * 1024);
        if (!raw.empty()) write_text_file(cdx_bak, raw);
    }
    auto dsh_live = resolve_dsh_live_creds_path();
    auto dsh_bak = dsh_builtin_backup_path();
    if (std::filesystem::exists(dsh_live, ec) && !std::filesystem::exists(dsh_bak, ec)) {
        std::string raw = read_text_file(dsh_live, 256 * 1024);
        if (!raw.empty()) write_text_file(dsh_bak, raw);
    }
}

bool LocalAccountManager::parse_codex_auth_identity(
    const std::filesystem::path& p, std::string& out_acc_id, std::string& out_email)
{
    out_acc_id.clear();
    out_email.clear();
    std::error_code ec;
    if (!std::filesystem::exists(p, ec)) return false;
    Json aj = Json::parse_or_null(read_text_file(p, 128 * 1024));
    if (!aj.is_object()) return false;

    const Json& toks = aj.at_or_null("tokens");
    out_acc_id = toks.is_object() ? toks.get_str("account_id") : std::string();
    if (out_acc_id.empty()) out_acc_id = aj.get_str("account_id");
    out_email = aj.get_str("email");

    if (toks.is_object()) {
        for (const char* tk : { "id_token", "access_token" }) {
            std::string jwt = toks.get_str(tk);
            if (jwt.empty()) continue;
            Json cl = decode_jwt_payload_claims(jwt);
            if (!cl.is_object()) continue;
            if (out_email.empty()) out_email = cl.get_str("email");
            if (out_email.empty()) out_email = cl.at_or_null("https://api.openai.com/profile").get_str("email");
            if (out_acc_id.empty()) out_acc_id = cl.at_or_null("https://api.openai.com/auth").get_str("chatgpt_account_id");
            if (out_acc_id.empty()) out_acc_id = cl.get_str("sub");
        }
    }
    return !out_acc_id.empty() || !out_email.empty() || aj.contains("OPENAI_API_KEY") || toks.is_object();
}

std::string LocalAccountManager::extract_dsh_yaml_key(const std::string& yaml_txt) {
    if (yaml_txt.empty()) return {};
    static const std::regex re_key(R"((?:^|\n)[ \t]*(?:api_key|apiKey|token)[ \t]*:[ \t]*['"]?([^'"\r\n#]+?)['"]?[ \t]*(?:#[^\n]*)?(?:\r?$|\n))");
    std::smatch m;
    if (std::regex_search(yaml_txt, m, re_key)) {
        return lb_detail::trim_ws(m.str(1));
    }
    return {};
}

std::string LocalAccountManager::patch_dsh_yaml_key(const std::string& base_yaml, const std::string& new_key) {
    if (new_key.empty()) return base_yaml;
    if (base_yaml.empty()) {
        return "version: 1\napi_key: \"" + new_key + "\"\n";
    }
    std::istringstream iss(base_yaml);
    std::ostringstream oss;
    std::string line;
    bool replaced = false;
    while (std::getline(iss, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!replaced) {
            std::string tr = lb_detail::trim_ws(line);
            size_t indent_len = line.find_first_not_of(" \t");
            std::string indent = (indent_len == std::string::npos) ? "" : line.substr(0, indent_len);
            if (tr.rfind("api_key:", 0) == 0) {
                oss << indent << "api_key: \"" << new_key << "\"\n";
                replaced = true;
                continue;
            }
            if (tr.rfind("token:", 0) == 0) {
                oss << indent << "token: \"" << new_key << "\"\n";
                replaced = true;
                continue;
            }
        }
        oss << line << "\n";
    }
    if (!replaced) oss << "api_key: \"" << new_key << "\"\n";
    return oss.str();
}

bool LocalAccountManager::probe_dsh_balance_api(
    const std::string& api_key, double& out_cny, int& out_http, std::string& out_err)
{
    out_cny = -1.0;
    out_http = 0;
    out_err.clear();
    if (api_key.empty()) {
        out_err = "empty_api_key";
        return false;
    }

    std::string url = get_env_utf8(L"SHUJI_DSH_BALANCE_URL");
    if (url.empty()) url = "https://api.deepseek.com/user/balance";

    std::wstring wurl = utf8_to_wide(url);
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {}, path[1024] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 1023;
    if (!WinHttpCrackUrl(wurl.c_str(), static_cast<DWORD>(wurl.size()), 0, &uc)) {
        out_err = "invalid_balance_url";
        return false;
    }

    bool is_https = (uc.nScheme == INTERNET_SCHEME_HTTPS);
    bool is_local = (std::wstring(host) == L"127.0.0.1" || std::wstring(host) == L"localhost");
    DWORD access_type = is_local ? WINHTTP_ACCESS_TYPE_NO_PROXY : WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY;
    HINTERNET hSess = WinHttpOpen(L"ShuJiKernel/1.1", access_type,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSess) { out_err = "winhttp_open_failed"; return false; }
    WinHttpSetTimeouts(hSess, 2500, 2500, 3000, 3500);

    INTERNET_PORT port = uc.nPort ? uc.nPort : (is_https ? INTERNET_DEFAULT_HTTPS_PORT : INTERNET_DEFAULT_HTTP_PORT);
    HINTERNET hConn = WinHttpConnect(hSess, host, port, 0);
    if (!hConn) { WinHttpCloseHandle(hSess); out_err = "winhttp_connect_failed"; return false; }

    DWORD req_flags = is_https ? WINHTTP_FLAG_SECURE : 0;
    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", path[0] ? path : L"/user/balance",
                                        nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, req_flags);
    if (!hReq) { WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); out_err = "winhttp_req_failed"; return false; }

    std::wstring hdrs = L"Accept: application/json\r\nAuthorization: Bearer " + utf8_to_wide(api_key) + L"\r\n";
    WinHttpAddRequestHeaders(hReq, hdrs.c_str(), static_cast<DWORD>(-1L),
                             WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);

    std::string body;
    bool ok = false;
    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hReq, nullptr)) {
        DWORD status = 0, ssz = sizeof(status);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);
        out_http = static_cast<int>(status);
        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0 && body.size() < 262144) {
            std::string chunk(avail, '\0');
            DWORD rd = 0;
            if (!WinHttpReadData(hReq, chunk.data(), avail, &rd) || rd == 0) break;
            chunk.resize(rd);
            body.append(chunk);
        }
        if (out_http >= 200 && out_http < 300) {
            Json j = Json::parse_or_null(body);
            if (j.is_object()) {
                if (j.at_or_null("balance_infos").is_array()) {
                    for (const auto& bi : j.at_or_null("balance_infos").as_array()) {
                        if (!bi.is_object()) continue;
                        std::string cur = bi.get_str("currency");
                        std::string tb = bi.get_str("total_balance");
                        double v = tb.empty() ? bi.get_double("total_balance", -1.0) : std::strtod(tb.c_str(), nullptr);
                        if (v >= 0.0 && (cur == "CNY" || out_cny < 0.0)) out_cny = v;
                    }
                } else if (j.contains("balance_cny")) {
                    out_cny = j.get_double("balance_cny", -1.0);
                }
                ok = (out_cny >= 0.0);
                if (!ok) out_err = "balance_field_missing";
            } else {
                out_err = "invalid_json";
            }
        } else {
            out_err = "http_" + std::to_string(out_http);
        }
    } else {
        out_err = "network_unreachable";
    }
    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    return ok;
}

Json LocalAccountManager::switch_account(const std::string& account_id) {
    std::lock_guard<std::mutex> lk(mu_);
    ensure_builtin_backups_locked();

    // 1. Plan A Honest Tiering: Antigravity is strictly HOST_MANAGED_READONLY (zero fake switch!)
    if (account_id.rfind("agy_", 0) == 0) {
        Json e = Json::object();
        e["ok"] = false;
        e["platform"] = "AGY";
        e["error_code"] = "HOST_MANAGED_READONLY";
        e["error"] = "Antigravity 账号由宿主进程加密托管（只读跟随），请点击「聚焦 Antigravity 宿主窗口切号」在宿主内切换。";
        return e;
    }

    std::string plat;
    std::filesystem::path src_file;
    bool is_builtin_target = false;
    std::string dsh_prof = "desktop";

    const Json& saved = accounts_store_.at_or_null("saved_accounts");
    if (saved.is_array()) {
        for (const auto& sa : saved.as_array()) {
            if (sa.get_str("id") != account_id) continue;
            plat = sa.get_str("platform");
            if (plat == "AGY") {
                Json e = Json::object();
                e["ok"] = false; e["platform"] = "AGY"; e["error_code"] = "HOST_MANAGED_READONLY";
                e["error"] = "Antigravity 账号为宿主只读跟随模式，禁止伪切换。";
                return e;
            }
            std::string vf = sa.get_str("vault_file");
            if (!vf.empty()) src_file = utf8_to_wide(vf);
            if (plat == "DSH") dsh_prof = sa.get_str("name", "saved");
            break;
        }
    }

    if (plat.empty()) {
        const Json& synced = accounts_store_.at_or_null("last_synced_accounts");
        if (synced.is_array()) {
            for (const auto& la : synced.as_array()) {
                if (la.get_str("id") == account_id) {
                    plat = la.get_str("platform");
                    is_builtin_target = la.get_bool("builtin_live", false);
                    break;
                }
            }
        }
        if (plat.empty() && (account_id == "codex_builtin_live" || account_id.rfind("codex_", 0) == 0)) {
            plat = "Codex"; is_builtin_target = true;
        } else if (plat.empty() && (account_id == "dsh_builtin_live" || account_id.rfind("dsh_", 0) == 0)) {
            plat = "DSH"; is_builtin_target = true;
        }
    }

    if (plat == "AGY") {
        Json e = Json::object();
        e["ok"] = false; e["platform"] = "AGY"; e["error_code"] = "HOST_MANAGED_READONLY";
        e["error"] = "Antigravity 账号仅支持只读跟随宿主，请聚焦 Antigravity 宿主窗口切号。";
        return e;
    }

    std::error_code ec;
    if (plat == "Codex") {
        if (is_builtin_target) src_file = codex_builtin_backup_path();
        if (src_file.empty() || !std::filesystem::exists(src_file, ec)) {
            Json e = Json::object();
            e["ok"] = false; e["platform"] = "Codex"; e["error_code"] = "CODEX_VAULT_MISSING";
            e["error"] = "未找到目标 Codex 账号凭据快照文件，无法执行原子切换。";
            return e;
        }
        std::string raw_src = read_text_file(src_file, 256 * 1024);
        Json parsed_src = Json::parse_or_null(raw_src);
        if (!parsed_src.is_object()) {
            Json e = Json::object();
            e["ok"] = false; e["platform"] = "Codex"; e["error_code"] = "CODEX_AUTH_INVALID_JSON";
            e["error"] = "目标 Codex auth.json 快照格式无效。";
            return e;
        }
        std::string exp_acc_id, exp_email;
        parse_codex_auth_identity(src_file, exp_acc_id, exp_email);
        std::string exp_sha = sha256_hex(raw_src.data(), raw_src.size());

        auto live_auth = resolve_codex_live_auth_path();
        if (!write_text_file(live_auth, raw_src)) {
            Json e = Json::object();
            e["ok"] = false; e["platform"] = "Codex"; e["error_code"] = "CODEX_AUTH_WRITE_FAILED";
            e["error"] = "写入 Codex auth.json 失败。";
            return e;
        }
        std::string rb_raw = read_text_file(live_auth, 256 * 1024);
        std::string rb_sha = sha256_hex(rb_raw.data(), rb_raw.size());
        std::string rb_acc_id, rb_email;
        parse_codex_auth_identity(live_auth, rb_acc_id, rb_email);
        bool verified = (rb_sha == exp_sha && rb_acc_id == exp_acc_id && rb_email == exp_email);

        accounts_store_["active_codex_id"] = account_id;
        save_accounts_locked();

        Json out = Json::object();
        out["ok"] = verified;
        out["platform"] = "Codex";
        out["switched_id"] = account_id;
        out["builtin_live"] = is_builtin_target;
        out["verified"] = verified;
        out["target_path"] = wide_to_utf8(live_auth.wstring());
        out["account_id"] = rb_acc_id;
        out["email"] = rb_email;
        out["sha256"] = rb_sha;
        return out;
    }

    if (plat == "DSH") {
        if (is_builtin_target) {
            src_file = dsh_builtin_backup_path();
            dsh_prof = "desktop";
        }
        if (src_file.empty() || !std::filesystem::exists(src_file, ec)) {
            Json e = Json::object();
            e["ok"] = false; e["platform"] = "DSH"; e["error_code"] = "DSH_VAULT_MISSING";
            e["error"] = "未找到目标 DeepSeek 凭据 YAML 快照文件。";
            return e;
        }
        std::string raw_src = read_text_file(src_file, 256 * 1024);
        std::string exp_sha = sha256_hex(raw_src.data(), raw_src.size());
        std::string api_key = extract_dsh_yaml_key(raw_src);

        auto live_creds = resolve_dsh_live_creds_path();
        if (!write_text_file(live_creds, raw_src)) {
            Json e = Json::object();
            e["ok"] = false; e["platform"] = "DSH"; e["error_code"] = "DSH_CREDS_WRITE_FAILED";
            e["error"] = "写入 DeepSeek credentials.yaml 失败。";
            return e;
        }
        std::string rb_raw = read_text_file(live_creds, 256 * 1024);
        std::string rb_sha = sha256_hex(rb_raw.data(), rb_raw.size());
        bool verified = (rb_sha == exp_sha);

        double bal_cny = -1.0;
        int bal_http = 0;
        std::string bal_err;
        bool probe_ok = probe_dsh_balance_api(api_key, bal_cny, bal_http, bal_err);
        if (probe_ok) {
            Json bc = Json::object();
            bc["balance_cny"] = bal_cny;
            bc["ts_ms"] = now_epoch_ms();
            bc["account_id"] = account_id;
            write_text_file(dsh_balance_cache_path(), bc.dump() + "\n");
        }

        accounts_store_["active_dsh_id"] = account_id;
        accounts_store_["active_dsh_profile"] = dsh_prof;
        save_accounts_locked();

        Json out = Json::object();
        out["ok"] = verified;
        out["platform"] = "DSH";
        out["switched_id"] = account_id;
        out["builtin_live"] = is_builtin_target;
        out["verified"] = verified;
        out["target_path"] = wide_to_utf8(live_creds.wstring());
        out["sha256"] = rb_sha;
        out["balance_probe_ok"] = probe_ok;
        out["balance_http_status"] = bal_http;
        if (probe_ok) out["balance_cny"] = bal_cny;
        if (!bal_err.empty()) out["balance_probe_error"] = bal_err;
        return out;
    }

    Json e = Json::object();
    e["ok"] = false;
    e["error_code"] = "ACCOUNT_NOT_FOUND";
    e["error"] = "未找到匹配的本地账号槽位：" + account_id;
    return e;
}

Json LocalAccountManager::focus_agy_host_window() {
    struct FindCtx { HWND found = nullptr; std::wstring title; };
    FindCtx ctx;
    EnumWindows([](HWND h, LPARAM lp) -> BOOL {
        auto* c = reinterpret_cast<FindCtx*>(lp);
        if (!IsWindowVisible(h) && !IsIconic(h)) return TRUE;
        wchar_t cls[128] = {}, ttl[256] = {};
        GetClassNameW(h, cls, 127);
        if (std::wstring(cls) == L"ShujiStudioV1" || std::wstring(cls) == L"ShuJiTideBarV1") return TRUE;
        GetWindowTextW(h, ttl, 255);
        std::wstring wt(ttl);
        if (wt.find(L"Antigravity") != std::wstring::npos) {
            c->found = h;
            c->title = wt;
            return FALSE;
        }
        return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    Json out = Json::object();
    if (!ctx.found) {
        out["ok"] = false;
        out["focused"] = false;
        out["error"] = "未检测到运行中的 Antigravity 宿主窗口";
        return out;
    }
    if (IsIconic(ctx.found)) ShowWindow(ctx.found, SW_RESTORE);
    else ShowWindow(ctx.found, SW_SHOW);
    SetForegroundWindow(ctx.found);
    out["ok"] = true;
    out["focused"] = true;
    out["title"] = wide_to_utf8(ctx.title);
    return out;
}

} // namespace shuji
