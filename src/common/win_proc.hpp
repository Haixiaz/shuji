#pragma once
// Headless Subprocess Execution (CREATE_NO_WINDOW, Zero Focus Steal, D-Drive Temp Lock)
#include "win_str_fs.hpp"
#include <utility>

namespace shuji {

struct ProcResult {
    int exit_code = -1;
    std::string stdout_str;
    bool timed_out = false;
};

inline std::wstring build_sanitized_env_block(
    bool set_worker_env,
    const std::vector<std::pair<std::wstring, std::wstring>>& extra_env = {})
{
    std::wstring tmp_w = resolve_cache_tmp_dir().wstring();
    std::vector<std::pair<std::wstring, std::wstring>> overrides = extra_env;
    overrides.emplace_back(L"TEMP", tmp_w);
    overrides.emplace_back(L"TMP", tmp_w);
    if (set_worker_env) {
        overrides.emplace_back(L"SHUJI_WORKER", L"1");
    }

    auto matches_override = [&](const std::wstring& entry) -> bool {
        size_t eq = entry.find(L'=');
        if (eq == std::wstring::npos || eq == 0) return false;
        std::wstring k = entry.substr(0, eq);
        for (const auto& [ok, _] : overrides) {
            if (_wcsicmp(k.c_str(), ok.c_str()) == 0) return true;
        }
        return false;
    };

    std::wstring env_block;
    LPWCH raw = GetEnvironmentStringsW();
    if (raw) {
        const wchar_t* cur = raw;
        while (*cur) {
            std::wstring entry(cur);
            if (!matches_override(entry)) {
                env_block.append(entry);
                env_block.push_back(L'\0');
            }
            cur += entry.size() + 1;
        }
        FreeEnvironmentStringsW(raw);
    }
    for (const auto& [k, v] : overrides) {
        env_block.append(k + L"=" + v);
        env_block.push_back(L'\0');
    }
    env_block.push_back(L'\0');
    return env_block;
}

inline ProcResult run_headless_process(
    const std::wstring& cmdline,
    const std::wstring& cwd = L"",
    DWORD timeout_ms = 15000,
    bool set_worker_env = false,
    const std::vector<std::pair<std::wstring, std::wstring>>& extra_env = {})
{
    ProcResult res;
    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) return res;
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hWrite;
    si.hStdError = hWrite;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    std::wstring env_block = build_sanitized_env_block(set_worker_env, extra_env);
    void* pEnv = env_block.empty() ? nullptr : env_block.data();

    PROCESS_INFORMATION pi{};
    std::wstring mut_cmd = cmdline;
    DWORD flags = CREATE_NO_WINDOW | (pEnv ? CREATE_UNICODE_ENVIRONMENT : 0);
    BOOL ok = CreateProcessW(
        nullptr, mut_cmd.data(), nullptr, nullptr, TRUE,
        flags, pEnv, cwd.empty() ? nullptr : cwd.c_str(), &si, &pi);
    CloseHandle(hWrite);

    if (!ok) {
        CloseHandle(hRead);
        return res;
    }

    char buf[4096];
    ULONGLONG start_tick = GetTickCount64();
    while (true) {
        DWORD avail = 0;
        if (PeekNamedPipe(hRead, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD got = 0;
            if (ReadFile(hRead, buf, sizeof(buf), &got, nullptr) && got > 0) {
                if (res.stdout_str.size() < 1024 * 1024)
                    res.stdout_str.append(buf, got);
            }
        } else {
            DWORD w = WaitForSingleObject(pi.hProcess, 15);
            if (w == WAIT_OBJECT_0) {
                DWORD got = 0;
                while (PeekNamedPipe(hRead, nullptr, 0, nullptr, &avail, nullptr) && avail > 0 &&
                       ReadFile(hRead, buf, sizeof(buf), &got, nullptr) && got > 0) {
                    if (res.stdout_str.size() < 1024 * 1024)
                        res.stdout_str.append(buf, got);
                }
                break;
            }
            if (GetTickCount64() - start_tick > timeout_ms) {
                TerminateProcess(pi.hProcess, 124);
                res.timed_out = true;
                break;
            }
        }
    }

    DWORD ec = 1;
    GetExitCodeProcess(pi.hProcess, &ec);
    res.exit_code = static_cast<int>(ec);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(hRead);
    return res;
}

inline ProcResult run_headless_process_stdin(
    const std::wstring& cmdline,
    const std::string& stdin_utf8,
    const std::wstring& cwd = L"",
    DWORD timeout_ms = 20000,
    bool set_worker_env = false,
    const std::vector<std::pair<std::wstring, std::wstring>>& extra_env = {})
{
    ProcResult res;
    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE hOutR = nullptr, hOutW = nullptr;
    HANDLE hInR = nullptr, hInW = nullptr;
    if (!CreatePipe(&hOutR, &hOutW, &sa, 0)) return res;
    if (!CreatePipe(&hInR, &hInW, &sa, 0)) { CloseHandle(hOutR); CloseHandle(hOutW); return res; }
    SetHandleInformation(hOutR, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(hInW, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = hOutW;
    si.hStdError = hOutW;
    si.hStdInput = hInR;

    std::wstring env_block = build_sanitized_env_block(set_worker_env, extra_env);
    void* pEnv = env_block.empty() ? nullptr : env_block.data();

    PROCESS_INFORMATION pi{};
    std::wstring mut_cmd = cmdline;
    DWORD flags = CREATE_NO_WINDOW | (pEnv ? CREATE_UNICODE_ENVIRONMENT : 0);
    BOOL ok = CreateProcessW(nullptr, mut_cmd.data(), nullptr, nullptr, TRUE,
        flags, pEnv, cwd.empty() ? nullptr : cwd.c_str(), &si, &pi);
    CloseHandle(hOutW);
    CloseHandle(hInR);

    if (!ok) {
        CloseHandle(hOutR);
        CloseHandle(hInW);
        return res;
    }

    if (!stdin_utf8.empty()) {
        size_t off = 0;
        while (off < stdin_utf8.size()) {
            DWORD written = 0;
            if (!WriteFile(hInW, stdin_utf8.data() + off,
                    static_cast<DWORD>(std::min<size_t>(stdin_utf8.size() - off, 32768)), &written, nullptr)) break;
            off += written;
        }
    }
    CloseHandle(hInW);

    char buf[4096];
    ULONGLONG start_tick = GetTickCount64();
    while (true) {
        DWORD avail = 0;
        if (PeekNamedPipe(hOutR, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD got = 0;
            if (ReadFile(hOutR, buf, sizeof(buf), &got, nullptr) && got > 0) {
                if (res.stdout_str.size() < 1024 * 1024)
                    res.stdout_str.append(buf, got);
            }
        } else {
            DWORD w = WaitForSingleObject(pi.hProcess, 15);
            if (w == WAIT_OBJECT_0) {
                DWORD got = 0;
                while (PeekNamedPipe(hOutR, nullptr, 0, nullptr, &avail, nullptr) && avail > 0 &&
                       ReadFile(hOutR, buf, sizeof(buf), &got, nullptr) && got > 0) {
                    if (res.stdout_str.size() < 1024 * 1024)
                        res.stdout_str.append(buf, got);
                }
                break;
            }
            if (GetTickCount64() - start_tick > timeout_ms) {
                TerminateProcess(pi.hProcess, 124);
                res.timed_out = true;
                break;
            }
        }
    }

    DWORD ec = 1;
    GetExitCodeProcess(pi.hProcess, &ec);
    res.exit_code = static_cast<int>(ec);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    CloseHandle(hOutR);
    return res;
}

inline DWORD spawn_detached_process_stdin(
    const std::wstring& cmdline,
    const std::string& stdin_utf8,
    const std::wstring& cwd = L"",
    bool set_worker_env = false,
    const std::vector<std::pair<std::wstring, std::wstring>>& extra_env = {})
{
    SECURITY_ATTRIBUTES sa{ sizeof(sa), nullptr, TRUE };
    HANDLE hInR = nullptr, hInW = nullptr;
    if (!CreatePipe(&hInR, &hInW, &sa, 0)) return 0;
    SetHandleInformation(hInW, HANDLE_FLAG_INHERIT, 0);

    HANDLE hNull = CreateFileW(L"NUL", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                               &sa, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = hInR;
    si.hStdOutput = hNull ? hNull : GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = hNull ? hNull : GetStdHandle(STD_ERROR_HANDLE);

    std::wstring env_block = build_sanitized_env_block(set_worker_env, extra_env);
    void* pEnv = env_block.empty() ? nullptr : env_block.data();

    PROCESS_INFORMATION pi{};
    std::wstring mut_cmd = cmdline;
    DWORD flags = CREATE_NO_WINDOW | DETACHED_PROCESS | (pEnv ? CREATE_UNICODE_ENVIRONMENT : 0);
    BOOL ok = CreateProcessW(nullptr, mut_cmd.data(), nullptr, nullptr, TRUE,
        flags, pEnv, cwd.empty() ? nullptr : cwd.c_str(), &si, &pi);
    CloseHandle(hInR);
    if (hNull && hNull != INVALID_HANDLE_VALUE) CloseHandle(hNull);

    if (!ok) {
        CloseHandle(hInW);
        return 0;
    }

    if (!stdin_utf8.empty()) {
        size_t off = 0;
        while (off < stdin_utf8.size()) {
            DWORD written = 0;
            if (!WriteFile(hInW, stdin_utf8.data() + off,
                    static_cast<DWORD>(std::min<size_t>(stdin_utf8.size() - off, 32768)), &written, nullptr)) break;
            off += written;
        }
    }
    CloseHandle(hInW);
    DWORD pid = pi.dwProcessId;
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return pid;
}

// Headless daemon supervisor for shuji-tide.exe singleton companion bar (skipped in sandboxed test overrides)
inline void ensure_tide_companion_alive() {
    if (get_env_utf8(L"SHUJI_NO_TIDE") == "1") return;
    if (!get_env_utf8(L"SHUJI_STATE_DIR_OVERRIDE").empty() || !get_env_utf8(L"SHUJI_PIPE_NAME_OVERRIDE").empty()) return;
    HANDLE hm = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\ShuJiTideCompanionV1");
    if (hm) {
        CloseHandle(hm);
        return;
    }
    if (FindWindowW(L"ShuJiTideBarV1", nullptr)) return;

    wchar_t exe_path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    auto bin_dir = std::filesystem::path(exe_path).parent_path();
    auto tide_exe = bin_dir / L"shuji-tide.exe";
    if (!std::filesystem::exists(tide_exe)) return;

    std::wstring cmd = L"\"" + tide_exe.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWNOACTIVATE;
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                       DETACHED_PROCESS, nullptr, bin_dir.c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

} // namespace shuji
