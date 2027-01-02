#pragma once
// Cleanroom Cross-Process WAL Sync Bus for ShuJi Star-Arc Orbit (<= 55L, UTF-8 LF)
#include "mandate_db.hpp"
#include <windows.h>
#include <atomic>
#include <functional>
#include <mutex>
#include <string>
#include <thread>

namespace shuji::mandate {

class MandateSyncBus {
public:
    using OnSnapshotCallback = std::function<void(MandateSnapshot&&)>;

    explicit MandateSyncBus(std::string db_path = "");
    ~MandateSyncBus();

    MandateDb& db() { return db_; }
    const MandateDb& db() const { return db_; }

    void start(OnSnapshotCallback on_snapshot, HWND notify_hwnd, UINT notify_msg);
    void stop();
    void set_active_mandate(const std::string& mandate_id);
    void request_immediate_refresh();
    void set_foreground(bool fg) { foreground_.store(fg); }
    MandateSnapshot latest_snapshot() const;

private:
    void worker_loop();
    void dispatch_refresh();

    MandateDb db_;
    OnSnapshotCallback on_snapshot_;
    HWND notify_hwnd_ = nullptr;
    UINT notify_msg_ = 0;
    HANDLE sync_event_ = nullptr;
    HANDLE wake_event_ = nullptr;
    std::atomic<bool> running_{ false };
    std::atomic<bool> foreground_{ true };
    std::atomic<bool> force_refresh_{ false };
    std::atomic<int64_t> last_revision_{ -1 };
    std::atomic<int64_t> last_data_version_{ -1 };
    std::thread worker_;
    mutable std::mutex mu_;
    std::string active_mandate_id_;
    MandateSnapshot latest_;
};

} // namespace shuji::mandate
