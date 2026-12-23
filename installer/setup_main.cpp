// Pure Windows Native C++20 + Direct2D 1.1 + DirectWrite Bilingual Offline Installer for ShuJi v1.0.1
// CLI: ShuJi-Setup-v1.0.1-win64.exe [--silent] [--lang en|zh] [--dir <path>] [--portable] [--no-shortcuts] [--no-registry] [--register-plugin] [--capture-ui <png>]
#include "setup_core.hpp"
#include <windowsx.h>
#include <d2d1.h>
#include <dwrite.h>
#include <dwmapi.h>
#include <wincodec.h>
#include <thread>

namespace {

using Microsoft::WRL::ComPtr;
using namespace shuji::setup_engine;

struct SetupUi {
    HWND hwnd = nullptr;
    ComPtr<ID2D1Factory> d2d_fac;
    ComPtr<IDWriteFactory> dw_fac;
    ComPtr<ID2D1HwndRenderTarget> rt;
    ComPtr<IDWriteTextFormat> f_title, f_sub, f_body, f_mono, f_btn;

    InstallOptions opt;
    bool english = true;
    int stage = 0; // 0=config, 1=installing, 2=done, 3=error
    float progress = 0.0f;
    std::wstring status_msg;
    int hover_id = -1;

    void reset_default_status() {
        status_msg = english
            ? L"Offline payload ready · Zstd L19 + Windows CNG SHA-256 verified · 0 network required"
            : L"离线载荷已就绪 · Zstd 压缩包内置 SHA-256 硬件校验 · 0 联网依赖";
    }

    bool rebuild_fonts() {
        if (!dw_fac) return false;
        const wchar_t* fam = english ? L"Segoe UI" : L"Microsoft YaHei UI";
        const wchar_t* loc = english ? L"en-US" : L"zh-CN";
        f_title.Reset(); f_sub.Reset(); f_body.Reset(); f_mono.Reset(); f_btn.Reset();
        dw_fac->CreateTextFormat(english ? L"Georgia" : fam, nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, english ? 21.5f : 21.0f, loc, &f_title);
        dw_fac->CreateTextFormat(fam, nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.2f, loc, &f_sub);
        dw_fac->CreateTextFormat(fam, nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.6f, loc, &f_body);
        dw_fac->CreateTextFormat(L"Consolas", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 12.0f, L"en-US", &f_mono);
        dw_fac->CreateTextFormat(fam, nullptr, DWRITE_FONT_WEIGHT_SEMI_BOLD, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL, 13.0f, loc, &f_btn);
        if (f_btn) { f_btn->SetTextAlignment(DWRITE_TEXT_ALIGNMENT_CENTER); f_btn->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER); }
        return f_title != nullptr;
    }

    bool init_dwrite() {
        if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, d2d_fac.GetAddressOf()))) return false;
        if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), reinterpret_cast<IUnknown**>(dw_fac.GetAddressOf())))) return false;
        reset_default_status();
        return rebuild_fonts();
    }

    void draw_to_target(ID2D1RenderTarget* t, float W, float H) {
        auto col = [](int r, int g, int b, float a = 1.0f) { return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, a); };
        auto mk = [&](D2D1_COLOR_F c) { ComPtr<ID2D1SolidColorBrush> b; t->CreateSolidColorBrush(c, &b); return b; };

        D2D1_GRADIENT_STOP bg_s[3] = { { 0.0f, col(2, 7, 18) }, { 0.55f, col(5, 14, 30) }, { 1.0f, col(8, 22, 44) } };
        ComPtr<ID2D1GradientStopCollection> bg_sc; ComPtr<ID2D1LinearGradientBrush> bg_br;
        if (SUCCEEDED(t->CreateGradientStopCollection(bg_s, 3, &bg_sc)) &&
            SUCCEEDED(t->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({ 0, 0 }, { W, H }), bg_sc.Get(), &bg_br))) {
            t->FillRectangle(D2D1::RectF(0, 0, W, H), bg_br.Get());
        }

        // Star-Arc dual orbital emblem
        D2D1_POINT_2F cx{ 48.0f, 50.0f };
        t->SetTransform(D2D1::Matrix3x2F::Rotation(-24.0f, cx));
        t->DrawEllipse(D2D1::Ellipse(cx, 22.0f, 8.5f), mk(col(122, 206, 255, 0.86f)).Get(), 1.5f);
        t->SetTransform(D2D1::Matrix3x2F::Rotation(22.0f, cx));
        t->DrawEllipse(D2D1::Ellipse(cx, 17.5f, 6.2f), mk(col(246, 212, 168, 0.82f)).Get(), 1.15f);
        t->SetTransform(D2D1::Matrix3x2F::Identity());
        t->FillEllipse(D2D1::Ellipse(cx, 3.6f, 3.6f), mk(col(248, 252, 255)).Get());

        const wchar_t* ttl = english ? L"ShuJi · Star-Arc Hailan  v1.0.1" : L"枢机 · 星弧海澜   ShuJi Native v1.0.1";
        t->DrawTextW(ttl, static_cast<UINT32>(wcslen(ttl)), f_title.Get(), D2D1::RectF(86, 23, W - 128, 54), mk(col(244, 250, 255)).Get());

        // Top-Right Language Switcher Pill ([EN / 中文])
        D2D1_RECT_F lang_rc = D2D1::RectF(W - 118, 26, W - 32, 52);
        t->FillRoundedRectangle(D2D1::RoundedRect(lang_rc, 6.5f, 6.5f), mk(col(86, 164, 232, hover_id == 30 ? 0.28f : 0.14f)).Get());
        t->DrawRoundedRectangle(D2D1::RoundedRect(lang_rc, 6.5f, 6.5f), mk(col(164, 218, 255, 0.36f)).Get(), 0.85f);
        const wchar_t* lang_lbl = english ? L"EN / 中文" : L"中文 / EN";
        t->DrawTextW(lang_lbl, static_cast<UINT32>(wcslen(lang_lbl)), f_btn.Get(), lang_rc, mk(col(236, 246, 255)).Get());

        const wchar_t* sub = english
            ? L"Pure Windows C++20 Multi-Agent Microkernel · Offline Installer  |  Origin: github.com/Haixiaz/shuji"
            : L"100% 纯 Windows C++20 原生智能体协同微内核 · 离线安装向导  |  Origin: github.com/Haixiaz/shuji";
        t->DrawTextW(sub, static_cast<UINT32>(wcslen(sub)), f_sub.Get(), D2D1::RectF(86, 54, W - 32, 76), mk(col(142, 184, 220)).Get());
        t->DrawLine({ 32.0f, 88.0f }, { W - 32.0f, 88.0f }, mk(col(148, 204, 248, 0.18f)).Get(), 1.0f);

        const wchar_t* plbl = english
            ? L"Target Directory (Defaults to D:\\ShuJi to keep 0 bytes on C:; falls back to %LOCALAPPDATA% on C:-only PCs)"
            : L"目标安装路径（默认优先 D:\\ShuJi 保持零 C 盘占用；仅单 C 盘设备回退本地用户目录）";
        t->DrawTextW(plbl, static_cast<UINT32>(wcslen(plbl)), f_sub.Get(), D2D1::RectF(32, 102, W - 32, 122), mk(col(176, 212, 242)).Get());
        D2D1_RECT_F path_rc = D2D1::RectF(32, 126, W - 134, 160);
        t->FillRoundedRectangle(D2D1::RoundedRect(path_rc, 7, 7), mk(col(3, 9, 20, 0.86f)).Get());
        t->DrawRoundedRectangle(D2D1::RoundedRect(path_rc, 7, 7), mk(col(148, 204, 248, 0.26f)).Get(), 0.9f);
        std::wstring pstr = opt.install_dir.wstring();
        t->DrawTextW(pstr.c_str(), static_cast<UINT32>(pstr.size()), f_mono.Get(), D2D1::RectF(44, 135, W - 144, 156), mk(col(232, 244, 255)).Get());

        D2D1_RECT_F brw_rc = D2D1::RectF(W - 124, 126, W - 32, 160);
        t->FillRoundedRectangle(D2D1::RoundedRect(brw_rc, 7, 7), mk(col(86, 164, 232, hover_id == 10 ? 0.26f : 0.14f)).Get());
        t->DrawRoundedRectangle(D2D1::RoundedRect(brw_rc, 7, 7), mk(col(164, 218, 255, 0.36f)).Get(), 0.9f);
        const wchar_t* brw_txt = english ? L"Browse…" : L"浏览…";
        t->DrawTextW(brw_txt, static_cast<UINT32>(wcslen(brw_txt)), f_btn.Get(), brw_rc, mk(col(236, 246, 255)).Get());

        D2D1_RECT_F opt_slab = D2D1::RectF(32, 176, W - 32, 336);
        t->FillRoundedRectangle(D2D1::RoundedRect(opt_slab, 10, 10), mk(col(6, 15, 30, 0.56f)).Get());
        t->DrawRoundedRectangle(D2D1::RoundedRect(opt_slab, 10, 10), mk(col(152, 206, 248, 0.18f)).Get(), 0.85f);

        struct ChkRow { bool val; const wchar_t* en_t; const wchar_t* zh_t; };
        ChkRow rows[4] = {
            { opt.agree_license,
              L"Accept ShuJi Non-Commercial Share-Alike License (No Commercial / No Anthropic / Credit Haixiaz/shuji)",
              L"同意《ShuJi 非商用同源共享协议》（禁商用 / 禁 Anthropic / 二次发行须声明源自 Haixiaz/shuji）" },
            { opt.create_shortcuts,
              L"Create Desktop & Start Menu shortcuts and register Windows Installed Apps uninstaller",
              L"创建桌面与开始菜单「枢机 · 星弧海澜」快捷方式及系统应用卸载项" },
            { opt.register_plugin,
              L"Register local MCP orchestration server & PreToolUse GuardHook for current user",
              L"自动向当前用户注册本地 MCP 协同服务与 PreToolUse 内核守卫配置" },
            { opt.portable_mode,
              L"Enable standalone portable mode (lock SQLite WAL state & caches inside target folder)",
              L"启用独立便携封装模式（将 SQLite WAL 状态库与缓存全部锁定在安装目录内）" }
        };
        for (int i = 0; i < 4; ++i) {
            float ry = 190.0f + i * 35.0f;
            D2D1_RECT_F box = D2D1::RectF(48, ry + 2, 66, ry + 20);
            t->FillRoundedRectangle(D2D1::RoundedRect(box, 4.5f, 4.5f),
                                    mk(rows[i].val ? col(76, 168, 242, 0.38f) : col(3, 9, 20, 0.85f)).Get());
            t->DrawRoundedRectangle(D2D1::RoundedRect(box, 4.5f, 4.5f),
                                    mk(rows[i].val ? col(168, 226, 255, 0.85f) : col(140, 180, 216, 0.32f)).Get(), 1.0f);
            if (rows[i].val) {
                t->DrawLine({ 52.0f, ry + 11.5f }, { 56.0f, ry + 15.5f }, mk(col(246, 252, 255)).Get(), 1.8f);
                t->DrawLine({ 56.0f, ry + 15.5f }, { 62.5f, ry + 6.5f }, mk(col(246, 252, 255)).Get(), 1.8f);
            }
            const wchar_t* rtxt = english ? rows[i].en_t : rows[i].zh_t;
            t->DrawTextW(rtxt, static_cast<UINT32>(wcslen(rtxt)), f_body.Get(),
                         D2D1::RectF(78, ry + 1, W - 40, ry + 24),
                         mk(i == 0 ? col(246, 222, 186) : col(226, 240, 252)).Get());
        }

        D2D1_RECT_F bar_bg = D2D1::RectF(32, 356, W - 32, 366);
        t->FillRoundedRectangle(D2D1::RoundedRect(bar_bg, 5, 5), mk(col(3, 9, 20, 0.88f)).Get());
        if (progress > 0.01f) {
            D2D1_RECT_F bar_fg = D2D1::RectF(32, 356, 32 + (W - 64) * std::clamp(progress, 0.0f, 1.0f), 366);
            t->FillRoundedRectangle(D2D1::RoundedRect(bar_fg, 5, 5), mk(col(108, 204, 255, 0.92f)).Get());
        }
        t->DrawTextW(status_msg.c_str(), static_cast<UINT32>(status_msg.size()), f_sub.Get(),
                     D2D1::RectF(32, 374, W - 216, 424),
                     mk(stage == 3 ? col(255, 146, 146) : (stage == 2 ? col(138, 236, 204) : col(146, 186, 220))).Get());

        D2D1_RECT_F cta = D2D1::RectF(W - 204, 382, W - 32, 424);
        bool can_click = (stage == 0 && opt.agree_license) || stage == 2 || stage == 3;
        t->FillRoundedRectangle(D2D1::RoundedRect(cta, 8, 8),
                                mk(!can_click ? col(50, 70, 94, 0.35f)
                                              : (stage == 2 ? col(56, 178, 142, hover_id == 20 ? 0.52f : 0.36f)
                                                            : col(68, 158, 236, hover_id == 20 ? 0.52f : 0.36f))).Get());
        t->DrawRoundedRectangle(D2D1::RoundedRect(cta, 8, 8),
                                mk(can_click ? col(182, 232, 255, 0.68f) : col(120, 150, 180, 0.22f)).Get(), 1.0f);
        const wchar_t* cta_txt = english
            ? ((stage == 1) ? L"Installing Offline…" : (stage == 2 ? L"Launch ShuJi Studio" : L"Install Offline"))
            : ((stage == 1) ? L"正在离线部署…" : (stage == 2 ? L"启动 枢机指挥台" : L"立即离线安装"));
        t->DrawTextW(cta_txt, static_cast<UINT32>(wcslen(cta_txt)), f_btn.Get(), cta,
                     mk(can_click ? col(248, 252, 255) : col(150, 174, 198)).Get());
    }

    bool capture_offscreen_png(const std::wstring& png_path) {
        ComPtr<IWICImagingFactory> wic;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) return false;
        const UINT W = 772, H = 446;
        ComPtr<IWICBitmap> bmp;
        if (FAILED(wic->CreateBitmap(W, H, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnLoad, &bmp))) return false;
        D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
        ComPtr<ID2D1RenderTarget> wrt;
        if (FAILED(d2d_fac->CreateWicBitmapRenderTarget(bmp.Get(), props, &wrt))) return false;
        wrt->BeginDraw();
        draw_to_target(wrt.Get(), static_cast<float>(W), static_cast<float>(H));
        if (FAILED(wrt->EndDraw())) return false;

        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::path(png_path).parent_path(), ec);
        ComPtr<IWICStream> stm; ComPtr<IWICBitmapEncoder> enc; ComPtr<IWICBitmapFrameEncode> frm;
        if (FAILED(wic->CreateStream(&stm)) || FAILED(stm->InitializeFromFilename(png_path.c_str(), GENERIC_WRITE))) return false;
        if (FAILED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) || FAILED(enc->Initialize(stm.Get(), WICBitmapEncoderNoCache))) return false;
        if (FAILED(enc->CreateNewFrame(&frm, nullptr)) || FAILED(frm->Initialize(nullptr)) || FAILED(frm->SetSize(W, H))) return false;
        WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
        frm->SetPixelFormat(&fmt);
        return SUCCEEDED(frm->WriteSource(bmp.Get(), nullptr)) && SUCCEEDED(frm->Commit()) && SUCCEEDED(enc->Commit());
    }

    void render_hwnd() {
        if (!hwnd) return;
        RECT rc{}; GetClientRect(hwnd, &rc);
        UINT w = std::max<UINT>(1, rc.right - rc.left), h = std::max<UINT>(1, rc.bottom - rc.top);
        if (!rt) {
            d2d_fac->CreateHwndRenderTarget(D2D1::RenderTargetProperties(), D2D1::HwndRenderTargetProperties(hwnd, D2D1::SizeU(w, h)), &rt);
            rt->SetDpi(96.0f, 96.0f);
        }
        if (!rt) return;
        rt->BeginDraw();
        draw_to_target(rt.Get(), static_cast<float>(w), static_cast<float>(h));
        if (rt->EndDraw() == D2DERR_RECREATE_TARGET) rt.Reset();
    }
};

LRESULT CALLBACK SetupWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* ui = reinterpret_cast<SetupUi*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_CREATE: {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
        BOOL dark = TRUE; DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps; BeginPaint(hwnd, &ps);
        if (ui) ui->render_hwnd();
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (!ui) return 0;
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        RECT rc{}; GetClientRect(hwnd, &rc); int W = rc.right - rc.left;
        int nh = (x >= W - 118 && x <= W - 32 && y >= 26 && y <= 52) ? 30
               : ((x >= W - 124 && x <= W - 32 && y >= 126 && y <= 160) ? 10
               : ((x >= W - 204 && x <= W - 32 && y >= 382 && y <= 424) ? 20 : -1));
        if (nh != ui->hover_id) { ui->hover_id = nh; InvalidateRect(hwnd, nullptr, FALSE); }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        if (!ui || ui->stage == 1) return 0;
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        RECT rc{}; GetClientRect(hwnd, &rc); int W = rc.right - rc.left;
        if (x >= W - 118 && x <= W - 32 && y >= 26 && y <= 52) {
            ui->english = !ui->english;
            ui->rebuild_fonts();
            if (ui->stage == 0) ui->reset_default_status();
            SetWindowTextW(hwnd, ui->english ? L"Install ShuJi Native Workstation v1.0.1 (Offline Setup)"
                                             : L"安装 枢机 · 星弧海澜 (ShuJi v1.0.1 Offline Setup)");
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        if (ui->stage == 0) {
            for (int i = 0; i < 4; ++i) {
                int ry = 190 + i * 35;
                if (x >= 44 && x <= W - 44 && y >= ry && y <= ry + 26) {
                    if (i == 0) ui->opt.agree_license = !ui->opt.agree_license;
                    else if (i == 1) ui->opt.create_shortcuts = !ui->opt.create_shortcuts;
                    else if (i == 2) ui->opt.register_plugin = !ui->opt.register_plugin;
                    else if (i == 3) ui->opt.portable_mode = !ui->opt.portable_mode;
                    InvalidateRect(hwnd, nullptr, FALSE);
                    return 0;
                }
            }
            if (x >= W - 124 && x <= W - 32 && y >= 126 && y <= 160) {
                BROWSEINFOW bi{}; bi.hwndOwner = hwnd;
                bi.lpszTitle = ui->english ? L"Select ShuJi v1.0.1 Install Directory" : L"选择 枢机 (ShuJi v1.0.1) 安装目录";
                bi.ulFlags = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE;
                PIDLIST_ABSOLUTE pidl = SHBrowseForFolderW(&bi);
                if (pidl) {
                    wchar_t picked[MAX_PATH] = {};
                    if (SHGetPathFromIDListW(pidl, picked)) ui->opt.install_dir = std::filesystem::path(picked) / L"ShuJi";
                    CoTaskMemFree(pidl);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }
                return 0;
            }
        }
        if (x >= W - 204 && x <= W - 32 && y >= 382 && y <= 424) {
            if (ui->stage == 2) {
                auto studio = ui->opt.install_dir / L"bin\\shuji-studio.exe";
                std::wstring args = ui->english ? L"--lang en" : L"--lang zh";
                ShellExecuteW(nullptr, L"open", studio.c_str(), args.c_str(), ui->opt.install_dir.c_str(), SW_SHOWNORMAL);
                DestroyWindow(hwnd);
                return 0;
            }
            if ((ui->stage == 0 || ui->stage == 3) && ui->opt.agree_license) {
                ui->stage = 1; ui->progress = 0.05f;
                ui->status_msg = ui->english ? L"Verifying SHA-256 and extracting native C++20 payload…"
                                             : L"正在校验 SHA-256 并解压纯原生 C++20 组件…";
                InvalidateRect(hwnd, nullptr, FALSE);
                std::thread([ui, hwnd]() {
                    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
                    std::wstring err;
                    bool ok = perform_offline_install(ui->opt, &err, &ui->progress);
                    if (ok) {
                        auto data_dir = resolve_target_data_dir(ui->opt);
                        const std::string lc = ui->english ? "en-US" : "zh-CN";
                        write_text_file(data_dir / L"state\\studio_prefs.json",
                                        "{\"ui_language\":\"" + lc + "\",\"version\":\"1.0.1\"}\n");
                        auto ks_path = data_dir / L"state\\kernel_settings.json";
                        if (!std::filesystem::exists(ks_path)) {
                            write_text_file(ks_path, "{\"ui_language\":\"" + lc + "\"}\n");
                        }
                    }
                    CoUninitialize();
                    ui->stage = ok ? 2 : 3;
                    ui->status_msg = ok ? ((ui->english ? L"✓ Installed offline to: " : L"✓ 离线安装完成：") + ui->opt.install_dir.wstring())
                                        : (L"✕ " + err);
                    InvalidateRect(hwnd, nullptr, FALSE);
                }).detach();
            }
        }
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

} // namespace

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    InstallOptions opt;
    opt.install_dir = resolve_default_install_dir();
    bool lang_en = (GetUserDefaultUILanguage() != 0x0804);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool silent = false;
    std::wstring capture_png;
    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"--silent" || a == L"/S") silent = true;
        else if (a == L"--dir" && i + 1 < argc) opt.install_dir = argv[++i];
        else if (a == L"--lang" && i + 1 < argc) {
            std::wstring lv = argv[++i];
            lang_en = (lv != L"zh" && lv != L"zh-CN");
        }
        else if (a == L"--portable") opt.portable_mode = true;
        else if (a == L"--no-shortcuts") opt.create_shortcuts = false;
        else if (a == L"--no-registry") opt.register_registry = false;
        else if (a == L"--register-plugin") opt.register_plugin = true;
        else if (a == L"--capture-ui" && i + 1 < argc) capture_png = argv[++i];
    }
    if (argv) LocalFree(argv);

    if (!capture_png.empty()) {
        opt.register_plugin = true;
        SetupUi ui; ui.opt = opt; ui.english = lang_en;
        ui.opt.install_dir = L"D:\\ShuJi";
        bool ok = ui.init_dwrite() && ui.capture_offscreen_png(capture_png);
        CoUninitialize();
        return ok ? 0 : 1;
    }
    if (silent) {
        std::wstring err;
        bool ok = perform_offline_install(opt, &err, nullptr);
        if (ok) {
            auto data_dir = resolve_target_data_dir(opt);
            const std::string lc = lang_en ? "en-US" : "zh-CN";
            write_text_file(data_dir / L"state\\studio_prefs.json",
                            "{\"ui_language\":\"" + lc + "\",\"version\":\"1.0.1\"}\n");
            auto ks_path = data_dir / L"state\\kernel_settings.json";
            if (!std::filesystem::exists(ks_path)) {
                write_text_file(ks_path, "{\"ui_language\":\"" + lc + "\"}\n");
            }
        }
        CoUninitialize();
        return ok ? 0 : 1;
    }

    opt.register_plugin = true;
    SetupUi ui; ui.opt = opt; ui.english = lang_en;
    if (!ui.init_dwrite()) { CoUninitialize(); return 1; }

    WNDCLASSEXW wc{ sizeof(wc) };
    wc.lpfnWndProc = SetupWndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"ShuJiNativeSetupV1";
    RegisterClassExW(&wc);

    RECT wr{ 0, 0, 772, 446 };
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    AdjustWindowRect(&wr, style, FALSE);
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    int ww = wr.right - wr.left, wh = wr.bottom - wr.top;
    ui.hwnd = CreateWindowExW(0, wc.lpszClassName,
                              lang_en ? L"Install ShuJi Native Workstation v1.0.1 (Offline Setup)"
                                      : L"安装 枢机 · 星弧海澜 (ShuJi v1.0.1 Offline Setup)",
                              style, (sw - ww) / 2, (sh - wh) / 2, ww, wh, nullptr, nullptr, hInst, &ui);
    ShowWindow(ui.hwnd, nShow);
    UpdateWindow(ui.hwnd);

    MSG m{};
    while (GetMessageW(&m, nullptr, 0, 0)) { TranslateMessage(&m); DispatchMessageW(&m); }
    CoUninitialize();
    return 0;
}
