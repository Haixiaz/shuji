#include "gpu_renderer.hpp"
#include "shaders_embedded.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace shuji {

namespace {

struct alignas(16) SceneCBData {
    float u_res[2];
    float u_time;
    float u_stream;
    float u_mouse[2];
    float u_handoff;
    float u_pure;
    float u_ripple[4];
    float u_mode[4];
    float u_stars[16][4];
    float u_star_meta[16][4];
};

struct alignas(16) BlurCBData {
    float u_texelSize[2];
    float u_spread;
    float u_pad;
};

struct alignas(16) PostCBData {
    float u_res[2];
    float u_time;
    float u_bloomStrength;
};

bool create_rt(ID3D11Device* dev, uint32_t w, uint32_t h, DXGI_FORMAT fmt,
               Microsoft::WRL::ComPtr<ID3D11Texture2D>& tex,
               Microsoft::WRL::ComPtr<ID3D11RenderTargetView>& rtv,
               Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& srv) {
    D3D11_TEXTURE2D_DESC td{};
    td.Width = std::max(1u, w);
    td.Height = std::max(1u, h);
    td.MipLevels = 1;
    td.ArraySize = 1;
    td.Format = fmt;
    td.SampleDesc.Count = 1;
    td.Usage = D3D11_USAGE_DEFAULT;
    td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(dev->CreateTexture2D(&td, nullptr, &tex))) return false;
    if (FAILED(dev->CreateRenderTargetView(tex.Get(), nullptr, &rtv))) return false;
    if (FAILED(dev->CreateShaderResourceView(tex.Get(), nullptr, &srv))) return false;
    return true;
}

} // namespace

bool GpuRenderer::init(HWND hwnd, uint32_t width_px, uint32_t height_px, float dpi) {
    shutdown();
    hwnd_ = hwnd;
    width_px_ = std::max(64u, width_px);
    height_px_ = std::max(64u, height_px);
    dpi_ = std::max(96.0f, dpi);

    // 1. Direct3D 11 Device (Hardware RTX 4050 first, WARP fallback)
    UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
    D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
    D3D_FEATURE_LEVEL fl{};
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags,
                                   levels, 2, D3D11_SDK_VERSION, &d3d_dev_, &fl, &d3d_ctx_);
    if (FAILED(hr)) {
        hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, flags,
                               levels, 2, D3D11_SDK_VERSION, &d3d_dev_, &fl, &d3d_ctx_);
    }
    if (FAILED(hr)) return false;

    Microsoft::WRL::ComPtr<IDXGIDevice> dxgi_dev;
    Microsoft::WRL::ComPtr<IDXGIAdapter> dxgi_adapter;
    Microsoft::WRL::ComPtr<IDXGIFactory2> dxgi_factory;
    if (FAILED(d3d_dev_.As(&dxgi_dev))) return false;
    if (FAILED(dxgi_dev->GetAdapter(&dxgi_adapter))) return false;
    if (FAILED(dxgi_adapter->GetParent(IID_PPV_ARGS(&dxgi_factory)))) return false;

    // 2. Flip-Discard Composition SwapChain
    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = width_px_;
    scd.Height = height_px_;
    scd.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    scd.Stereo = FALSE;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = 3; // Triple-buffered Flip-Discard for micro-stutter-free 60/120Hz silky pacing
    scd.Scaling = DXGI_SCALING_STRETCH;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
    if (FAILED(dxgi_factory->CreateSwapChainForComposition(d3d_dev_.Get(), &scd, nullptr, &swap_chain_))) {
        return false;
    }

    // 3. DirectComposition Visual attached to Borderless HWND
    if (FAILED(DCompositionCreateDevice(dxgi_dev.Get(), IID_PPV_ARGS(&dcomp_dev_)))) return false;
    if (FAILED(dcomp_dev_->CreateTargetForHwnd(hwnd_, TRUE, &dcomp_target_))) return false;
    if (FAILED(dcomp_dev_->CreateVisual(&dcomp_visual_))) return false;
    if (FAILED(dcomp_visual_->SetContent(swap_chain_.Get()))) return false;
    if (FAILED(dcomp_target_->SetRoot(dcomp_visual_.Get()))) return false;
    if (FAILED(dcomp_dev_->Commit())) return false;

    // 4. Direct2D 1.3 + DirectWrite 3
    D2D1_FACTORY_OPTIONS fopts{};
    if (FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof(ID2D1Factory3), &fopts,
                                 reinterpret_cast<void**>(d2d_factory_.GetAddressOf())))) {
        return false;
    }
    if (FAILED(d2d_factory_->CreateDevice(dxgi_dev.Get(), &d2d_dev_))) return false;
    if (FAILED(d2d_dev_->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &d2d_ctx_))) return false;
    d2d_ctx_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
    d2d_ctx_->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
    d2d_ctx_->SetDpi(dpi_, dpi_);

    if (FAILED(d2d_ctx_->CreateSolidColorBrush(D2D1::ColorF(0.004f, 0.02f, 0.055f, 0.78f), &shadow_brush_))) {
        return false;
    }

    if (FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory5),
                                   reinterpret_cast<IUnknown**>(dwrite_factory_.GetAddressOf())))) {
        return false;
    }

    // Calibrated optical dark-mode DirectWrite rendering parameters (retina crispness on deep #010712 obsidian)
    if (SUCCEEDED(dwrite_factory_->CreateCustomRenderingParams(
            1.80f, 0.65f, 0.0f, DWRITE_PIXEL_GEOMETRY_FLAT,
            DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC, &text_render_params_)) && text_render_params_) {
        d2d_ctx_->SetTextRenderingParams(text_render_params_.Get());
    }

    if (!create_shaders()) return false;
    if (!init_fonts()) return false;
    if (!create_size_dependent_resources()) return false;

    ready_ = true;
    return true;
}

void GpuRenderer::shutdown() {
    ready_ = false;
    clear_text_cache();
    release_size_dependent_resources();
    text_render_params_.Reset();
    shadow_brush_.Reset();
    d2d_ctx_.Reset();
    d2d_dev_.Reset();
    d2d_factory_.Reset();
    dwrite_factory_.Reset();
    bs_opaque_.Reset();
    rs_cull_none_.Reset();
    samp_linear_.Reset();
    cb_scene_.Reset();
    cb_blur_.Reset();
    cb_post_.Reset();
    vs_fullscreen_.Reset();
    ps_scene_.Reset();
    ps_bloom_extract_.Reset();
    ps_kawase_.Reset();
    ps_agx_.Reset();
    dcomp_visual_.Reset();
    dcomp_target_.Reset();
    dcomp_dev_.Reset();
    swap_chain_.Reset();
    d3d_ctx_.Reset();
    d3d_dev_.Reset();
}

bool GpuRenderer::create_shaders() {
    using namespace shaders;
    if (FAILED(d3d_dev_->CreateVertexShader(kFullscreenVsCso, kFullscreenVsCsoSize, nullptr, &vs_fullscreen_))) return false;
    if (FAILED(d3d_dev_->CreatePixelShader(kXinghuHailanPsCso, kXinghuHailanPsCsoSize, nullptr, &ps_scene_))) return false;
    if (FAILED(d3d_dev_->CreatePixelShader(kBloomExtractPsCso, kBloomExtractPsCsoSize, nullptr, &ps_bloom_extract_))) return false;
    if (FAILED(d3d_dev_->CreatePixelShader(kKawaseBlurPsCso, kKawaseBlurPsCsoSize, nullptr, &ps_kawase_))) return false;
    if (FAILED(d3d_dev_->CreatePixelShader(kAgxDitherPsCso, kAgxDitherPsCsoSize, nullptr, &ps_agx_))) return false;

    auto mk_cb = [&](UINT bytes, Microsoft::WRL::ComPtr<ID3D11Buffer>& out) {
        D3D11_BUFFER_DESC bd{};
        bd.ByteWidth = bytes;
        bd.Usage = D3D11_USAGE_DYNAMIC;
        bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        return SUCCEEDED(d3d_dev_->CreateBuffer(&bd, nullptr, &out));
    };
    if (!mk_cb(sizeof(SceneCBData), cb_scene_)) return false;
    if (!mk_cb(sizeof(BlurCBData), cb_blur_)) return false;
    if (!mk_cb(sizeof(PostCBData), cb_post_)) return false;

    D3D11_SAMPLER_DESC sd{};
    sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    sd.AddressU = sd.AddressV = sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    if (FAILED(d3d_dev_->CreateSamplerState(&sd, &samp_linear_))) return false;

    D3D11_RASTERIZER_DESC rsd{};
    rsd.FillMode = D3D11_FILL_SOLID;
    rsd.CullMode = D3D11_CULL_NONE;
    rsd.FrontCounterClockwise = FALSE;
    rsd.DepthClipEnable = FALSE;
    rsd.ScissorEnable = FALSE;
    if (FAILED(d3d_dev_->CreateRasterizerState(&rsd, &rs_cull_none_))) return false;

    D3D11_BLEND_DESC bsd{};
    bsd.RenderTarget[0].BlendEnable = FALSE;
    bsd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    if (FAILED(d3d_dev_->CreateBlendState(&bsd, &bs_opaque_))) return false;
    return true;
}

Microsoft::WRL::ComPtr<IDWriteTextFormat> GpuRenderer::make_font(
    const wchar_t* family, float size_dip, DWRITE_FONT_WEIGHT weight, float axis_weight) {
    const wchar_t* loc = english_ui_ ? L"en-US" : L"zh-CN";
    Microsoft::WRL::ComPtr<IDWriteTextFormat> fmt;
    HRESULT hr = dwrite_factory_->CreateTextFormat(
        family, nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
        size_dip, loc, &fmt);
    if (FAILED(hr) || !fmt) {
        dwrite_factory_->CreateTextFormat(
            L"Segoe UI", nullptr, weight, DWRITE_FONT_STYLE_NORMAL, DWRITE_FONT_STRETCH_NORMAL,
            size_dip, loc, &fmt);
    }
    if (fmt && axis_weight > 0.0f) {
        Microsoft::WRL::ComPtr<IDWriteTextFormat3> fmt3;
        if (SUCCEEDED(fmt.As(&fmt3))) {
            DWRITE_FONT_AXIS_VALUE ax{};
            ax.axisTag = DWRITE_FONT_AXIS_TAG_WEIGHT;
            ax.value = axis_weight;
            fmt3->SetFontAxisValues(&ax, 1);
        }
    }
    return fmt;
}

void GpuRenderer::set_ui_language(bool english) {
    if (english_ui_ == english) return;
    english_ui_ = english;
    clear_text_cache();
    if (dwrite_factory_) init_fonts();
}

bool GpuRenderer::init_fonts() {
    if (english_ui_) {
        // Refined native English DirectWrite typography stack (Georgia Editorial Serif + Segoe UI Variable + Cascadia Mono)
        fonts_.serif_hero      = make_font(L"Georgia", 34.0f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.serif_brand     = make_font(L"Georgia", 15.0f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.serif_h1        = make_font(L"Georgia", 20.0f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.serif_pure      = make_font(L"Georgia", 21.0f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.serif_drawer    = make_font(L"Georgia", 15.5f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.serif_nav       = make_font(L"Segoe UI Variable Display", 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        fonts_.serif_shot_line = make_font(L"Georgia", 16.5f, DWRITE_FONT_WEIGHT_NORMAL);

        fonts_.serif_seat      = make_font(L"Segoe UI Variable Display", 13.0f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        fonts_.serif_sec       = make_font(L"Segoe UI Variable Display", 12.2f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        fonts_.serif_ws        = make_font(L"Segoe UI Variable Text", 11.8f, DWRITE_FONT_WEIGHT_SEMI_BOLD);
        fonts_.serif_act       = make_font(L"Segoe UI Variable Text", 12.4f, DWRITE_FONT_WEIGHT_MEDIUM);
        fonts_.serif_small     = make_font(L"Segoe UI Variable Text", 11.4f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.serif_micro     = make_font(L"Segoe UI Variable Small", 10.6f, DWRITE_FONT_WEIGHT_MEDIUM);

        fonts_.engrave_sm      = make_font(L"Segoe UI Variable", 9.4f, DWRITE_FONT_WEIGHT_SEMI_BOLD);

        fonts_.body_prose      = make_font(L"Segoe UI Variable Text", 13.4f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.body_sub        = make_font(L"Segoe UI Variable Text", 11.5f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.body_micro      = make_font(L"Segoe UI Variable Small", 10.8f, DWRITE_FONT_WEIGHT_NORMAL);

        fonts_.mono_code       = make_font(L"Cascadia Mono", 11.8f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.mono_sm         = make_font(L"Cascadia Mono", 10.6f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.mono_xs         = make_font(L"Segoe UI Variable Small", 10.5f, DWRITE_FONT_WEIGHT_MEDIUM);
    } else {
        // Ceremonial editorial display serif (Noto Serif SC variable axis — silky vector outlines, zero bitmap jaggedness)
        fonts_.serif_hero      = make_font(L"Noto Serif SC", 36.0f, DWRITE_FONT_WEIGHT_NORMAL, 360.0f);
        fonts_.serif_brand     = make_font(L"Noto Serif SC", 15.5f, DWRITE_FONT_WEIGHT_NORMAL, 450.0f);
        fonts_.serif_h1        = make_font(L"Noto Serif SC", 21.0f, DWRITE_FONT_WEIGHT_NORMAL, 450.0f);
        fonts_.serif_pure      = make_font(L"Noto Serif SC", 22.0f, DWRITE_FONT_WEIGHT_NORMAL, 420.0f);
        fonts_.serif_drawer    = make_font(L"Noto Serif SC", 16.5f, DWRITE_FONT_WEIGHT_NORMAL, 440.0f);
        fonts_.serif_nav       = make_font(L"Noto Serif SC", 13.5f, DWRITE_FONT_WEIGHT_NORMAL, 440.0f);
        fonts_.serif_shot_line = make_font(L"Noto Serif SC", 17.5f, DWRITE_FONT_WEIGHT_NORMAL, 440.0f);

        // Architectural geometric UI sans-serif (Noto Sans SC variable weights — unified CJK + Latin vector stems)
        fonts_.serif_seat      = make_font(L"Noto Sans SC", 13.2f, DWRITE_FONT_WEIGHT_MEDIUM, 540.0f);
        fonts_.serif_sec       = make_font(L"Noto Sans SC", 12.6f, DWRITE_FONT_WEIGHT_MEDIUM, 550.0f);
        fonts_.serif_ws        = make_font(L"Noto Sans SC", 12.0f, DWRITE_FONT_WEIGHT_MEDIUM, 530.0f);
        fonts_.serif_act       = make_font(L"Noto Sans SC", 12.8f, DWRITE_FONT_WEIGHT_NORMAL, 470.0f);
        fonts_.serif_small     = make_font(L"Noto Sans SC", 11.8f, DWRITE_FONT_WEIGHT_NORMAL, 450.0f);
        fonts_.serif_micro     = make_font(L"Noto Sans SC", 10.8f, DWRITE_FONT_WEIGHT_NORMAL, 460.0f);

        fonts_.engrave_sm      = make_font(L"Segoe UI Variable", 9.4f, DWRITE_FONT_WEIGHT_SEMI_BOLD);

        fonts_.body_prose      = make_font(L"Noto Sans SC", 13.8f, DWRITE_FONT_WEIGHT_NORMAL, 410.0f);
        fonts_.body_sub        = make_font(L"Noto Sans SC", 11.8f, DWRITE_FONT_WEIGHT_NORMAL, 410.0f);
        fonts_.body_micro      = make_font(L"Noto Sans SC", 11.0f, DWRITE_FONT_WEIGHT_NORMAL, 410.0f);

        fonts_.mono_code       = make_font(L"Cascadia Mono", 12.0f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.mono_sm         = make_font(L"Cascadia Mono", 10.8f, DWRITE_FONT_WEIGHT_NORMAL);
        fonts_.mono_xs         = make_font(L"Noto Sans SC",  10.8f, DWRITE_FONT_WEIGHT_NORMAL, 460.0f);
    }

    if (fonts_.body_prose) {
        fonts_.body_prose->SetLineSpacing(DWRITE_LINE_SPACING_METHOD_PROPORTIONAL, 1.64f, 1.20f);
    }
    return fonts_.serif_h1 != nullptr;
}

void GpuRenderer::release_size_dependent_resources() {
    if (d2d_ctx_) d2d_ctx_->SetTarget(nullptr);
    d2d_target_bmp_.Reset();
    d2d_bg_blur_bmp_.Reset();
    back_rtv_.Reset();
    back_tex_.Reset();
    bg_copy_srv_.Reset(); bg_copy_tex_.Reset();
    bg_half_rtv_.Reset(); bg_half_srv_.Reset(); bg_half_tex_.Reset();
    bg_blur_rtv_.Reset(); bg_blur_srv_.Reset(); bg_blur_tex_.Reset();
    hdr_rtv_.Reset(); hdr_srv_.Reset(); hdr_tex_.Reset();
    bloom_half_a_rtv_.Reset(); bloom_half_a_srv_.Reset(); bloom_half_a_tex_.Reset();
    bloom_qtr_rtv_.Reset(); bloom_qtr_srv_.Reset(); bloom_qtr_tex_.Reset();
    bloom_half_b_rtv_.Reset(); bloom_half_b_srv_.Reset(); bloom_half_b_tex_.Reset();
}

bool GpuRenderer::create_size_dependent_resources() {
    release_size_dependent_resources();
    if (FAILED(swap_chain_->GetBuffer(0, IID_PPV_ARGS(&back_tex_)))) return false;
    if (FAILED(d3d_dev_->CreateRenderTargetView(back_tex_.Get(), nullptr, &back_rtv_))) return false;

    D3D11_TEXTURE2D_DESC bgd{};
    back_tex_->GetDesc(&bgd);
    bgd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    if (FAILED(d3d_dev_->CreateTexture2D(&bgd, nullptr, &bg_copy_tex_))) return false;
    if (FAILED(d3d_dev_->CreateShaderResourceView(bg_copy_tex_.Get(), nullptr, &bg_copy_srv_))) return false;

    // HDR FP16 scene target + Dual-Kawase half/quarter bloom targets + 1/4-res GPU smoked-glass blur targets
    if (!create_rt(d3d_dev_.Get(), width_px_, height_px_, DXGI_FORMAT_R16G16B16A16_FLOAT, hdr_tex_, hdr_rtv_, hdr_srv_)) return false;
    const uint32_t hw = std::max(1u, width_px_ / 2), hh = std::max(1u, height_px_ / 2);
    const uint32_t qw = std::max(1u, width_px_ / 4), qh = std::max(1u, height_px_ / 4);
    if (!create_rt(d3d_dev_.Get(), hw, hh, DXGI_FORMAT_R16G16B16A16_FLOAT, bloom_half_a_tex_, bloom_half_a_rtv_, bloom_half_a_srv_)) return false;
    if (!create_rt(d3d_dev_.Get(), qw, qh, DXGI_FORMAT_R16G16B16A16_FLOAT, bloom_qtr_tex_, bloom_qtr_rtv_, bloom_qtr_srv_)) return false;
    if (!create_rt(d3d_dev_.Get(), hw, hh, DXGI_FORMAT_R16G16B16A16_FLOAT, bloom_half_b_tex_, bloom_half_b_rtv_, bloom_half_b_srv_)) return false;

    if (!create_rt(d3d_dev_.Get(), hw, hh, DXGI_FORMAT_B8G8R8A8_UNORM, bg_half_tex_, bg_half_rtv_, bg_half_srv_)) return false;
    if (!create_rt(d3d_dev_.Get(), qw, qh, DXGI_FORMAT_B8G8R8A8_UNORM, bg_blur_tex_, bg_blur_rtv_, bg_blur_srv_)) return false;

    // Direct2D surface bindings
    Microsoft::WRL::ComPtr<IDXGISurface> back_surf, blur_surf;
    if (FAILED(back_tex_.As(&back_surf))) return false;
    if (FAILED(bg_blur_tex_.As(&blur_surf))) return false;

    D2D1_BITMAP_PROPERTIES1 tgt_props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), dpi_, dpi_);
    if (FAILED(d2d_ctx_->CreateBitmapFromDxgiSurface(back_surf.Get(), &tgt_props, &d2d_target_bmp_))) return false;

    D2D1_BITMAP_PROPERTIES1 bg_props = D2D1::BitmapProperties1(
        D2D1_BITMAP_OPTIONS_NONE,
        D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.0f, 96.0f);
    if (FAILED(d2d_ctx_->CreateBitmapFromDxgiSurface(blur_surf.Get(), &bg_props, &d2d_bg_blur_bmp_))) return false;

    d2d_ctx_->SetDpi(dpi_, dpi_);
    return true;
}

bool GpuRenderer::resize(uint32_t width_px, uint32_t height_px, float dpi) {
    if (!ready_) return false;
    width_px = std::max(64u, width_px);
    height_px = std::max(64u, height_px);
    dpi = std::max(96.0f, dpi);
    if (width_px == width_px_ && height_px == height_px_ && std::abs(dpi - dpi_) < 0.1f) return true;

    width_px_ = width_px;
    height_px_ = height_px;
    dpi_ = dpi;
    release_size_dependent_resources();
    if (FAILED(swap_chain_->ResizeBuffers(3, width_px_, height_px_, DXGI_FORMAT_B8G8R8A8_UNORM, 0))) return false;
    return create_size_dependent_resources();
}

} // namespace shuji
