// shuji-studio.exe v1.5.0 — Pure Windows Native C++20 Workstation Entrypoint
// Zero Web/HTML/JS/WebView2/Electron. D3D11/HLSL + Direct2D 1.3 + DirectWrite 3 + DirectComposition + Media Foundation + IME.
#include "studio_app.hpp"
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "../mandate_ui/studio_mandate_bridge.hpp"
#endif

namespace shuji::studio_host {
StudioApp* g_app = nullptr;
}

using namespace shuji::studio_host;

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int nCmdShow) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    struct ComScope {
        ComScope() { CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED); }
        ~ComScope() { CoUninitialize(); }
    } com_scope;

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool capture_mode = false;
    bool has_win_rect = false;
    int cli_wx = 0, cli_wy = 0, cli_ww = 0, cli_wh = 0;
    std::string cli_start_view;
    std::string cli_db_override;
    bool start_in_tray = false;
    bool start_minimized = false;
    std::wstring capture_dir;
    bool toast_test_mode = false;
    std::wstring toast_receipt;
    std::wstring export_ico, export_preview;
    std::string cli_lang;
    std::vector<std::string> cli_args;
    for (int i = 1; i < argc; ++i) {
        cli_args.push_back(shuji::wide_to_utf8(argv[i]));
        if (wcscmp(argv[i], L"--selftest-blocker-toast") == 0 || wcscmp(argv[i], L"--test-blocker-toast") == 0) {
            toast_test_mode = true;
            if (i + 1 < argc && argv[i + 1][0] != L'-') toast_receipt = argv[++i];
        } else if (wcscmp(argv[i], L"--capture-frames") == 0 && i + 1 < argc) {
            capture_mode = true;
            capture_dir = argv[++i];
            cli_args.push_back(shuji::wide_to_utf8(argv[i]));
        } else if (wcscmp(argv[i], L"--db") == 0 && i + 1 < argc) {
            cli_db_override = shuji::wide_to_utf8(argv[++i]);
            cli_args.push_back(cli_db_override);
        } else if (wcscmp(argv[i], L"--window-rect") == 0 && i + 1 < argc) {
            std::wstring rv = argv[++i];
            if (swscanf_s(rv.c_str(), L"%d,%d,%d,%d", &cli_wx, &cli_wy, &cli_ww, &cli_wh) == 4 && cli_ww >= 640 && cli_wh >= 480) {
                has_win_rect = true;
            }
        } else if (wcscmp(argv[i], L"--start-view") == 0 && i + 1 < argc) {
            cli_start_view = shuji::to_lower_ascii(shuji::wide_to_utf8(argv[++i]));
        } else if (wcscmp(argv[i], L"--lang") == 0 && i + 1 < argc) {
            std::wstring lv = argv[++i];
            cli_lang = (lv == L"zh" || lv == L"zh-CN") ? "zh-CN" : "en-US";
            cli_args.push_back(shuji::wide_to_utf8(argv[i]));
        } else if (wcscmp(argv[i], L"--export-icon") == 0 && i + 1 < argc) {
            export_ico = argv[++i];
            cli_args.push_back(shuji::wide_to_utf8(argv[i]));
            if (i + 1 < argc && argv[i + 1][0] != L'-') { export_preview = argv[++i]; cli_args.push_back(shuji::wide_to_utf8(argv[i])); }
        } else if (wcscmp(argv[i], L"--tray") == 0 || wcscmp(argv[i], L"--background") == 0) {
            start_in_tray = true;
        } else if (wcscmp(argv[i], L"--minimized") == 0) {
            start_minimized = true;
        }
    }
    if (argv) LocalFree(argv);
    shuji::WorkspaceIsolation::apply_cli_flags(cli_args);

    if (!export_ico.empty()) {
        return shuji::export_brand_icon(export_ico, export_preview) ? 0 : 3;
    }

    const std::wstring wnd_class = resolve_studio_window_class();
    if (!capture_mode && !toast_test_mode) {
        HWND existing = FindWindowW(wnd_class.c_str(), nullptr);
        if (existing) {
            DWORD epid = 0;
            GetWindowThreadProcessId(existing, &epid);
            AllowSetForegroundWindow(epid ? epid : ASFW_ANY);
            PostMessageW(existing, WM_SHUJI_WAKE, 0, 0);
            return 0;
        }
    }

    int exit_code = 0;
    {
    StudioApp app;
    app.hinst = hInstance;
    app.wm_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");
    g_app = &app;
    app.start_tp = std::chrono::steady_clock::now();
    if (!capture_mode) enable_dark_win32_menus();
    shuji::init_default_studio_state(app.state);
    app.state.ov.ui_language = (GetUserDefaultUILanguage() == 0x0804) ? "zh-CN" : "en-US";
    if (!capture_mode) load_studio_prefs(app.state);
    if (!cli_lang.empty()) app.state.ov.ui_language = cli_lang;
    if (shuji::WorkspaceIsolation::is_active()) { app.state.onboarded = true; app.state.ov.close_to_tray = false; }
    if (!cli_start_view.empty()) {
        int vm = (cli_start_view == "sea") ? shuji::kViewSea : ((cli_start_view == "orbit") ? shuji::kViewOrbit : shuji::kViewStage);
        app.state.view_mode = vm;
        app.state.sea_anim = (vm == shuji::kViewSea) ? 1.0f : 0.0f;
        app.state.orbit_anim = (vm == shuji::kViewOrbit) ? 1.0f : 0.0f;
        app.state.onboarded = true;
        app.state.ov.play_intro_on_launch = false;
        app.state.ov.close_to_tray = false;
    }
#ifdef SHUJI_ENABLE_MANDATE_TAB
    init_studio_mandate_state(app, cli_db_override);
#endif

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW | CS_DBLCLKS;
    wc.lpfnWndProc = StudioWndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                             GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                               GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    wc.lpszClassName = wnd_class.c_str();
    if (!RegisterClassExW(&wc)) {
        g_app = nullptr;
        return 1;
    }

    int init_x = 120, init_y = 60, init_w = 1440, init_h = 900;
    if (!capture_mode) {
        if (has_win_rect) {
            init_x = cli_wx; init_y = cli_wy; init_w = cli_ww; init_h = cli_wh;
        } else {
            RECT wa{};
            SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
            int sw = wa.right - wa.left;
            int sh = wa.bottom - wa.top;
            init_w = std::clamp(static_cast<int>(sw * 0.88f), 1120, 1920);
            init_h = std::clamp(static_cast<int>(sh * 0.88f), 720, 1200);
            init_x = wa.left + (sw - init_w) / 2;
            init_y = wa.top + (sh - init_h) / 2;
        }
    } else {
        init_x = -32000;
        init_y = -32000;
    }

    DWORD style = WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU | WS_CLIPCHILDREN;
    DWORD ex_style = WS_EX_NOREDIRECTIONBITMAP | (capture_mode ? WS_EX_TOOLWINDOW : WS_EX_APPWINDOW);

    const bool init_en = (app.state.ov.ui_language == "en-US");
    std::wstring init_title = shuji::WorkspaceIsolation::is_active()
        ? (init_en ? (L"ShuJi · " + shuji::utf8_to_wide(shuji::WorkspaceIsolation::workspace_basename()) + L" (Isolated)")
                   : (L"枢机 · " + shuji::utf8_to_wide(shuji::WorkspaceIsolation::workspace_basename()) + L" (纯净工作区)"))
        : (init_en ? L"ShuJi · Star-Arc Hailan v1.5.0" : L"枢机 · 星弧海澜 v1.5.0");
    app.hwnd = CreateWindowExW(
        ex_style, wnd_class.c_str(), init_title.c_str(), style,
        init_x, init_y, init_w, init_h, nullptr, nullptr, hInstance, nullptr);
    if (!app.hwnd) {
        g_app = nullptr;
        return 1;
    }

    BOOL dark = TRUE;
    DwmSetWindowAttribute(app.hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
    int corner = 2 /*DWMWCP_ROUND*/;
    DwmSetWindowAttribute(app.hwnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &corner, sizeof(corner));

    app.dpi = capture_mode ? 96.0f : get_window_dpi(app.hwnd);
    RECT cr{};
    GetClientRect(app.hwnd, &cr);
    app.win_w = capture_mode ? 1440u : static_cast<uint32_t>(std::max<LONG>(64, cr.right - cr.left));
    app.win_h = capture_mode ? 900u : static_cast<uint32_t>(std::max<LONG>(64, cr.bottom - cr.top));

    if (!app.gpu.init(app.hwnd, app.win_w, app.win_h, app.dpi)) {
        g_app = nullptr;
        DestroyWindow(app.hwnd);
        return 1;
    }
    app.gpu.set_ui_language(app.state.ov.ui_language == "en-US");

    app.chrome.set_pipe_callback([](const std::string& method, const shuji::Json& params, shuji::Json& resp) {
        return shuji::pipe_rpc_call(method, params, resp, 1500);
    });
    app.chrome.set_window_callbacks(
        [&]() { ShowWindow(app.hwnd, SW_MINIMIZE); },
        [&]() { ShowWindow(app.hwnd, IsZoomed(app.hwnd) ? SW_RESTORE : SW_MAXIMIZE); },
        [&]() { PostMessageW(app.hwnd, WM_CLOSE, 0, 0); }
    );

    DragAcceptFiles(app.hwnd, TRUE);
    app.chrome.load_composer_drafts(app.state);
    if (toast_test_mode) {
        int rc = run_blocker_toast_selftest(app, toast_receipt);
        DestroyWindow(app.hwnd);
        CoUninitialize();
        return rc;
    }
    if (capture_mode) {
#ifdef SHUJI_ENABLE_MANDATE_TAB
        start_studio_mandate_runtime(app);
#endif
        exit_code = run_capture_verification(app, capture_dir);
#ifdef SHUJI_ENABLE_MANDATE_TAB
        stop_studio_mandate_runtime(app);
#endif
        app.chrome.release_gpu_resources();
        app.media.close();
        app.gpu.shutdown();
        g_app = nullptr;
        DestroyWindow(app.hwnd);
        app.hwnd = nullptr;
    } else {
        ensure_shujid_running();
#ifdef SHUJI_ENABLE_MANDATE_TAB
        start_studio_mandate_runtime(app);
#endif
        if (!cli_lang.empty()) {
            shuji::Json lp = shuji::Json::object();
            lp["ui_language"] = cli_lang;
            shuji::Json lresp;
            shuji::pipe_rpc_call("update_kernel_settings", lp, lresp, 1500);
        }
        bool snap_synced = false;
        {
            shuji::Json snap;
            if (shuji::pipe_rpc_call("get_snapshot", shuji::Json::object(), snap, 2000)) {
                app.last_snap_revision.store(snap.get_int("revision", 0));
                shuji::apply_daemon_snapshot(app.state, snap);
                if (!cli_lang.empty()) app.state.ov.ui_language = cli_lang;
                sync_active_media_scrubber(&app);
                check_and_fire_blocker_toasts(&app);
                snap_synced = true;
            }
        }
        if (snap_synced) {
            if (app.state.ov.tide_companion_enabled) ensure_tide_running();
            else stop_tide_running();
        }

        app.poller_thread = std::thread([&app]() {
            int ticks = 0;
            fetch_local_convs_blocking(&app);
            while (!app.stop_poller.load()) {
                // Tray/minimized drops polling cadence to 15s lightweight since_revision heartbeat!
                int sleep_steps = app.window_hidden_or_min.load() ? 150 : 25;
                for (int i = 0; i < sleep_steps && !app.stop_poller.load(); ++i) {
                    Sleep(100);
                    if (sleep_steps > 25 && !app.window_hidden_or_min.load()) break;
                }
                if (app.stop_poller.load()) break;
                ++ticks;
                if (ticks % 4 == 0 && app.state.ov.exec_mode_synced_from_kernel) {
                    if (app.state.ov.tide_companion_enabled) ensure_tide_running();
                    else stop_tide_running();
                }
                if (!app.window_hidden_or_min.load() && ticks % 36 == 0) fetch_local_convs_blocking(&app);
                shuji::Json req = shuji::Json::object();
                int64_t known_rev = app.last_snap_revision.load();
                if (known_rev > 0) req["since_revision"] = known_rev;
                shuji::Json snap;
                if (shuji::pipe_rpc_call("get_snapshot", req, snap, 2000)) {
                    if (snap.get_bool("unchanged", false)) continue;
                    int64_t nrev = snap.get_int("revision", 0);
                    if (nrev > 0) app.last_snap_revision.store(nrev);
                    {
                        std::lock_guard<std::mutex> lk(app.snap_mtx);
                        app.pending_snap = std::move(snap);
                        app.has_pending_snap = true;
                    }
                    if (app.hwnd) PostMessageW(app.hwnd, WM_SHUJI_SNAPSHOT, 0, 0);
                }
            }
        });

        if (!shuji::WorkspaceIsolation::is_active()) add_tray_icon(&app);

        // Frame 0 pre-render BEFORE ShowWindow (zero white flash, zero theme drift!)
        if (app.state.ov.play_intro_on_launch) app.chrome.trigger_intro(app.state, 0.0f);
        {
            shuji::ShaderParams sp0{};
            build_shader_params(&app, 0.0f, sp0);
            if (app.gpu.begin_frame(sp0)) {
                app.chrome.render(app.gpu, app.media, app.state, 0.0f);
                app.gpu.end_frame(false);
            }
        }

        if (start_in_tray) {
            app.tray_hint_shown = true;
            app.window_hidden_or_min.store(true);
            ShowWindow(app.hwnd, SW_HIDE);
        } else if (start_minimized) {
            app.window_hidden_or_min.store(true);
            ShowWindow(app.hwnd, SW_SHOWMINNOACTIVE);
        } else {
            ShowWindow(app.hwnd, nCmdShow == SW_HIDE ? SW_SHOW : nCmdShow);
            UpdateWindow(app.hwnd);
        }

        using TimePeriodFn = UINT(WINAPI*)(UINT);
        HMODULE hWinmm = LoadLibraryW(L"winmm.dll");
        TimePeriodFn fnBegin = hWinmm ? reinterpret_cast<TimePeriodFn>(GetProcAddress(hWinmm, "timeBeginPeriod")) : nullptr;
        TimePeriodFn fnEnd   = hWinmm ? reinterpret_cast<TimePeriodFn>(GetProcAddress(hWinmm, "timeEndPeriod")) : nullptr;
        bool timer_1ms_active = false;
        auto set_timer_1ms = [&](bool want) {
            if (want == timer_1ms_active) return;
            if (want) { if (fnBegin) fnBegin(1); }
            else { if (fnEnd) fnEnd(1); }
            timer_1ms_active = want;
        };

        auto prev_tp = std::chrono::steady_clock::now();
        MSG msg{};
        while (app.running) {
            if (IsIconic(app.hwnd) || !IsWindowVisible(app.hwnd)) {
                app.window_hidden_or_min.store(true);
                set_timer_1ms(false);
                if (GetMessageW(&msg, nullptr, 0, 0) <= 0) break;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
                prev_tp = std::chrono::steady_clock::now();
                continue;
            }
            app.window_hidden_or_min.store(false);

            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT) {
                    app.running = false;
                    break;
                }
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            if (!app.running) break;

            auto now_tp = std::chrono::steady_clock::now();
            float dt = std::chrono::duration<float>(now_tp - prev_tp).count();
            prev_tp = now_tp;
            float elapsed_s = std::chrono::duration<float>(now_tp - app.start_tp).count();

            app.chrome.tick(app.state, std::clamp(dt, 0.001f, 0.08f), elapsed_s);
            if (app.state.prefs_dirty) {
                app.state.prefs_dirty = false;
                save_studio_prefs(app.state);
            }
            {
                bool want_en = (app.state.ov.ui_language == "en-US");
                if (app.gpu.is_english_ui() != want_en) {
                    app.gpu.set_ui_language(want_en);
                    SetWindowTextW(app.hwnd, want_en ? L"ShuJi · Star-Arc Hailan v1.5.0" : L"枢机 · 星弧海澜 v1.5.0");
                }
            }

            shuji::ShaderParams sp{};
            build_shader_params(&app, elapsed_s, sp);

            if (app.gpu.begin_frame(sp)) {
                app.chrome.render(app.gpu, app.media, app.state, elapsed_s);
                app.gpu.end_frame(true);
            }

            bool visible_exec_running = false;
            if (app.state.view_mode == shuji::kViewStage) {
                auto check_ep = [&](const std::string& tid) {
                    auto it = app.state.exec_progress.find(tid);
                    if (it != app.state.exec_progress.end() && it->second.running) visible_exec_running = true;
                };
                check_ep(app.state.active_thread_id);
                if (app.state.split_open) check_ep(app.state.split_thread_id);
            }
            bool scroll_gliding = (std::abs(app.state.msg_scroll - app.state.msg_scroll_target) > 0.3f) ||
                                  (std::abs(app.state.split_scroll - app.state.split_scroll_target) > 0.3f) ||
                                  (std::abs(app.state.rail_scroll - app.state.rail_scroll_target) > 0.3f) ||
                                  (std::abs(app.state.lens_scroll - app.state.lens_scroll_target) > 0.3f) ||
                                  (std::abs(app.state.conv_picker_scroll - app.state.conv_picker_scroll_target) > 0.3f) ||
                                  (std::abs(app.state.ov.settings_scroll - app.state.ov.settings_scroll_target) > 0.3f) ||
                                  (app.state.drag_lift_anim > 0.005f);
            // Visible idle >= 2.5s (even in kViewSea / kViewOrbit!) drops to ~13.5 FPS & releases timeBeginPeriod(1)
            bool animating = app.state.intro_active || app.state.handoff_active || app.state.ripple_active || app.state.scrubbing ||
                             app.state.shot_playing || visible_exec_running || scroll_gliding ||
                             !app.state.dragging_thread_id.empty() || !app.state.drag_press_tid.empty() ||
                             app.state.toast_timer > 0.0f || (elapsed_s - app.last_input_s < 2.5) ||
                             (app.state.left_anim > 0.005f && app.state.left_anim < 0.995f) ||
                             (app.state.right_anim > 0.005f && app.state.right_anim < 0.995f) ||
                             (app.state.ov.account_popover_anim > 0.005f && app.state.ov.account_popover_anim < 0.995f) ||
                             (app.state.ov.settings_anim > 0.005f && app.state.ov.settings_anim < 0.995f) ||
                             (app.state.pure_anim > 0.005f && app.state.pure_anim < 0.995f) ||
                             (app.state.xray_anim > 0.005f && app.state.xray_anim < 0.995f) ||
                             (app.state.sea_anim > 0.005f && app.state.sea_anim < 0.995f) ||
                             (app.state.orbit_anim > 0.005f && app.state.orbit_anim < 0.995f);
            if (animating) {
                set_timer_1ms(true);
            } else {
                set_timer_1ms(false);
                Sleep(72);
            }
        }
        set_timer_1ms(false);
        if (hWinmm) FreeLibrary(hWinmm);

        remove_tray_icon(&app);
#ifdef SHUJI_ENABLE_MANDATE_TAB
        stop_studio_mandate_runtime(app);
#endif
        app.stop_poller.store(true);
        if (app.poller_thread.joinable()) app.poller_thread.join();
        save_studio_prefs(app.state);
        app.chrome.release_gpu_resources();
        app.media.close();
        app.gpu.shutdown();
        g_app = nullptr;
        if (app.hwnd) {
            DestroyWindow(app.hwnd);
            app.hwnd = nullptr;
        }
    }
    }
    return exit_code;
}
