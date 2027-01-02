// 枢机原生 Windows 托盘系统通知弹窗与阻碍房间一键跳转回调
#include "studio_app.hpp"
#include <cwchar>

namespace shuji::studio_host {

namespace {

bool build_blocker_balloon_nid(
    StudioApp* app, const std::string& room_id,
    const std::string& title, const std::string& summary,
    NOTIFYICONDATAW& out_nid, std::wstring& out_wtitle, std::wstring& out_wbody)
{
    if (!app || !app->hwnd) return false;
    out_nid = NOTIFYICONDATAW{};
    out_nid.cbSize = sizeof(out_nid);
    out_nid.hWnd = app->hwnd;
    out_nid.uID = kTrayIconId;
    out_nid.uFlags = NIF_INFO;
    out_nid.dwInfoFlags = NIIF_WARNING | NIIF_LARGE_ICON;
    out_nid.hBalloonIcon = app->tray_hicon;

    out_wtitle = L"枢机阻碍提醒 · " + utf8_to_wide(title.empty() ? room_id : title);
    out_wbody = utf8_to_wide(summary.empty() ? "讨论室触发硬熔断或重大阻碍，点击立即前往裁决。" : summary);
    wcsncpy_s(out_nid.szInfoTitle, out_wtitle.c_str(), _TRUNCATE);
    wcsncpy_s(out_nid.szInfo, out_wbody.c_str(), _TRUNCATE);
    return true;
}

} // namespace

bool show_blocker_balloon_toast(
    StudioApp* app, const std::string& room_id,
    const std::string& title, const std::string& summary)
{
    if (!app || !app->hwnd) return false;
    if (!app->tray_added) add_tray_icon(app);
    if (!app->tray_added) return false;

    app->state.ov.collab.last_toast_room_id = room_id;
    NOTIFYICONDATAW nid{};
    std::wstring wt, wb;
    if (!build_blocker_balloon_nid(app, room_id, title, summary, nid, wt, wb)) return false;
    return Shell_NotifyIconW(NIM_MODIFY, &nid) != FALSE;
}

void check_and_fire_blocker_toasts(StudioApp* app) {
    if (!app || !app->hwnd) return;
    for (const auto& al : app->state.ov.collab.blocker_alerts) {
        if (al.alert_id.empty()) continue;
        if (app->state.ov.collab.notified_blocker_ids.count(al.alert_id)) continue;
        app->state.ov.collab.notified_blocker_ids.insert(al.alert_id);
        show_blocker_balloon_toast(app, al.room_id, al.title, al.summary);
    }
}

void handle_blocker_balloon_click(StudioApp* app) {
    if (!app || !app->hwnd) return;
    restore_from_tray(app, false);
    std::string rid = app->state.ov.collab.last_toast_room_id;
    if (rid.empty()) {
        for (const auto& r : app->state.ov.collab.collab_rooms) {
            if (r.status == "BLOCKED_ALERT") { rid = r.room_id; break; }
        }
    }
    if (!rid.empty()) {
        app->chrome.jump_to_collab_room(app->state, rid);
    }
    mark_activity(app);
}

// 静默自测入口：仅在进程内完整构造并校验 NOTIFYICONDATAW 与点击跳转状态机，绝不向真实桌面发送系统气泡
int run_blocker_toast_selftest(StudioApp& app, const std::wstring& receipt_path) {
    const std::string test_rid = "CR-toast-selftest";
    const std::string test_title = "阻碍自检房间";
    const std::string test_sum = "已满 4 轮自动协商未对齐，等待总监裁决";

    CollabRoomUiItem demo_room;
    demo_room.room_id = test_rid;
    demo_room.room_kind = "temp_discuss";
    demo_room.title = test_title;
    demo_room.status = "BLOCKED_ALERT";
    demo_room.auto_turn_count = 4;
    demo_room.max_auto_turns = 4;
    demo_room.blocker_summary = test_sum;
    app.state.ov.collab.collab_rooms.push_back(demo_room);
    app.state.ov.collab.last_toast_room_id = test_rid;

    NOTIFYICONDATAW nid{};
    std::wstring wt, wb;
    bool built = build_blocker_balloon_nid(&app, test_rid, test_title, test_sum, nid, wt, wb);
    size_t title_len = std::wcslen(nid.szInfoTitle);
    size_t body_len = std::wcslen(nid.szInfo);
    bool struct_ok = built &&
                     nid.cbSize == sizeof(NOTIFYICONDATAW) &&
                     nid.hWnd == app.hwnd &&
                     nid.uID == kTrayIconId &&
                     nid.uFlags == NIF_INFO &&
                     nid.dwInfoFlags == (NIIF_WARNING | NIIF_LARGE_ICON) &&
                     title_len > 0 && title_len == wt.size() && title_len < 64 &&
                     body_len > 0 && body_len == wb.size() && body_len < 256;

    // 直接向窗口过程派发 NIN_BALLOONUSERCLICK 验证点击跳转状态机（零真桌面托盘气泡）
    StudioWndProc(app.hwnd, WM_SHUJI_TRAY, static_cast<WPARAM>(kTrayIconId), static_cast<LPARAM>(NIN_BALLOONUSERCLICK));

    bool jumped_section = (app.state.ov.collab.left_section == 1);
    bool jumped_room = (app.state.ov.collab.active_room_id == test_rid);
    bool focused_composer = (app.state.focus == StudioState::FocusTarget::Composer);

    Json out = Json::object();
    out["ok"] = (struct_ok && jumped_section && jumped_room && focused_composer);
    out["silent_selftest"] = true;
    out["os_desktop_notified"] = false;
    out["tray_added"] = app.tray_added;
    out["nif_info_validated"] = struct_ok;
    out["nif_info_sent"] = struct_ok;
    out["sz_info_title"] = wide_to_utf8(nid.szInfoTitle);
    out["sz_info_body"] = wide_to_utf8(nid.szInfo);
    out["click_callback_jumped_section"] = jumped_section;
    out["click_callback_active_room_id"] = app.state.ov.collab.active_room_id;
    out["click_callback_focused_composer"] = focused_composer;
    out["left_section"] = app.state.ov.collab.left_section;
    out["view_mode"] = app.state.view_mode;

    if (!receipt_path.empty()) {
        write_text_file(std::filesystem::path(receipt_path), out.dump() + "\n");
    }
    return out.get_bool("ok") ? 0 : 2;
}

} // namespace shuji::studio_host
