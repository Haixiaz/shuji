#pragma once
// Cross-process atomic file lock for collab-bus/board.json.lock (ShuJi v1.1.0, )
// Prevents concurrent write clobbering between C++ shujid.exe and Node collab-core/bus.mjs.
#include <winsock2.h>
#include <windows.h>
#include <filesystem>
#include <string>
#include "../common/win_util.hpp"

namespace shuji {

class BoardFileLock {
public:
    explicit BoardFileLock(const std::filesystem::path& board_path, int timeout_ms = 3500)
        : lock_path_(board_path.wstring() + L".lock")
    {
        acquire(timeout_ms);
    }

    ~BoardFileLock() {
        release();
    }

    BoardFileLock(const BoardFileLock&) = delete;
    BoardFileLock& operator=(const BoardFileLock&) = delete;

    bool locked() const { return acquired_; }

    void release() {
        if (!acquired_) return;
        std::error_code ec;
        std::filesystem::remove(lock_path_, ec);
        acquired_ = false;
    }

private:
    static bool is_stale_lock(const std::filesystem::path& lp) {
        WIN32_FILE_ATTRIBUTE_DATA fad{};
        if (!GetFileAttributesExW(lp.c_str(), GetFileExInfoStandard, &fad)) return false;
        ULARGE_INTEGER ft{};
        ft.LowPart = fad.ftLastWriteTime.dwLowDateTime;
        ft.HighPart = fad.ftLastWriteTime.dwHighDateTime;
        FILETIME now_ft{};
        GetSystemTimeAsFileTime(&now_ft);
        ULARGE_INTEGER now_u{};
        now_u.LowPart = now_ft.dwLowDateTime;
        now_u.HighPart = now_ft.dwHighDateTime;
        // Stale if older than 12 seconds (12 * 10,000,000 * 100ns ticks)
        if (now_u.QuadPart > ft.QuadPart && (now_u.QuadPart - ft.QuadPart) > 120000000ULL) {
            return true;
        }
        return false;
    }

    void acquire(int timeout_ms) {
        std::error_code ec;
        std::filesystem::create_directories(lock_path_.parent_path(), ec);
        const ULONGLONG deadline = GetTickCount64() + static_cast<ULONGLONG>(timeout_ms > 0 ? timeout_ms : 1000);
        while (true) {
            HANDLE h = CreateFileW(
                lock_path_.c_str(),
                GENERIC_WRITE,
                0,
                nullptr,
                CREATE_NEW,
                FILE_ATTRIBUTE_NORMAL,
                nullptr);
            if (h != INVALID_HANDLE_VALUE) {
                std::string stamp = "{\"pid\":" + std::to_string(GetCurrentProcessId()) +
                                    ",\"owner\":\"shujid\",\"ts\":\"" + now_iso8601() + "\"}\n";
                DWORD written = 0;
                WriteFile(h, stamp.data(), static_cast<DWORD>(stamp.size()), &written, nullptr);
                CloseHandle(h);
                acquired_ = true;
                return;
            }
            DWORD err = GetLastError();
            if (err != ERROR_FILE_EXISTS && err != ERROR_ALREADY_EXISTS && err != ERROR_SHARING_VIOLATION) {
                return;
            }
            if (is_stale_lock(lock_path_)) {
                std::filesystem::remove(lock_path_, ec);
                continue;
            }
            if (GetTickCount64() >= deadline) return;
            Sleep(25);
        }
    }

    std::filesystem::path lock_path_;
    bool acquired_ = false;
};

} // namespace shuji
