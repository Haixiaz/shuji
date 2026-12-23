// ShuJi v1.0.0 Inline High-Risk Command & Tool Approval Card (Star-Arc Ultra Glass Edition)
// Pure Direct2D 1.3 Translucent Smoked Glass + Cascadia Mono Syntax Highlighting + Inline IME Redirect Input.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_vector_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>

namespace shuji {

using namespace uidraw;
using uivec::UiIcon;

namespace {

std::vector<std::string> split_code_lines(const std::string& raw, size_t max_cols = 86) {
    std::vector<std::string> out;
    std::istringstream iss(raw);
    std::string ln;
    while (std::getline(iss, ln)) {
        if (!ln.empty() && ln.back() == '\r') ln.pop_back();
        if (ln.empty()) continue;
        size_t pos = 0;
        while (pos < ln.size()) {
            size_t take = std::min(max_cols, ln.size() - pos);
            if (pos + take < ln.size()) {
                while (take > 1 && (static_cast<unsigned char>(ln[pos + take]) & 0xC0) == 0x80) --take;
            }
            out.push_back(ln.substr(pos, take));
            pos += take;
            if (out.size() >= 7) break;
        }
        if (out.size() >= 7) break;
    }
    if (out.empty()) out.push_back("(empty command)");
    return out;
}

bool contains_high_risk_tok(const std::string& line) {
    std::string lo = to_lower_ascii(line);
    const char* toks[] = {
        "remove-item", "-recurse", "-force", "rm -rf", "rd /s", "del /s",
        "reset --hard", "push --force", "clean -f", "branch -d",
        "stop-process", "taskkill", "reg delete", "reg add", "netsh", "| iex"
    };
    for (const char* t : toks) if (lo.find(t) != std::string::npos) return true;
    return false;
}

void draw_highlighted_code_line(GpuRenderer& gpu, ID2D1DeviceContext2* dc, const std::string& line,
                                float x, float y, float max_w) {
    const auto& f = gpu.fonts();
    float cx = x;
    const float right = x + max_w;
    size_t i = 0, n = line.size();
    while (i < n && cx < right - 6.0f) {
        size_t start = i;
        D2D1_COLOR_F col = rgba(212, 228, 244, 0.92f);
        if (line[i] == '\'' || line[i] == '"') {
            char q = line[i++];
            while (i < n && line[i] != q) ++i;
            if (i < n) ++i;
            col = rgba(142, 232, 186, 0.94f);
        } else if (line[i] == '$') {
            ++i;
            while (i < n && (std::isalnum(static_cast<unsigned char>(line[i])) || line[i] == '_' || line[i] == ':')) ++i;
            col = rgba(136, 216, 255, 0.95f);
        } else if (std::isalpha(static_cast<unsigned char>(line[i])) || line[i] == '-') {
            ++i;
            while (i < n && (std::isalnum(static_cast<unsigned char>(line[i])) || line[i] == '-' || line[i] == '_')) ++i;
            std::string word = to_lower_ascii(line.substr(start, i - start));
            if (word == "remove-item" || word == "-recurse" || word == "-force" || word == "rm" ||
                word == "-rf" || word == "reset" || word == "--hard" || word == "--force" ||
                word == "stop-process" || word == "taskkill" || word == "delete" || word == "clean") {
                col = rgba(248, 208, 132, 0.98f);
            } else if (word == "powershell" || word == "if" || word == "exit" || word == "git" ||
                       word == "-literalpath" || word == "-file" || word == "-noprofile") {
                col = rgba(128, 208, 252, 0.94f);
            }
        } else {
            ++i;
            while (i < n && line[i] != '\'' && line[i] != '"' && line[i] != '$' &&
                   !std::isalpha(static_cast<unsigned char>(line[i])) && line[i] != '-') {
                ++i;
            }
        }
        std::wstring seg = utf8_w(line.substr(start, i - start));
        float sw = gpu.measure_tracked_width(seg, f.mono_sm.Get());
        gpu.draw_tracked_text(seg, f.mono_sm.Get(), D2D1::RectF(cx, y, right, y + 17.0f),
                              solid(dc, col).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        cx += sw;
    }
}

} // namespace

const PendingApprovalUiItem* StudioChrome::active_pane_approval(const StudioState& st, int pane_idx) const {
    if (st.ov.pending_approvals.empty()) return nullptr;
    const auto* th = st.pane_thread(pane_idx);
    if (th) {
        for (const auto& ap : st.ov.pending_approvals) {
            if (ap.thread_id == th->id) return &ap;
        }
    }
    if (!st.split_open || pane_idx == 0) return &st.ov.pending_approvals.front();
    return nullptr;
}

float StudioChrome::measure_risk_approval_height(
    GpuRenderer& /*gpu*/, const StudioState& st, int pane_idx, float /*col_w*/) const
{
    const auto* ap = active_pane_approval(st, pane_idx);
    if (!ap) return 0.0f;
    auto lines = split_code_lines(ap->command_preview, st.split_open ? 54 : 84);
    float code_h = 16.0f + static_cast<float>(lines.size()) * 17.5f;
    return 62.0f + code_h + 10.0f + 34.0f + 7.0f + 36.0f + 16.0f;
}

void StudioChrome::render_risk_approval_card(
    GpuRenderer& gpu, StudioState& st, const PendingApprovalUiItem& ap,
    float x0, float x1, float y_bottom, int pane_idx, float t)
{
    auto* dc = gpu.d2d();
    auto* fac = gpu.d2d_factory();
    const auto& f = gpu.fonts();
    const bool interactive = (!st.pure_canvas && !st.xray_on() && !st.lightbox_open &&
                              !st.conv_picker_open && !st.ov.settings_open);

    auto lines = split_code_lines(ap.command_preview, st.split_open ? 54 : 84);
    const float code_h = 16.0f + static_cast<float>(lines.size()) * 17.5f;
    const float card_h = 62.0f + code_h + 10.0f + 34.0f + 7.0f + 36.0f + 16.0f;
    D2D1_RECT_F card = D2D1::RectF(x0, y_bottom - card_h, x1, y_bottom);

    gpu.draw_optical_glass_card(card, 16.0f, 0.86f, 0.80f, 0.28f, true, true);
    draw_horiz_fade_line(dc, card.left + 24.0f, card.right - 24.0f, card.top + 0.6f, rgba(246, 218, 178, 0.44f), 0.85f);

    // 1. Header: Vector Terminal Prompt Icon + Sapphire Beacon + "是否允许 <action_title>?"
    float y = card.top + 13.0f;
    uivec::draw_icon(dc, fac, UiIcon::Command, card.left + 25.0f, y + 10.5f, 17.5f, rgba(226, 242, 255, 0.90f), 1.18f);
    dc->FillEllipse(D2D1::Ellipse({ card.left + 32.5f, y + 4.0f }, 2.7f, 2.7f), solid(dc, rgba(96, 188, 255, 0.98f)).Get());

    std::string q_title = "是否允许 " + (ap.action_title.empty() ? "执行高危终端指令" : ap.action_title) + "?";
    gpu.draw_tracked_text(utf8_w(q_title), f.serif_seat.Get(),
                          D2D1::RectF(card.left + 42.0f, y + 0.5f, card.right - 172.0f, y + 22.0f),
                          solid(dc, rgba(248, 252, 255, 0.98f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

    std::string seat_tag = ui_platform_full_name(ap.platform) + " · " + ap.seat_name;
    uivec::draw_etched_tag(gpu, card.right - 166.0f, y + 10.5f, seat_tag, "warm", 150.0f);
    y += 24.0f;

    // 2. Subtitle
    std::string sub = "[枢机 GuardHook 风险确认] 命中高危规则「" + ap.rule_label + "」，请人工确认";
    gpu.draw_tracked_text(utf8_w(sub), f.body_micro.Get(),
                          D2D1::RectF(card.left + 16.0f, y, card.right - 16.0f, y + 19.0f),
                          solid(dc, rgba(162, 192, 222, 0.80f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    y += 24.0f;

    // 3. Recessed Obsidian Code Chamber (Cascadia Mono)
    D2D1_RECT_F code_rc = D2D1::RectF(card.left + 15.0f, y, card.right - 15.0f, y + code_h);
    D2D1_ROUNDED_RECT code_rr = D2D1::RoundedRect(code_rc, 10.0f, 10.0f);
    dc->FillRoundedRectangle(code_rr, solid(dc, rgba(2, 6, 14, 0.82f)).Get());
    dc->DrawRoundedRectangle(code_rr, solid(dc, rgba(154, 200, 240, 0.14f)).Get(), 0.68f);

    float ly = code_rc.top + 8.0f;
    for (const auto& ln : lines) {
        if (contains_high_risk_tok(ln)) {
            dc->FillRectangle(D2D1::RectF(code_rc.left + 2.0f, ly - 0.5f, code_rc.right - 2.0f, ly + 16.5f),
                              solid(dc, rgba(246, 198, 114, 0.055f)).Get());
        }
        draw_highlighted_code_line(gpu, dc, ln, code_rc.left + 12.0f, ly, (code_rc.right - code_rc.left) - 24.0f);
        ly += 17.5f;
    }
    y += code_h + 10.0f;

    // 4. Option Row 1: [1] 是，仅本次允许 (Etched smoked-glass row, 0.68 DIP directional rim)
    D2D1_RECT_F opt1 = D2D1::RectF(card.left + 15.0f, y, card.right - 15.0f, y + 34.0f);
    bool sel1 = (st.ov.approval_choice == 1);
    bool hov1 = interactive && pt_in_rect(st.cursor_x, st.cursor_y, opt1);
    D2D1_ROUNDED_RECT opt1_rr = D2D1::RoundedRect(opt1, 8.5f, 8.5f);
    dc->FillRoundedRectangle(opt1_rr, solid(dc, sel1 ? rgba(118, 192, 255, 0.12f)
                                                     : (hov1 ? rgba(118, 192, 255, 0.06f) : rgba(6, 14, 28, 0.42f))).Get());
    dc->DrawRoundedRectangle(opt1_rr, solid(dc, sel1 ? rgba(172, 224, 255, 0.36f) : rgba(154, 196, 234, 0.12f)).Get(), 0.68f);

    D2D1_RECT_F k1 = D2D1::RectF(opt1.left + 10.0f, opt1.top + 7.5f, opt1.left + 29.0f, opt1.bottom - 7.5f);
    dc->FillRoundedRectangle(D2D1::RoundedRect(k1, 4.5f, 4.5f), solid(dc, rgba(154, 206, 246, sel1 ? 0.20f : 0.10f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(k1, 4.5f, 4.5f), solid(dc, rgba(186, 228, 255, sel1 ? 0.34f : 0.16f)).Get(), 0.65f);
    gpu.draw_tracked_text(L"1", f.mono_xs.Get(), D2D1::RectF(k1.left, k1.top + 1.5f, k1.right, k1.bottom),
                          solid(dc, rgba(236, 246, 255, 0.94f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    gpu.draw_tracked_text(L"是，仅本次允许", f.serif_act.Get(),
                          D2D1::RectF(opt1.left + 39.0f, opt1.top + 7.0f, opt1.right - 16.0f, opt1.bottom),
                          solid(dc, sel1 ? rgba(250, 253, 255, 0.98f) : rgba(204, 224, 242, 0.82f)).Get());
    if (interactive) add_hit(st, opt1, HitKind::ApprovalChoice1, ap.id, pane_idx);
    y += 34.0f + 7.0f;

    // 5. Option Row 2: [2] No + Inline DirectWrite/IME Redirect Input + [跳过] + Optical Glass [提交 ↵]
    D2D1_RECT_F opt2 = D2D1::RectF(card.left + 15.0f, y, card.right - 15.0f, y + 36.0f);
    bool sel2 = (st.ov.approval_choice == 2);
    bool foc2 = (st.focus == StudioState::FocusTarget::ApprovalInput);
    D2D1_ROUNDED_RECT opt2_rr = D2D1::RoundedRect(opt2, 8.5f, 8.5f);
    dc->FillRoundedRectangle(opt2_rr, solid(dc, (sel2 || foc2) ? rgba(118, 192, 255, 0.10f) : rgba(4, 10, 22, 0.44f)).Get());
    dc->DrawRoundedRectangle(opt2_rr, solid(dc, (sel2 || foc2) ? rgba(172, 224, 255, 0.36f) : rgba(154, 196, 234, 0.11f)).Get(), 0.68f);

    D2D1_RECT_F k2 = D2D1::RectF(opt2.left + 10.0f, opt2.top + 8.5f, opt2.left + 29.0f, opt2.bottom - 8.5f);
    dc->FillRoundedRectangle(D2D1::RoundedRect(k2, 4.5f, 4.5f), solid(dc, rgba(154, 206, 246, sel2 ? 0.20f : 0.09f)).Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(k2, 4.5f, 4.5f), solid(dc, rgba(186, 228, 255, sel2 ? 0.32f : 0.14f)).Get(), 0.65f);
    gpu.draw_tracked_text(L"2", f.mono_xs.Get(), D2D1::RectF(k2.left, k2.top + 1.5f, k2.right, k2.bottom),
                          solid(dc, rgba(226, 238, 250, 0.90f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);
    gpu.draw_tracked_text(L"No", f.serif_act.Get(),
                          D2D1::RectF(opt2.left + 38.0f, opt2.top + 8.0f, opt2.left + 68.0f, opt2.bottom),
                          solid(dc, sel2 ? rgba(248, 252, 255, 0.98f) : rgba(202, 222, 240, 0.82f)).Get());

    D2D1_RECT_F sub_btn = D2D1::RectF(opt2.right - 74.0f, opt2.top + 4.5f, opt2.right - 5.0f, opt2.bottom - 4.5f);
    D2D1_RECT_F skp_btn = D2D1::RectF(sub_btn.left - 54.0f, opt2.top + 4.5f, sub_btn.left - 6.0f, opt2.bottom - 4.5f);
    D2D1_RECT_F inp_rc = D2D1::RectF(opt2.left + 70.0f, opt2.top + 8.0f, skp_btn.left - 8.0f, opt2.bottom - 5.0f);
    st.ov.approval_input_rect = inp_rc;

    std::wstring rdisp = st.ov.approval_redirect_text + (foc2 ? st.ime_comp : L"");
    gpu.draw_tracked_text(rdisp.empty() ? L"（告诉智能体改为执行什么操作）" : rdisp, f.body_sub.Get(), inp_rc,
                          solid(dc, rdisp.empty() ? rgba(138, 172, 206, foc2 ? 0.58f : 0.42f) : rgba(246, 250, 255, 0.96f)).Get(),
                          0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
    if (foc2 && std::fmod(t, 1.05f) < 0.58f) {
        float cw = gpu.measure_tracked_width(rdisp, f.body_sub.Get());
        float cx = std::min(inp_rc.right - 2.0f, inp_rc.left + cw + 1.5f);
        dc->DrawLine({ cx, inp_rc.top + 2.0f }, { cx, inp_rc.top + 18.0f }, solid(dc, rgba(244, 214, 182, 0.94f)).Get(), 1.15f);
    }

    bool skh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, skp_btn);
    if (skh) dc->FillRoundedRectangle(D2D1::RoundedRect(skp_btn, 6.5f, 6.5f), solid(dc, rgba(142, 204, 250, 0.10f)).Get());
    gpu.draw_tracked_text(L"跳过", f.serif_small.Get(),
                          D2D1::RectF(skp_btn.left, skp_btn.top + 4.5f, skp_btn.right, skp_btn.bottom),
                          solid(dc, skh ? rgba(252, 254, 255) : rgba(168, 200, 230, 0.76f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_CENTER);

    bool sbh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, sub_btn);
    auto sb_fill = make_vgrad(dc, sub_btn.top, sub_btn.bottom,
                              sbh ? rgba(112, 194, 255, 0.42f) : rgba(78, 166, 244, 0.30f),
                              sbh ? rgba(62, 146, 232, 0.30f)  : rgba(42, 118, 204, 0.22f),
                              rgba(28, 92, 176, 0.20f));
    dc->FillRoundedRectangle(D2D1::RoundedRect(sub_btn, 7.5f, 7.5f), sb_fill.Get());
    dc->DrawRoundedRectangle(D2D1::RoundedRect(sub_btn, 7.5f, 7.5f),
                             solid(dc, rgba(182, 228, 255, sbh ? 0.68f : 0.48f)).Get(), 0.72f);
    gpu.draw_tracked_text(L"提交 ↵", f.serif_small.Get(),
                          D2D1::RectF(sub_btn.left, sub_btn.top + 4.5f, sub_btn.right, sub_btn.bottom),
                          solid(dc, rgba(248, 252, 255, 0.98f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_CENTER);

    if (interactive) {
        add_hit(st, D2D1::RectF(opt2.left, opt2.top, skp_btn.left - 4.0f, opt2.bottom), HitKind::ApprovalChoice2, ap.id, pane_idx, true);
        add_hit(st, skp_btn, HitKind::ApprovalSkip, ap.id, pane_idx);
        add_hit(st, sub_btn, HitKind::ApprovalSubmit, ap.id, pane_idx);
    }
}

} // namespace shuji
