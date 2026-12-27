// Win32 Borderless Window Procedure, System Tray Sleep & Inline DirectWrite IME Handler (shuji-studio.exe v1.4.1)
#include "studio_app.hpp"

namespace shuji::studio_host {

void add_tray_icon(StudioApp* app) {
    if (!app || !app->hwnd) return;
    if (!app->tray_hicon) {
        int smx = GetSystemMetrics(SM_CXSMICON);
        int smy = GetSystemMetrics(SM_CYSMICON);
        app->tray_hicon = static_cast<HICON>(LoadImageW(
            app->hinst, MAKEINTRESOURCEW(1), IMAGE_ICON, smx > 0 ? smx : 16, smy > 0 ? smy : 16, LR_DEFAULTCOLOR));
    }
    NOTIFYICONDATAW nid{};
    nid.cbSize = sizeof(nid);
    nid.hWnd = app->hwnd;
    nid.uID = kTrayIconId;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    nid.uCallbackMessage = WM_SHUJI_TRAY;
    nid.hIcon = app->tray_hicon;
    const bool en_tip = (app->state.ov.ui_language == "en-US");
    wcsncpy_s(nid.szTip, en_tip ? L"ShuJi · Star-Arc Hailan v1.4.1" : L"枢机 · 星弧海澜 v1.4.1", _TRUNCATE);
    if (Shell_NotifyIconW(NIM_ADD, &nid)) {
        nid.uVersion = NOTIFYICON_VERSION_4;
        Shell_NotifyIconW(NIM_SETVERSION, &nid);
        app->tray_added = true;
    }
}

void remove_tray_icon(StudioApp* app) {
    if (!app) return;
    if (app->tray_added && app->hwnd) {
        NOTIFYICONDATAW nid{};
        nid.cbSize = sizeof(nid);
        nid.hWnd = app->hwnd;
        nid.uID = kTrayIconId;
        Shell_NotifyIconW(NIM_DELETE, &nid);
        app->tray_added = false;
    }
    if (app->tray_hicon) {
        DestroyIcon(app->tray_hicon);
        app->tray_hicon = nullptr;
    }
}

void hide_to_tray(StudioApp* app) {
    if (!app || !app->hwnd) return;
    save_studio_prefs(app->state);
    ShowWindow(app->hwnd, SW_HIDE);
    if (app->tray_added && !app->tray_hint_shown) {
        app->tray_hint_shown = true;
        NOTIFYICONDATAW nid{};
        nid.cbSize = sizeof(nid);
        nid.hWnd = app->hwnd;
        nid.uID = kTrayIconId;
        nid.uFlags = NIF_INFO;
        nid.dwInfoFlags = NIIF_USER | NIIF_NOSOUND | NIIF_LARGE_ICON;
        nid.hBalloonIcon = app->tray_hicon;
        wcsncpy_s(nid.szInfoTitle, L"枢机已驻留后台托盘", _TRUNCATE);
        wcsncpy_s(nid.szInfo, L"左键单击托盘图标立即唤起，右键可切模式、重播开场或彻底退出。", _TRUNCATE);
        Shell_NotifyIconW(NIM_MODIFY, &nid);
    }
}

void restore_from_tray(StudioApp* app, bool play_intro) {
    if (!app || !app->hwnd) return;
    const bool was_hidden = !IsWindowVisible(app->hwnd) || IsIconic(app->hwnd);
    if (play_intro) {
        app->chrome.trigger_intro(app->state, 0.0f);
    } else if (was_hidden) {
        app->state.target_stream = 0.56f;
    }
    if (was_hidden && app->gpu.is_ready()) {
        float elapsed_s = std::chrono::duration<float>(std::chrono::steady_clock::now() - app->start_tp).count();
        ShaderParams sp{};
        build_shader_params(app, elapsed_s, sp);
        if (app->gpu.begin_frame(sp)) {
            app->chrome.render(app->gpu, app->media, app->state, elapsed_s);
            app->gpu.end_frame(false);
        }
    }
    HWND fg = GetForegroundWindow();
    DWORD cur_tid = GetCurrentThreadId();
    DWORD fg_tid = (fg && fg != app->hwnd) ? GetWindowThreadProcessId(fg, nullptr) : 0;
    bool attached = false;
    if (fg_tid != 0 && fg_tid != cur_tid) {
        attached = (AttachThreadInput(cur_tid, fg_tid, TRUE) != FALSE);
    }

    if (IsIconic(app->hwnd)) ShowWindow(app->hwnd, SW_RESTORE);
    else ShowWindow(app->hwnd, SW_SHOW);
    SetWindowPos(app->hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);
    BringWindowToTop(app->hwnd);
    SetForegroundWindow(app->hwnd);
    SetFocus(app->hwnd);
    SetWindowPos(app->hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_SHOWWINDOW);

    if (attached) {
        AttachThreadInput(cur_tid, fg_tid, FALSE);
    }
    mark_activity(app);
}

void show_tray_menu(StudioApp* app) {
    if (!app || !app->hwnd) return;
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    const bool visible = IsWindowVisible(app->hwnd) && !IsIconic(app->hwnd);
    const bool en = (app->state.ov.ui_language == "en-US");
    AppendMenuW(menu, MF_STRING, kTrayShowToggle, visible ? (en ? L"Hide to System Tray" : L"隐藏至后台托盘") : (en ? L"Open ShuJi Workstation" : L"打开枢机主窗"));
    SetMenuDefaultItem(menu, kTrayShowToggle, FALSE);
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING | ((!app->state.pure_canvas && app->state.view_mode == kViewSea) ? MF_CHECKED : 0),   kTrayModeSea,    en ? L"Star Sea" : L"星海模式");
    AppendMenuW(menu, MF_STRING | ((!app->state.pure_canvas && app->state.view_mode == kViewStage) ? MF_CHECKED : 0), kTrayModeStage,  en ? L"Command Stage" : L"主座对话");
    AppendMenuW(menu, MF_STRING | ((!app->state.pure_canvas && app->state.view_mode == kViewOrbit) ? MF_CHECKED : 0), kTrayModeOrbit,  en ? L"Orbital Canopy" : L"星轨全景");
    AppendMenuW(menu, MF_STRING | ((!app->state.pure_canvas && app->state.view_mode == kViewCodex) ? MF_CHECKED : 0), kTrayModeCodex,  en ? L"Celestial Codex" : L"星典藏书阁");
    AppendMenuW(menu, MF_STRING | (app->state.pure_canvas ? MF_CHECKED : 0), kTrayPureCanvas, en ? L"Pure Zen Canvas" : L"纯净观澜");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kTraySettings,    en ? L"Observatory · Settings (Ctrl+,)" : L"司天仪枢台 · 全局设置 (Ctrl+,)");
    AppendMenuW(menu, MF_STRING, kTrayReplayIntro, en ? L"Replay Launch Sequence" : L"重播当前主题开场动画");
    AppendMenuW(menu, MF_STRING, kTraySyncNow,     en ? L"Sync Live 3-Vendor Telemetry" : L"同步三端实机状态");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, kTrayExit,        en ? L"Quit ShuJi" : L"彻底退出枢机");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(app->hwnd);
    TrackPopupMenuEx(menu, TPM_RIGHTALIGN | TPM_BOTTOMALIGN | TPM_LEFTBUTTON, pt.x, pt.y, app->hwnd, nullptr);
    PostMessageW(app->hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

LRESULT CALLBACK StudioWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    StudioApp* app = g_app;
    if (!app) return DefWindowProcW(hwnd, msg, wParam, lParam);

    switch (msg) {
    case WM_NCCALCSIZE: {
        if (wParam == TRUE) {
            if (IsZoomed(hwnd)) {
                auto* ncp = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
                HMONITOR mon = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                MONITORINFO mi{ sizeof(mi) };
                if (GetMonitorInfoW(mon, &mi)) ncp->rgrc[0] = mi.rcWork;
            }
            return 0;
        }
        break;
    }

    case WM_NCHITTEST: {
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(hwnd, &pt);
        RECT rc{};
        GetClientRect(hwnd, &rc);
        const int w = rc.right - rc.left;
        const int h = rc.bottom - rc.top;
        const int border = std::max(5, static_cast<int>(std::round(6.0f * app->dpi / 96.0f)));

        if (!IsZoomed(hwnd)) {
            bool left = pt.x < border, right = pt.x >= w - border;
            bool top = pt.y < border, bottom = pt.y >= h - border;
            if (top && left) return HTTOPLEFT;
            if (top && right) return HTTOPRIGHT;
            if (bottom && left) return HTBOTTOMLEFT;
            if (bottom && right) return HTBOTTOMRIGHT;
            if (left) return HTLEFT;
            if (right) return HTRIGHT;
            if (top) return HTTOP;
            if (bottom) return HTBOTTOM;
        }

        const float scale = app->dpi / 96.0f;
        const float dx = static_cast<float>(pt.x) / scale;
        const float dy = static_cast<float>(pt.y) / scale;
        const float dip_w = static_cast<float>(w) / scale;
        if (dy >= 4.0f && dy < 38.0f && dx > 250.0f && dx < dip_w - 220.0f) {
            bool hit_ui = false;
            for (const auto& hr : app->state.hits) {
                if (dx >= hr.rect.left && dx <= hr.rect.right && dy >= hr.rect.top && dy <= hr.rect.bottom) {
                    hit_ui = true;
                    break;
                }
            }
            if (!hit_ui) return HTCAPTION;
        }
        return HTCLIENT;
    }

    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
        mmi->ptMinTrackSize.x = static_cast<LONG>(960.0f * app->dpi / 96.0f);
        mmi->ptMinTrackSize.y = static_cast<LONG>(620.0f * app->dpi / 96.0f);
        return 0;
    }

    case WM_SIZE: {
        uint32_t nw = LOWORD(lParam), nh = HIWORD(lParam);
        if (nw > 0 && nh > 0 && wParam != SIZE_MINIMIZED) {
            app->win_w = nw;
            app->win_h = nh;
            app->dpi = get_window_dpi(hwnd);
            if (app->gpu.is_ready()) {
                app->chrome.release_gpu_resources();
                app->media.release_gpu_resources();
                app->gpu.resize(nw, nh, app->dpi);
            }
            mark_activity(app);
        }
        return 0;
    }

    case WM_DROPFILES: {
        app->chrome.handle_dropped_files(app->state, reinterpret_cast<HDROP>(wParam));
        mark_activity(app);
        return 0;
    }

    case WM_DPICHANGED: {
        app->dpi = static_cast<float>(HIWORD(wParam));
        const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
        SetWindowPos(hwnd, nullptr, suggested->left, suggested->top,
                     suggested->right - suggested->left, suggested->bottom - suggested->top,
                     SWP_NOZORDER | SWP_NOACTIVATE);
        mark_activity(app);
        return 0;
    }

    case WM_SHUJI_WAKE: {
        bool was_hidden = !IsWindowVisible(hwnd) || IsIconic(hwnd);
        restore_from_tray(app, was_hidden);
        return 0;
    }

    case WM_SHUJI_TRAY: {
        UINT ev = LOWORD(lParam);
        if (ev == NIN_BALLOONUSERCLICK) {
            handle_blocker_balloon_click(app);
        } else if (ev == WM_LBUTTONUP || ev == WM_LBUTTONDBLCLK || ev == NIN_SELECT || ev == NIN_KEYSELECT) {
            restore_from_tray(app, false);
        } else if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) {
            show_tray_menu(app);
        }
        return 0;
    }

    case WM_COMMAND: {
        switch (LOWORD(wParam)) {
            case kTrayShowToggle:
                if (IsWindowVisible(app->hwnd) && !IsIconic(app->hwnd)) hide_to_tray(app);
                else restore_from_tray(app, false);
                return 0;
            case kTrayModeSea:
                app->chrome.set_view_mode(app->state, kViewSea);
                save_studio_prefs(app->state);
                restore_from_tray(app, false);
                return 0;
            case kTrayModeStage:
                app->chrome.set_view_mode(app->state, kViewStage);
                save_studio_prefs(app->state);
                restore_from_tray(app, false);
                return 0;
            case kTrayModeOrbit:
                app->chrome.set_view_mode(app->state, kViewOrbit);
                save_studio_prefs(app->state);
                restore_from_tray(app, false);
                return 0;
            case kTrayModeCodex:
                app->chrome.set_view_mode(app->state, kViewCodex);
                save_studio_prefs(app->state);
                restore_from_tray(app, false);
                return 0;
            case kTrayPureCanvas:
                app->state.pure_canvas = !app->state.pure_canvas;
                restore_from_tray(app, false);
                return 0;
            case kTraySettings:
                app->chrome.open_settings_modal(app->state, 2);
                restore_from_tray(app, false);
                return 0;
            case kTrayReplayIntro:
                restore_from_tray(app, true);
                return 0;
            case kTraySyncNow: {
                Json snap;
                if (pipe_rpc_call("get_snapshot", Json::object(), snap, 2000)) {
                    apply_daemon_snapshot(app->state, snap);
                    sync_active_media_scrubber(app);
                    check_and_fire_blocker_toasts(app);
                    app->chrome.show_toast(app->state, "已同步 shujid 三端实机遥测快照");
                }
                restore_from_tray(app, false);
                return 0;
            }
            case kTrayExit:
                app->force_quit = true;
                PostMessageW(hwnd, WM_CLOSE, 0, 0);
                return 0;
        }
        break;
    }

    case WM_SHUJI_SNAPSHOT: {
        {
            std::lock_guard<std::mutex> lk(app->snap_mtx);
            if (app->has_pending_snap) {
                apply_daemon_snapshot(app->state, app->pending_snap);
                app->has_pending_snap = false;
            }
        }
        sync_active_media_scrubber(app);
        return 0;
    }

    case WM_SHUJI_CONVS: {
        Json resp;
        {
            std::lock_guard<std::mutex> lk(app->snap_mtx);
            if (!app->has_pending_convs) return 0;
            resp = std::move(app->pending_convs);
            app->has_pending_convs = false;
        }
        app->chrome.ingest_local_convs(app->state, resp);
        if (!app->state.onboarded && !app->state.ov.workspace_only_active && !app->state.conv_picker_open && !app->state.local_convs.empty()) {
            if (app->state.intro_active) app->state.pending_onboarding = true;
            else app->chrome.open_conv_picker_onboarding(app->state);
        }
        mark_activity(app);
        return 0;
    }

    case WM_MOUSEMOVE: {
        const float scale = app->dpi / 96.0f;
        app->chrome.on_mouse_move(app->state, static_cast<float>(GET_X_LPARAM(lParam)) / scale,
                                  static_cast<float>(GET_Y_LPARAM(lParam)) / scale, app->gpu.dip_width(), app->gpu.dip_height());
        mark_activity(app);
        return 0;
    }

    case WM_LBUTTONDOWN: {
        SetCapture(hwnd);
        const float scale = app->dpi / 96.0f;
        app->chrome.on_mouse_down(app->state, static_cast<float>(GET_X_LPARAM(lParam)) / scale,
                                  static_cast<float>(GET_Y_LPARAM(lParam)) / scale, app->gpu.dip_width(), app->gpu.dip_height());
        mark_activity(app);
        return 0;
    }

    case WM_LBUTTONUP: {
        if (GetCapture() == hwnd) ReleaseCapture();
        app->chrome.on_mouse_up(app->state);
        mark_activity(app);
        return 0;
    }

    case WM_LBUTTONDBLCLK: {
        const float scale = app->dpi / 96.0f;
        app->chrome.on_double_click(app->state, static_cast<float>(GET_X_LPARAM(lParam)) / scale,
                                    static_cast<float>(GET_Y_LPARAM(lParam)) / scale, app->gpu.dip_width(), app->gpu.dip_height());
        mark_activity(app);
        return 0;
    }

    case WM_MOUSEWHEEL: {
        POINT pt{ GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam) };
        ScreenToClient(hwnd, &pt);
        const float scale = app->dpi / 96.0f;
        const float delta = static_cast<float>(GET_WHEEL_DELTA_WPARAM(wParam)) / 120.0f;
        app->chrome.on_mouse_wheel(app->state, static_cast<float>(pt.x) / scale, static_cast<float>(pt.y) / scale,
                                   delta, app->gpu.dip_width(), app->gpu.dip_height());
        mark_activity(app);
        return 0;
    }

    case WM_SETCURSOR:
        if (LOWORD(lParam) == HTCLIENT) {
            SetCursor(app->chrome.get_cursor(app->state));
            return TRUE;
        }
        break;

    case WM_CHAR:
        app->chrome.on_char(app->state, static_cast<wchar_t>(wParam));
        mark_activity(app);
        return 0;

    case WM_KEYDOWN: {
        bool shift = (GetKeyState(VK_SHIFT) & 0x8000) != 0;
        bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        app->chrome.on_key_down(app->state, wParam, shift, ctrl);
        mark_activity(app);
        return 0;
    }

    case WM_KEYUP:
        app->chrome.on_key_up(app->state, wParam);
        mark_activity(app);
        return 0;

    case WM_SYSKEYDOWN:
        if (wParam == VK_F4) break;
        if (wParam == VK_MENU) {
            app->chrome.on_key_down(app->state, VK_MENU, false, false);
            mark_activity(app);
            return 0;
        }
        break;

    case WM_SYSKEYUP:
        if (wParam == VK_MENU) {
            app->chrome.on_key_up(app->state, VK_MENU);
            mark_activity(app);
            return 0;
        }
        break;

    case WM_IME_STARTCOMPOSITION:
        position_ime_candidate(app);
        return 0;

    case WM_IME_COMPOSITION: {
        position_ime_candidate(app);
        HIMC himc = ImmGetContext(hwnd);
        if (himc) {
            bool handled = false;
            if (lParam & GCS_RESULTSTR) {
                app->chrome.on_ime_composition(app->state, read_ime_str(himc, GCS_RESULTSTR), true);
                handled = true;
            }
            if (lParam & GCS_COMPSTR) {
                app->chrome.on_ime_composition(app->state, read_ime_str(himc, GCS_COMPSTR), false);
                handled = true;
            }
            ImmReleaseContext(hwnd, himc);
            mark_activity(app);
            if (handled) return 0;
        }
        return 0;
    }

    case WM_IME_ENDCOMPOSITION:
        app->state.ime_comp.clear();
        mark_activity(app);
        return 0;

    case WM_KILLFOCUS:
        app->state.xray_alt_held = false;
        app->state.scrubbing = false;
        return 0;

    case WM_ERASEBKGND:
        return 1;

    case WM_CLOSE:
        if (!app->force_quit && app->tray_added && app->state.ov.close_to_tray) {
            hide_to_tray(app);
            return 0;
        }
        DestroyWindow(hwnd);
        return 0;

    case WM_QUERYENDSESSION:
        app->force_quit = true;
        return TRUE;

    case WM_ENDSESSION:
        if (wParam) {
            app->force_quit = true;
            app->running = false;
        }
        return 0;

    case WM_DESTROY:
        remove_tray_icon(app);
        app->running = false;
        PostQuitMessage(0);
        return 0;
    }

    if (app->wm_taskbar_created != 0 && msg == app->wm_taskbar_created && app->tray_added) {
        add_tray_icon(app);
        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace shuji::studio_host
