// Cleanroom Thin Bridge Wiring Orbital Ledger SyncBus into shuji-studio (<= 85L, UTF-8 LF)
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "studio_mandate_bridge.hpp"
#include "../studio/studio_app.hpp"

namespace shuji::studio_host {

void init_studio_mandate_state(StudioApp& app, const std::string& db_override) {
    app.mandate_bus = std::make_unique<mandate::MandateSyncBus>(
        mandate::resolve_mandate_db_path(db_override));
    app.mandate_bus->db().ensure_schema_and_migrate();
    app.mandate_view.init(app.mandate_bus.get());
    mandate::MandateSnapshot msnap;
    if (app.mandate_bus->db().load_snapshot(msnap)) {
        app.mandate_view.apply_snapshot(msnap);
    }
    app.chrome.set_mandate_bridge(&app.mandate_view, app.mandate_bus.get());
}

void start_studio_mandate_runtime(StudioApp& app) {
    if (!app.mandate_bus) return;
    app.mandate_bus->start([&app](mandate::MandateSnapshot&& s) {
        std::lock_guard<std::mutex> lk(app.mandate_snap_mu);
        app.pending_mandate_snap = std::move(s);
        app.has_pending_mandate_snap = true;
    }, app.hwnd, WM_SHUJI_MANDATE_SNAP);
}

void stop_studio_mandate_runtime(StudioApp& app) {
    if (app.mandate_bus) app.mandate_bus->stop();
}

bool handle_studio_mandate_msg(StudioApp* app, HWND hwnd, UINT msg, WPARAM /*wParam*/, LPARAM lParam, LRESULT& out_lr) {
    if (!app) return false;
    if (msg == WM_SHUJI_MANDATE_SNAP) {
        std::lock_guard<std::mutex> lk(app->mandate_snap_mu);
        if (app->has_pending_mandate_snap) {
            app->mandate_view.apply_snapshot(app->pending_mandate_snap);
            app->has_pending_mandate_snap = false;
        }
        out_lr = 0;
        return true;
    }
    if (app->state.view_mode == kViewOrbit) {
        const float scale = app->dpi / 96.0f;
        if (msg == WM_RBUTTONDOWN) {
            SetCapture(hwnd);
            if (app->chrome.handle_ultra_mouse_down(app->state, static_cast<float>(GET_X_LPARAM(lParam)) / scale,
                                                    static_cast<float>(GET_Y_LPARAM(lParam)) / scale,
                                                    app->gpu.dip_width(), app->gpu.dip_height(), true, false)) {
                mark_activity(app);
                out_lr = 0;
                return true;
            }
        } else if (msg == WM_RBUTTONUP) {
            if (GetCapture() == hwnd) ReleaseCapture();
            if (app->chrome.handle_ultra_mouse_up(app->state)) {
                mark_activity(app);
                out_lr = 0;
                return true;
            }
        }
    }
    return false;
}

} // namespace shuji::studio_host
#endif
