#pragma once
// Haute-Horlogerie Precision Geometric Vector UI Icons & Etched Crystal Badges (shuji-studio.exe v1.0.0)
// Pure Direct2D 1.3 mathematical vector geometry — ZERO Unicode emoji substitution, ZERO opaque plastic stickers.
#include <d2d1_3.h>
#include <string>
#include "gpu_renderer.hpp"

namespace shuji::uivec {

enum class UiIcon {
    Gear,
    Pin,
    ChevronsUpDown,
    Refresh,
    Plus,
    TideHorizon,
    Accounts,
    Profile,
    Layout,
    Command,
    Shield,
    Relay,
    Gateway,
    Search,
    Edit,
    Check,
    Close,
    Spark,
    ExternalArrow
};

// Draws a crisp, subpixel-balanced geometric line icon centered at (cx, cy) within `size` DIP.
void draw_icon(ID2D1DeviceContext2* dc, ID2D1Factory3* fac, UiIcon icon,
               float cx, float cy, float size, D2D1_COLOR_F col, float stroke_w = 1.18f, bool filled_state = false);

// Draws a translucent smoked-crystal etched micro-tag (zero solid white/mint/orange plastic background).
// Returns the right-edge X coordinate of the drawn tag.
float draw_etched_tag(GpuRenderer& gpu, float x, float cy, const std::string& label,
                      const std::string& theme, float max_w = 148.0f);

// Draws an authentic per-account circular avatar:
// 1. Real decoded account photo if `bmp` is present;
// 2. Otherwise platform-authentic Haute-Horlogerie disc (AGY sapphire crest, Codex warm terracotta-amber monogram, DSH abyssal whale emblem).
void draw_account_avatar(GpuRenderer& gpu, ID2D1Bitmap1* bmp, const std::string& name,
                         const std::string& platform, float cx, float cy, float r,
                         bool online, bool show_vendor_subbadge = false);

} // namespace shuji::uivec
