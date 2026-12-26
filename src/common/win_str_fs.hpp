#pragma once
// Native Windows UTF-8/UTF-16, filesystem, atomic file IO, and ISO-8601 helpers for ShuJi v1.3.1
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace shuji {

inline std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

inline std::string wide_to_utf8(const std::wstring& w) {
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr, nullptr);
    return s;
}

inline std::string to_lower_ascii(std::string s) {
    for (char& c : s) {
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

inline int64_t now_epoch_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

inline std::string now_hhmm() {
    std::time_t t = std::time(nullptr);
    std::tm tm_local{};
    localtime_s(&tm_local, &t);
    char buf[16];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", tm_local.tm_hour, tm_local.tm_min);
    return buf;
}

inline std::string now_iso8601() {
    std::time_t t = std::time(nullptr);
    std::tm tm_local{};
    localtime_s(&tm_local, &t);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d+08:00",
        tm_local.tm_year + 1900, tm_local.tm_mon + 1, tm_local.tm_mday,
        tm_local.tm_hour, tm_local.tm_min, tm_local.tm_sec);
    return buf;
}

inline std::string get_env_utf8(const wchar_t* name) {
    DWORD len = GetEnvironmentVariableW(name, nullptr, 0);
    if (len == 0) return {};
    std::wstring buf(len, L'\0');
    DWORD got = GetEnvironmentVariableW(name, buf.data(), len);
    if (got == 0) return {};
    buf.resize(got);
    return wide_to_utf8(buf);
}

inline std::filesystem::path resolve_install_bin_dir() {
    wchar_t exePath[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    return std::filesystem::path(exePath).parent_path();
}

inline bool is_fixed_drive_available(wchar_t letter) {
    wchar_t root[4] = { letter, L':', L'\\', L'\0' };
    UINT dt = GetDriveTypeW(root);
    return dt == DRIVE_FIXED;
}

inline std::filesystem::path resolve_dsh_root() {
    for (const wchar_t* k : { L"SHUJI_ROOT", L"AGY_DSH_ROOT" }) {
        std::string env = get_env_utf8(k);
        if (!env.empty()) {
            auto p = std::filesystem::path(utf8_to_wide(env));
            std::error_code ec;
            std::filesystem::create_directories(p, ec);
            return p;
        }
    }
    auto bin_dir = resolve_install_bin_dir();
    auto app_root = (bin_dir.filename() == L"bin") ? bin_dir.parent_path() : bin_dir;
    std::error_code ec;
    if (std::filesystem::exists(app_root / L"portable.flag", ec) ||
        std::filesystem::exists(app_root / L"state", ec)) {
        return app_root;
    }
    std::string app_lo = to_lower_ascii(wide_to_utf8(app_root.wstring()));
    if (!app_lo.empty() && app_lo[0] != 'c') {
        return app_root;
    }
    if (is_fixed_drive_available(L'D')) {
        auto d_root = std::filesystem::path(L"D:\\ShuJi");
        std::filesystem::create_directories(d_root, ec);
        return d_root;
    }
    std::string local_app = get_env_utf8(L"LOCALAPPDATA");
    if (!local_app.empty()) {
        auto data_dir = std::filesystem::path(utf8_to_wide(local_app)) / L"ShuJi";
        std::filesystem::create_directories(data_dir, ec);
        return data_dir;
    }
    return app_root;
}

inline std::string workspace_only_hash10() {
    std::string raw = get_env_utf8(L"SHUJI_WORKSPACE_ONLY");
    if (raw.empty()) return {};
    for (char& c : raw) if (c == '/') c = '\\';
    while (raw.size() > 3 && raw.back() == '\\') raw.pop_back();
    std::string lo = to_lower_ascii(raw);
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char ch : lo) { h ^= ch; h *= 1099511628211ULL; }
    char buf[20];
    std::snprintf(buf, sizeof(buf), "%010llx", static_cast<unsigned long long>(h & 0xFFFFFFFFFFULL));
    return buf;
}

inline std::filesystem::path resolve_state_dir() {
    std::string ov = get_env_utf8(L"SHUJI_STATE_DIR_OVERRIDE");
    std::filesystem::path d;
    if (!ov.empty()) {
        d = std::filesystem::path(utf8_to_wide(ov));
    } else {
        std::string wsh = workspace_only_hash10();
        d = !wsh.empty()
            ? (resolve_dsh_root() / L".cache" / L"shuji-ws-state" / utf8_to_wide(wsh))
            : (resolve_dsh_root() / L"state");
    }
    std::error_code ec;
    std::filesystem::create_directories(d, ec);
    return d;
}

inline std::filesystem::path resolve_collab_board_path() {
    std::string ov = get_env_utf8(L"SHUJI_BOARD_PATH_OVERRIDE");
    if (!ov.empty()) {
        return std::filesystem::path(utf8_to_wide(ov));
    }
    return resolve_dsh_root() / L".cache" / L"collab-bus" / L"board.json";
}

inline std::filesystem::path resolve_cache_tmp_dir() {
    auto d = resolve_dsh_root() / L".cache" / L"tmp";
    std::error_code ec;
    std::filesystem::create_directories(d, ec);
    return d;
}

inline int64_t file_mtime_ns(const std::filesystem::path& p) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fad)) return 0;
    ULARGE_INTEGER u{};
    u.LowPart = fad.ftLastWriteTime.dwLowDateTime;
    u.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    return static_cast<int64_t>(u.QuadPart) * 100LL;
}

inline uint64_t file_size_bytes(const std::filesystem::path& p) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fad)) return 0;
    ULARGE_INTEGER u{};
    u.LowPart = fad.nFileSizeLow;
    u.HighPart = fad.nFileSizeHigh;
    return u.QuadPart;
}

inline bool write_text_file(const std::filesystem::path& path, const std::string& content) {
    std::error_code ec;
    std::filesystem::create_directories(path.parent_path(), ec);
    auto tmp = path;
    tmp += L"." + std::to_wstring(GetCurrentThreadId()) + L".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f) return false;
        f.write(content.data(), static_cast<std::streamsize>(content.size()));
        if (!f.good()) return false;
    }
    return MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
}

inline std::string read_text_file(const std::filesystem::path& path, size_t max_bytes = 2 * 1024 * 1024) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    f.seekg(0, std::ios::end);
    auto end_pos = f.tellg();
    if (end_pos <= 0) return {};
    auto sz = static_cast<size_t>(end_pos);
    if (sz > max_bytes) sz = max_bytes;
    f.seekg(0, std::ios::beg);
    std::string out(sz, '\0');
    if (sz > 0) f.read(out.data(), static_cast<std::streamsize>(sz));
    return out;
}

inline std::string read_tail_file(const std::filesystem::path& path, size_t max_bytes = 512 * 1024) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return {};
    f.seekg(0, std::ios::end);
    auto end_pos = f.tellg();
    if (end_pos <= 0) return {};
    auto total = static_cast<size_t>(end_pos);
    size_t start = (total > max_bytes) ? (total - max_bytes) : 0;
    size_t len = total - start;
    f.seekg(static_cast<std::streamoff>(start), std::ios::beg);
    std::string out(len, '\0');
    if (len > 0) f.read(out.data(), static_cast<std::streamsize>(len));
    if (start > 0) {
        size_t nl = out.find('\n');
        if (nl != std::string::npos) out.erase(0, nl + 1);
    }
    return out;
}

inline std::wstring resolve_git_exe() {
    static std::wstring cached;
    if (!cached.empty()) return cached;
    std::string local_app = get_env_utf8(L"LOCALAPPDATA");
    std::vector<std::wstring> cands;
    if (!local_app.empty()) {
        cands.push_back(utf8_to_wide(local_app) + L"\\MinGit\\cmd\\git.exe");
    }
    cands.push_back(L"C:\\Program Files\\Git\\cmd\\git.exe");
    cands.push_back(L"C:\\Program Files (x86)\\Git\\cmd\\git.exe");
    for (const auto& c : cands) {
        if (std::filesystem::exists(c)) {
            cached = c;
            return cached;
        }
    }
    cached = L"git.exe";
    return cached;
}

inline std::wstring quote_arg_w(const std::wstring& s) {
    return L"\"" + s + L"\"";
}

inline bool is_process_alive(DWORD pid) {
    if (pid == 0) return false;
    HANDLE hp = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hp) return false;
    DWORD exit_code = 0;
    bool alive = (GetExitCodeProcess(hp, &exit_code) != 0 && exit_code == STILL_ACTIVE);
    CloseHandle(hp);
    return alive;
}

inline int64_t parse_iso8601_to_epoch_ms(const std::string& iso) {
    if (iso.size() < 19) return 0;
    int Y = 0, M = 0, D = 0, h = 0, m = 0, s = 0;
    char sep = 'T';
    if (sscanf_s(iso.c_str(), "%4d-%2d-%2d%c%2d:%2d:%2d", &Y, &M, &D, &sep, 1u, &h, &m, &s) != 7) return 0;
    std::tm tm_utc{};
    tm_utc.tm_year = Y - 1900;
    tm_utc.tm_mon = M - 1;
    tm_utc.tm_mday = D;
    tm_utc.tm_hour = h;
    tm_utc.tm_min = m;
    tm_utc.tm_sec = s;
    std::time_t t = _mkgmtime(&tm_utc);
    if (t < 0) return 0;
    size_t tz_pos = iso.find_first_of("+-", 19);
    if (tz_pos != std::string::npos && tz_pos + 3 <= iso.size()) {
        int sign = (iso[tz_pos] == '+') ? 1 : -1;
        int tzh = 0, tzm = 0;
        sscanf_s(iso.c_str() + tz_pos + 1, "%2d:%2d", &tzh, &tzm);
        t -= sign * (tzh * 3600 + tzm * 60);
    }
    return static_cast<int64_t>(t) * 1000LL;
}

} // namespace shuji
