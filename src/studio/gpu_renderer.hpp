#pragma once
// Pure Native Direct3D 11 + HLSL SM 5.0 + Direct2D 1.3 + DirectWrite 3 + DirectComposition Renderer
// Zero Web/HTML/JS/WebView2/Electron. True 3-Pass HDR Optical Bloom + AgX + Real-Time Gaussian Smoked Glass.
#include <windows.h>
#include <wrl/client.h>
#include <d3d11_1.h>
#include <dxgi1_4.h>
#include <d2d1_3.h>
#include <d2d1effects_2.h>
#include <dwrite_3.h>
#include <dcomp.h>
#include <wincodec.h>
#include <string>
#include <list>
#include <unordered_map>

namespace shuji {

struct GpuStarSlot {
    float u = 0.0f;         // normalized X [0..1]
    float v = 0.0f;         // normalized Y top-down [0..1]
    float intensity = 0.0f; // 0 = off, ~0.85 rest, ~1.45 hover
    float hue = 0.0f;       // 0 = sapphire, 1 = champagne, 2 = jade
    float breath = 0.0f;    // [0..1] breathing lighthouse alert (unread / running / review)
    float phase = 0.0f;     // unique phase offset (radians)
    float binary = 0.0f;    // 1.0 for orbiting companion star
    float opacity = 1.0f;   // mode fade [0..1]
};

struct ShaderParams {
    float time = 0.0f;
    float stream_energy = 0.14f;
    float mouse_x = 0.0f;
    float mouse_y = 0.0f;
    float handoff = 0.0f;
    float pure = 0.0f;
    float ripple_u = 0.5f;
    float ripple_v = 0.3f;
    float ripple_age = 0.0f;
    float ripple_active = 0.0f;
    float sea_drop = 0.0f;
    float orbit_dome = 0.0f;
    float intro_p = 0.0f;   // 0 = normal settled mode; (0..1] = Ultra cinema opening progress
    int star_count = 0;
    GpuStarSlot stars[16]{};
};

struct FontVault {
    // Luxury Serif (Noto Serif SC, variable light weight + DirectWrite character spacing)
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_hero;      // 36pt wght 340 (Ultra opening title)
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_brand;     // 15.5pt wght 320
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_h1;        // 22pt wght 300
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_pure;      // 22pt wght 340
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_drawer;    // 16pt wght 280
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_nav;       // 13.5pt wght 320
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_seat;      // 13.5pt wght 360
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_sec;       // 13pt wght 320
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_ws;        // 12.6pt wght 340
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_act;       // 12.5pt wght 340
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_small;     // 11.2pt wght 320
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_micro;     // 10.2pt wght 320
    Microsoft::WRL::ComPtr<IDWriteTextFormat> serif_shot_line; // 18pt wght 360

    // Engravings (Felix Titling / Perpetua Titling MT)
    Microsoft::WRL::ComPtr<IDWriteTextFormat> engrave_sm;      // 9pt

    // Body prose & input (Clean Noto Sans SC — zero ornament)
    Microsoft::WRL::ComPtr<IDWriteTextFormat> body_prose;      // 14.5pt regular
    Microsoft::WRL::ComPtr<IDWriteTextFormat> body_sub;        // 11.5pt regular
    Microsoft::WRL::ComPtr<IDWriteTextFormat> body_micro;      // 10.8pt regular

    // Monospace code & telemetry (Cascadia Mono)
    Microsoft::WRL::ComPtr<IDWriteTextFormat> mono_code;       // 12pt
    Microsoft::WRL::ComPtr<IDWriteTextFormat> mono_sm;         // 10.5pt
    Microsoft::WRL::ComPtr<IDWriteTextFormat> mono_xs;         // 9.2pt
};

class GpuRenderer {
public:
    GpuRenderer() = default;
    ~GpuRenderer() { shutdown(); }

    GpuRenderer(const GpuRenderer&) = delete;
    GpuRenderer& operator=(const GpuRenderer&) = delete;

    bool init(HWND hwnd, uint32_t width_px, uint32_t height_px, float dpi);
    void shutdown();
    bool resize(uint32_t width_px, uint32_t height_px, float dpi);

    // 1. Runs 3-Pass HLSL 「星弧海澜」 + Dual-Kawase HDR Bloom + AgX + Dither -> Backbuffer
    // 2. Copies live rendered backdrop for real-time Gaussian smoked-glass veils
    // 3. Begins Direct2D 1.3 drawing pass
    bool begin_frame(const ShaderParams& params);

    // Ends Direct2D pass & presents via DXGI Flip-Discard + DirectComposition
    void end_frame(bool vsync = true);

    // Ends Direct2D pass, captures exact current backbuffer to lossless PNG BEFORE Present, then presents
    bool end_frame_and_capture(const std::wstring& out_path);

    // Captures current backbuffer to lossless PNG via WIC
    bool capture_png(const std::wstring& out_path);

    // Real-time GPU blurred smoked-glass helpers (using live background texture!)
    void draw_feathered_left_veil(float width_dip, float height_dip, float x_offset_dip);
    void draw_feathered_right_veil(float width_dip, float height_dip, float win_w_dip, float x_offset_dip);
    void draw_frosted_block(D2D1_RECT_F rect, float tint_alpha_top = 0.64f, float tint_alpha_bot = 0.50f);
    void draw_optical_glass_card(D2D1_RECT_F rect, float radius = 12.0f,
                                 float fill_top_a = 0.68f, float fill_bot_a = 0.54f,
                                 float rim_alpha = 0.24f, bool warm_accent = false,
                                 bool with_shadow = false);
    void clear_text_cache();

    // DirectWrite tracked text helper (crisp kerning + letter-spacing + optional single-line or wrapped ellipsis & clip)
    void draw_tracked_text(
        const std::wstring& text,
        IDWriteTextFormat* fmt,
        D2D1_RECT_F rect,
        ID2D1Brush* brush,
        float tracking_em = 0.0f,
        DWRITE_TEXT_ALIGNMENT align = DWRITE_TEXT_ALIGNMENT_LEADING,
        bool drop_shadow = false,
        bool single_line_ellipsis = false,
        bool wrap_clip_ellipsis = false);

    float measure_tracked_width(const std::wstring& text, IDWriteTextFormat* fmt, float tracking_em = 0.0f);
    float measure_wrapped_height(const std::wstring& text, IDWriteTextFormat* fmt, float max_width, float tracking_em = 0.0f);

    ID2D1DeviceContext2* d2d() const { return d2d_ctx_.Get(); }
    ID2D1Factory3* d2d_factory() const { return d2d_factory_.Get(); }
    IDWriteFactory5* dwrite() const { return dwrite_factory_.Get(); }
    const FontVault& fonts() const { return fonts_; }

    void set_ui_language(bool english);
    bool is_english_ui() const { return english_ui_; }

    float dip_width() const { return static_cast<float>(width_px_) * 96.0f / dpi_; }
    float dip_height() const { return static_cast<float>(height_px_) * 96.0f / dpi_; }
    float dpi() const { return dpi_; }
    bool is_ready() const { return ready_; }

private:
    bool create_shaders();
    bool create_size_dependent_resources();
    void release_size_dependent_resources();
    bool init_fonts();
    Microsoft::WRL::ComPtr<IDWriteTextFormat> make_font(
        const wchar_t* family, float size_dip, DWRITE_FONT_WEIGHT weight, float axis_weight = 0.0f);

    HWND hwnd_ = nullptr;
    uint32_t width_px_ = 1440;
    uint32_t height_px_ = 900;
    float dpi_ = 96.0f;
    bool ready_ = false;
    bool english_ui_ = false;

    // D3D11 + DXGI + DirectComposition
    Microsoft::WRL::ComPtr<ID3D11Device> d3d_dev_;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> d3d_ctx_;
    Microsoft::WRL::ComPtr<IDXGISwapChain1> swap_chain_;
    Microsoft::WRL::ComPtr<IDCompositionDevice> dcomp_dev_;
    Microsoft::WRL::ComPtr<IDCompositionTarget> dcomp_target_;
    Microsoft::WRL::ComPtr<IDCompositionVisual> dcomp_visual_;

    // Shaders & Pipeline
    Microsoft::WRL::ComPtr<ID3D11VertexShader> vs_fullscreen_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> ps_scene_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> ps_bloom_extract_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> ps_kawase_;
    Microsoft::WRL::ComPtr<ID3D11PixelShader> ps_agx_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> cb_scene_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> cb_blur_;
    Microsoft::WRL::ComPtr<ID3D11Buffer> cb_post_;
    Microsoft::WRL::ComPtr<ID3D11SamplerState> samp_linear_;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> rs_cull_none_;
    Microsoft::WRL::ComPtr<ID3D11BlendState> bs_opaque_;

    // HDR + Bloom RTs + Backbuffer + Fast 1/4-Res GPU Kawase Smoked-Glass Backdrop
    Microsoft::WRL::ComPtr<ID3D11Texture2D> back_tex_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> back_rtv_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> bg_copy_tex_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> bg_copy_srv_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> bg_half_tex_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> bg_half_rtv_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> bg_half_srv_;
    Microsoft::WRL::ComPtr<ID3D11Texture2D> bg_blur_tex_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> bg_blur_rtv_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> bg_blur_srv_;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> hdr_tex_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> hdr_rtv_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> hdr_srv_;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> bloom_half_a_tex_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> bloom_half_a_rtv_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> bloom_half_a_srv_;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> bloom_qtr_tex_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> bloom_qtr_rtv_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> bloom_qtr_srv_;

    Microsoft::WRL::ComPtr<ID3D11Texture2D> bloom_half_b_tex_;
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> bloom_half_b_rtv_;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> bloom_half_b_srv_;

    // Direct2D 1.3 + DirectWrite 3 + Gaussian Smoked Glass Effect
    Microsoft::WRL::ComPtr<ID2D1Factory3> d2d_factory_;
    Microsoft::WRL::ComPtr<ID2D1Device2> d2d_dev_;
    Microsoft::WRL::ComPtr<ID2D1DeviceContext2> d2d_ctx_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> d2d_target_bmp_;
    Microsoft::WRL::ComPtr<ID2D1Bitmap1> d2d_bg_blur_bmp_;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> shadow_brush_;
    Microsoft::WRL::ComPtr<IDWriteRenderingParams> text_render_params_;

    struct TextCacheKey {
        uint64_t hash = 0;
        uint32_t len = 0;
        int w_q = 0;
        int h_q = 0;
        uintptr_t fmt_ptr = 0;
        uint32_t flags = 0;
        bool operator==(const TextCacheKey& o) const {
            return hash == o.hash && len == o.len && w_q == o.w_q && h_q == o.h_q && fmt_ptr == o.fmt_ptr && flags == o.flags;
        }
    };
    struct TextCacheHash {
        size_t operator()(const TextCacheKey& k) const {
            uint64_t h = k.hash ^ (static_cast<uint64_t>(k.w_q) << 17) ^ (static_cast<uint64_t>(k.h_q) << 31)
                       ^ static_cast<uint64_t>(k.fmt_ptr) ^ (static_cast<uint64_t>(k.flags) << 48);
            h ^= h >> 33; h *= 0xff51afd7ed558ccdULL; h ^= h >> 33;
            return static_cast<size_t>(h);
        }
    };
    std::list<TextCacheKey> text_lru_;
    std::unordered_map<TextCacheKey, std::pair<Microsoft::WRL::ComPtr<IDWriteTextLayout>, std::list<TextCacheKey>::iterator>, TextCacheHash> text_cache_;

    Microsoft::WRL::ComPtr<IDWriteFactory5> dwrite_factory_;
    FontVault fonts_;
};

} // namespace shuji
