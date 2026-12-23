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

bool GpuRenderer::begin_frame(const ShaderParams& p) {
    if (!ready_) return false;

    // Unbind D2D target and restore clean opaque un-culled D3D11 pipeline state before 3-pass HDR background
    d2d_ctx_->SetTarget(nullptr);

    ID3D11ShaderResourceView* null_srvs[2] = { nullptr, nullptr };
    d3d_ctx_->PSSetShaderResources(0, 2, null_srvs);
    d3d_ctx_->IASetInputLayout(nullptr);
    d3d_ctx_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    d3d_ctx_->RSSetState(rs_cull_none_.Get());
    d3d_ctx_->OMSetBlendState(bs_opaque_.Get(), nullptr, 0xFFFFFFFFu);
    d3d_ctx_->OMSetDepthStencilState(nullptr, 0);
    d3d_ctx_->GSSetShader(nullptr, nullptr, 0);
    d3d_ctx_->HSSetShader(nullptr, nullptr, 0);
    d3d_ctx_->DSSetShader(nullptr, nullptr, 0);
    d3d_ctx_->VSSetShader(vs_fullscreen_.Get(), nullptr, 0);
    ID3D11SamplerState* samps[1] = { samp_linear_.Get() };
    d3d_ctx_->PSSetSamplers(0, 1, samps);

    auto set_vp = [&](uint32_t w, uint32_t h) {
        D3D11_VIEWPORT vp{ 0.0f, 0.0f, static_cast<float>(std::max(1u, w)), static_cast<float>(std::max(1u, h)), 0.0f, 1.0f };
        d3d_ctx_->RSSetViewports(1, &vp);
    };

    // --- PASS 1: 6-Layer 「星弧海澜」 Linear HDR ---
    {
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(d3d_ctx_->Map(cb_scene_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            SceneCBData d{};
            d.u_res[0] = static_cast<float>(width_px_);
            d.u_res[1] = static_cast<float>(height_px_);
            d.u_time = p.time;
            d.u_stream = p.stream_energy;
            d.u_mouse[0] = p.mouse_x;
            d.u_mouse[1] = p.mouse_y;
            d.u_handoff = p.handoff;
            d.u_pure = p.pure;
            d.u_ripple[0] = p.ripple_u;
            d.u_ripple[1] = p.ripple_v;
            d.u_ripple[2] = p.ripple_age;
            d.u_ripple[3] = p.ripple_active;
            d.u_mode[0] = p.sea_drop;
            d.u_mode[1] = p.orbit_dome;
            int sc = std::clamp(p.star_count, 0, 16);
            d.u_mode[2] = static_cast<float>(sc);
            d.u_mode[3] = std::clamp(p.intro_p, 0.0f, 1.0f);
            for (int i = 0; i < sc; ++i) {
                d.u_stars[i][0] = p.stars[i].u;
                d.u_stars[i][1] = p.stars[i].v;
                d.u_stars[i][2] = p.stars[i].intensity;
                d.u_stars[i][3] = p.stars[i].hue;
                d.u_star_meta[i][0] = p.stars[i].breath;
                d.u_star_meta[i][1] = p.stars[i].phase;
                d.u_star_meta[i][2] = p.stars[i].binary;
                d.u_star_meta[i][3] = p.stars[i].opacity;
            }
            std::memcpy(m.pData, &d, sizeof(d));
            d3d_ctx_->Unmap(cb_scene_.Get(), 0);
        }
        ID3D11RenderTargetView* rtv = hdr_rtv_.Get();
        d3d_ctx_->OMSetRenderTargets(1, &rtv, nullptr);
        set_vp(width_px_, height_px_);
        d3d_ctx_->PSSetShader(ps_scene_.Get(), nullptr, 0);
        ID3D11Buffer* cb = cb_scene_.Get();
        d3d_ctx_->PSSetConstantBuffers(0, 1, &cb);
        d3d_ctx_->Draw(3, 0);
    }

    const uint32_t hw = std::max(1u, width_px_ / 2), hh = std::max(1u, height_px_ / 2);
    const uint32_t qw = std::max(1u, width_px_ / 4), qh = std::max(1u, height_px_ / 4);

    // --- PASS 2a: Bloom Extract (HDR -> Half-A) ---
    {
        ID3D11RenderTargetView* rtv = bloom_half_a_rtv_.Get();
        d3d_ctx_->OMSetRenderTargets(1, &rtv, nullptr);
        set_vp(hw, hh);
        d3d_ctx_->PSSetShader(ps_bloom_extract_.Get(), nullptr, 0);
        ID3D11ShaderResourceView* srv = hdr_srv_.Get();
        d3d_ctx_->PSSetShaderResources(0, 1, &srv);
        d3d_ctx_->Draw(3, 0);
        d3d_ctx_->PSSetShaderResources(0, 1, null_srvs);
    }

    auto run_kawase = [&](ID3D11ShaderResourceView* src, ID3D11RenderTargetView* dst,
                          uint32_t src_w, uint32_t src_h, uint32_t dst_w, uint32_t dst_h, float spread) {
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(d3d_ctx_->Map(cb_blur_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            BlurCBData d{ { 1.0f / std::max(1u, src_w), 1.0f / std::max(1u, src_h) }, spread, 0.0f };
            std::memcpy(m.pData, &d, sizeof(d));
            d3d_ctx_->Unmap(cb_blur_.Get(), 0);
        }
        d3d_ctx_->OMSetRenderTargets(1, &dst, nullptr);
        set_vp(dst_w, dst_h);
        d3d_ctx_->PSSetShader(ps_kawase_.Get(), nullptr, 0);
        ID3D11Buffer* cb = cb_blur_.Get();
        d3d_ctx_->PSSetConstantBuffers(0, 1, &cb);
        d3d_ctx_->PSSetShaderResources(0, 1, &src);
        d3d_ctx_->Draw(3, 0);
        d3d_ctx_->PSSetShaderResources(0, 1, null_srvs);
    };

    // --- PASS 2b: Dual-Kawase Downsample (Half-A -> Qtr) & Upsample (Qtr -> Half-B) ---
    run_kawase(bloom_half_a_srv_.Get(), bloom_qtr_rtv_.Get(), hw, hh, qw, qh, 1.0f);
    run_kawase(bloom_qtr_srv_.Get(), bloom_half_b_rtv_.Get(), qw, qh, hw, hh, 1.65f);

    // --- PASS 3: Composite + AgX Tone Map + Triangular Dither -> Backbuffer ---
    {
        D3D11_MAPPED_SUBRESOURCE m{};
        if (SUCCEEDED(d3d_ctx_->Map(cb_post_.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            // Restrained optical halation bloom swell during Ultra opening ignition peak (0.14 -> 0.21 -> 0.14)
            float bloom_s = 0.14f;
            if (p.intro_p > 0.001f && p.intro_p < 0.72f) {
                float peak = std::sin(std::clamp((p.intro_p - 0.04f) / 0.58f, 0.0f, 1.0f) * 3.14159265f);
                bloom_s = 0.14f + 0.07f * peak * peak;
            }
            PostCBData d{ { static_cast<float>(width_px_), static_cast<float>(height_px_) }, p.time, bloom_s };
            std::memcpy(m.pData, &d, sizeof(d));
            d3d_ctx_->Unmap(cb_post_.Get(), 0);
        }
        ID3D11RenderTargetView* rtv = back_rtv_.Get();
        d3d_ctx_->OMSetRenderTargets(1, &rtv, nullptr);
        set_vp(width_px_, height_px_);
        d3d_ctx_->PSSetShader(ps_agx_.Get(), nullptr, 0);
        ID3D11Buffer* cb = cb_post_.Get();
        d3d_ctx_->PSSetConstantBuffers(0, 1, &cb);
        ID3D11ShaderResourceView* srvs[2] = { hdr_srv_.Get(), bloom_half_b_srv_.Get() };
        d3d_ctx_->PSSetShaderResources(0, 2, srvs);
        d3d_ctx_->Draw(3, 0);
        d3d_ctx_->PSSetShaderResources(0, 2, null_srvs);
    }

    // Ultra-fast 0.08ms 2-pass hardware GPU Kawase blur into 1/4-res BGRA texture for zero-stutter smoked-glass veils
    ID3D11RenderTargetView* null_rtv = nullptr;
    d3d_ctx_->OMSetRenderTargets(1, &null_rtv, nullptr);
    d3d_ctx_->CopyResource(bg_copy_tex_.Get(), back_tex_.Get());
    run_kawase(bg_copy_srv_.Get(), bg_half_rtv_.Get(), width_px_, height_px_, hw, hh, 1.55f);
    run_kawase(bg_half_srv_.Get(), bg_blur_rtv_.Get(), hw, hh, qw, qh, 2.35f);
    d3d_ctx_->OMSetRenderTargets(1, &null_rtv, nullptr);

    // Begin Direct2D 1.3 optical UI composition
    d2d_ctx_->SetTarget(d2d_target_bmp_.Get());
    d2d_ctx_->BeginDraw();
    d2d_ctx_->SetTransform(D2D1::Matrix3x2F::Identity());
    return true;
}

void GpuRenderer::end_frame(bool vsync) {
    if (!ready_) return;
    d2d_ctx_->EndDraw();
    swap_chain_->Present(vsync ? 1 : 0, 0);
    dcomp_dev_->Commit();
}

bool GpuRenderer::end_frame_and_capture(const std::wstring& out_path) {
    if (!ready_) return false;
    HRESULT hr = d2d_ctx_->EndDraw();
    if (FAILED(hr)) return false;
    d3d_ctx_->Flush();
    bool ok = capture_png(out_path);
    swap_chain_->Present(0, 0);
    dcomp_dev_->Commit();
    return ok;
}

bool GpuRenderer::capture_png(const std::wstring& out_path) {
    if (!ready_ || !back_tex_) return false;
    D3D11_TEXTURE2D_DESC desc{};
    back_tex_->GetDesc(&desc);
    desc.Usage = D3D11_USAGE_STAGING;
    desc.BindFlags = 0;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    desc.MiscFlags = 0;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
    if (FAILED(d3d_dev_->CreateTexture2D(&desc, nullptr, &staging))) return false;
    d3d_ctx_->CopyResource(staging.Get(), back_tex_.Get());

    D3D11_MAPPED_SUBRESOURCE mapped{};
    if (FAILED(d3d_ctx_->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped))) return false;

    Microsoft::WRL::ComPtr<IWICImagingFactory> wic;
    Microsoft::WRL::ComPtr<IWICStream> stream;
    Microsoft::WRL::ComPtr<IWICBitmapEncoder> encoder;
    Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic))) &&
        SUCCEEDED(wic->CreateStream(&stream)) &&
        SUCCEEDED(stream->InitializeFromFilename(out_path.c_str(), GENERIC_WRITE)) &&
        SUCCEEDED(wic->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
        SUCCEEDED(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache)) &&
        SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr)) &&
        SUCCEEDED(frame->Initialize(nullptr)) &&
        SUCCEEDED(frame->SetSize(desc.Width, desc.Height))) {
        WICPixelFormatGUID pf = GUID_WICPixelFormat32bppBGRA;
        frame->SetPixelFormat(&pf);
        // Ensure opaque alpha on saved PNG
        std::vector<uint8_t> buf(static_cast<size_t>(desc.Width) * desc.Height * 4);
        for (uint32_t y = 0; y < desc.Height; ++y) {
            const uint8_t* src = static_cast<const uint8_t*>(mapped.pData) + static_cast<size_t>(y) * mapped.RowPitch;
            uint8_t* dst = buf.data() + static_cast<size_t>(y) * desc.Width * 4;
            std::memcpy(dst, src, static_cast<size_t>(desc.Width) * 4);
            for (uint32_t x = 0; x < desc.Width; ++x) dst[x * 4 + 3] = 255;
        }
        if (SUCCEEDED(frame->WritePixels(desc.Height, desc.Width * 4, static_cast<UINT>(buf.size()), buf.data())) &&
            SUCCEEDED(frame->Commit()) &&
            SUCCEEDED(encoder->Commit())) {
            ok = true;
        }
    }
    d3d_ctx_->Unmap(staging.Get(), 0);
    return ok;
}

} // namespace shuji
