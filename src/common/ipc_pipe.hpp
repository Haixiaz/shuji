#pragma once
// Fast (<2ms) Length-Prefixed JSON-RPC over Windows Named Pipe \\.\pipe\shuji_v1
#include <windows.h>
#include <atomic>
#include <cstdint>
#include <functional>
#include <string>
#include <thread>
#include "json.hpp"

namespace shuji {

inline constexpr const wchar_t* kShujiPipeName = L"\\\\.\\pipe\\shuji_v1";

inline std::wstring resolve_shuji_pipe_name() {
    DWORD len = GetEnvironmentVariableW(L"SHUJI_PIPE_NAME_OVERRIDE", nullptr, 0);
    if (len > 1) {
        std::wstring buf(len, L'\0');
        DWORD got = GetEnvironmentVariableW(L"SHUJI_PIPE_NAME_OVERRIDE", buf.data(), len);
        if (got > 0) {
            buf.resize(got);
            return buf;
        }
    }
    return kShujiPipeName;
}

inline bool pipe_read_exact(HANDLE h, void* dst, size_t len) {
    uint8_t* p = static_cast<uint8_t*>(dst);
    size_t got_total = 0;
    while (got_total < len) {
        DWORD got = 0;
        if (!ReadFile(h, p + got_total, static_cast<DWORD>(len - got_total), &got, nullptr) || got == 0)
            return false;
        got_total += got;
    }
    return true;
}

inline bool pipe_write_exact(HANDLE h, const void* src, size_t len) {
    const uint8_t* p = static_cast<const uint8_t*>(src);
    size_t sent_total = 0;
    while (sent_total < len) {
        DWORD sent = 0;
        if (!WriteFile(h, p + sent_total, static_cast<DWORD>(len - sent_total), &sent, nullptr) || sent == 0)
            return false;
        sent_total += sent;
    }
    return true;
}

inline bool pipe_send_json(HANDLE h, const Json& msg) {
    std::string payload = msg.dump();
    uint32_t sz = static_cast<uint32_t>(payload.size());
    if (!pipe_write_exact(h, &sz, sizeof(sz))) return false;
    if (sz > 0 && !pipe_write_exact(h, payload.data(), sz)) return false;
    FlushFileBuffers(h);
    return true;
}

inline bool pipe_recv_json(HANDLE h, Json& out) {
    uint32_t sz = 0;
    if (!pipe_read_exact(h, &sz, sizeof(sz))) return false;
    if (sz > 16 * 1024 * 1024) return false;
    std::string payload(sz, '\0');
    if (sz > 0 && !pipe_read_exact(h, payload.data(), sz)) return false;
    return Json::parse(payload, out);
}

inline bool pipe_rpc_call(const std::string& method, const Json& params, Json& response_out, DWORD wait_ms = 2500) {
    const std::wstring pipe_name = resolve_shuji_pipe_name();
    for (int attempt = 0; attempt < 2; ++attempt) {
        HANDLE h = CreateFileW(pipe_name.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_PIPE_BUSY) {
                WaitNamedPipeW(pipe_name.c_str(), wait_ms);
                continue;
            }
            return false;
        }
        DWORD mode = PIPE_READMODE_BYTE;
        SetNamedPipeHandleState(h, &mode, nullptr, nullptr);
        Json req = Json::object();
        req["method"] = method;
        req["params"] = params;
        bool ok = pipe_send_json(h, req) && pipe_recv_json(h, response_out);
        CloseHandle(h);
        return ok;
    }
    return false;
}

class NamedPipeRpcServer {
public:
    using Handler = std::function<Json(const std::string& method, const Json& params)>;

    NamedPipeRpcServer(Handler handler) : handler_(std::move(handler)), pipe_name_(resolve_shuji_pipe_name()) {}

    void stop() {
        running_.store(false);
        // Poke listening pipe so ConnectNamedPipe unblocks cleanly
        HANDLE h = CreateFileW(pipe_name_.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    }

    void run_blocking() {
        running_.store(true);
        while (running_.load()) {
            HANDLE hPipe = CreateNamedPipeW(
                pipe_name_.c_str(),
                PIPE_ACCESS_DUPLEX,
                PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT,
                PIPE_UNLIMITED_INSTANCES,
                65536, 65536, 0, nullptr);
            if (hPipe == INVALID_HANDLE_VALUE) {
                Sleep(50);
                continue;
            }
            BOOL connected = ConnectNamedPipe(hPipe, nullptr) ? TRUE : (GetLastError() == ERROR_PIPE_CONNECTED);
            if (!connected || !running_.load()) {
                CloseHandle(hPipe);
                continue;
            }
            std::thread([this, hPipe]() {
                Json req;
                if (pipe_recv_json(hPipe, req)) {
                    std::string method = req.get_str("method");
                    Json params = req.at_or_null("params");
                    Json resp;
                    try {
                        resp = handler_(method, params);
                    } catch (const std::exception& e) {
                        resp = Json::object();
                        resp["ok"] = false;
                        resp["error"] = e.what();
                    }
                    pipe_send_json(hPipe, resp);
                }
                DisconnectNamedPipe(hPipe);
                CloseHandle(hPipe);
            }).detach();
        }
    }

private:
    Handler handler_;
    std::wstring pipe_name_;
    std::atomic<bool> running_{ false };
};

} // namespace shuji
