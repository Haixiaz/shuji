#pragma once
// StudioApp Core Host Context, Daemon/Tide Watchdog & Inline IME Helpers for shuji-studio.exe v1.1.0
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>
#include <imm.h>
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../common/ipc_pipe.hpp"
#include "../common/win_util.hpp"
#include "../kernel/workspace_filter.hpp"
#include "gpu_renderer.hpp"
#include "icon_export.hpp"
#include "media_scrub.hpp"
#include "ui_chrome.hpp"
#include "ui_types.hpp"
#ifdef SHUJI_ENABLE_MANDATE_TAB
#include "../mandate_core/mandate_sync_bus.hpp"
#include "../mandate_ui/mandate_board_view.hpp"
#include <memory>
#endif

namespace shuji::studio_host {

constexpr const wchar_t* kStudioWindowClass = L"ShuJiStudioNativeV1";
constexpr const wchar_t* kTideWindowClass   = L"ShuJiTideBarV1";

inline std::wstring resolve_studio_window_class() {
    std::string ws_hash = workspace_only_hash10();
    if (!ws_hash.empty()) return std::wstring(kStudioWindowClass) + L"_" + utf8_to_wide(ws_hash);
    std::string pipe_ov = get_env_utf8(L"SHUJI_PIPE_NAME_OVERRIDE");
    if (!pipe_ov.empty()) {
        uint32_t h = 2166136261u;
        for (unsigned char c : pipe_ov) { h ^= c; h *= 16777619u; }
        wchar_t buf[20];
        std::swprintf(buf, 20, L"_OV_%08X", h);
        return std::wstring(kStudioWindowClass) + buf;
    }
    return kStudioWindowClass;
}
constexpr UINT WM_SHUJI_WAKE         = WM_APP + 77;
constexpr UINT WM_SHUJI_SNAPSHOT     = WM_APP + 78;
constexpr UINT WM_SHUJI_CONVS        = WM_APP + 79;
constexpr UINT WM_SHUJI_TRAY         = WM_APP + 80;
constexpr UINT WM_SHUJI_MANDATE_SNAP = WM_APP + 81;
constexpr UINT kTrayIconId           = 1001;

enum TrayCmd : UINT {
    kTrayShowToggle  = 40001,
    kTrayModeSea     = 40002,
    kTrayModeStage   = 40003,
    kTrayModeOrbit   = 40004,
    kTrayPureCanvas  = 40005,
    kTrayReplayIntro = 40006,
    kTraySyncNow     = 40007,
    kTrayExit        = 40008,
    kTraySettings    = 40009
};

struct StudioApp {
    HINSTANCE hinst = nullptr;
    HWND hwnd = nullptr;
    GpuRenderer gpu;
    MediaScrubber media;
    StudioChrome chrome;
    StudioState state;

    float dpi = 96.0f;
    uint32_t win_w = 1440;
    uint32_t win_h = 900;
    bool running = true;
    bool force_quit = false;
    bool tray_added = false;
    bool tray_hint_shown = false;
    HICON tray_hicon = nullptr;
    UINT wm_taskbar_created = 0;
    bool active_input = true;
    double last_input_s = 0.0;
    std::wstring opened_media_path;
    std::chrono::steady_clock::time_point start_tp;

    std::mutex snap_mtx;
    Json pending_snap;
    bool has_pending_snap = false;
    Json pending_convs;
    bool has_pending_convs = false;
    std::atomic<int64_t> last_snap_revision{ 0 };
    std::atomic<bool> window_hidden_or_min{ false };
    std::atomic<bool> stop_poller{ false };
    std::thread poller_thread;
#ifdef SHUJI_ENABLE_MANDATE_TAB
    std::unique_ptr<mandate::MandateSyncBus> mandate_bus;
    mandate_ui::MandateBoardView mandate_view;
    std::mutex mandate_snap_mu;
    mandate::MandateSnapshot pending_mandate_snap;
    bool has_pending_mandate_snap = false;
#endif
};

extern StudioApp* g_app;

inline std::filesystem::path studio_prefs_path() {
    return resolve_state_dir() / L"studio_prefs.json";
}

inline void load_studio_prefs(StudioState& st) {
    std::string raw = read_text_file(studio_prefs_path());
    Json j;
    if (raw.empty() || !Json::parse(raw, j) || !j.is_object()) {
        st.onboarded = false;
        st.view_mode = kViewStage;
        st.sea_anim = 0.0f;
        st.orbit_anim = 0.0f;
        return;
    }
    st.onboarded = j.get_bool("onboarded", false);
    st.view_mode = static_cast<int>(std::clamp<int64_t>(j.get_int("view_mode", kViewStage), 0, 2));
    st.sea_anim   = (st.view_mode == kViewSea) ? 1.0f : 0.0f;
    st.orbit_anim = (st.view_mode == kViewOrbit) ? 1.0f : 0.0f;
    st.rail_pinned = j.get_bool("rail_pinned", false);
    st.left_open = st.rail_pinned;
    st.ov.prevent_sleep = j.get_bool("prevent_sleep", true);
    st.ov.close_to_tray = j.get_bool("close_to_tray", true);
    st.ov.play_intro_on_launch = j.get_bool("play_intro_on_launch", true);
    std::string def_lang = (GetUserDefaultUILanguage() == 0x0804) ? "zh-CN" : "en-US";
    std::string l = j.get_str("ui_language", def_lang);
    st.ov.ui_language = (l == "zh-CN" || l == "en-US") ? l : def_lang;
    if (st.ov.prevent_sleep) SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED);
    const Json& cws = j.at_or_null("collapsed_ws_ids");
    if (cws.is_array()) {
        st.ov.collapsed_ws_ids.clear();
        for (const auto& el : cws.as_array()) {
            if (el.is_string() && !el.as_string().empty()) st.ov.collapsed_ws_ids.insert(el.as_string());
        }
    }
    std::string saved_tid = j.get_str("active_thread_id", "");
    if (!saved_tid.empty()) st.active_thread_id = saved_tid;
}

inline void save_studio_prefs(const StudioState& st) {
    Json j = Json::object();
    j["onboarded"] = st.onboarded;
    j["view_mode"] = static_cast<int64_t>(st.view_mode);
    j["active_thread_id"] = st.active_thread_id;
    j["rail_pinned"] = st.rail_pinned;
    j["prevent_sleep"] = st.ov.prevent_sleep;
    j["close_to_tray"] = st.ov.close_to_tray;
    j["play_intro_on_launch"] = st.ov.play_intro_on_launch;
    j["ui_language"] = st.ov.ui_language;
    Json cws = Json::array();
    for (const auto& id : st.ov.collapsed_ws_ids) cws.push_back(id);
    j["collapsed_ws_ids"] = std::move(cws);
    j["version"] = "1.5.0";
    write_text_file(studio_prefs_path(), j.dump());
}

inline void sync_active_media_scrubber(StudioApp* app) {
    if (!app || app->state.active_video_path.empty()) return;
    std::wstring wp = utf8_to_wide(app->state.active_video_path);
    if (wp == app->opened_media_path) return;
    if (!std::filesystem::exists(wp)) return;
    if (app->media.open(wp)) {
        app->opened_media_path = wp;
        app->state.shot_duration = app->media.duration();
    }
}

inline void fetch_local_convs_blocking(StudioApp* app) {
    Json resp;
    if (pipe_rpc_call("list_local_conversations", Json::object(), resp, 4000) && !app->stop_poller.load()) {
        {
            std::lock_guard<std::mutex> lk(app->snap_mtx);
            app->pending_convs = std::move(resp);
            app->has_pending_convs = true;
        }
        if (app->hwnd) PostMessageW(app->hwnd, WM_SHUJI_CONVS, 0, 0);
    }
}

inline float get_window_dpi(HWND hwnd) {
    UINT d = GetDpiForWindow(hwnd);
    return d >= 96 ? static_cast<float>(d) : 96.0f;
}

inline void ensure_shujid_running() {
    Json resp;
    if (pipe_rpc_call("ping", Json::object(), resp, 150)) return;

    wchar_t exe_path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    auto bin_dir = std::filesystem::path(exe_path).parent_path();
    auto daemon_exe = bin_dir / L"shujid.exe";
    if (!std::filesystem::exists(daemon_exe)) return;

    std::wstring cmd = L"\"" + daemon_exe.wstring() + L"\" --daemon";
    if (WorkspaceIsolation::is_active()) {
        cmd += L" --workspace-only \"" + utf8_to_wide(WorkspaceIsolation::workspace_dir()) + L"\"";
        cmd += WorkspaceIsolation::is_privacy_mask_enabled() ? L" --privacy-mask" : L" --no-privacy-mask";
    }
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr,
                       bin_dir.c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
        for (int i = 0; i < 12; ++i) {
            Sleep(50);
            if (pipe_rpc_call("ping", Json::object(), resp, 100)) break;
        }
    }
}

// Automatic guardian keep-alive for shuji-tide.exe companion bar!
inline void ensure_tide_running() {
    if (WorkspaceIsolation::is_active()) return;
    if (FindWindowW(kTideWindowClass, nullptr)) return;
    wchar_t exe_path[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
    auto bin_dir = std::filesystem::path(exe_path).parent_path();
    auto tide_exe = bin_dir / L"shuji-tide.exe";
    if (!std::filesystem::exists(tide_exe)) return;

    std::wstring cmd = L"\"" + tide_exe.wstring() + L"\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_SHOWNOACTIVATE;
    PROCESS_INFORMATION pi{};
    if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE,
                       CREATE_NO_WINDOW | DETACHED_PROCESS, nullptr,
                       bin_dir.c_str(), &si, &pi)) {
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
}

inline void stop_tide_running() {
    if (WorkspaceIsolation::is_active()) return;
    if (HWND hw = FindWindowW(kTideWindowClass, nullptr)) {
        PostMessageW(hw, WM_CLOSE, 0, 0);
    }
}

inline void position_ime_candidate(StudioApp* app) {
    if (!app || !app->hwnd) return;
    HIMC himc = ImmGetContext(app->hwnd);
    if (!himc) return;
    const float scale = app->dpi / 96.0f;
    const float dip_w = static_cast<float>(app->win_w) / scale;
    const float dip_h = static_cast<float>(app->win_h) / scale;

    POINT pt{};
    if (app->state.focus == StudioState::FocusTarget::WsRename) {
        const auto& r = app->state.ws_edit_rect;
        float rx = (r.right > r.left) ? r.left + 8.0f : 48.0f;
        float ry = (r.bottom > r.top) ? r.bottom + 2.0f : 140.0f;
        pt.x = static_cast<LONG>(rx * scale);
        pt.y = static_cast<LONG>(ry * scale);
    } else if (app->state.focus == StudioState::FocusTarget::LineAnnot) {
        const auto& r = app->state.annot_rect;
        float rx = (r.right > r.left) ? r.left + 48.0f : dip_w * 0.36f;
        float ry = (r.bottom > r.top) ? r.bottom + 2.0f : dip_h * 0.56f;
        pt.x = static_cast<LONG>(rx * scale);
        pt.y = static_cast<LONG>(ry * scale);
    } else if (app->state.focus == StudioState::FocusTarget::ApprovalInput) {
        const auto& r = app->state.ov.approval_input_rect;
        pt.x = static_cast<LONG>(((r.right > r.left) ? r.left + 12.0f : dip_w * 0.32f) * scale);
        pt.y = static_cast<LONG>(((r.bottom > r.top) ? r.bottom + 2.0f : dip_h - 140.0f) * scale);
    } else if (app->state.focus == StudioState::FocusTarget::SettingsSearch) {
        const auto& r = app->state.ov.settings_search_rect;
        pt.x = static_cast<LONG>(((r.right > r.left) ? r.left + 24.0f : dip_w * 0.20f) * scale);
        pt.y = static_cast<LONG>(((r.bottom > r.top) ? r.bottom + 2.0f : 180.0f) * scale);
    } else if (app->state.focus == StudioState::FocusTarget::SettingsProfileField) {
        const auto& r = app->state.ov.settings_profile_rect;
        pt.x = static_cast<LONG>(((r.right > r.left) ? r.left + 10.0f : dip_w * 0.55f) * scale);
        pt.y = static_cast<LONG>(((r.bottom > r.top) ? r.bottom + 2.0f : 260.0f) * scale);
    } else if (app->state.focus == StudioState::FocusTarget::SettingsAddAccName ||
               app->state.focus == StudioState::FocusTarget::SettingsAddAccEmail ||
               app->state.focus == StudioState::FocusTarget::SettingsAddAccTier) {
        int idx = (app->state.focus == StudioState::FocusTarget::SettingsAddAccName) ? 0
                : ((app->state.focus == StudioState::FocusTarget::SettingsAddAccEmail) ? 1 : 2);
        const auto& r = app->state.ov.add_acc_rects[idx];
        pt.x = static_cast<LONG>(((r.right > r.left) ? r.left + 8.0f : dip_w * 0.45f) * scale);
        pt.y = static_cast<LONG>(((r.bottom > r.top) ? r.bottom + 2.0f : 380.0f) * scale);
    } else if (app->state.focus == StudioState::FocusTarget::ConPtyInput) {
        const auto& r = app->state.ov.conpty_cmd_rect;
        pt.x = static_cast<LONG>(((r.right > r.left) ? r.left + 8.0f : dip_w - 330.0f) * scale);
        pt.y = static_cast<LONG>(((r.bottom > r.top) ? r.top - 24.0f : dip_h - 80.0f) * scale);
    } else if (app->state.focus == StudioState::FocusTarget::NewRoomTitle ||
               app->state.focus == StudioState::FocusTarget::NewRoomTopic) {
        const auto& r = (app->state.focus == StudioState::FocusTarget::NewRoomTopic)
            ? app->state.ov.collab.new_room_topic_rc : app->state.ov.collab.new_room_title_rc;
        pt.x = static_cast<LONG>(((r.right > r.left) ? r.left + 12.0f : dip_w * 0.40f) * scale);
        pt.y = static_cast<LONG>(((r.bottom > r.top) ? r.bottom + 2.0f : dip_h * 0.50f) * scale);
    } else if (app->state.focus == StudioState::FocusTarget::NewSeatName ||
               app->state.focus == StudioState::FocusTarget::NewSeatPrompt) {
        const auto& r = (app->state.focus == StudioState::FocusTarget::NewSeatPrompt)
            ? app->state.ov.new_seat_prompt_rect : app->state.ov.new_seat_name_rect;
        pt.x = static_cast<LONG>(((r.right > r.left) ? r.left + 12.0f : dip_w * 0.40f) * scale);
        pt.y = static_cast<LONG>(((r.bottom > r.top) ? r.bottom + 2.0f : dip_h * 0.50f) * scale);
    } else {
        int pane = (app->state.split_open && app->state.active_pane == 1) ? 1 : 0;
        const auto& r = app->state.composer_rect[pane];
        float rx = (r.right > r.left) ? r.left + 12.0f : std::max(140.0f, dip_w * (pane == 1 ? 0.56f : 0.24f));
        float ry = (r.bottom > r.top) ? r.top + 24.0f : (dip_h - 60.0f);
        pt.x = static_cast<LONG>(rx * scale);
        pt.y = static_cast<LONG>(ry * scale);
    }

    COMPOSITIONFORM cf{};
    cf.dwStyle = CFS_POINT;
    cf.ptCurrentPos = pt;
    ImmSetCompositionWindow(himc, &cf);

    CANDIDATEFORM cand{};
    cand.dwIndex = 0;
    cand.dwStyle = CFS_CANDIDATEPOS;
    cand.ptCurrentPos = pt;
    ImmSetCandidateWindow(himc, &cand);
    ImmReleaseContext(app->hwnd, himc);
}

inline std::wstring read_ime_str(HIMC himc, DWORD flag) {
    LONG bytes = ImmGetCompositionStringW(himc, flag, nullptr, 0);
    if (bytes <= 0) return {};
    std::wstring out(static_cast<size_t>(bytes) / sizeof(wchar_t), L'\0');
    ImmGetCompositionStringW(himc, flag, out.data(), static_cast<DWORD>(bytes));
    return out;
}

inline void mark_activity(StudioApp* app) {
    if (!app) return;
    double elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - app->start_tp).count();
    app->last_input_s = elapsed;
    app->active_input = true;
}

inline void enable_dark_win32_menus() {
    HMODULE hUx = LoadLibraryW(L"uxtheme.dll");
    if (!hUx) return;
    using SetPreferredAppModeFn = int(WINAPI*)(int);
    using FlushMenuThemesFn = void(WINAPI*)();
    auto fnSet = reinterpret_cast<SetPreferredAppModeFn>(GetProcAddress(hUx, MAKEINTRESOURCEA(135)));
    auto fnFlush = reinterpret_cast<FlushMenuThemesFn>(GetProcAddress(hUx, MAKEINTRESOURCEA(136)));
    if (fnSet) fnSet(2 /*ForceDark*/);
    if (fnFlush) fnFlush();
}

inline void build_shader_params(StudioApp* app, float elapsed_s, ShaderParams& sp) {
    sp = ShaderParams{};
    sp.time = elapsed_s;
    sp.stream_energy = app->state.stream_energy;
    sp.mouse_x = app->state.mouse_nx;
    sp.mouse_y = app->state.mouse_ny;
    sp.handoff = app->state.handoff_wave;
    sp.pure = app->state.pure_anim;
    sp.ripple_u = app->state.ripple_u;
    sp.ripple_v = app->state.ripple_v;
    sp.ripple_age = app->state.ripple_age;
    sp.ripple_active = app->state.ripple_active ? 1.0f : 0.0f;
    sp.sea_drop = app->state.sea_anim;
    sp.orbit_dome = app->state.orbit_anim;
    if (app->state.intro_active) {
        float ip = std::clamp(app->state.intro_elapsed / std::max(0.1f, app->state.intro_duration), 0.0f, 1.0f);
        sp.intro_p = std::max(0.001f, ip);
    } else {
        sp.intro_p = 0.0f;
    }
    app->chrome.populate_gpu_stars(app->state, app->gpu.dip_width(), app->gpu.dip_height(), elapsed_s, sp);
}

void add_tray_icon(StudioApp* app);
void remove_tray_icon(StudioApp* app);
void hide_to_tray(StudioApp* app);
void restore_from_tray(StudioApp* app, bool play_intro);
void show_tray_menu(StudioApp* app);
LRESULT CALLBACK StudioWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
int run_capture_verification(StudioApp& app, const std::wstring& out_dir);
bool show_blocker_balloon_toast(StudioApp* app, const std::string& room_id, const std::string& title, const std::string& summary);
void check_and_fire_blocker_toasts(StudioApp* app);
void handle_blocker_balloon_click(StudioApp* app);
int run_blocker_toast_selftest(StudioApp& app, const std::wstring& receipt_path);

} // namespace shuji::studio_host
