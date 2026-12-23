#pragma once
// Shared Direct2D micro-helpers for shuji-studio UI translation units (single source of truth).
#include <d2d1_3.h>
#include <wrl/client.h>
#include <cstdint>
#include <string>
#include "../common/win_util.hpp"

namespace shuji::uidraw {

inline D2D1_COLOR_F rgba(uint8_t r, uint8_t g, uint8_t b, float a = 1.0f) {
    return D2D1::ColorF(r / 255.0f, g / 255.0f, b / 255.0f, a);
}

inline Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> solid(ID2D1DeviceContext2* dc, D2D1_COLOR_F c) {
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br;
    dc->CreateSolidColorBrush(c, &br);
    return br;
}

inline Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> make_vgrad(
    ID2D1DeviceContext2* dc, float y0, float y1, D2D1_COLOR_F c0, D2D1_COLOR_F c1, D2D1_COLOR_F c2) {
    D2D1_GRADIENT_STOP st[3] = { { 0.0f, c0 }, { 0.65f, c1 }, { 1.0f, c2 } };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1LinearGradientBrush> br;
    dc->CreateGradientStopCollection(st, 3, &sc);
    dc->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties(D2D1::Point2F(0, y0), D2D1::Point2F(0, y1)), sc.Get(), &br);
    return br;
}

inline std::wstring utf8_w(const std::string& s) { return utf8_to_wide(s); }

inline bool pt_in_rect(float x, float y, D2D1_RECT_F r) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

// Approximate luminous horizon curve rendered by ps_xinghu_hailan.hlsl (DIP space)
inline float horizon_y(float x, float W, float H) {
    float k = (W > 1.0f) ? (x - W * 0.5f) / (W * 0.5f) : 0.0f;
    return H * (0.392f + 0.108f * k * k);
}

inline uint32_t fnv1a(const std::string& s, uint32_t seed = 2166136261u) {
    uint32_t h = seed;
    for (unsigned char c : s) { h ^= c; h *= 16777619u; }
    return h;
}

inline std::string short_sid_display(const std::string& sid, size_t n = 8) {
    if (sid.empty()) return "-";
    size_t off = (sid.rfind("session-", 0) == 0 && sid.size() > 8) ? 8 : 0;
    return sid.substr(off, std::min<size_t>(sid.size() - off, n));
}

} // namespace shuji::uidraw
