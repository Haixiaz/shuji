// ShuJi v1.3.0 — Native Windows Bottom-Right System Notification Toast & Click-to-Jump Room Callback
#include "studio_app.hpp"

namespace shuji::studio_host {

bool show_blocker_balloon_toast(
    StudioApp* app, const std::string& room_id,
    const std::string& title, const std::string& summary)
{
    if (!app || !app->hwnd) return false;
    if (!app->tray_added) add_tray_icon(app);
    if (!app->tray_added) return false;

    app->state.ov.v14.last_toast_room_id = room_id;

    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = app->hwnd;
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_INFO;
    nid.dwInfoFlags = NIIF_WARNING | NIIF_LARGE_ICON;
    nid.hBalloonIcon = app->tray_hicon;

    std::wstring wtitle = L"枢机阻碍提醒 · " + utf8_to_wide(title.empty() ? room_id : title);
    std::wstring wbody = utf8_to_wide(summary.empty() ? "讨论室触发硬熔断或重大阻碍，点击立即前往裁决。" : summary);
    wcsncpy_s(nid.szInfoTitle, wtitle.c_str(), _TRUNCATE);
    wcsncpy_s(nid.szInfo, wbody.c_str(), _TRUNCATE);

    return Shell_NotifyIconW(NIM_MODIFY, &nid) != FALSE;
}

void check_and_fire_blocker_toasts(StudioApp* app) {
    if (!app || !app->hwnd) return;
    for (const auto& al : app->state.ov.v14.blocker_alerts) {
        if (al.alert_id.empty()) continue;
        if (app->state.ov.v14.notified_blocker_ids.count(al.alert_id)) continue;
        app->state.ov.v14.notified_blocker_ids.insert(al.alert_id);
        show_blocker_balloon_toast(app, al.room_id, al.title, al.summary);
    }
}

void handle_blocker_balloon_click(StudioApp* app) {
    if (!app || !app->hwnd) return;
    restore_from_tray(app, false);
    std::string rid = app->state.ov.v14.last_toast_room_id;
    if (rid.empty()) {
        for (const auto& r : app->state.ov.v14.collab_rooms) {
            if (r.status == "BLOCKED_ALERT") { rid = r.room_id; break; }
        }
    }
    if (!rid.empty()) {
        app->chrome.jump_to_collab_room(app->state, rid);
    }
    mark_activity(app);
}

int run_blocker_toast_selftest(StudioApp& app, const std::wstring& receipt_path) {
    const std::string test_rid = "CR-toast-selftest";
    const std::string test_title = "T3 阻碍弹窗实测讨论室";
    const std::string test_sum = "已满 4 轮 AI 协商未对齐，点击跳转裁决";

    CollabRoomUiItem demo_room;
    demo_room.room_id = test_rid;
    demo_room.room_kind = "temp_discuss";
    demo_room.title = test_title;
    demo_room.status = "BLOCKED_ALERT";
    demo_room.auto_turn_count = 4;
    demo_room.max_auto_turns = 4;
    demo_room.blocker_summary = test_sum;
    app.state.ov.v14.collab_rooms.push_back(demo_room);

    add_tray_icon(&app);
    bool toast_ok = show_blocker_balloon_toast(&app, test_rid, test_title, test_sum);

    // Simulate NIN_BALLOONUSERCLICK callback dispatch into StudioWndProc
    StudioWndProc(app.hwnd, WM_SHUJI_TRAY, static_cast<WPARAM>(kTrayIconId), static_cast<LPARAM>(NIN_BALLOONUSERCLICK));

    bool jumped_section = (app.state.ov.v14.left_section == 1);
    bool jumped_room = (app.state.ov.v14.active_room_id == test_rid);
    bool focused_composer = (app.state.focus == StudioState::FocusTarget::Composer);

    Json out = Json::object();
    out["ok"] = (toast_ok && jumped_section && jumped_room && focused_composer);
    out["tray_added"] = app.tray_added;
    out["nif_info_sent"] = toast_ok;
    out["click_callback_jumped_section"] = jumped_section;
    out["click_callback_active_room_id"] = app.state.ov.v14.active_room_id;
    out["click_callback_focused_composer"] = focused_composer;
    out["left_section"] = app.state.ov.v14.left_section;
    out["view_mode"] = app.state.view_mode;

    if (!receipt_path.empty()) {
        write_text_file(std::filesystem::path(receipt_path), out.dump() + "\n");
    }
    remove_tray_icon(&app);
    return out.get_bool("ok") ? 0 : 2;
}

} // namespace shuji::studio_host
