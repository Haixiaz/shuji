// Cleanroom Cross-Process WAL Sync Bus Implementation (<= 115L, UTF-8 LF)
#include "mandate_sync_bus.hpp"
#include "../common/win_str_fs.hpp"

namespace shuji::mandate {

MandateSyncBus::MandateSyncBus(std::string db_path) : db_(std::move(db_path)) {}
MandateSyncBus::~MandateSyncBus() { stop(); }

void MandateSyncBus::start(OnSnapshotCallback on_snapshot, HWND notify_hwnd, UINT notify_msg) {
    if (running_.load()) return;
    db_.ensure_schema_and_migrate();
    on_snapshot_ = std::move(on_snapshot);
    notify_hwnd_ = notify_hwnd;
    notify_msg_ = notify_msg;
    std::wstring ev_name = resolve_mandate_sync_event_name();
    sync_event_ = CreateEventW(nullptr, TRUE, FALSE, ev_name.c_str());
    wake_event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    running_.store(true);
    force_refresh_.store(true);
    worker_ = std::thread(&MandateSyncBus::worker_loop, this);
}

void MandateSyncBus::stop() {
    if (!running_.exchange(false)) return;
    if (wake_event_) SetEvent(wake_event_);
    if (worker_.joinable()) worker_.join();
    if (sync_event_) { CloseHandle(sync_event_); sync_event_ = nullptr; }
    if (wake_event_) { CloseHandle(wake_event_); wake_event_ = nullptr; }
}

void MandateSyncBus::set_active_mandate(const std::string& mandate_id) {
    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(mu_);
        if (active_mandate_id_ != mandate_id) {
            active_mandate_id_ = mandate_id;
            changed = true;
        }
    }
    if (changed) {
        force_refresh_.store(true);
        if (wake_event_) SetEvent(wake_event_);
    }
}

void MandateSyncBus::request_immediate_refresh() {
    force_refresh_.store(true);
    if (wake_event_) SetEvent(wake_event_);
}

MandateSnapshot MandateSyncBus::latest_snapshot() const {
    std::lock_guard<std::mutex> lk(mu_);
    return latest_;
}

void MandateSyncBus::dispatch_refresh() {
    int64_t rev = 0, dver = 0, upd_ms = 0;
    std::string writer;
    if (!db_.read_sync_clock(rev, dver, upd_ms, writer)) return;

    const bool forced = force_refresh_.exchange(false);
    if (!forced && rev == last_revision_.load() && dver == last_data_version_.load()) return;

    std::string active_id;
    { std::lock_guard<std::mutex> lk(mu_); active_id = active_mandate_id_; }

    MandateSnapshot snap;
    if (!db_.load_snapshot(snap, active_id)) return;
    last_revision_.store(snap.revision);
    last_data_version_.store(dver);

    {
        std::lock_guard<std::mutex> lk(mu_);
        latest_ = snap;
        if (active_mandate_id_.empty() && !snap.active_mandate_id.empty()) {
            active_mandate_id_ = snap.active_mandate_id;
        }
    }
    if (on_snapshot_) {
        MandateSnapshot copy = snap;
        on_snapshot_(std::move(copy));
    }
    if (notify_hwnd_ && IsWindow(notify_hwnd_)) {
        PostMessageW(notify_hwnd_, notify_msg_, static_cast<WPARAM>(snap.revision), 0);
    }
}

void MandateSyncBus::worker_loop() {
    dispatch_refresh();
    HANDLE handles[2] = { wake_event_, sync_event_ };
    int count = (wake_event_ && sync_event_) ? 2 : (wake_event_ ? 1 : 0);
    while (running_.load()) {
        DWORD timeout = foreground_.load() ? 350 : 2000;
        DWORD wait_res = count > 0
            ? WaitForMultipleObjects(static_cast<DWORD>(count), handles, FALSE, timeout)
            : (Sleep(timeout), WAIT_TIMEOUT);
        if (!running_.load()) break;
        int64_t prev_rev = last_revision_.load();
        int64_t prev_dv = last_data_version_.load();
        dispatch_refresh();
        if (wait_res == WAIT_OBJECT_0 + 1 && prev_rev == last_revision_.load() && prev_dv == last_data_version_.load()) {
            Sleep(25);
        }
    }
}

} // namespace shuji::mandate
