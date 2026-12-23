#pragma once
#include "ui_markdown_parse.hpp"

namespace shuji::md {
namespace detail {

enum class OpKind : uint8_t {
    TextLayout = 0,
    CodeRect,
    HLine,
    QuoteBar,
    BulletDot
};

struct InlineCodeChip {
    float left = 0.0f;
    float top = 0.0f;
    float right = 0.0f;
    float bottom = 0.0f;
};

struct CompiledOp {
    OpKind kind = OpKind::TextLayout;
    float x = 0.0f;
    float y = 0.0f;
    float w = 0.0f;
    float h = 0.0f;
    D2D1_COLOR_F col{};
    bool bold_shadow = false;
    Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
    std::vector<Span> spans; // applied lazily on first visible draw with active D2D device brushes
    bool spans_applied = false;
    std::vector<InlineCodeChip> code_chips; // crisp frosted optical chips behind inline `code` tokens
};

struct CompiledBlock {
    float total_h = 0.0f;
    std::vector<CompiledOp> ops;
};

struct CacheKey {
    uint64_t hash = 0;
    uint32_t len = 0;
    int width_q = 0;
    uint32_t col_key = 0;
    bool operator==(const CacheKey& o) const {
        return hash == o.hash && len == o.len && width_q == o.width_q && col_key == o.col_key;
    }
};

struct CacheKeyHash {
    size_t operator()(const CacheKey& k) const {
        uint64_t h = k.hash ^ (static_cast<uint64_t>(k.len) << 17) ^ (static_cast<uint64_t>(k.width_q) << 33) ^ k.col_key;
        h ^= h >> 33; h *= 0xff51afd7ed558ccdULL; h ^= h >> 33;
        return static_cast<size_t>(h);
    }
};

inline uint64_t fnv1a64(const std::string& s) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
    return h;
}

struct MdCacheStore {
    ID2D1DeviceContext* owner_dc = nullptr;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_bold;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_code;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_link;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_shadow;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_code_bg;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_code_bar;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_chip_bg;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_chip_rim;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_quote_bar;
    Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> br_bullet;

    std::list<CacheKey> lru;
    std::unordered_map<CacheKey, std::pair<CompiledBlock, std::list<CacheKey>::iterator>, CacheKeyHash> map;

    void clear() {
        owner_dc = nullptr;
        br_bold.Reset(); br_code.Reset(); br_link.Reset(); br_shadow.Reset();
        br_code_bg.Reset(); br_code_bar.Reset(); br_chip_bg.Reset(); br_chip_rim.Reset();
        br_quote_bar.Reset(); br_bullet.Reset();
        map.clear();
        lru.clear();
    }

    void ensure_brushes(ID2D1DeviceContext2* dc) {
        if (owner_dc == dc && br_bold) return;
        clear();
        owner_dc = dc;
        br_bold      = solid(dc, rgba(252, 253, 255, 0.99f));
        br_code      = solid(dc, rgba(182, 228, 255, 0.96f));
        br_link      = solid(dc, rgba(138, 210, 255, 0.96f));
        br_shadow    = solid(dc, rgba(1, 5, 14, 0.52f));
        br_code_bg   = solid(dc, rgba(4, 11, 24, 0.72f));
        br_code_bar  = solid(dc, rgba(132, 206, 255, 0.42f));
        br_chip_bg   = solid(dc, rgba(115, 196, 255, 0.095f));
        br_chip_rim  = solid(dc, rgba(164, 218, 255, 0.17f));
        br_quote_bar = solid(dc, rgba(244, 214, 182, 0.50f));
        br_bullet    = solid(dc, rgba(164, 218, 255, 0.84f));
    }

    CompiledBlock compile(GpuRenderer& gpu, const std::string& md_utf8, float w, D2D1_COLOR_F prose_col) {
        CompiledBlock cb;
        const auto& f = gpu.fonts();
        float y = 0.0f;

        auto add_inline = [&](const std::wstring& raw_md, IDWriteTextFormat* fmt,
                              float x, float cur_y, float max_w, D2D1_COLOR_F col,
                              bool bold_base = false, bool single_line = false) -> float {
            if (!fmt || raw_md.empty()) return 0.0f;
            InlineParsed ip = parse_inline_markdown(raw_md);
            if (ip.text.empty()) return 0.0f;
            Microsoft::WRL::ComPtr<IDWriteTextLayout> layout;
            if (FAILED(gpu.dwrite()->CreateTextLayout(
                    ip.text.c_str(), static_cast<UINT32>(ip.text.size()),
                    fmt, std::max(32.0f, max_w), 4096.0f, &layout))) {
                return 20.0f;
            }
            if (single_line) {
                layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                Microsoft::WRL::ComPtr<IDWriteInlineObject> trim_sign;
                if (SUCCEEDED(gpu.dwrite()->CreateEllipsisTrimmingSign(fmt, &trim_sign))) {
                    DWRITE_TRIMMING trim{};
                    trim.granularity = DWRITE_TRIMMING_GRANULARITY_CHARACTER;
                    layout->SetTrimming(&trim, trim_sign.Get());
                }
            }
            if (bold_base) {
                layout->SetFontWeight(DWRITE_FONT_WEIGHT_SEMI_BOLD, { 0, static_cast<UINT32>(ip.text.size()) });
            }
            std::vector<InlineCodeChip> chips;
            for (const auto& sp : ip.spans) {
                DWRITE_TEXT_RANGE rng{ sp.start, sp.len };
                if (sp.kind == 1) layout->SetFontWeight(DWRITE_FONT_WEIGHT_SEMI_BOLD, rng);
                else if (sp.kind == 2) {
                    // Static hinted Consolas Regular — ZERO variable-font italic/slant distortion!
                    layout->SetFontFamilyName(L"Consolas", rng);
                    layout->SetFontStyle(DWRITE_FONT_STYLE_NORMAL, rng);
                    layout->SetFontWeight(DWRITE_FONT_WEIGHT_NORMAL, rng);
                    layout->SetFontSize(std::max(10.0f, fmt->GetFontSize() - 0.8f), rng);
                } else if (sp.kind == 3) {
                    layout->SetUnderline(TRUE, rng);
                }
            }
            // Precompute exact frosted inline-code pill chip geometry once at compile time!
            for (const auto& sp : ip.spans) {
                if (sp.kind != 2 || sp.len == 0) continue;
                UINT32 actual = 0;
                layout->HitTestTextRange(sp.start, sp.len, 0.0f, 0.0f, nullptr, 0, &actual);
                if (actual > 0 && actual <= 16) {
                    std::vector<DWRITE_HIT_TEST_METRICS> htm(actual);
                    if (SUCCEEDED(layout->HitTestTextRange(sp.start, sp.len, 0.0f, 0.0f, htm.data(), actual, &actual))) {
                        for (UINT32 k = 0; k < actual; ++k) {
                            if (htm[k].width < 2.0f || htm[k].height < 2.0f) continue;
                            chips.push_back({ htm[k].left - 3.5f, htm[k].top + 1.0f,
                                              htm[k].left + htm[k].width + 3.5f, htm[k].top + htm[k].height - 1.0f });
                        }
                    }
                }
            }
            DWRITE_TEXT_METRICS tm{};
            layout->GetMetrics(&tm);
            float h = std::ceil(tm.height);

            CompiledOp op;
            op.kind = OpKind::TextLayout;
            op.x = x; op.y = cur_y; op.w = max_w; op.h = h;
            op.col = col;
            op.bold_shadow = false; // NEVER double-draw TextLayout with SetDrawingEffect (causes double-vision smear!)
            op.layout = std::move(layout);
            op.spans = std::move(ip.spans);
            op.code_chips = std::move(chips);
            cb.ops.push_back(std::move(op));
            return h;
        };

        std::vector<std::string> lines;
        {
            std::istringstream iss(md_utf8);
            std::string ln;
            while (std::getline(iss, ln)) {
                if (!ln.empty() && ln.back() == '\r') ln.pop_back();
                lines.push_back(std::move(ln));
            }
        }

        size_t i = 0;
        while (i < lines.size()) {
            const std::string& raw = lines[i];
            size_t lead = 0;
            while (lead < raw.size() && (raw[lead] == ' ' || raw[lead] == '\t')) ++lead;
            std::string t = raw.substr(lead);
            if (t.empty()) { y += 6.0f; ++i; continue; }

            // 1. Fenced code block
            if (t.rfind("```", 0) == 0) {
                std::string lang = t.substr(3);
                std::vector<std::string> code_lines;
                ++i;
                while (i < lines.size()) {
                    size_t cl = 0; while (cl < lines[i].size() && (lines[i][cl] == ' ' || lines[i][cl] == '\t')) ++cl;
                    if (lines[i].compare(cl, 3, "```") == 0) { ++i; break; }
                    code_lines.push_back(lines[i]);
                    ++i;
                }
                if (!code_lines.empty()) {
                    int max_show = std::min<int>(static_cast<int>(code_lines.size()), 36);
                    float line_h = 18.5f;
                    float pad_top = lang.empty() ? 10.0f : 24.0f;
                    float bh = pad_top + static_cast<float>(max_show) * line_h + 10.0f;
                    cb.ops.push_back({ OpKind::CodeRect, 0.0f, y, w, bh, rgba(3, 10, 22, 0.68f), false, nullptr, {}, false });
                    if (!lang.empty()) {
                        add_inline(utf8_w(lang), f.mono_xs.Get(), 12.0f, y + 6.0f, w - 24.0f, rgba(146, 192, 232, 0.62f), false, true);
                    }
                    float cy = y + pad_top;
                    for (int k = 0; k < max_show; ++k) {
                        std::wstring lw = utf8_w(code_lines[static_cast<size_t>(k)]);
                        if (!lw.empty()) {
                            Microsoft::WRL::ComPtr<IDWriteTextLayout> cl;
                            if (SUCCEEDED(gpu.dwrite()->CreateTextLayout(lw.c_str(), static_cast<UINT32>(lw.size()),
                                    f.mono_code.Get(), std::max(32.0f, w - 22.0f), line_h, &cl))) {
                                cl->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
                                cb.ops.push_back({ OpKind::TextLayout, 12.0f, cy, w - 22.0f, line_h, rgba(206, 232, 252, 0.92f), false, std::move(cl), {}, true });
                            }
                        }
                        cy += line_h;
                    }
                    y += bh + 8.0f;
                }
                continue;
            }

            // 2. Markdown Table
            if (is_table_line(t) && i + 1 < lines.size() && is_table_sep_line(lines[i + 1])) {
                std::vector<std::vector<std::string>> rows;
                rows.push_back(split_md_table_row(t));
                i += 2;
                while (i < lines.size() && is_table_line(lines[i])) {
                    rows.push_back(split_md_table_row(lines[i]));
                    ++i;
                }
                size_t cols = 0;
                for (const auto& r : rows) cols = std::max(cols, r.size());
                if (cols > 0) {
                    cols = std::min<size_t>(cols, 6);
                    std::vector<float> cw(cols, 1.0f);
                    float sum_w = 0.0f;
                    for (size_t c = 0; c < cols; ++c) {
                        float best = 36.0f;
                        for (size_t r = 0; r < std::min<size_t>(rows.size(), 8); ++r) {
                            if (c < rows[r].size()) {
                                float mw = gpu.measure_tracked_width(utf8_w(rows[r][c]), f.body_sub.Get());
                                best = std::max(best, std::min(mw + 16.0f, w * 0.55f));
                            }
                        }
                        cw[c] = best; sum_w += best;
                    }
                    for (size_t c = 0; c < cols; ++c) cw[c] = (cw[c] / std::max(1.0f, sum_w)) * w;
                    y += 4.0f;
                    for (size_t r = 0; r < rows.size(); ++r) {
                        bool is_hdr = (r == 0);
                        float row_h = is_hdr ? 26.0f : 24.0f;
                        float cx = 0.0f;
                        for (size_t c = 0; c < cols; ++c) {
                            if (c < rows[r].size() && !rows[r][c].empty()) {
                                float ch = add_inline(utf8_w(rows[r][c]), is_hdr ? f.serif_small.Get() : f.body_sub.Get(),
                                                      cx + 4.0f, y + 4.0f, cw[c] - 10.0f,
                                                      is_hdr ? rgba(244, 249, 255, 0.94f) : rgba(214, 232, 248, 0.88f), is_hdr, false);
                                row_h = std::max(row_h, ch + 10.0f);
                            }
                            cx += cw[c];
                        }
                        cb.ops.push_back({ OpKind::HLine, 0.0f, y + row_h, w, is_hdr ? 0.9f : 0.6f,
                                           is_hdr ? rgba(176, 220, 252, 0.24f) : rgba(164, 208, 244, 0.09f), false, nullptr, {}, true });
                        y += row_h + 2.0f;
                    }
                    y += 8.0f;
                }
                continue;
            }

            // 3. Horizontal rule
            if (t == "---" || t == "***" || t == "___") {
                cb.ops.push_back({ OpKind::HLine, 0.0f, y + 6.0f, w, 0.8f, rgba(186, 226, 255, 0.24f), false, nullptr, {}, true });
                y += 14.0f; ++i; continue;
            }

            // 4. Headings
            if (t[0] == '#') {
                size_t h_lvl = 0;
                while (h_lvl < t.size() && h_lvl < 4 && t[h_lvl] == '#') ++h_lvl;
                if (h_lvl < t.size() && t[h_lvl] == ' ') {
                    y += (h_lvl <= 2 ? 6.0f : 3.0f);
                    IDWriteTextFormat* hfmt = (h_lvl <= 2) ? f.serif_seat.Get() : f.serif_sec.Get();
                    float hh = add_inline(utf8_w(t.substr(h_lvl + 1)), hfmt, 0.0f, y, w, rgba(248, 252, 255, 0.98f), true);
                    y += hh + 6.0f; ++i; continue;
                }
            }

            // 5. Blockquote or @[Quote] reply pill (native AGY style)
            if (t.rfind("> ", 0) == 0 || t.rfind("@[Quote]", 0) == 0) {
                bool is_atq = (t.rfind("@[Quote]", 0) == 0);
                std::string body = is_atq ? t.substr(8) : t.substr(2);
                size_t ba = 0; while (ba < body.size() && body[ba] == ' ') ++ba;
                body = body.substr(ba);
                std::wstring disp = is_atq ? (L"“ " + utf8_w(body)) : utf8_w(body);
                float qh = add_inline(disp, is_atq ? f.body_sub.Get() : f.body_prose.Get(),
                                      12.0f, y, w - 12.0f,
                                      is_atq ? rgba(154, 212, 250, 0.88f) : rgba(232, 224, 212, 0.86f));
                cb.ops.push_back({ OpKind::QuoteBar, 3.0f, y + 3.0f, 1.5f, std::max(4.0f, qh - 5.0f),
                                   is_atq ? rgba(132, 206, 255, 0.56f) : rgba(244, 214, 182, 0.50f), false, nullptr, {}, true });
                y += qh + 6.0f; ++i; continue;
            }

            // 5b. Chinese bracketed RFC / section header (e.g. 【内部评审记录】 / 【架构决议】)
            if (t.rfind("\xE3\x80\x90", 0) == 0 && t.find("\xE3\x80\x91") != std::string::npos && t.size() < 96) {
                y += 4.0f;
                float hh = add_inline(utf8_w(t), f.serif_sec.Get(), 0.0f, y, w, rgba(248, 252, 255, 0.98f), true);
                y += hh + 5.0f; ++i; continue;
            }

            // 6. Bullet list
            if (t.rfind("- ", 0) == 0 || t.rfind("* ", 0) == 0 || t.rfind("• ", 0) == 0) {
                size_t skip = (t.rfind("• ", 0) == 0) ? 4 : 2;
                float indent = std::min(36.0f, static_cast<float>(lead) * 6.0f);
                cb.ops.push_back({ OpKind::BulletDot, indent + 5.0f, y + 11.0f, 1.7f, 1.7f, rgba(164, 218, 255, 0.84f), false, nullptr, {}, true });
                float lh = add_inline(utf8_w(t.substr(skip)), f.body_prose.Get(), indent + 15.0f, y, w - indent - 15.0f, prose_col);
                y += lh + 5.0f; ++i; continue;
            }

            // 7. Numbered list
            size_t dig = 0;
            while (dig < t.size() && dig < 3 && t[dig] >= '0' && t[dig] <= '9') ++dig;
            if (dig > 0 && dig + 1 < t.size() && t[dig] == '.' && t[dig + 1] == ' ') {
                float indent = std::min(28.0f, static_cast<float>(lead) * 6.0f);
                add_inline(utf8_w(t.substr(0, dig + 1)), f.mono_sm.Get(), indent, y + 3.0f, 22.0f, rgba(244, 214, 182, 0.82f), false, true);
                float lh = add_inline(utf8_w(t.substr(dig + 2)), f.body_prose.Get(), indent + 22.0f, y, w - indent - 22.0f, prose_col);
                y += lh + 5.0f; ++i; continue;
            }

            // 8. Normal prose
            float lh = add_inline(utf8_w(t), f.body_prose.Get(), 0.0f, y, w, prose_col);
            y += lh + 6.0f; ++i;
        }
        cb.total_h = y;
        return cb;
    }

    CompiledBlock& get_or_compile(GpuRenderer& gpu, ID2D1DeviceContext2* dc, const std::string& md_utf8, float w, D2D1_COLOR_F prose_col) {
        ensure_brushes(dc);
        int wq = static_cast<int>(std::round(w * 0.5f)) * 2;
        uint32_t ck = (static_cast<uint32_t>(prose_col.r * 255) << 16) |
                      (static_cast<uint32_t>(prose_col.g * 255) << 8) |
                       static_cast<uint32_t>(prose_col.b * 255);
        CacheKey key{ fnv1a64(md_utf8), static_cast<uint32_t>(md_utf8.size()), wq, ck };
        auto it = map.find(key);
        if (it != map.end()) {
            lru.splice(lru.begin(), lru, it->second.second);
            return it->second.first;
        }
        if (map.size() >= 384 && !lru.empty()) {
            map.erase(lru.back());
            lru.pop_back();
        }
        lru.push_front(key);
        auto res = map.emplace(key, std::make_pair(compile(gpu, md_utf8, static_cast<float>(wq), prose_col), lru.begin()));
        return res.first->second.first;
    }
};

inline MdCacheStore& store() {
    static MdCacheStore s;
    return s;
}

} // namespace detail

inline void clear_markdown_cache() {
    detail::store().clear();
}

inline float measure_markdown_height(
    GpuRenderer& gpu, ID2D1DeviceContext2* dc,
    const std::string& md_utf8, float w, D2D1_COLOR_F prose_col)
{
    if (md_utf8.empty()) return 0.0f;
    return detail::store().get_or_compile(gpu, dc, md_utf8, std::max(60.0f, w), prose_col).total_h;
}

// Render complete Markdown block using LRU cached DirectWrite layouts (O(1) skip when off-screen!)
inline float render_markdown_block(
    GpuRenderer& gpu, ID2D1DeviceContext2* dc,
    const std::string& md_utf8,
    float x0, float x1, float y,
    D2D1_COLOR_F prose_col, float vis_top, float vis_bot)
{
    if (md_utf8.empty()) return y;
    const float w = std::max(60.0f, x1 - x0);
    auto& st = detail::store();
    auto& block = st.get_or_compile(gpu, dc, md_utf8, w, prose_col);

    // O(1) fast viewport cull — off-screen messages cost ZERO Direct2D draw calls!
    if (y + block.total_h < vis_top - 28.0f || y > vis_bot + 28.0f) {
        return y + block.total_h;
    }

    auto base_br = solid(dc, prose_col);
    for (auto& op : block.ops) {
        float oy = y + op.y;
        if (oy + op.h < vis_top - 24.0f || oy > vis_bot + 24.0f) continue;

        if (op.kind == detail::OpKind::TextLayout && op.layout) {
            if (!op.spans_applied && !op.spans.empty()) {
                for (const auto& sp : op.spans) {
                    DWRITE_TEXT_RANGE rng{ sp.start, sp.len };
                    if (sp.kind == 1) op.layout->SetDrawingEffect(st.br_bold.Get(), rng);
                    else if (sp.kind == 2) op.layout->SetDrawingEffect(st.br_code.Get(), rng);
                    else if (sp.kind == 3) op.layout->SetDrawingEffect(st.br_link.Get(), rng);
                }
                op.spans_applied = true;
            }
            ID2D1Brush* use_br = base_br.Get();
            Microsoft::WRL::ComPtr<ID2D1SolidColorBrush> custom_br;
            if (std::abs(op.col.r - prose_col.r) > 0.01f || std::abs(op.col.g - prose_col.g) > 0.01f ||
                std::abs(op.col.b - prose_col.b) > 0.01f || std::abs(op.col.a - prose_col.a) > 0.01f) {
                custom_br = solid(dc, op.col);
                use_br = custom_br.Get();
            }
            float px = std::round(x0 + op.x);
            float py = std::round(oy);
            // Draw refined optical sapphire glass pills cleanly behind inline `code` tokens
            if (!op.code_chips.empty() && st.br_chip_bg && st.br_chip_rim) {
                for (const auto& ch : op.code_chips) {
                    D2D1_ROUNDED_RECT crr = D2D1::RoundedRect(
                        D2D1::RectF(px + ch.left, py + ch.top, px + ch.right, py + ch.bottom), 4.0f, 4.0f);
                    dc->FillRoundedRectangle(crr, st.br_chip_bg.Get());
                    dc->DrawRoundedRectangle(crr, st.br_chip_rim.Get(), 0.65f);
                }
            }
            dc->DrawTextLayout({ px, py }, op.layout.Get(), use_br, D2D1_DRAW_TEXT_OPTIONS_ENABLE_COLOR_FONT);
        } else if (op.kind == detail::OpKind::CodeRect) {
            D2D1_ROUNDED_RECT rr = D2D1::RoundedRect(D2D1::RectF(x0, oy, x0 + op.w, oy + op.h), 8.0f, 8.0f);
            dc->FillRoundedRectangle(rr, st.br_code_bg.Get());
            dc->DrawRoundedRectangle(rr, solid(dc, rgba(164, 214, 252, 0.14f)).Get(), 0.8f);
            dc->DrawLine({ x0 + 1.0f, oy + 8.0f }, { x0 + 1.0f, oy + op.h - 8.0f }, st.br_code_bar.Get(), 1.5f);
        } else if (op.kind == detail::OpKind::HLine) {
            dc->DrawLine({ x0 + op.x, oy }, { x0 + op.x + op.w, oy }, solid(dc, op.col).Get(), op.h);
        } else if (op.kind == detail::OpKind::QuoteBar) {
            dc->DrawLine({ x0 + op.x, oy }, { x0 + op.x, oy + op.h }, st.br_quote_bar.Get(), 1.5f);
        } else if (op.kind == detail::OpKind::BulletDot) {
            dc->FillEllipse(D2D1::Ellipse({ x0 + op.x, oy }, op.w, op.h), st.br_bullet.Get());
        }
    }
    return y + block.total_h;
}

} // namespace shuji::md
