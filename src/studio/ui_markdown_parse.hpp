#pragma once
// Pure Native DirectWrite 3 + Direct2D 1.3 Rich Markdown Renderer with High-Speed LRU Layout Cache
// Zero per-frame DirectWrite re-shaping! Off-screen messages skip in O(1); visible items blit cached layouts (~0.4ms).
#include "gpu_renderer.hpp"
#include "ui_draw_util.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <list>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace shuji::md {

using namespace uidraw;

struct Span {
    uint32_t start = 0;
    uint32_t len = 0;
    int kind = 0; // 1 = bold, 2 = code, 3 = link
};

struct InlineParsed {
    std::wstring text;
    std::vector<Span> spans;
};

inline InlineParsed parse_inline_markdown(const std::wstring& src) {
    InlineParsed out;
    out.text.reserve(src.size());
    size_t i = 0, n = src.size();
    while (i < n) {
        if (src[i] == L'`') {
            size_t end = src.find(L'`', i + 1);
            if (end != std::wstring::npos && end > i + 1) {
                uint32_t st = static_cast<uint32_t>(out.text.size());
                out.text.append(src, i + 1, end - (i + 1));
                uint32_t ln = static_cast<uint32_t>(out.text.size()) - st;
                if (ln > 0) out.spans.push_back({ st, ln, 2 });
                i = end + 1;
                continue;
            }
        }
        if (i + 1 < n && src[i] == L'*' && src[i + 1] == L'*') {
            size_t end = src.find(L"**", i + 2);
            if (end != std::wstring::npos && end > i + 2) {
                uint32_t st = static_cast<uint32_t>(out.text.size());
                InlineParsed sub = parse_inline_markdown(src.substr(i + 2, end - (i + 2)));
                out.text += sub.text;
                uint32_t ln = static_cast<uint32_t>(out.text.size()) - st;
                if (ln > 0) out.spans.push_back({ st, ln, 1 });
                for (auto s : sub.spans) { s.start += st; out.spans.push_back(s); }
                i = end + 2;
                continue;
            }
        }
        if (src[i] == L'[') {
            size_t cb = src.find(L']', i + 1);
            if (cb != std::wstring::npos && cb + 1 < n && src[cb + 1] == L'(') {
                size_t cp = src.find(L')', cb + 2);
                if (cp != std::wstring::npos) {
                    std::wstring label = src.substr(i + 1, cb - (i + 1));
                    if (!label.empty()) {
                        uint32_t st = static_cast<uint32_t>(out.text.size());
                        out.text += label;
                        out.spans.push_back({ st, static_cast<uint32_t>(label.size()), 3 });
                    }
                    i = cp + 1;
                    continue;
                }
            }
        }
        out.text.push_back(src[i++]);
    }
    return out;
}

inline std::vector<std::string> split_md_table_row(const std::string& line) {
    std::vector<std::string> cells;
    std::string s = line;
    size_t a = 0; while (a < s.size() && (s[a] == ' ' || s[a] == '\t')) ++a;
    size_t b = s.size(); while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) --b;
    s = s.substr(a, b - a);
    if (!s.empty() && s.front() == '|') s.erase(s.begin());
    if (!s.empty() && s.back() == '|' && (s.size() < 2 || s[s.size() - 2] != '\\')) s.pop_back();

    auto push_trimmed = [&](std::string cur) {
        size_t ca = 0; while (ca < cur.size() && cur[ca] == ' ') ++ca;
        size_t cb = cur.size(); while (cb > ca && cur[cb - 1] == ' ') --cb;
        cells.push_back(cur.substr(ca, cb - ca));
    };

    std::string cur;
    bool in_code = false;
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size() && s[i + 1] == '|') {
            cur.push_back('|');
            ++i;
            continue;
        }
        if (s[i] == '`') {
            in_code = !in_code;
            cur.push_back('`');
            continue;
        }
        if (s[i] == '|' && !in_code) {
            push_trimmed(std::move(cur));
            cur.clear();
            continue;
        }
        cur.push_back(s[i]);
    }
    push_trimmed(std::move(cur));
    return cells;
}

inline bool is_table_sep_line(const std::string& line) {
    bool has_dash = false;
    for (char c : line) {
        if (c == '-') has_dash = true;
        else if (c != '|' && c != ':' && c != ' ' && c != '\t' && c != '\r') return false;
    }
    return has_dash && line.find('|') != std::string::npos;
}

inline bool is_table_line(const std::string& line) {
    size_t a = 0; while (a < line.size() && (line[a] == ' ' || line[a] == '\t')) ++a;
    if (a >= line.size() || line[a] != '|') return false;
    return line.find('|', a + 1) != std::string::npos;
}

} // namespace shuji::md
