#pragma once
// Pure C++20 UTF-8 Human Book Title, Short Constellation Label & Shelf Mapper for Knowledge Graph v3.1 (<= 140 lines)
#include <string>
#include <vector>

namespace shuji::kb_clean {

inline std::string trim_ascii_ws(const std::string& s) {
    size_t a = 0;
    while (a < s.size() && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    size_t b = s.size();
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}

inline std::string strip_prefix_utf8(const std::string& s, const char* prefix) {
    std::string p(prefix);
    if (s.rfind(p, 0) == 0) return trim_ascii_ws(s.substr(p.size()));
    return s;
}

inline std::string clean_human_title(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool in_tag = false;
    bool prev_sp = false;
    for (size_t i = 0; i < raw.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(raw[i]);
        if (c == '\r' || c == '\n') c = ' ';
        if (c == '#' || c == '@') { in_tag = true; continue; }
        if (in_tag) {
            if (c == ' ' || c == '\t') { in_tag = false; if (!prev_sp && !out.empty()) { out.push_back(' '); prev_sp = true; } }
            continue;
        }
        if (c == ' ' || c == '\t') {
            if (!prev_sp && !out.empty()) { out.push_back(' '); prev_sp = true; }
        } else {
            out.push_back(static_cast<char>(c));
            prev_sp = false;
        }
    }
    out = trim_ascii_ws(out);
    out = strip_prefix_utf8(out, "视频精要：");
    out = strip_prefix_utf8(out, "抖音拆解：");
    out = strip_prefix_utf8(out, "反面教材：");
    out = strip_prefix_utf8(out, "精拆报告：");
    // Strip leading YYYY-MM-DD- prefix if present
    if (out.size() > 11 && out[0] == '2' && out[1] == '0' && out[4] == '-' && out[7] == '-' && out[10] == '-') {
        out = trim_ascii_ws(out.substr(11));
    }
    out = strip_prefix_utf8(out, "抖音拆解：");
    out = strip_prefix_utf8(out, "视频精要：");
    // Trim unfinished trailing open Chinese parenthesis
    size_t op = out.rfind("（");
    if (op != std::string::npos && op > 12 && out.find("）", op) == std::string::npos) {
        out = trim_ascii_ws(out.substr(0, op));
    }
    return out.empty() ? raw : out;
}

inline std::string utf8_truncate_cp(const std::string& s, size_t max_cp) {
    const float max_units = static_cast<float>(max_cp) + 1.5f;
    float units = 0.0f;
    size_t i = 0;
    while (i < s.size()) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        size_t step = (c < 0x80) ? 1 : ((c & 0xE0) == 0xC0 ? 2 : ((c & 0xF0) == 0xE0 ? 3 : 4));
        if (i + step > s.size()) break;
        float w = (c < 0x80) ? 0.54f : 1.0f;
        if (units + w > max_units && i + step < s.size()) {
            return trim_ascii_ws(s.substr(0, i)) + "…";
        }
        i += step;
        units += w;
    }
    return s;
}

inline std::string make_short_constellation_title(const std::string& raw, size_t max_cp = 10) {
    std::string s = clean_human_title(raw);
    // Strip leading [D-XXX] / [D-XXX]/[D-YYY] / [跨模型强制禁令] tags
    for (int k = 0; k < 3; ++k) {
        s = trim_ascii_ws(s);
        if (!s.empty() && s[0] == '[') {
            size_t cb = s.find(']');
            if (cb != std::string::npos && cb < 36) {
                s = trim_ascii_ws(s.substr(cb + 1));
                if (!s.empty() && (s[0] == '/' || s[0] == '-')) s = trim_ascii_ws(s.substr(1));
                continue;
            }
        }
        break;
    }
    // Strip leading 01- / 02- / / SC-097 R1~R6
    if (s.size() > 3 && s[0] >= '0' && s[0] <= '9' && s[1] >= '0' && s[1] <= '9' && s[2] == '-') {
        s = trim_ascii_ws(s.substr(3));
    }
    s = strip_prefix_utf8(s, "分类一：");
    s = strip_prefix_utf8(s, "分类二：");
    s = strip_prefix_utf8(s, "分类三：");
    s = strip_prefix_utf8(s, "分类四：");
    s = strip_prefix_utf8(s, "");
    s = strip_prefix_utf8(s, "");
    // Strip parenthetical sub-clause
    size_t p_cn = s.find("（");
    if (p_cn != std::string::npos && p_cn >= 9) s = trim_ascii_ws(s.substr(0, p_cn));
    size_t p_en = s.find('(');
    if (p_en != std::string::npos && p_en >= 9) s = trim_ascii_ws(s.substr(0, p_en));
    // Prefer first clause before middle-dot when very long (UTF-8 " · " is 4 bytes, NOT 5!)
    const std::string kMidDot = " · ";
    size_t dot = s.find(kMidDot);
    if (dot != std::string::npos && dot >= 12) {
        std::string tail = trim_ascii_ws(s.substr(dot + kMidDot.size()));
        s = (tail.size() >= 12 && s.rfind("废除", 0) == 0) ? tail : trim_ascii_ws(s.substr(0, dot));
    }
    return utf8_truncate_cp(s.empty() ? "典籍" : s, max_cp);
}

inline std::string map_shelf_name(const std::string& category, const std::string& tier) {
    if (category == "01-软件工程与架构") return "确定性引擎与软件架构";
    if (category == "02-AI协同与提示工程") return "AI 协同与方法论";
    if (category == "04-视频与文章拆解笔记") return "专题影像拆解馆";
    if (category == "3A游戏工业与真实建筑物理标准解法") return "三维场景与物理工业";
    if (category == "模型设计流程与提示词工程") return "造型工艺与美术定调";
    if (category == "00-待反刍闪念") return "拾遗与闪念札记";
    if (category == "根目录" || category == "索引与规范") return "馆藏总目与规约";
    if (category.size() > 3 && category[0] >= '0' && category[0] <= '9' && category[2] == '-') return category.substr(3);
    return category.empty() ? (tier == "Tier-S" ? "核心宪章与最高铁律" : "典藏专题") : category;
}

} // namespace shuji::kb_clean
