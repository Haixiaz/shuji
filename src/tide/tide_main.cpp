// shuji-tide.exe v1.3.1 — Minimalist 4px Bottom-Edge Click-Through Star-Arc Companion
// Pure Windows Native C++20 + Direct3D 11 + Direct2D 1.1 + DirectComposition (Zero Web/HTML/JS, <10MB RAM).
// Dynamic 2~4 FPS (~3.0 FPS / 330ms) idle throttling + instant 30 FPS boost on cursor proximity!
#include <windows.h>
#include <wrl/client.h>
#include <d3d11_1.h>
#include <dxgi1_4.h>
#include <d2d1_1.h>
#include <dcomp.h>
#include <shellapi.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

#include "../common/ipc_pipe.hpp"
#include "../common/win_util.hpp"

namespace {

constexpr const wchar_t* kTideWindowClass = L"ShuJiTideBarV1";
constexpr const wchar_t* kStudioWindowClass = L"ShuJiStudioNativeV1";
constexpr UINT WM_SHUJI_WAKE = WM_APP + 77;
constexpr UINT_PTR kTickTimerId = 1;
constexpr UINT kIdleTimerMs = 330;   // ~3.03 FPS idle power saving (strictly within 2~4 FPS spec)
constexpr UINT kActiveTimerMs = 33;  // ~30.3 FPS silky hover glow & exact 180ms edge-wake

struct TideBar {
    HWND hwnd = nullptr;
    uint32_t width_px = 1920;
    uint32_t height_px = 4;

    Microsoft::WRL::ComPtr<ID3D11Device> d3d_dev;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_ctx;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swap_chain;
    Microsoft::WRL::ComPtr<IDCompositionDevice> dcomp_dev;
    Microsoft::WRL::ComPtr<IDCompositionTarget> dcomp_target;
    Microsoft::WRL::ComPtr<IDCompositionVisual> dcomp_visual;
    Microsoft::WRL::ComPtr<ID2D1Factory1> d2d_factory;
    Microsoft::WRL::ComPtr<ID2D1Device> d2d_dev;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext> d2d_ctx;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> target_bmp;

    std::atomic<int> agy_pct{ 0 };
    std::atomic<int> codex_pct{ 0 };
    std::atomic<int> dsh_pct{ 0 };
    std::atomic<bool> codex_disabled{ false };
    std::atomic<bool> telemetry_dirty{ true };
    std::atomic<bool> stop_poller{ false };
    std::thread poller;

    int dwell_ms = 0;
    ULONGLONG last_tick_ms = 0;
    ULONGLONG last_wake_tick = 0;
    UINT current_timer_ms = kIdleTimerMs;
    float proximity = 0.0f;
    std::chrono::steady_clock::time_point start_tp;

    bool init_gpu(HWND wnd, uint32_t w, uint32_t h) {
        hwnd = wnd;
        width_px = std::max(64u, w);
        height_px = std::max(3u, h);

        UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0;
        if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                     &fl, 1, D3D11_SDK_VERSION, &d3d_dev, nullptr, &d3d_ctx))) {
            if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags,
                                         &fl, 1, D3D11_SDK_VERSION, &d3d_dev, nullptr, &d3d_ctx))) {
                return false;
            }
        }

        Microsoft::WRL::ComPtr<IDXGIDevice> dxgi_dev;
        Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
        Microsoft::WRL::ComPtr<IDXGIFactory2> factory;
        if (FAILED(d3d_dev.As(&dxgi_dev)) ||
            FAILED(dxgi_dev->GetAdapter(&adapter)) ||
            FAILED(adapter->GetParent(IID_PPV_ARGS(&factory)))) {
            return false;
        }

        DXGI_SWAP_CHAIN_DESC1 scd{};
        scd.Width = width_px;
        scd.Height = height_px;
        scd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        scd.SampleDesc.Count = 1;
        scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        scd.BufferCount = 2;
        scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
        scd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
        if (FAILED(factory->CreateSwapChainForComposition(dxgi_dev.Get(), &scd, nullptr, &swap_chain))) {
            return false;
        }

        if (FAILED(DCompositionCreateDevice(dxgi_dev.Get(), IID_PPV_ARGS(&dcomp_dev))) ||
            FAILED(dcomp_dev->CreateTargetForHwnd(hwnd, TRUE, &dcomp_target)) ||
            FAILED(dcomp_dev->CreateVisual(&dcomp_visual)) ||
            FAILED(dcomp_visual->SetContent(swap_chain.Get())) ||
            FAILED(dcomp_target->SetRoot(dcomp_visual.Get()))) {
            return false;
        }
        dcomp_dev->Commit();

        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&d2d_factory))) ||
            FAILED(d2d_factory->CreateDevice(dxgi_dev.Get(), &d2d_dev)) ||
            FAILED(d2d_dev->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &d2d_ctx))) {
            return false;
        }

        Microsoft::WRL::ComPtr<IDXGISurface> surf;
        if (FAILED(swap_chain->GetBuffer(0, IID_PPV_ARGS(&surf)))) return false;
        D2D1_BITMAP_PROPERTIES1 bp = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED),
            96.0f, 96.0f);
        if (FAILED(d2d_ctx->CreateBitmapFromDxgiSurface(surf.Get(), &bp, &target_bmp))) return false;
        d2d_ctx->SetTarget(target_bmp.Get());
        return true;
    }

    void render(float t) {
        if (!d2d_ctx) return;
        const float W = static_cast<float>(width_px);
        const float H = static_cast<float>(height_px);
        const float boost = 1.0f + proximity * 0.85f;
        const float breath = 0.58f + 0.14f * std::sin(t * 1.15f);

        d2d_ctx->BeginDraw();
        d2d_ctx->Clear(D2D1::ColorF(0, 0, 0, 0));

        const float x0 = W * 0.16f;
        const float x1 = W * 0.84f;
        const float span = x1 - x0;
        const float y = H - 1.5f;

        auto stop_col = [&](int pct, bool off, bool is_codex) -> D2D1_COLOR_F {
            if (off) return D2D1::ColorF(0.89f, 0.55f, 0.48f, std::min(1.0f, 0.28f * boost));
            float load = std::clamp(pct / 100.0f, 0.05f, 1.0f);
            float alpha = std::min(1.0f, (0.24f + 0.44f * load) * breath * boost);
            if (pct >= 85) return D2D1::ColorF(0.96f, 0.80f, 0.58f, alpha);
            if (is_codex) return D2D1::ColorF(0.88f, 0.78f, 0.62f, alpha);
            return D2D1::ColorF(0.48f + 0.22f * load, 0.74f + 0.14f * load, 0.98f, alpha);
        };
        D2D1_GRADIENT_STOP stops[5] = {
            { 0.00f, D2D1::ColorF(0.45f, 0.72f, 0.96f, 0.00f) },
            { 0.24f, stop_col(agy_pct.load(), false, false) },
            { 0.50f, stop_col(codex_pct.load(), codex_disabled.load(), true) },
            { 0.78f, stop_col(dsh_pct.load(), false, false) },
            { 1.00f, D2D1::ColorF(0.45f, 0.72f, 0.96f, 0.00f) }
        };
        Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
        Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
        if (SUCCEEDED(d2d_ctx->CreateGradientStopCollection(stops, 5, &sc)) &&
            SUCCEEDED(d2d_ctx->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(x0, y), D2D1::Point2F(x1, y)),
                sc.Get(), &br))) {
            d2d_ctx->DrawLine(D2D1::Point2F(x0, y), D2D1::Point2F(x1, y), br.Get(), 1.35f);
        }

        float pulse_u = std::fmod(t * 0.14f, 1.0f);
        float px = x0 + span * pulse_u;
        float glint_alpha = std::sin(pulse_u * 3.14159265f) * (0.48f + 0.35f * proximity);
        if (glint_alpha > 0.02f) {
            D2D1_GRADIENT_STOP gstops[3] = {
                { 0.0f, D2D1::ColorF(0.95f, 0.98f, 1.00f, 0.0f) },
                { 0.5f, D2D1::ColorF(0.96f, 0.92f, 0.82f, std::min(1.0f, glint_alpha)) },
                { 1.0f, D2D1::ColorF(0.95f, 0.98f, 1.00f, 0.0f) }
            };
            Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> gsc;
            Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> gbr;
            if (SUCCEEDED(d2d_ctx->CreateGradientStopCollection(gstops, 3, &gsc)) &&
                SUCCEEDED(d2d_ctx->CreateLinearGradientBrush(
                    D2D1::LinearGradientBrushProperties(D2D1::Point2F(px - 64.0f, y), D2D1::Point2F(px + 64.0f, y)),
                    gsc.Get(), &gbr))) {
                d2d_ctx->DrawLine(D2D1::Point2F(px - 64.0f, y), D2D1::Point2F(px + 64.0f, y), gbr.Get(), 2.0f);
            }
        }

        d2d_ctx->EndDraw();
        swap_chain->Present(0, 0);
        dcomp_dev->Commit();
    }

    void wake_studio() {
        HWND studio = FindWindowW(kStudioWindowClass, nullptr);
        if (studio) {
            DWORD studio_pid = 0;
            GetWindowThreadProcessId(studio, &studio_pid);
            AllowSetForegroundWindow(studio_pid ? studio_pid : ASFW_ANY);
            PostMessageW(studio, WM_SHUJI_WAKE, 0, 0);
            return;
        }
        AllowSetForegroundWindow(ASFW_ANY);
        wchar_t exe_path[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, exe_path, MAX_PATH);
        auto bin_dir = std::filesystem::path(exe_path).parent_path();
        auto studio_exe = bin_dir / L"shuji-studio.exe";
        if (!std::filesystem::exists(studio_exe)) return;

        std::wstring cmd = L"\"" + studio_exe.wstring() + L"\"";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, 0, nullptr, bin_dir.c_str(), &si, &pi)) {
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
        }
    }
};

TideBar* g_tide = nullptr;

LRESULT CALLBACK TideWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_ERASEBKGND) return 1;
    if (msg == WM_TIMER && wParam == kTickTimerId && g_tide) {
        ULONGLONG now_ms = GetTickCount64();
        int dt_ms = (g_tide->last_tick_ms > 0)
            ? static_cast<int>(std::clamp<ULONGLONG>(now_ms - g_tide->last_tick_ms, 1, 500))
            : static_cast<int>(g_tide->current_timer_ms);
        g_tide->last_tick_ms = now_ms;

        POINT pt{};
        GetCursorPos(&pt);
        int sw = GetSystemMetrics(SM_CXSCREEN);
        int sh = GetSystemMetrics(SM_CYSCREEN);
        int dist_y = std::max(0, (sh - 1) - static_cast<int>(pt.y));
        bool in_band = (pt.x >= sw * 30 / 100) && (pt.x <= sw * 70 / 100);

        float target_prox = (in_band && dist_y < 48) ? (1.0f - static_cast<float>(dist_y) / 48.0f) : 0.0f;
        g_tide->proximity += (target_prox - g_tide->proximity) * 0.25f;
        if (g_tide->proximity < 0.005f && target_prox == 0.0f) g_tide->proximity = 0.0f;

        if (in_band && dist_y <= 2) {
            g_tide->dwell_ms += dt_ms;
            if (g_tide->dwell_ms >= 180 && (now_ms - g_tide->last_wake_tick) > 1500) {
                g_tide->last_wake_tick = now_ms;
                g_tide->dwell_ms = 0;
                g_tide->wake_studio();
            }
        } else {
            g_tide->dwell_ms = 0;
        }

        // Dynamic 2~4 FPS idle vs ~30 FPS hover timer switching
        bool want_fast = (in_band && dist_y < 64) || (g_tide->proximity > 0.015f) || g_tide->telemetry_dirty.exchange(false);
        UINT desired_ms = want_fast ? kActiveTimerMs : kIdleTimerMs;
        if (desired_ms != g_tide->current_timer_ms) {
            g_tide->current_timer_ms = desired_ms;
            SetTimer(hwnd, kTickTimerId, desired_ms, nullptr);
        }

        float elapsed = std::chrono::duration<float>(std::chrono::steady_clock::now() - g_tide->start_tp).count();
        g_tide->render(elapsed);
        return 0;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool smoke_test = false;
    for (int i = 1; i < argc; ++i) {
        if (wcscmp(argv[i], L"--smoke-test") == 0) smoke_test = true;
    }
    if (argv) LocalFree(argv);

    HANDLE mutex = nullptr;
    if (!smoke_test) {
        mutex = CreateMutexW(nullptr, TRUE, L"Local\\ShuJiTideCompanionV1");
        if (GetLastError() == ERROR_ALREADY_EXISTS) {
            if (mutex) CloseHandle(mutex);
            return 0;
        }
    }

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = TideWndProc;
    wc.hInstance = hInstance;
    wc.hIcon = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                             GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_DEFAULTCOLOR));
    wc.hIconSm = static_cast<HICON>(LoadImageW(hInstance, MAKEINTRESOURCEW(1), IMAGE_ICON,
                                               GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_DEFAULTCOLOR));
    wc.lpszClassName = kTideWindowClass;
    if (!RegisterClassExW(&wc)) {
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    int sw = GetSystemMetrics(SM_CXSCREEN);
    int sh = GetSystemMetrics(SM_CYSCREEN);
    int bar_h = 4;

    TideBar tide;
    g_tide = &tide;
    tide.start_tp = std::chrono::steady_clock::now();
    tide.last_tick_ms = GetTickCount64();

    DWORD ex_style = WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE |
                     WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOREDIRECTIONBITMAP;
    HWND hwnd = CreateWindowExW(
        ex_style, kTideWindowClass, L"ShuJi Tide Companion v1.3.1", WS_POPUP,
        0, sh - bar_h, sw, bar_h, nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) {
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    if (!tide.init_gpu(hwnd, static_cast<uint32_t>(sw), static_cast<uint32_t>(bar_h))) {
        DestroyWindow(hwnd);
        if (mutex) CloseHandle(mutex);
        return 1;
    }

    if (smoke_test) {
        for (int i = 0; i < 3; ++i) tide.render(0.5f * i);
        shuji::Json snap;
        shuji::pipe_rpc_call("get_snapshot", shuji::Json::object(), snap, 250);
        DestroyWindow(hwnd);
        return 0;
    }

    tide.poller = std::thread([&tide]() {
        while (!tide.stop_poller.load()) {
            shuji::Json snap;
            if (shuji::pipe_rpc_call("get_telemetry_snapshot", shuji::Json::object(), snap, 1500)) {
                bool changed = false;
                auto tel = snap.at_or_null("telemetry");
                if (tel.is_array()) {
                    for (const auto& item : tel.as_array()) {
                        std::string key = item.get_str("key");
                        int q = std::max(static_cast<int>(item.get_int("quota_5h_pct", 0)),
                                         static_cast<int>(item.get_int("quota_7d_pct", 0)));
                        if (key == "AGY") { if (tide.agy_pct.exchange(q) != q) changed = true; }
                        else if (key == "Codex") {
                            int cq = item.get_bool("has_5h", false) ? q : static_cast<int>(item.get_int("quota_7d_pct", 0));
                            if (tide.codex_pct.exchange(cq) != cq) changed = true;
                            bool dis = item.get_bool("disabled", false);
                            if (tide.codex_disabled.exchange(dis) != dis) changed = true;
                        } else if (key == "DSH") {
                            double bal = item.get_double("balance_cny", 50.0);
                            double warn_cny = item.get_double("low_balance_warn_cny", 15.0);
                            int dq = (bal > 0.0 && bal < warn_cny) ? 88 : 22;
                            if (tide.dsh_pct.exchange(dq) != dq) changed = true;
                        }
                    }
                }
                if (changed) tide.telemetry_dirty.store(true);
            }
            for (int i = 0; i < 50 && !tide.stop_poller.load(); ++i) Sleep(100);
        }
    });

    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    tide.render(0.0f);
    SetTimer(hwnd, kTickTimerId, kIdleTimerMs, nullptr);

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    KillTimer(hwnd, kTickTimerId);
    tide.stop_poller.store(true);
    if (tide.poller.joinable()) tide.poller.join();
    if (mutex) CloseHandle(mutex);
    return 0;
}
