#pragma once
// Pure Windows Native ConPTY (CreatePseudoConsole) Real-Time CLI Output Stream Slice for ShuJi v1.1.0
#include "win_proc.hpp"
#include "win_crypto.hpp"
#include "json.hpp"
#include <deque>
#include <mutex>
#include <thread>

namespace shuji {

struct ConPtySessionRecord {
    std::string stream_id;
    std::string seat_id;
    std::string label;
    std::string cmdline;
    bool running = false;
    bool killed = false;
    int exit_code = -1;
    int64_t started_ms = 0;
    int64_t updated_ms = 0;
    HANDLE h_proc = nullptr;
    HANDLE h_pty_in_w = nullptr;
    std::deque<std::string> lines;
};

inline std::string strip_vt_ansi(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    for (size_t i = 0; i < raw.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(raw[i]);
        if (c == 0x1B) {
            if (i + 1 < raw.size() && raw[i + 1] == '[') {
                i += 2;
                while (i < raw.size() && !(raw[i] >= '@' && raw[i] <= '~')) ++i;
                continue;
            }
            if (i + 1 < raw.size() && raw[i + 1] == ']') {
                i += 2;
                while (i < raw.size()) {
                    if (raw[i] == 0x07) break;
                    if (raw[i] == 0x1B && i + 1 < raw.size() && raw[i + 1] == '\\') { ++i; break; }
                    ++i;
                }
                continue;
            }
            continue;
        }
        if (c == '\r') continue;
        if (c >= 0x20 || c == '\n' || c == '\t' || c >= 0x80) out.push_back(static_cast<char>(c));
    }
    return out;
}

class ConPtyHub {
public:
    static ConPtyHub& instance() {
        static ConPtyHub hub;
        return hub;
    }

    std::string begin_session(const std::string& seat_id, const std::string& label,
                              const std::string& cmd_utf8, const std::string& forced_sid = "") {
        std::lock_guard<std::mutex> lk(mu_);
        std::string id = forced_sid.empty() ? ("pty_" + generate_uuid_v4().substr(0, 8)) : forced_sid;
        for (auto& s : sessions_) {
            if (s.stream_id == id) {
                s.running = true;
                s.updated_ms = now_epoch_ms();
                return id;
            }
        }
        ConPtySessionRecord rec;
        rec.stream_id = id;
        rec.seat_id = seat_id;
        rec.label = label;
        rec.cmdline = cmd_utf8;
        rec.running = true;
        rec.started_ms = now_epoch_ms();
        rec.updated_ms = rec.started_ms;
        sessions_.push_back(std::move(rec));
        while (sessions_.size() > 16) sessions_.pop_front();
        return id;
    }

    void bind_live_handles(const std::string& stream_id, HANDLE h_proc, HANDLE h_in_w) {
        std::lock_guard<std::mutex> lk(mu_);
        for (auto& s : sessions_) {
            if (s.stream_id == stream_id) {
                s.h_proc = h_proc;
                s.h_pty_in_w = h_in_w;
                if (s.killed && h_proc) TerminateProcess(h_proc, 137);
                break;
            }
        }
    }

    void clear_live_handles(const std::string& stream_id) {
        std::lock_guard<std::mutex> lk(mu_);
        for (auto& s : sessions_) {
            if (s.stream_id == stream_id) {
                s.h_proc = nullptr;
                s.h_pty_in_w = nullptr;
                break;
            }
        }
    }

    Json kill_session(const std::string& stream_id) {
        Json out = Json::object();
        out["stream_id"] = stream_id;
        std::lock_guard<std::mutex> lk(mu_);
        for (auto& s : sessions_) {
            if (s.stream_id != stream_id) continue;
            s.killed = true;
            if (s.h_proc) {
                BOOL ok = TerminateProcess(s.h_proc, 137);
                s.updated_ms = now_epoch_ms();
                s.lines.push_back("[ConPTY] 已由总监手工终止 (exit=137)");
                out["ok"] = (ok != 0);
                out["terminated"] = (ok != 0);
                return out;
            }
            out["ok"] = !s.running;
            out["terminated"] = false;
            out["already_finished"] = !s.running;
            return out;
        }
        out["ok"] = false;
        out["error"] = "CONPTY_SESSION_NOT_FOUND";
        return out;
    }

    Json send_input(const std::string& stream_id, const std::string& input_line) {
        Json out = Json::object();
        out["stream_id"] = stream_id;
        std::lock_guard<std::mutex> lk(mu_);
        for (auto& s : sessions_) {
            if (s.stream_id != stream_id) continue;
            if (!s.running || !s.h_pty_in_w) {
                out["ok"] = false;
                out["error"] = "CONPTY_NOT_RUNNING";
                return out;
            }
            std::string wire = input_line;
            if (wire.empty() || wire.back() != '\n') wire += "\r\n";
            DWORD written = 0;
            BOOL ok = WriteFile(s.h_pty_in_w, wire.data(), static_cast<DWORD>(wire.size()), &written, nullptr);
            s.updated_ms = now_epoch_ms();
            out["ok"] = (ok != 0);
            out["bytes_written"] = static_cast<int>(written);
            return out;
        }
        out["ok"] = false;
        out["error"] = "CONPTY_SESSION_NOT_FOUND";
        return out;
    }

    void append_chunk(const std::string& stream_id, const std::string& chunk_clean) {
        if (chunk_clean.empty()) return;
        std::lock_guard<std::mutex> lk(mu_);
        for (auto& s : sessions_) {
            if (s.stream_id != stream_id) continue;
            s.updated_ms = now_epoch_ms();
            size_t pos = 0;
            while (pos < chunk_clean.size()) {
                size_t nl = chunk_clean.find('\n', pos);
                std::string piece = (nl == std::string::npos)
                    ? chunk_clean.substr(pos)
                    : chunk_clean.substr(pos, nl - pos);
                if (!piece.empty()) {
                    s.lines.push_back(piece);
                    while (s.lines.size() > 160) s.lines.pop_front();
                }
                if (nl == std::string::npos) break;
                pos = nl + 1;
            }
            break;
        }
    }

    void finish_session(const std::string& stream_id, int exit_code) {
        std::lock_guard<std::mutex> lk(mu_);
        for (auto& s : sessions_) {
            if (s.stream_id == stream_id) {
                s.running = false;
                s.exit_code = exit_code;
                s.updated_ms = now_epoch_ms();
                break;
            }
        }
    }

    Json snapshot_json(int max_sessions = 8, int max_lines_per_session = 40) {
        std::lock_guard<std::mutex> lk(mu_);
        Json arr = Json::array();
        int count = 0;
        for (auto it = sessions_.rbegin(); it != sessions_.rend() && count < max_sessions; ++it, ++count) {
            Json item = Json::object();
            item["stream_id"] = it->stream_id;
            item["seat_id"] = it->seat_id;
            item["label"] = it->label;
            item["cmdline"] = it->cmdline;
            item["running"] = it->running;
            item["exit_code"] = it->exit_code;
            item["started_ms"] = it->started_ms;
            item["updated_ms"] = it->updated_ms;
            Json lns = Json::array();
            size_t start = (it->lines.size() > static_cast<size_t>(max_lines_per_session))
                ? (it->lines.size() - static_cast<size_t>(max_lines_per_session)) : 0;
            for (size_t i = start; i < it->lines.size(); ++i) lns.push_back(it->lines[i]);
            item["lines"] = std::move(lns);
            arr.push_back(std::move(item));
        }
        return arr;
    }

    ProcResult run_conpty_sync(
        const std::string& seat_id,
        const std::string& label,
        const std::wstring& cmdline,
        const std::wstring& cwd = L"",
        DWORD timeout_ms = 30000,
        bool set_worker_env = true,
        const std::string& stdin_utf8 = "",
        std::string* out_stream_id = nullptr,
        const std::string& forced_sid = "")
    {
        ProcResult res;
        std::string sid = begin_session(seat_id, label, wide_to_utf8(cmdline), forced_sid);
        if (out_stream_id) *out_stream_id = sid;

        HANDLE hPtyInR = nullptr, hPtyInW = nullptr;
        HANDLE hPtyOutR = nullptr, hPtyOutW = nullptr;
        if (!CreatePipe(&hPtyInR, &hPtyInW, nullptr, 0)) { finish_session(sid, -1); return res; }
        if (!CreatePipe(&hPtyOutR, &hPtyOutW, nullptr, 0)) {
            CloseHandle(hPtyInR); CloseHandle(hPtyInW); finish_session(sid, -1); return res;
        }

        HPCON hPC = nullptr;
        COORD sz{ 120, 32 };
        HRESULT hr = CreatePseudoConsole(sz, hPtyInR, hPtyOutW, 0, &hPC);
        CloseHandle(hPtyInR);
        CloseHandle(hPtyOutW);
        if (FAILED(hr) || !hPC) {
            CloseHandle(hPtyInW); CloseHandle(hPtyOutR);
            res = run_headless_process_stdin(cmdline, stdin_utf8, cwd, timeout_ms, set_worker_env);
            append_chunk(sid, strip_vt_ansi(res.stdout_str));
            finish_session(sid, res.exit_code);
            return res;
        }

        SIZE_T attr_sz = 0;
        InitializeProcThreadAttributeList(nullptr, 1, 0, &attr_sz);
        std::vector<uint8_t> attr_buf(attr_sz);
        auto pAttr = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attr_buf.data());
        InitializeProcThreadAttributeList(pAttr, 1, 0, &attr_sz);
        UpdateProcThreadAttribute(pAttr, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, hPC, sizeof(HPCON), nullptr, nullptr);

        STARTUPINFOEXW siex{};
        siex.StartupInfo.cb = sizeof(STARTUPINFOEXW);
        // CRITICAL Win32 ConPTY rule when parent daemon was spawned with stdio='ignore' (\\.\NUL handles):
        // Explicitly set STARTF_USESTDHANDLES with nullptr handles so CreateProcessInternalW binds child
        // stdio to HPCON instead of inheriting parent PEB's \\.\NUL StandardOutput!
        siex.StartupInfo.dwFlags = STARTF_USESHOWWINDOW | STARTF_USESTDHANDLES;
        siex.StartupInfo.wShowWindow = SW_HIDE;
        siex.StartupInfo.hStdInput = nullptr;
        siex.StartupInfo.hStdOutput = nullptr;
        siex.StartupInfo.hStdError = nullptr;
        siex.lpAttributeList = pAttr;

        std::wstring env_block = build_sanitized_env_block(set_worker_env);
        PROCESS_INFORMATION pi{};
        std::wstring mut_cmd = cmdline;
        BOOL ok = CreateProcessW(
            nullptr, mut_cmd.data(), nullptr, nullptr, FALSE,
            EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT,
            env_block.data(), cwd.empty() ? nullptr : cwd.c_str(),
            &siex.StartupInfo, &pi);

        DeleteProcThreadAttributeList(pAttr);
        if (!ok) {
            ClosePseudoConsole(hPC);
            CloseHandle(hPtyInW);
            CloseHandle(hPtyOutR);
            finish_session(sid, -1);
            return res;
        }
        bind_live_handles(sid, pi.hProcess, hPtyInW);

        if (!stdin_utf8.empty()) {
            DWORD written = 0;
            WriteFile(hPtyInW, stdin_utf8.data(), static_cast<DWORD>(stdin_utf8.size()), &written, nullptr);
        }

        // Dedicated pipe reader thread (official Win32 ConPTY pattern): prevents >4KB pipe buffer
        // deadlock during ClosePseudoConsole() AND captures fast <5ms child output without loss.
        std::mutex out_mu;
        std::thread reader([&]() {
            char buf[4096];
            DWORD got = 0;
            while (ReadFile(hPtyOutR, buf, sizeof(buf), &got, nullptr) && got > 0) {
                std::string clean = strip_vt_ansi(std::string(buf, got));
                if (!clean.empty()) {
                    {
                        std::lock_guard<std::mutex> lk(out_mu);
                        if (res.stdout_str.size() < 1024 * 1024) res.stdout_str.append(clean);
                    }
                    append_chunk(sid, clean);
                }
            }
        });

        DWORD wait_rc = WaitForSingleObject(pi.hProcess, timeout_ms);
        if (wait_rc == WAIT_TIMEOUT) {
            TerminateProcess(pi.hProcess, 124);
            res.timed_out = true;
            WaitForSingleObject(pi.hProcess, 2000);
        }

        DWORD ec = 1;
        GetExitCodeProcess(pi.hProcess, &ec);
        res.exit_code = static_cast<int>(ec);

        // Allow conhost.exe's asynchronous ~60Hz VT render thread to flush fast (<5ms) child writes
        // before tearing down the pseudo-console, and call ClosePseudoConsole() BEFORE closing hPtyInW
        // so conhost performs a clean final-frame flush instead of aborting on broken input pipe.
        if (!res.timed_out) {
            Sleep(80);
        }
        if (hPC) {
            ClosePseudoConsole(hPC);
            hPC = nullptr;
        }
        if (reader.joinable()) reader.join();
        clear_live_handles(sid);
        CloseHandle(hPtyInW);

        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        CloseHandle(hPtyOutR);
        finish_session(sid, res.exit_code);
        return res;
    }

    std::string spawn_conpty_async(
        const std::string& seat_id,
        const std::string& label,
        const std::wstring& cmdline,
        const std::wstring& cwd = L"",
        DWORD timeout_ms = 180000,
        bool set_worker_env = true,
        const std::string& stdin_utf8 = "")
    {
        std::string pre_id = begin_session(seat_id, label, wide_to_utf8(cmdline));
        std::thread([=, this]() {
            run_conpty_sync(seat_id, label, cmdline, cwd, timeout_ms, set_worker_env, stdin_utf8, nullptr, pre_id);
        }).detach();
        return pre_id;
    }

private:
    std::mutex mu_;
    std::deque<ConPtySessionRecord> sessions_;
};

} // namespace shuji
