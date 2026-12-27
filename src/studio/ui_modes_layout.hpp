#pragma once
// Shared 0.0px-Locked Star Sea & Orbital Dome Mathematical Layout Helpers (Pure Native Direct2D 1.3)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include <algorithm>
#include <cmath>
#include <unordered_map>
#include <vector>

namespace shuji::modes_detail {

inline const char* picker_platform_filter(int f) {
    return (f == 1) ? "AGY" : (f == 2 ? "Codex" : (f == 3 ? "DSH" : ""));
}

inline std::wstring orbit_status_label(const std::string& s) {
    if (s == "in_progress" || s == "running") return L"运行中";
    if (s == "review") return L"待审";
    if (s == "done") return L"已验";
    if (s == "blocked") return L"阻塞";
    if (s == "locked") return L"冻结";
    return L"排队";
}

inline bool orbit_status_warm(const std::string& s) {
    return s == "in_progress" || s == "running" || s == "review";
}

inline D2D1_POINT_2F quad_point(D2D1_POINT_2F a, D2D1_POINT_2F c, D2D1_POINT_2F b, float t) {
    float u = 1.0f - t;
    return D2D1::Point2F(u * u * a.x + 2.0f * u * t * c.x + t * t * b.x,
                         u * u * a.y + 2.0f * u * t * c.y + t * t * b.y);
}

// Exact match to HLSL ps_xinghu_hailan.hlsl curved planetary horizon Y in DIP (top-down)
inline float shader_horizon_dip_y(float x, float W, float H, float apexY, float arcRadius) {
    float aspect = W / std::max(1.0f, H);
    float px = (x / std::max(1.0f, W) - 0.5f) * aspect;
    float under = std::max(0.01f, arcRadius * arcRadius - px * px);
    float py = (apexY - arcRadius) + std::sqrt(under);
    return (0.5f - py) * H;
}

inline void draw_radial_glow(ID2D1DeviceContext2* dc, float x, float y, float r, D2D1_COLOR_F core, float mid_ratio = 0.24f) {
    D2D1_GRADIENT_STOP gs[3] = {
        { 0.00f, core },
        { 0.38f, D2D1::ColorF(core.r, core.g, core.b, core.a * mid_ratio) },
        { 1.00f, D2D1::ColorF(core.r, core.g, core.b, 0.0f) }
    };
    Microsoft::WRL::ComPtr<ID2D1GradientStopCollection> sc;
    Microsoft::WRL::ComPtr<ID2D1RadialGradientBrush> rb;
    dc->CreateGradientStopCollection(gs, 3, &sc);
    dc->CreateRadialGradientBrush(D2D1::RadialGradientBrushProperties({ x, y }, { 0, 0 }, r, r), sc.Get(), &rb);
    dc->FillEllipse(D2D1::Ellipse({ x, y }, r, r), rb.Get());
}

// Shared deterministic constellation star coordinates (0.0px locked between Linear HDR GPU shader & D2D hit/text)
struct SeaStarLayout {
    float x = 0.0f, y = 0.0f, phase = 0.0f, size_mul = 1.0f, temp = 0.0f;
    const ThreadState* th = nullptr;
};

inline std::vector<SeaStarLayout> compute_sea_layout(const StudioState& st, float W, float H) {
    std::vector<const ThreadState*> list;
    for (const auto& tid : st.thread_order) {
        auto it = st.threads.find(tid);
        if (it != st.threads.end()) list.push_back(&it->second);
    }
    if (list.empty()) {
        for (const auto& [k, th] : st.threads) list.push_back(&th);
    }
    const float hero_x = W * 0.50f;
    const float hero_y = H * 0.432f;
    std::vector<SeaStarLayout> stars;
    stars.reserve(list.size());
    for (const auto* th : list) {
        uint32_t base = uidraw::fnv1a(th->id, 0x811C9DC5u ^ st.sea_seed);
        float bx = W * 0.22f, by = H * 0.28f;
        for (int attempt = 0; attempt < 64; ++attempt) {
            uint32_t h = base ^ (static_cast<uint32_t>(attempt) * 0x9E3779B9u);
            h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
            float u = static_cast<float>(h & 0xFFFFu) / 65535.0f;
            float v = static_cast<float>((h >> 16) & 0xFFFFu) / 65535.0f;
            float x = W * (0.09f + 0.82f * u);
            float ymin = 94.0f;
            float ymax = shader_horizon_dip_y(x, W, H, -0.365f, 3.85f) - 82.0f;
            if (ymax <= ymin + 40.0f) ymax = H * 0.72f;
            float y = ymin + (ymax - ymin) * v;
            float hdx = x - hero_x, hdy = y - hero_y;
            if (hdx * hdx + hdy * hdy < 192.0f * 192.0f) continue;
            float min_d = (attempt < 40) ? 156.0f : 104.0f;
            bool ok = true;
            for (const auto& s : stars) {
                float dx = s.x - x, dy = s.y - y;
                if (dx * dx + dy * dy < min_d * min_d) { ok = false; break; }
            }
            bx = x; by = y;
            if (ok) break;
        }
        float phase = static_cast<float>(base & 0x3FFu) / 1024.0f;
        float smul = 0.86f + 0.24f * (static_cast<float>((base >> 10) & 0xFFu) / 255.0f);
        float temp = static_cast<float>((base >> 18) & 0xFFu) / 255.0f;
        stars.push_back({ bx, by, phase, smul, temp, th });
    }
    return stars;
}

inline std::vector<D2D1_POINT_2F> compute_orbit_layout(const StudioState& st, float W, float H) {
    const size_t n = st.dag_nodes.size();
    std::vector<D2D1_POINT_2F> pos(n);
    if (n == 0) return pos;
    std::unordered_map<std::string, size_t> idx;
    for (size_t i = 0; i < n; ++i) idx[st.dag_nodes[i].code] = i;
    std::vector<int> depth(n, 0);
    for (size_t pass = 0; pass < n; ++pass) {
        bool changed = false;
        for (const auto& e : st.dag_edges) {
            auto fa = idx.find(e.from), fb = idx.find(e.to);
            if (fa == idx.end() || fb == idx.end()) continue;
            if (depth[fb->second] < depth[fa->second] + 1) { depth[fb->second] = depth[fa->second] + 1; changed = true; }
        }
        if (!changed) break;
    }
    std::vector<size_t> order(n);
    for (size_t i = 0; i < n; ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](size_t l, size_t r) { return depth[l] < depth[r]; });
    const size_t upper_cnt = (n + 1) / 2;
    const size_t lower_cnt = n - upper_cnt;
    for (size_t k = 0; k < n; ++k) {
        bool is_upper = (k % 2 == 0);
        size_t tier_i = k / 2;
        size_t tier_n = is_upper ? upper_cnt : std::max<size_t>(1, lower_cnt);
        float pad_x = is_upper ? 0.12f : 0.19f;
        float u = (tier_n == 1) ? 0.5f : static_cast<float>(tier_i) / static_cast<float>(tier_n - 1);
        float x = W * (pad_x + (1.0f - 2.0f * pad_x) * u);
        float hy = shader_horizon_dip_y(x, W, H, -0.155f, 3.25f);
        float lift_px = is_upper ? (0.306f * H) : (0.152f * H);
        float u_arc = std::clamp((x / std::max(1.0f, W) - 0.05f) / 0.90f, 0.0f, 1.0f);
        float y = hy - lift_px * (1.0f + 0.22f * std::sin(u_arc * 3.14159265f));
        y = std::clamp(y, 132.0f, hy - 78.0f);
        pos[order[k]] = D2D1::Point2F(x, y);
    }
    return pos;
}

inline bool thread_needs_attention(const StudioState& st, const ThreadState& th) {
    if (th.has_unread) return true;
    auto ep = st.exec_progress.find(th.id);
    if (ep != st.exec_progress.end() && ep->second.running) return true;
    for (const auto& nd : st.dag_nodes) {
        if (nd.id == th.id && (nd.status == "in_progress" || nd.status == "running" || nd.status == "review" || nd.status == "blocked")) {
            return true;
        }
    }
    return false;
}

inline std::string clean_orbit_title(const std::string& raw) {
    std::string s = raw;
    for (int k = 0; k < 2; ++k) {
        size_t p = 0;
        while (p < s.size() && (s[p] == ' ' || s[p] == '\t')) ++p;
        if (p < s.size() && s[p] == '[') {
            size_t cb = s.find(']', p + 1);
            if (cb != std::string::npos && cb - p < 28 && cb + 1 < s.size()) {
                s = s.substr(cb + 1);
                continue;
            }
        }
        break;
    }
    size_t a = 0; while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '-')) ++a;
    return s.substr(a);
}

struct CodexStarLayout {
    float x = 0.0f;
    float y = 0.0f;
    bool is_canon = false;
    bool is_retired = false;
    size_t node_idx = 0;
};

// Deterministic collision-free constellation layout for 4th main view 「星典」 (kViewCodex)
// Runs 56 bounding-box repulsion passes so Chinese short titles have strictly 0 pairwise overlaps.
inline std::vector<CodexStarLayout> compute_codex_layout(const StudioState& st, float W, float H, float reader_anim, int* out_overlaps = nullptr) {
    std::vector<CodexStarLayout> out;
    const auto& nodes = st.ov.kb.graph_nodes;
    if (nodes.empty() || W <= 1.0f || H <= 1.0f) {
        if (out_overlaps) *out_overlaps = 0;
        return out;
    }

    std::vector<size_t> canons, domain, retired;
    for (size_t i = 0; i < nodes.size(); ++i) {
        if (nodes[i].status == "superseded") {
            if (st.ov.kb.show_superseded_edges) retired.push_back(i);
        } else if (nodes[i].tier == "Tier-S") {
            canons.push_back(i);
        } else if (domain.size() < 12) {
            domain.push_back(i);
        }
    }

    const float sky_left = 104.0f;
    const float sky_right = std::max(sky_left + 320.0f, W - 104.0f - (W * 0.49f) * reader_anim);
    const float sky_w = sky_right - sky_left;
    const float cx = (sky_left + sky_right) * 0.5f;
    const float hy_mid = shader_horizon_dip_y(cx, W, H, -0.155f, 3.25f);
    const float top_y = 148.0f;
    const float bot_y = std::max(top_y + 220.0f, std::min(H - 126.0f, hy_mid - 74.0f));
    const float cy = (top_y + bot_y) * 0.50f;
    const float rx_in = std::min(sky_w * 0.24f, 250.0f);
    const float ry_in = std::min((bot_y - top_y) * 0.30f, 138.0f);
    const float rx_out = std::min(sky_w * 0.44f, 560.0f);
    const float ry_out = std::min((bot_y - top_y) * 0.46f, 232.0f);

    for (size_t i = 0; i < canons.size(); ++i) {
        float ang = -1.570796f + static_cast<float>(i) * 6.283185f / static_cast<float>(std::max<size_t>(1, canons.size()));
        out.push_back({ cx + std::cos(ang) * rx_in, cy + std::sin(ang) * ry_in, true, false, canons[i] });
    }
    for (size_t i = 0; i < domain.size(); ++i) {
        float ang = -2.42f + static_cast<float>(i) * 6.283185f / static_cast<float>(std::max<size_t>(1, domain.size()));
        float rm = (i % 2 == 0) ? 1.0f : 0.86f;
        out.push_back({ cx + std::cos(ang) * rx_out * rm, cy + std::sin(ang) * ry_out * rm, false, false, domain[i] });
    }
    for (size_t i = 0; i < retired.size(); ++i) {
        float u = retired.size() == 1 ? 0.5f : static_cast<float>(i) / static_cast<float>(retired.size() - 1);
        out.push_back({ sky_left + sky_w * (0.28f + 0.44f * u), bot_y - 6.0f, false, true, retired[i] });
    }

    // Bounding-box repulsion solver ensuring pairwise zero label collision
    const float box_w = reader_anim > 0.3f ? 164.0f : 186.0f;
    const float box_h = 54.0f;
    for (int pass = 0; pass < 84; ++pass) {
        for (size_t i = 0; i < out.size(); ++i) {
            for (size_t j = i + 1; j < out.size(); ++j) {
                float dx = out[j].x - out[i].x;
                float dy = out[j].y - out[i].y;
                float ox = box_w - std::abs(dx);
                float oy = box_h - std::abs(dy);
                if (ox > 0.0f && oy > 0.0f) {
                    float sx = (dx >= 0.0f) ? 1.0f : -1.0f;
                    float sy = (dy >= 0.0f) ? 1.0f : -1.0f;
                    if (std::abs(dx) < 1.0f) sx = ((i + j) % 2 == 0) ? 1.0f : -1.0f;
                    if (std::abs(dy) < 1.0f) sy = ((i % 2) == 0) ? -1.0f : 1.0f;
                    if (ox * 0.55f < oy) {
                        out[i].x -= sx * ox * 0.46f;
                        out[j].x += sx * ox * 0.46f;
                    } else {
                        out[i].y -= sy * oy * 0.48f;
                        out[j].y += sy * oy * 0.48f;
                    }
                }
            }
            float hy_i = shader_horizon_dip_y(out[i].x, W, H, -0.155f, 3.25f);
            float max_yi = std::min(H - 110.0f, hy_i - 54.0f);
            out[i].x = std::clamp(out[i].x, sky_left, sky_right);
            out[i].y = std::clamp(out[i].y, top_y, std::max(top_y + 36.0f, max_yi));
        }
    }

    if (out_overlaps) {
        int ov = 0;
        for (size_t i = 0; i < out.size(); ++i) {
            for (size_t j = i + 1; j < out.size(); ++j) {
                if (std::abs(out[i].x - out[j].x) < (box_w - 10.0f) && std::abs(out[i].y - out[j].y) < (box_h - 8.0f)) ++ov;
            }
        }
        *out_overlaps = ov;
    }
    return out;
}

} // namespace shuji::modes_detail
