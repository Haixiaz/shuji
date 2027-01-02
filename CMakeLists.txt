cmake_minimum_required(VERSION 3.24)
cmake_policy(SET CMP0091 NEW)
project(ShuJiNative VERSION 1.5.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(SHUJI_BIN_OUT_DIR "${CMAKE_BINARY_DIR}/bin_out" CACHE PATH "Output directory for ShuJi binaries")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${SHUJI_BIN_OUT_DIR}")
foreach(cfg Debug Release RelWithDebInfo MinSizeRel)
    string(TOUPPER ${cfg} CFG_UPPER)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CFG_UPPER} "${SHUJI_BIN_OUT_DIR}")
endforeach()

add_compile_definitions(
    UNICODE
    _UNICODE
    NOMINMAX
    WIN32_LEAN_AND_MEAN
    WINVER=0x0A00
    _WIN32_WINNT=0x0A00
)

if(MSVC)
    add_compile_options(/utf-8 /W3 /EHsc /permissive- /Brepro)
    add_compile_options("$<$<CONFIG:Release>:/O2>")
    add_compile_options("$<$<CONFIG:Debug>:/Zi>")
    add_link_options(/BREPRO "$<$<CONFIG:Debug>:/DEBUG>")
endif()

set(SHUJI_COMMON_INC "${CMAKE_SOURCE_DIR}/src")

set(SHUJI_ICON_RC "")
if(EXISTS "${CMAKE_SOURCE_DIR}/res/shuji.ico")
    set(SHUJI_ICON_RC "${CMAKE_SOURCE_DIR}/res/shuji.rc")
endif()

# ---------------------------------------------------------------------------
# 1. shujid.exe v1.5.0 — Headless Native Microkernel + 6-Tool MCP + E2EE :18792 + ConPTY
# ---------------------------------------------------------------------------
add_executable(shujid
    third_party/zstddeclib.c
    src/kernel/gatekeeper_code.cpp
    src/kernel/gatekeeper_media_art.cpp
    src/kernel/db_schema.cpp
    src/kernel/db_snapshot_ws.cpp
    src/kernel/db_messages.cpp
    src/kernel/db_workflow.cpp
    src/kernel/lb_http.cpp
    src/kernel/lb_telemetry.cpp
    src/kernel/lb_dispatch.cpp
    src/kernel/lb_convs.cpp
    src/kernel/lb_session_agy_codex.cpp
    src/kernel/lb_session_dsh.cpp
    src/kernel/lb_board_git_media.cpp
    src/kernel/lb_git_diff.cpp
    src/kernel/lb_plugins.cpp
    src/kernel/local_accounts.cpp
    src/kernel/local_accounts_switch.cpp
    src/kernel/local_approvals.cpp
    src/kernel/review_triage.cpp
    src/kernel/shujid_rpc.cpp
    src/kernel/shujid_collab_rpc.cpp
    src/kernel/shujid_sync.cpp
    src/kernel/shujid_mobile_media.cpp
    src/kernel/shujid_mobile_rpc.cpp
    src/kernel/db_collab_pulse.cpp
    src/kernel/db_pulse_contracts.cpp
    src/kernel/collab_room_router.cpp
    src/kernel/shujid_graph_rpc.cpp
    src/kernel/pulse_sync.cpp
    src/kernel/gatekeeper_antireinvent.cpp
    src/kernel/plan_autofanout.cpp
    src/kernel/seat_conpty_rpc.cpp
    src/kernel/shujid_main.cpp
    ${SHUJI_ICON_RC}
)
if(MSVC)
    set_source_files_properties(third_party/zstddeclib.c PROPERTIES COMPILE_OPTIONS "/W0")
endif()
target_compile_definitions(shujid PRIVATE SHUJI_RC_TARGET_KERNEL=1)
target_include_directories(shujid PRIVATE ${SHUJI_COMMON_INC} "${CMAKE_SOURCE_DIR}/third_party")
target_link_libraries(shujid PRIVATE
    winsqlite3 bcrypt ws2_32 winhttp windowscodecs
    mfplat mfreadwrite mfuuid ole32 shell32 shlwapi advapi32
)

# ---------------------------------------------------------------------------
# 2. shuji-studio.exe v1.5.0 — Pure Native D3D11/HLSL + Direct2D 1.3 + DirectComposition
# ---------------------------------------------------------------------------
add_executable(shuji-studio WIN32
    src/studio/gpu_init.cpp
    src/studio/gpu_frame.cpp
    src/studio/gpu_glass_text.cpp
    src/studio/media_scrub.cpp
    src/studio/ui_data.cpp
    src/studio/ui_primitives.cpp
    src/studio/ui_vector_icons.cpp
    src/studio/ui_stage_exec.cpp
    src/studio/ui_thread_header_body.cpp
    src/studio/ui_thread_cards.cpp
    src/studio/ui_composer_crown.cpp
    src/studio/ui_modals_intro.cpp
    src/studio/ui_left_veil.cpp
    src/studio/ui_right_lens.cpp
    src/studio/ui_lens_orbit_review.cpp
    src/studio/ui_astrolabe_tide.cpp
    src/studio/ui_pulse_sync.cpp
    src/studio/ui_i18n_core.cpp
    src/studio/ui_i18n_settings.cpp
    src/studio/ui_i18n_orbit.cpp
    src/studio/ui_risk_approval.cpp
    src/studio/ui_account_popover.cpp
    src/studio/ui_settings_modal.cpp
    src/studio/ui_settings_pages.cpp
    src/studio/ui_settings_pages_guard.cpp
    src/studio/ui_overlay_input.cpp
    src/studio/ui_actions.cpp
    src/studio/ui_input_mouse.cpp
    src/studio/ui_input_key.cpp
    src/studio/ui_modes_sea.cpp
    src/studio/ui_modes_orbit.cpp
    src/studio/ui_conv_picker.cpp
    src/studio/ui_new_seat_modal.cpp
    src/studio/ui_conpty_bar.cpp
    src/studio/ui_left_collab_rooms.cpp
    src/studio/ui_collab_room_view.cpp
    src/studio/ui_composer_editor.cpp
    src/studio/ui_lens_pulse.cpp
    src/studio/ui_graph_actions.cpp
    src/mandate_core/mandate_db.cpp
    src/mandate_core/mandate_sync_bus.cpp
    src/mandate_ui/mandate_board_view.cpp
    src/mandate_ui/studio_mandate_bridge.cpp
    src/studio/ui_celestial_mandate.cpp
    src/studio/ui_celestial_rows.cpp
    src/studio/ui_orbit_hdr_layout.cpp
    src/studio/ui_orbit_3d_constellation.cpp
    src/studio/ui_orbit_planet_holo.cpp
    src/studio/ui_orbit_right_scroll.cpp
    src/studio/ui_orbit_ultra.cpp
    src/studio/ui_orbit_ultra_input.cpp
    src/studio/ui_mainseat_mandate_pop.cpp
    src/studio/ui_lens_orbit_mandate.cpp
    src/studio/studio_win_notify.cpp
    src/studio/icon_export.cpp
    src/studio/studio_wndproc.cpp
    src/studio/studio_capture.cpp
    src/studio/studio_main.cpp
    ${SHUJI_ICON_RC}
)
target_compile_definitions(shuji-studio PRIVATE SHUJI_ENABLE_MANDATE_TAB=1)
target_include_directories(shuji-studio PRIVATE ${SHUJI_COMMON_INC})
target_link_libraries(shuji-studio PRIVATE
    winsqlite3
    d3d11 dxgi d3dcompiler d2d1 dwrite dcomp dwmapi dxguid
    mfplat mfreadwrite mfuuid windowscodecs bcrypt imm32 comdlg32
    ole32 shell32 shlwapi user32 gdi32
)

# ---------------------------------------------------------------------------
# 3. shuji-tide.exe v1.5.0 — Minimalist 4px Bottom-Edge Click-Through Star-Arc Companion
# ---------------------------------------------------------------------------
add_executable(shuji-tide WIN32
    src/tide/tide_main.cpp
    ${SHUJI_ICON_RC}
)
target_compile_definitions(shuji-tide PRIVATE SHUJI_RC_TARGET_TIDE=1)
target_include_directories(shuji-tide PRIVATE ${SHUJI_COMMON_INC})
target_link_libraries(shuji-tide PRIVATE
    d3d11 dxgi d2d1 dcomp user32 shell32 ole32
)

# ---------------------------------------------------------------------------
# 4. shuji-uninstall.exe v1.5.0 — Pure Native Win32 Uninstaller
# ---------------------------------------------------------------------------
if(EXISTS "${CMAKE_SOURCE_DIR}/installer/uninstall_main.cpp")
add_executable(shuji-uninstall WIN32
    installer/uninstall_main.cpp
    ${SHUJI_ICON_RC}
)
target_compile_definitions(shuji-uninstall PRIVATE SHUJI_RC_TARGET_UNINSTALL=1)
target_include_directories(shuji-uninstall PRIVATE ${SHUJI_COMMON_INC})
target_link_libraries(shuji-uninstall PRIVATE
    user32 shell32 advapi32 ole32 shlwapi d2d1 dwrite
)
endif()

# ---------------------------------------------------------------------------
# 5. ShuJi-Setup (Offline Native Installer, built once payload_embedded.hpp exists)
# ---------------------------------------------------------------------------
if(EXISTS "${CMAKE_SOURCE_DIR}/installer/setup_main.cpp" AND EXISTS "${CMAKE_BINARY_DIR}/generated/payload_embedded.hpp")
add_executable(shuji-setup WIN32
    third_party/zstddeclib.c
    installer/setup_main.cpp
    ${SHUJI_ICON_RC}
)
if(MSVC)
    set_source_files_properties(third_party/zstddeclib.c PROPERTIES COMPILE_OPTIONS "/W0")
endif()
target_include_directories(shuji-setup PRIVATE
    ${SHUJI_COMMON_INC}
    "${CMAKE_SOURCE_DIR}/third_party"
    "${CMAKE_BINARY_DIR}/generated"
)
target_link_libraries(shuji-setup PRIVATE
    d2d1 dwrite dwmapi windowscodecs user32 gdi32 shell32 ole32 uuid advapi32 shlwapi comdlg32 bcrypt
)
target_compile_definitions(shuji-setup PRIVATE SHUJI_RC_TARGET_SETUP=1)
set_target_properties(shuji-setup PROPERTIES OUTPUT_NAME "ShuJi-Setup-v1.5.0-win64")
endif()
