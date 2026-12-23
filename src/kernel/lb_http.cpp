#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"
#include <regex>

namespace shuji {

using namespace lb_detail;

LiveHttpResult LiveBridge::winhttp_post_json(
    const std::wstring& host, int port, const std::wstring& path,
    const Json& body, const std::vector<std::pair<std::wstring, std::wstring>>& extra_headers,
    int timeout_ms)
{
    LiveHttpResult res;
    if (port <= 0 || port > 65535) return res;

    HINTERNET hSession = WinHttpOpen(L"ShuJiKernel/1.1", WINHTTP_ACCESS_TYPE_NO_PROXY,
                                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSession) return res;
    WinHttpSetTimeouts(hSession, timeout_ms, timeout_ms, timeout_ms, timeout_ms);

    HINTERNET hConnect = WinHttpConnect(hSession, host.c_str(), static_cast<INTERNET_PORT>(port), 0);
    if (!hConnect) { WinHttpCloseHandle(hSession); return res; }

    HINTERNET hReq = WinHttpOpenRequest(hConnect, L"POST", path.c_str(), nullptr,
                                        WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    if (!hReq) { WinHttpCloseHandle(hConnect); WinHttpCloseHandle(hSession); return res; }

    std::wstring hdrs = L"Content-Type: application/json\r\n";
    for (const auto& [k, v] : extra_headers) {
        hdrs += k + L": " + v + L"\r\n";
    }
    WinHttpAddRequestHeaders(hReq, hdrs.c_str(), static_cast<DWORD>(-1L), WINHTTP_ADDREQ_FLAG_ADD | WINHTTP_ADDREQ_FLAG_REPLACE);

    std::string payload = body.is_null() ? "{}" : body.dump();
    BOOL sent = WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                   const_cast<char*>(payload.data()),
                                   static_cast<DWORD>(payload.size()),
                                   static_cast<DWORD>(payload.size()), 0);
    if (sent && WinHttpReceiveResponse(hReq, nullptr)) {
        DWORD status_code = 0;
        DWORD sz = sizeof(status_code);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status_code, &sz, WINHTTP_NO_HEADER_INDEX);
        res.status = static_cast<int>(status_code);

        DWORD avail = 0;
        while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0) {
            std::string chunk(avail, '\0');
            DWORD got = 0;
            if (WinHttpReadData(hReq, chunk.data(), avail, &got) && got > 0) {
                chunk.resize(got);
                res.body.append(chunk);
                if (res.body.size() > 4 * 1024 * 1024) break;
            } else {
                break;
            }
        }
        res.ok = (res.status >= 200 && res.status < 300);
        if (!res.body.empty()) res.json = Json::parse_or_null(res.body);
    }

    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConnect);
    WinHttpCloseHandle(hSession);
    return res;
}

bool LiveBridge::probe_localhost_tcp(uint16_t port, int timeout_ms) {
    WSADATA wsa{};
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) return false;
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) { WSACleanup(); return false; }

    u_long nonblock = 1;
    ioctlsocket(s, FIONBIO, &nonblock);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(port);

    connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    fd_set wfds;
    FD_ZERO(&wfds);
    FD_SET(s, &wfds);
    timeval tv{};
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    bool up = false;
    if (select(0, nullptr, &wfds, nullptr, &tv) > 0) {
        int so_err = 0;
        int len = sizeof(so_err);
        getsockopt(s, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&so_err), &len);
        up = (so_err == 0);
    }
    closesocket(s);
    WSACleanup();
    return up;
}

AgyLsEndpoint LiveBridge::discover_agy_ls() {
    AgyLsEndpoint ep;
    std::vector<std::filesystem::path> dirs = {
        resolve_gemini_root() / L"antigravity" / L"daemon"
    };
    std::string up_env = get_env_utf8(L"USERPROFILE");
    if (!up_env.empty()) {
        dirs.push_back(std::filesystem::path(utf8_to_wide(up_env)) / L".gemini" / L"antigravity" / L"daemon");
    }

    struct Cand {
        std::filesystem::file_time_type wt;
        int pid = 0;
        int port = 0;
        std::string csrf;
        std::string ver;
    };
    std::vector<Cand> cands;
    std::set<std::wstring> seen_files;
    std::error_code ec;

    for (const auto& disc_dir : dirs) {
        if (!std::filesystem::exists(disc_dir, ec)) continue;
        for (const auto& ent : std::filesystem::directory_iterator(disc_dir, ec)) {
            std::wstring fn = ent.path().filename().wstring();
            // Antigravity 2.43+ (--subclient_type hub) writes hub_<port>.json; legacy writes ls_*.json
            if ((fn.rfind(L"ls_", 0) != 0 && fn.rfind(L"hub_", 0) != 0) || ent.path().extension() != L".json") continue;
            auto canon = std::filesystem::weakly_canonical(ent.path(), ec);
            std::wstring key = ec ? ent.path().wstring() : canon.wstring();
            if (seen_files.count(key)) continue;
            seen_files.insert(key);

            Json j = Json::parse_or_null(read_text_file(ent.path(), 16384));
            if (!j.is_object()) continue;
            int pid = static_cast<int>(j.get_int("pid", 0));
            int port = static_cast<int>(j.get_int("httpPort", 0));
            std::string csrf = j.get_str("csrfToken");
            if (pid <= 0 || port <= 0 || port > 65535 || csrf.empty()) continue;
            if (!is_process_alive(static_cast<DWORD>(pid))) continue;
            cands.push_back({ ent.last_write_time(ec), pid, port, csrf, j.get_str("lsVersion") });
        }
    }

    std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.wt > b.wt; });
    for (const auto& c : cands) {
        if (probe_localhost_tcp(static_cast<uint16_t>(c.port), 150)) {
            ep.found = true;
            ep.pid = c.pid;
            ep.http_port = c.port;
            ep.csrf_token = c.csrf;
            ep.ls_version = c.ver;
            return ep;
        }
    }
    if (!cands.empty()) {
        ep.found = true;
        ep.pid = cands[0].pid;
        ep.http_port = cands[0].port;
        ep.csrf_token = cands[0].csrf;
        ep.ls_version = cands[0].ver;
    }
    return ep;
}

std::wstring LiveBridge::resolve_codex_exe() {
    std::wstring base = utf8_to_wide(get_env_utf8(L"LOCALAPPDATA")) + L"\\Programs";
    std::vector<std::wstring> cands = {
        L"C:\\Program Files\\WindowsApps\\OpenAI.Codex_26.313.5234.0_x64__2p2nqsd0c76g0\\app\\resources\\codex.exe",
        base + L"\\codex\\codex.exe"
    };
    std::error_code ec;
    if (std::filesystem::exists(L"C:\\Program Files\\WindowsApps", ec)) {
        for (const auto& ent : std::filesystem::directory_iterator(L"C:\\Program Files\\WindowsApps", ec)) {
            std::wstring fn = ent.path().filename().wstring();
            if (fn.rfind(L"OpenAI.Codex_", 0) == 0) {
                auto p = ent.path() / L"app" / L"resources" / L"codex.exe";
                if (std::filesystem::exists(p, ec)) return p.wstring();
            }
        }
    }
    for (const auto& c : cands) {
        if (std::filesystem::exists(c, ec)) return c;
    }
    return L"codex.exe";
}

int64_t LiveBridge::parse_rate_limit_cooldown_ms(const std::string& err_text, int64_t now_ms) {
    if (err_text.empty()) return 0;
    if (now_ms <= 0) now_ms = now_epoch_ms();

    std::smatch m;
    static const std::regex re_pipe_epoch(R"((?:limit\s*reached\||"resets_at"\s*:\s*|resets?_at[=:\s]+)([0-9]{10,13}))", std::regex::icase);
    if (std::regex_search(err_text, m, re_pipe_epoch)) {
        int64_t ep = std::stoll(m.str(1));
        if (ep < 10000000000LL) ep *= 1000LL;
        if (ep > now_ms) return ep;
    }

    static const std::regex re_iso(R"(try\s+again\s+at\s+([0-9]{4}-[0-9]{2}-[0-9]{2}[T ][0-9]{2}:[0-9]{2}:[0-9]{2}(?:Z|[+-][0-9]{2}:[0-9]{2})?))", std::regex::icase);
    if (std::regex_search(err_text, m, re_iso)) {
        int64_t t = parse_iso8601_to_epoch_ms(m.str(1));
        if (t > now_ms) return t;
    }

    static const std::regex re_rel(R"(try\s+again\s+in\s+([0-9]+)\s*(h|hr|hour|hours|m|min|minute|minutes|s|sec|second|seconds))", std::regex::icase);
    if (std::regex_search(err_text, m, re_rel)) {
        int64_t v = std::stoll(m.str(1));
        char u = static_cast<char>(std::tolower(static_cast<unsigned char>(m.str(2)[0])));
        int64_t mult = (u == 'h') ? 3600000LL : (u == 'm' ? 60000LL : 1000LL);
        return now_ms + v * mult;
    }

    static const std::regex re_hhmm(R"(try\s+again\s+at\s+([0-2]?[0-9]):([0-5][0-9]))", std::regex::icase);
    if (std::regex_search(err_text, m, re_hhmm)) {
        int hh = std::stoi(m.str(1));
        int mm = std::stoi(m.str(2));
        std::time_t now_t = static_cast<std::time_t>(now_ms / 1000LL);
        std::tm lt{};
        localtime_s(&lt, &now_t);
        lt.tm_hour = hh; lt.tm_min = mm; lt.tm_sec = 0;
        std::time_t cand = std::mktime(&lt);
        if (cand * 1000LL <= now_ms) cand += 86400;
        return static_cast<int64_t>(cand) * 1000LL;
    }

    std::string lo = to_lower_ascii(err_text);
    const char* rl_pats[] = {
        "usage_limit_reached", "usage limit", "rate_limit_exceeded",
        "429 too many requests", "http 429", "status 429", "quota exceeded"
    };
    for (const char* p : rl_pats) {
        if (lo.find(p) != std::string::npos) return now_ms + 30 * 60 * 1000LL;
    }
    return 0;
}

Json LiveBridge::record_cli_rate_limit_text(const std::string& engine_key, const std::string& raw_err_text) {
    int64_t now = now_epoch_ms();
    int64_t until_ms = parse_rate_limit_cooldown_ms(raw_err_text, now);
    Json out = Json::object();
    out["ok"] = true;
    out["engine"] = engine_key;
    out["cooldown_until_ms"] = until_ms;
    out["tripped"] = (until_ms > now);
    if (until_ms > now) {
        auto fp = resolve_state_dir() / L"engine_cooldowns.json";
        Json store = Json::parse_or_null(read_text_file(fp, 65536));
        if (!store.is_object()) store = Json::object();
        Json rec = Json::object();
        rec["cooldown_until_ms"] = until_ms;
        rec["recorded_ms"] = now;
        rec["reason"] = utf8_truncate(sanitize_one_line(raw_err_text), 180);
        store[engine_key] = std::move(rec);
        write_text_file(fp, store.dump() + "\n");
    }
    return out;
}

int64_t LiveBridge::read_persisted_cooldown_ms(const std::string& engine_key) {
    auto fp = resolve_state_dir() / L"engine_cooldowns.json";
    if (!std::filesystem::exists(fp)) return 0;
    Json store = Json::parse_or_null(read_text_file(fp, 65536));
    if (!store.is_object()) return 0;
    int64_t until_ms = store.at_or_null(engine_key).get_int("cooldown_until_ms", 0);
    return (until_ms > now_epoch_ms()) ? until_ms : 0;
}

} // namespace shuji
