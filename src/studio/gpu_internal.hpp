#pragma once
// 内部 GPU 渲染管线公共常量缓冲区与渲染目标构建辅助（由 gpu_init.cpp 与 gpu_frame.cpp 共用）
#include "gpu_renderer.hpp"
#include <algorithm>

namespace shuji::gpu_detail {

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

inline bool create_rt(ID3D11Device* dev, uint32_t w, uint32_t h, DXGI_FORMAT fmt,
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

} // namespace shuji::gpu_detail
