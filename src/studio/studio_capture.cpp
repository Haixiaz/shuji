// Offscreen D3D11/Direct2D Multi-Frame Render Verification Suite for shuji-studio.exe v1.5.0
#include "studio_app.hpp"

namespace shuji::studio_host {

int run_capture_verification(StudioApp& app, const std::wstring& out_dir) {
    std::error_code ec;
    std::filesystem::create_directories(out_dir, ec);

    const std::string forced_lang = app.state.ov.ui_language;
    Json snap;
    for (int attempt = 0; attempt < 18; ++attempt) {
        if (pipe_rpc_call("get_snapshot", Json::object(), snap, 4000)) {
            apply_daemon_snapshot(app.state, snap);
            sync_active_media_scrubber(&app);
            break;
        }
        Sleep(500);
    }
    if (!forced_lang.empty()) {
        app.state.ov.ui_language = forced_lang;
        app.gpu.set_ui_language(forced_lang == "en-US");
    }

    auto render_and_save = [&](const std::wstring& filename, float elapsed_s) -> bool {
        ShaderParams sp{};
        build_shader_params(&app, elapsed_s, sp);

        for (int pass = 0; pass < 2; ++pass) {
            if (!app.gpu.begin_frame(sp)) return false;
            app.chrome.render(app.gpu, app.media, app.state, elapsed_s);
            if (pass == 0) {
                app.gpu.end_frame(false);
            } else {
                auto full_path = (std::filesystem::path(out_dir) / filename).wstring();
                if (!app.gpu.end_frame_and_capture(full_path)) return false;
            }
        }
        return true;
    };

    auto reset_view = [&]() {
        app.state.intro_active = false;
        app.state.intro_elapsed = 0.0f;
        app.state.intro_speed = 1.0f;
        app.state.left_open = false;
        app.state.left_anim = 0.0f;
        app.state.right_open = false;
        app.state.right_anim = 0.0f;
        app.state.pure_canvas = false;
        app.state.pure_anim = 0.0f;
        app.state.xray_pinned = false;
        app.state.xray_alt_held = false;
        app.state.xray_anim = 0.0f;
        app.state.top_engaged = false;
        app.state.top_anim = 0.0f;
        app.state.split_open = false;
        app.state.split_picker_open = false;
        app.state.lightbox_open = false;
        app.state.conv_picker_open = false;
        app.state.conv_picker_onboarding = false;
        app.state.ov.account_popover_open = false;
        app.state.ov.account_popover_anim = 0.0f;
        app.state.ov.settings_open = false;
        app.state.ov.settings_anim = 0.0f;
        app.state.ov.new_seat_open = false;
        app.state.ov.new_seat_busy = false;
        app.state.ov.collab.left_section = 0;
        app.state.ov.collab.active_room_id.clear();
        app.state.ov.collab.new_room_open = false;
        app.state.ov.collab.quote_chips[0].clear();
        app.state.composer_attachments.clear();
        app.state.composer_text[0].clear();
        app.state.intent_menu_open = false;
        app.state.focus = StudioState::FocusTarget::Composer;
        app.state.ov.pending_approvals.clear();
        app.state.ov.collapsed_ws_ids.clear();
        app.state.view_mode = kViewStage;
        app.state.sea_anim = 0.0f;
        app.state.orbit_anim = 0.0f;
        app.state.moving_thread_id.clear();
        app.state.ripple_active = false;
        app.state.msg_scroll = 0.0f;
        app.state.msg_scroll_target = 0.0f;
        app.state.split_scroll = 0.0f;
        app.state.split_scroll_target = 0.0f;
        app.state.rail_scroll = 0.0f;
        app.state.rail_scroll_target = 0.0f;
        app.state.lens_scroll = 0.0f;
        app.state.lens_scroll_target = 0.0f;
        app.state.row_anim_y.clear();
        app.state.row_target_y.clear();
        app.state.ws_anim_y.clear();
        app.state.ws_target_y.clear();
        app.state.drag_lift_anim = 0.0f;
        app.state.cursor_x = -1000.0f;
        app.state.cursor_y = -1000.0f;
    };

    bool all_ok = true;

    reset_view();
    app.state.active_thread_id = "core";
    app.state.view_mode = kViewSea;
    app.chrome.trigger_intro(app.state, 2.50f);
    app.state.intro_elapsed = 0.42f;
    all_ok &= render_and_save(L"00_sea_1_birth.png", 0.42f);
    app.state.intro_elapsed = 1.02f;
    all_ok &= render_and_save(L"00_sea_2_cosmos.png", 1.02f);
    app.state.intro_elapsed = 1.72f;
    all_ok &= render_and_save(L"00_sea_3_stars.png", 1.72f);

    reset_view();
    app.state.active_thread_id = "core";
    app.state.view_mode = kViewStage;
    app.chrome.trigger_intro(app.state, 2.40f);
    app.state.intro_elapsed = 0.40f;
    all_ok &= render_and_save(L"00_stage_1_singularity.png", 0.40f);
    app.state.intro_elapsed = 1.00f;
    all_ok &= render_and_save(L"00_stage_2_dawn.png", 1.00f);
    app.state.intro_elapsed = 1.92f;
    all_ok &= render_and_save(L"00_stage_3_stage.png", 1.92f);

    reset_view();
    app.state.active_thread_id = "core";
    app.state.view_mode = kViewOrbit;
    app.chrome.trigger_intro(app.state, 2.55f);
    app.state.intro_elapsed = 0.44f;
    all_ok &= render_and_save(L"00_orbit_1_conjunction.png", 0.44f);
    app.state.intro_elapsed = 1.06f;
    all_ok &= render_and_save(L"00_orbit_2_dome.png", 1.06f);
    app.state.intro_elapsed = 1.88f;
    all_ok &= render_and_save(L"00_orbit_3_network.png", 1.88f);

    reset_view();
    app.state.active_thread_id = "core";
    all_ok &= render_and_save(L"01_main_core.png", 6.2f);

    reset_view();
    app.state.active_thread_id = "core";
    app.state.left_open = true;
    app.state.left_anim = 1.0f;
    all_ok &= render_and_save(L"02_left_rail.png", 7.1f);
    app.state.rail_scroll = 96.0f;
    app.state.rail_scroll_target = 96.0f;
    all_ok &= render_and_save(L"02b_left_rail_scrolled.png", 7.3f);

    reset_view();
    app.state.active_thread_id = "core";
    app.state.right_open = true;
    app.state.right_anim = 1.0f;
    app.state.lens_tab = 0;
    all_ok &= render_and_save(L"03_right_dag.png", 8.0f);

    reset_view();
    app.state.active_thread_id = "core";
    app.state.right_open = true;
    app.state.right_anim = 1.0f;
    app.state.lens_tab = 1;
    all_ok &= render_and_save(L"04_right_seats.png", 8.8f);

    reset_view();
    app.state.active_thread_id = "core";
    app.state.right_open = true;
    app.state.right_anim = 1.0f;
    app.state.lens_tab = 2;
    all_ok &= render_and_save(L"05_right_ledger.png", 9.5f);

    reset_view();
    app.state.active_thread_id = "media";
    app.state.exec_card_expanded = false;
    app.state.msg_scroll = 150.0f;
    app.state.shot_time = 1.25;
    all_ok &= render_and_save(L"06_media_scrub_real_frame.png", 10.2f);

    reset_view();
    app.state.pure_canvas = true;
    app.state.pure_anim = 1.0f;
    app.state.ripple_active = true;
    app.state.ripple_u = 0.52f;
    app.state.ripple_v = 0.24f;
    app.state.ripple_age = 0.72f;
    all_ok &= render_and_save(L"07_pure_guanlan.png", 11.4f);

    reset_view();
    app.state.active_thread_id = "core";
    app.state.xray_pinned = true;
    app.state.xray_anim = 1.0f;
    all_ok &= render_and_save(L"08_xray_astrolabe.png", 12.1f);

    reset_view();
    app.state.active_thread_id = "pm";
    app.state.split_thread_id = "media";
    app.state.split_open = true;
    app.state.exec_card_expanded = false;
    app.state.split_scroll = 135.0f;
    app.state.active_pane = 1;
    app.state.shot_time = 1.25;
    all_ok &= render_and_save(L"09_split_dual_composer.png", 12.8f);

    reset_view();
    app.state.active_thread_id = "media";
    app.state.exec_card_expanded = true;
    app.state.msg_scroll = 90.0f;
    app.state.shot_time = 1.25;
    all_ok &= render_and_save(L"10_live_steps_progress.png", 13.5f);

    reset_view();
    app.state.active_thread_id = "core";
    app.state.right_open = true;
    app.state.right_anim = 1.0f;
    app.state.lens_tab = 3;
    all_ok &= render_and_save(L"11_right_plugins.png", 14.2f);

    reset_view();
    app.state.active_thread_id = "art2d";
    all_ok &= render_and_save(L"12_art2d_wic_image.png", 14.9f);

    reset_view();
    app.state.active_thread_id = "core";
    app.chrome.open_conv_picker(app.state, "ws_core");
    {
        int picked = 0;
        for (auto& lc : app.state.local_convs) {
            if (!lc.bound && picked < 3) { lc.selected = true; ++picked; }
        }
    }
    all_ok &= render_and_save(L"13_conv_picker.png", 15.6f);
    for (auto& lc : app.state.local_convs) lc.selected = false;

    reset_view();
    app.chrome.open_conv_picker_onboarding(app.state);
    all_ok &= render_and_save(L"14_onboarding_picker.png", 16.1f);
    app.state.conv_picker_open = false;
    app.state.conv_picker_onboarding = false;

    reset_view();
    app.state.view_mode = kViewSea;
    app.state.sea_anim = 1.0f;
    all_ok &= render_and_save(L"15_mode_sea.png", 16.8f);
    {
        for (const auto& hr : app.state.hits) {
            if (hr.kind == HitKind::SeaStar) {
                app.state.cursor_x = (hr.rect.left + hr.rect.right) * 0.5f;
                app.state.cursor_y = (hr.rect.top + hr.rect.bottom) * 0.5f;
                break;
            }
        }
        all_ok &= render_and_save(L"16_mode_sea_hover.png", 17.2f);
    }

    reset_view();
    app.state.view_mode = kViewOrbit;
    app.state.orbit_anim = 1.0f;
    all_ok &= render_and_save(L"17_mode_orbit.png", 17.9f);

    reset_view();
    app.state.view_mode = kViewStage;
    app.state.active_thread_id = "core";
    app.state.top_engaged = true;
    app.state.top_anim = 1.0f;
    all_ok &= render_and_save(L"18_mode_stage_crown.png", 18.4f);

    reset_view();
    app.state.view_mode = kViewStage;
    app.state.active_thread_id = "frontend";
    app.state.msg_scroll = 99999.0f;
    all_ok &= render_and_save(L"19_dsh_full_conv.png", 19.0f);

    reset_view();
    app.state.view_mode = kViewStage;
    app.state.active_thread_id = "pm";
    app.state.msg_scroll = 99999.0f;
    all_ok &= render_and_save(L"20_agy_full_conv.png", 19.5f);

    reset_view();
    app.state.view_mode = kViewStage;
    app.state.active_thread_id = "pm";
    app.state.left_open = true;
    app.state.left_anim = 1.0f;
    app.state.dragging_thread_id = "frontend";
    app.state.drag_hover_ws_id = "ws_core";
    app.state.drag_lift_anim = 1.0f;
    app.state.drag_card_y = 216.0f;
    app.state.cursor_x = 152.0f;
    app.state.cursor_y = 244.0f;
    all_ok &= render_and_save(L"21_drag_spring_gap.png", 20.1f);
    app.state.dragging_thread_id.clear();
    app.state.drag_hover_ws_id.clear();
    app.state.drag_lift_anim = 0.0f;

    // 22. Right Observatory Tab 4: Native ConPTY Live Terminal Stream Slice
    reset_view();
    app.state.active_thread_id = "maint";
    app.state.right_open = true;
    app.state.right_anim = 1.0f;
    app.state.lens_tab = 4;
    all_ok &= render_and_save(L"22_right_conpty.png", 20.6f);

    // 23. v1.5.0 Inline High-Risk Command Approval Card + 7D Fast Pacing Pill (Image 1)
    reset_view();
    app.state.active_thread_id = "maint";
    app.state.ov.agy_pacing_fast = true;
    app.state.ov.pending_approvals = {{
        "appr_demo_1", "maint", "原生工具底座席", "AGY",
        "rebuild native C++20 release binaries and clean temporary staging cache",
        "ASK_RECURSIVE_DELETE",
        "递归或强制删除文件/目录 (rm -rf / Remove-Item -Recurse / rd /s)",
        "$env:TEMP = 'D:\\ShuJi\\.cache\\tmp'\n"
        "Remove-Item -LiteralPath 'D:\\ShuJi\\.cache\\tmp\\release_staging' -Recurse -Force -ErrorAction SilentlyContinue\n"
        "cmake --build ./build --config Release --target shujid shuji-studio shuji-tide --parallel",
        0
    }};
    all_ok &= render_and_save(L"23_risk_approval_card.png", 21.2f);

    // 24. v1.5.0 Collapsible Star Vein Workspace Groups + Adaptive Badges + Account Capsule (Images 2 & 3)
    reset_view();
    app.state.active_thread_id = "pm";
    app.state.left_open = true;
    app.state.left_anim = 1.0f;
    app.state.ov.collapsed_ws_ids.insert("ws_art");
    all_ok &= render_and_save(L"24_left_rail_collapsed_and_capsule.png", 21.8f);

    // 25. v1.5.0 Floating Local 3-Vendor Account Switcher Popover (Images 4 & 6)
    reset_view();
    app.state.active_thread_id = "pm";
    app.state.left_open = true;
    app.state.left_anim = 1.0f;
    app.state.ov.account_popover_open = true;
    app.state.ov.account_popover_anim = 1.0f;
    all_ok &= render_and_save(L"25_account_switcher_popover.png", 22.4f);

    // 26..32: All 7 Settings Observatory Pages (1:1 visual audit against user's 9 screenshots!)
    const wchar_t* set_shots[7] = {
        L"26_settings_accounts_quota.png",
        L"28_settings_director_profile.png",
        L"27_settings_general_layout.png",
        L"29_settings_composer_keys.png",
        L"30_settings_risk_redlines.png",
        L"31_settings_relay_gates.png",
        L"32_settings_tide_gateway.png"
    };
    for (int st_tab = 0; st_tab < 7; ++st_tab) {
        reset_view();
        app.state.ov.settings_open = true;
        app.state.ov.settings_anim = 1.0f;
        app.state.ov.settings_tab = st_tab;
        all_ok &= render_and_save(set_shots[st_tab], 23.0f + st_tab * 0.4f);
    }

    // 33 & 34: v1.2.1 Star-Orbit Causal Topology & Full-Spectrum Review Triage Workbench (Expanded + Viewed Tab)
    reset_view();
    app.state.active_thread_id = "art3d";
    app.state.right_open = true;
    app.state.right_anim = 1.0f;
    app.state.lens_tab = 0;
    app.state.ov.review_triage_tab = 0;
    for (const auto& n : app.state.all_dag_tasks) {
        if (n.triage_bucket == "active" && n.status == "review") {
            app.state.ov.expanded_review_code = n.code;
            break;
        }
    }
    if (app.state.ov.expanded_review_code.empty() && !app.state.all_dag_tasks.empty()) {
        app.state.ov.expanded_review_code = app.state.all_dag_tasks.front().code;
    }
    all_ok &= render_and_save(L"33_lens_orbit_review_expanded.png", 26.2f);

    app.state.ov.expanded_review_code.clear();
    app.state.ov.review_triage_tab = 1;
    all_ok &= render_and_save(L"34_lens_orbit_review_viewed_tab.png", 26.6f);

    reset_view();
    app.state.active_thread_id = "maint";
    app.state.ov.workspace_only_active = true;
    app.state.ov.workspace_only_name = "starfield-shooter";
    app.chrome.open_new_seat_modal(app.state, "ws_isolated");
    app.state.ov.new_seat_name = L"Game Logic";
    app.state.ov.new_seat_plat_idx = 1;
    all_ok &= render_and_save(L"35_new_seat_modal.png", 27.0f);

    reset_view();
    app.state.active_thread_id = "maint";
    app.state.right_open = true;
    app.state.right_anim = 1.0f;
    app.state.lens_tab = 4;
    app.state.focus = StudioState::FocusTarget::ConPtyInput;
    app.state.ov.conpty_cmd_text = L"npm run build";
    app.state.ov.cur_conpty_cmd.move_to_end(app.state.ov.conpty_cmd_text);
    all_ok &= render_and_save(L"36_conpty_command_bar.png", 27.4f);

    // 37..40: v1.5.0 Dual-Section Collab Rooms, Consensus+Blocker Room Stage, Best-of-3 Composer & Pulse Sync Timeline
    reset_view();
    app.state.left_open = true;
    app.state.left_anim = 1.0f;
    app.state.ov.collab.left_section = 1;
    app.state.ov.collab.collab_rooms = {
        { "CR-task01", "task_long", "ws_core", "Lock-Free Ring Buffer & Contract Sync", "T-1002", "pm", "ACTIVE", 2, 4, "", {}, "", 0, 6, "Core seat aligning 64B cache-line atomics", 0, { { "pm", "AGY", "", "Lead" }, { "core", "Codex", "", "Core" } } },
        { "CR-disc02", "temp_discuss", "ws_core", "Shared Util Extraction & Anti-Rewrite Alignment", "T-1003", "core", "CONCLUDED_UNREAD", 2, 4, "Extract clamp/hash into util/common.mjs with zero duplicate definitions", { { "core", "Export shared util contracts" }, { "frontend", "Adopt shared util imports" } }, "", 0, 5, "Consensus plan locked; immediate zero-wait execution", 0, { { "pm", "AGY", "", "Lead" }, { "core", "Codex", "", "Core" }, { "frontend", "DSH", "", "Frontend" } } },
        { "CR-blk03",  "temp_discuss", "ws_core", "Upstream Schema Change Conflict", "T-1006", "frontend", "BLOCKED_ALERT", 4, 4, "", {}, "4 auto-turns reached without alignment; awaiting Lead ruling", 0, 7, "⚠ 4-turn circuit breaker tripped", 0, { { "frontend", "DSH", "", "Frontend" }, { "core", "Codex", "", "Core" } } },
        { "CR-arch04", "temp_discuss", "ws_core", "Isolated Workspace Filter Verification", "T-1007", "maint", "ARCHIVED", 1, 4, "Zero host leakage verified", { { "maint", "Cleanroom audit complete" } }, "", 1, 4, "Archived with 100% lossless history", 0, { { "maint", "AGY", "", "Platform" } } }
    };
    all_ok &= render_and_save(L"37_left_dual_section_rooms.png", 27.8f);

    app.state.left_open = false;
    app.state.left_anim = 0.0f;
    app.state.ov.collab.active_room_id = "CR-disc02";
    app.state.ov.collab.active_room_detail = app.state.ov.collab.collab_rooms[1];
    app.state.ov.collab.active_room_msgs = {
        { 1, "agent", "core", "Codex", "Proposing shared `clampValue` and `sha256Hex` in `util/common.mjs` to eliminate duplicate helpers.", "open_topic", "17:12", "", {} },
        { 2, "agent", "frontend", "DSH", "Agreed. Removing local duplicate helpers and switching directly to `util/common.mjs`.", "turn", "17:13", "", {} },
        { 3, "system", "core", "Consensus", "《讨论共识：最终实施方案与分工卡》", "consensus_card", "17:14", "Unify clampValue/sha256Hex in util/common.mjs & register in shared_contracts; execute immediately.", { { "core (Codex)", "Export util/common.mjs & update shared_contracts" }, { "frontend (DeepSeek)", "Remove duplicates & pass Gatekeeper" } } },
        { 4, "director", "Studio Lead", "Director", "Clean plan. Keep each module <= 500 lines and run Gatekeeper before commit.", "director_turn", "17:15", "", {} }
    };
    all_ok &= render_and_save(L"38_collab_room_consensus_blocker.png", 28.2f);

    reset_view();
    app.state.active_thread_id = "maint";
    app.state.ov.collab.quote_chips[0] = { { "Lead Architect", "Reuse util/common.mjs — zero duplicate helpers or wholesale rewrites" } };
    app.state.ov.collab.send_mode = "steer";
    app.state.composer_text[0] = L"Verify util/common.mjs exported symbols\nLine 2: Confirm shared_contracts synced\nLine 3: Run anti-reinvention gate @";
    app.state.ov.collab.ws_recent_files = { "src/util/common.mjs", "src/kernel/pulse_sync.cpp", "src/kernel/gatekeeper_antireinvent.cpp" };
    app.state.intent_menu_open = true;
    app.state.intent_mode = 1;
    app.state.intent_pane = 0;
    all_ok &= render_and_save(L"39_composer_multiline_quote_slash.png", 28.6f);

    reset_view();
    app.state.active_thread_id = "maint";
    app.state.ov.collab.left_section = 1;
    app.state.ov.collab.active_room_id = "CR-disc02";
    app.state.right_open = true;
    app.state.right_anim = 1.0f;
    app.state.lens_tab = 5;
    app.state.ov.collab.pulse_latest_seq = 128;
    app.state.ov.collab.shared_contracts_count = 6;
    app.state.ov.collab.pulse_events = {
        { 128, "core",     "方案共识", "T-1003", "CR-disc02", "Shared util extraction aligned into util/common.mjs", "Immediate zero-wait execution", 0 },
        { 127, "frontend", "阻碍告警", "T-1006", "CR-blk03",  "Upstream schema conflict · 4-turn circuit breaker", "Awaiting Lead ruling", 0 },
        { 126, "pm",       "门禁通过", "T-1002", "",          "Code gate + Anti-Reinvention gate 100% PASS", "Green ticket signed", 0 }
    };
    all_ok &= render_and_save(L"40_lens_pulse_timeline.png", 29.0f);

    return all_ok ? 0 : 2;
}

} // namespace shuji::studio_host
