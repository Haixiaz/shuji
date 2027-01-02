// ShuJi v1.3.0 — Unified Best-of-3 Composer Engine (Auto-Grow 1..7 Lines, WIC Ctrl+V Screenshot,
// Explorer WM_DROPFILES, Per-Target Persistent Drafts, @[Quote] Amber Chips, Queue/Steer & @ / Autocomplete)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "vendor_icons.hpp"
#include "../common/win_util.hpp"
#include <wincodec.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>
#include <fstream>

namespace shuji {

using namespace uidraw;

namespace {

std::filesystem::path composer_drafts_path() {
    return resolve_state_dir() / L"composer_drafts.json";
}

} // namespace

void StudioChrome::load_composer_drafts(StudioState& st) {
    if (st.ov.collab.drafts_loaded) return;
    st.ov.collab.drafts_loaded = true;
    std::string raw = read_text_file(composer_drafts_path(), 512 * 1024);
    Json j = Json::parse_or_null(raw);
    if (!j.is_object()) return;
    for (const auto& [k, v] : j.as_object()) {
        if (v.is_string() && !v.as_string().empty()) st.ov.collab.drafts_by_target[k] = utf8_to_wide(v.as_string());
    }
}

void StudioChrome::save_composer_drafts(StudioState& st) {
    Json j = Json::object();
    for (const auto& [k, v] : st.ov.collab.drafts_by_target) {
        if (!v.empty()) j[k] = wide_to_utf8(v);
    }
    write_text_file(composer_drafts_path(), j.dump());
}

void StudioChrome::sync_composer_draft_target(StudioState& st, int pane_idx, const std::string& next_key) {
    if (pane_idx < 0 || pane_idx > 1) return;
    load_composer_drafts(st);
    std::string& cur_key = st.ov.collab.draft_target_key[pane_idx];
    if (cur_key == next_key) return;
    if (!cur_key.empty()) {
        if (st.composer_text[pane_idx].empty()) st.ov.collab.drafts_by_target.erase(cur_key);
        else st.ov.collab.drafts_by_target[cur_key] = st.composer_text[pane_idx];
    }
    cur_key = next_key;
    auto it = st.ov.collab.drafts_by_target.find(next_key);
    st.composer_text[pane_idx] = (it != st.ov.collab.drafts_by_target.end()) ? it->second : std::wstring();
    st.ov.cur_composer[pane_idx].move_to_end(st.composer_text[pane_idx]);
    save_composer_drafts(st);
}

void StudioChrome::persist_active_composer_draft(StudioState& st, int pane_idx) {
    if (pane_idx < 0 || pane_idx > 1) return;
    std::string key = (pane_idx == 0 && st.ov.collab.left_section == 1 && !st.ov.collab.active_room_id.empty())
        ? ("room:" + st.ov.collab.active_room_id)
        : ("thread:" + (pane_idx == 1 ? st.split_thread_id : st.active_thread_id));
    st.ov.collab.draft_target_key[pane_idx] = key;
    if (st.composer_text[pane_idx].empty()) st.ov.collab.drafts_by_target.erase(key);
    else st.ov.collab.drafts_by_target[key] = st.composer_text[pane_idx];
    save_composer_drafts(st);
}

float StudioChrome::measure_composer_box_height(GpuRenderer& gpu, StudioState& st, int pane_idx, float inner_w) {
    const std::wstring& txt = st.composer_text[pane_idx];
    float line_h = 21.0f;
    float text_h = line_h;
    if (!txt.empty() && gpu.dwrite() && gpu.fonts().body_prose) {
        Microsoft::WRL::ComPtr<IDWriteTextLayout> lay;
        if (SUCCEEDED(gpu.dwrite()->CreateTextLayout(txt.c_str(), static_cast<UINT32>(txt.size()),
                gpu.fonts().body_prose.Get(), std::max(120.0f, inner_w), 2000.0f, &lay))) {
            DWRITE_TEXT_METRICS tm{};
            if (SUCCEEDED(lay->GetMetrics(&tm))) text_h = std::max(line_h, tm.height + 4.0f);
        }
    }
    const float max_7_lines = line_h * 7.0f + 4.0f;
    float vis_text_h = std::clamp(text_h, 28.0f, max_7_lines);
    float chip_h = (!st.ov.collab.quote_chips[pane_idx].empty() || !st.pending_annotations[pane_idx].empty() || !st.composer_attachments.empty()) ? 24.0f : 0.0f;
    float box_h = std::clamp(vis_text_h + chip_h + 44.0f, 80.0f, 224.0f);
    st.ov.collab.composer_box_h[pane_idx] = box_h;
    return box_h;
}

bool StudioChrome::paste_clipboard_image_if_present(StudioState& st) {
    if (!IsClipboardFormatAvailable(CF_BITMAP) && !IsClipboardFormatAvailable(CF_DIB)) return false;
    if (!OpenClipboard(nullptr)) return false;
    HBITMAP hbmp = static_cast<HBITMAP>(GetClipboardData(CF_BITMAP));
    if (!hbmp) { CloseClipboard(); return false; }

    Microsoft::WRL::ComPtr<IWICImagingFactory> fac;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)))) {
        CloseClipboard();
        return false;
    }
    Microsoft::WRL::ComPtr<IWICBitmap> wbmp;
    HRESULT hr = fac->CreateBitmapFromHBITMAP(hbmp, nullptr, WICBitmapIgnoreAlpha, &wbmp);
    CloseClipboard();
    if (FAILED(hr) || !wbmp) return false;

    std::string ov = get_env_utf8(L"SHUJI_UPLOADS_DIR_OVERRIDE");
    std::filesystem::path up_root = !ov.empty() ? std::filesystem::path(utf8_to_wide(ov)) : (resolve_dsh_root() / L".collab-uploads");
    std::filesystem::path dst_dir = up_root / utf8_to_wide(now_iso8601().substr(0, 10));
    std::error_code ec;
    std::filesystem::create_directories(dst_dir, ec);
    std::filesystem::path dst = dst_dir / utf8_to_wide("clip_" + std::to_string(now_epoch_ms()) + "_" + generate_uuid_v4().substr(0, 6) + ".png");

    Microsoft::WRL::ComPtr<IWICStream> stream;
    Microsoft::WRL::ComPtr<IWICBitmapEncoder> enc;
    Microsoft::WRL::ComPtr<IWICBitmapFrameEncode> frame;
    if (FAILED(fac->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromFilename(dst.c_str(), GENERIC_WRITE)) ||
        FAILED(fac->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) ||
        FAILED(enc->Initialize(stream.Get(), WICBitmapEncoderNoCache)) ||
        FAILED(enc->CreateNewFrame(&frame, nullptr)) ||
        FAILED(frame->Initialize(nullptr)) ||
        FAILED(frame->WriteSource(wbmp.Get(), nullptr)) ||
        FAILED(frame->Commit()) ||
        FAILED(enc->Commit())) {
        return false;
    }

    st.composer_attachments.push_back(wide_to_utf8(dst.wstring()));
    show_toast(st, "已将剪贴板截图编码保存并附入发令框");
    return true;
}

void StudioChrome::handle_dropped_files(StudioState& st, HDROP hdrop) {
    UINT cnt = DragQueryFileW(hdrop, 0xFFFFFFFF, nullptr, 0);
    int added = 0;
    for (UINT i = 0; i < cnt && i < 8; ++i) {
        wchar_t buf[MAX_PATH] = {};
        if (DragQueryFileW(hdrop, i, buf, MAX_PATH) > 0) {
            st.composer_attachments.push_back(wide_to_utf8(buf));
            ++added;
        }
    }
    DragFinish(hdrop);
    if (added > 0) show_toast(st, "已拖入 " + std::to_string(added) + " 个本地文件至发令框");
}

void StudioChrome::render_collab_composer_chips(
    GpuRenderer& gpu, StudioState& st, D2D1_RECT_F box,
    int pane_idx, bool interactive, float& iy)
{
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float col_w = box.right - box.left;

    auto& quotes = st.ov.collab.quote_chips[pane_idx];
    auto& annots = st.pending_annotations[pane_idx];
    if (!quotes.empty() || !annots.empty() || !st.composer_attachments.empty()) {
        float ax = box.left + 14.0f;
        for (size_t i = 0; i < quotes.size() && ax < box.right - 90.0f; ++i) {
            std::wstring lbl = L"❝ " + utf8_w(quotes[i].text) + L" ×";
            float sw = std::min(col_w * 0.42f, gpu.measure_tracked_width(lbl, f.mono_xs.Get()) + 16.0f);
            D2D1_RECT_F qrc = D2D1::RectF(ax, iy - 2.0f, ax + sw, iy + 16.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(qrc, 6.0f, 6.0f), solid(dc, rgba(244, 206, 152, 0.16f)).Get());
            dc->DrawRoundedRectangle(D2D1::RoundedRect(qrc, 6.0f, 6.0f), solid(dc, rgba(246, 214, 166, 0.46f)).Get(), 0.7f);
            gpu.draw_tracked_text(lbl, f.mono_xs.Get(), D2D1::RectF(qrc.left + 6, qrc.top + 2, qrc.right - 5, qrc.bottom),
                                  solid(dc, rgba(255, 238, 210, 0.95f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            if (interactive) add_hit(st, qrc, HitKind::RemoveQuoteChip, std::to_string(pane_idx), static_cast<int>(i));
            ax += sw + 8.0f;
        }
        for (size_t i = 0; i < annots.size() && ax < box.right - 90.0f; ++i) {
            std::string fbn = annots[i].file.empty() ? "" : wide_to_utf8(std::filesystem::path(utf8_to_wide(annots[i].file)).filename().wstring());
            std::wstring s = (fbn.empty() ? L"↳ L" : (L"↳ " + utf8_w(fbn) + L":L")) + std::to_wstring(annots[i].ln) + L"：" + utf8_w(annots[i].text) + L" ×";
            float sw = std::min(col_w * 0.40f, gpu.measure_tracked_width(s, f.mono_xs.Get()) + 10.0f);
            D2D1_RECT_F arc = D2D1::RectF(ax, iy - 2.0f, ax + sw, iy + 16.0f);
            gpu.draw_tracked_text(s, f.mono_xs.Get(), arc, solid(dc, rgba(244, 214, 182, 0.90f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            if (interactive) add_hit(st, arc, HitKind::RemoveAnnot, std::to_string(pane_idx), static_cast<int>(i));
            ax += sw + 8.0f;
        }
        for (size_t i = 0; i < st.composer_attachments.size() && ax < box.right - 90.0f; ++i) {
            std::string fn = wide_to_utf8(std::filesystem::path(utf8_to_wide(st.composer_attachments[i])).filename().wstring());
            std::wstring lbl = L"📎 " + utf8_w(fn) + L" ×";
            float sw = std::min(156.0f, gpu.measure_tracked_width(lbl, f.mono_xs.Get()) + 14.0f);
            D2D1_RECT_F crc = D2D1::RectF(ax, iy - 2.0f, ax + sw, iy + 16.0f);
            dc->FillRoundedRectangle(D2D1::RoundedRect(crc, 6.0f, 6.0f), solid(dc, rgba(115, 204, 255, 0.14f)).Get());
            gpu.draw_tracked_text(lbl, f.mono_xs.Get(), D2D1::RectF(crc.left + 5, crc.top + 2, crc.right - 4, crc.bottom),
                                  solid(dc, rgba(196, 230, 255, 0.92f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
            if (interactive) add_hit(st, crc, HitKind::RemoveAttachmentChip, "", static_cast<int>(i));
            ax += sw + 8.0f;
        }
        iy += 22.0f;
    }

    // Running-seat [排队 Queue] vs [插话 Steer] toggle pill beside mode selector
    float bar_y = box.bottom - 29.0f;
    bool is_steer = (st.ov.collab.send_mode == "steer");
    D2D1_RECT_F qrc = D2D1::RectF(box.right - 180.0f, bar_y, box.right - 114.0f, box.bottom - 5.0f);
    bool qh = interactive && pt_in_rect(st.cursor_x, st.cursor_y, qrc);
    dc->FillRoundedRectangle(D2D1::RoundedRect(qrc, 6.0f, 6.0f),
                             solid(dc, is_steer ? rgba(244, 198, 138, qh ? 0.24f : 0.14f) : rgba(132, 206, 255, qh ? 0.16f : 0.08f)).Get());
    gpu.draw_tracked_text(is_steer ? L"插话" : L"排队", f.serif_micro.Get(),
                          D2D1::RectF(qrc.left, qrc.top + 4.0f, qrc.right, qrc.bottom),
                          solid(dc, is_steer ? rgba(255, 230, 186, 0.96f) : rgba(176, 218, 252, 0.86f)).Get(),
                          0.04f, DWRITE_TEXT_ALIGNMENT_CENTER);
    if (interactive) add_hit(st, qrc, HitKind::ComposerSendModeToggle, "", pane_idx);
}

void StudioChrome::render_collab_intent_popover(GpuRenderer& gpu, StudioState& st, D2D1_RECT_F box, int pane_idx) {
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    struct DynItem { std::wstring label; std::wstring sub; std::string arg; icons::VendorKind vk; bool has_icon; };
    std::vector<DynItem> items;

    if (st.intent_mode == 1) {
        // Unified '@' Autocomplete: 1) Seats, 2) Recent Workspace Files, 3) Active Tasks (@T-xxxx)
        for (const auto& tid : st.thread_order) {
            auto it = st.threads.find(tid);
            if (it == st.threads.end()) continue;
            items.push_back({
                L"@" + utf8_w(it->second.seat),
                utf8_w(ui_platform_full_name(it->second.platform) + " · 席位"),
                "@" + it->second.id + " ",
                icons::resolve_vendor(it->second.platform, it->second.short_eng), true
            });
            if (items.size() >= 5) break;
        }
        for (size_t i = 0; i < st.ov.collab.ws_recent_files.size() && i < 3; ++i) {
            const auto& rf = st.ov.collab.ws_recent_files[i];
            items.push_back({ L"@" + utf8_w(rf), L"工作区文件", "@" + rf + " ", icons::VendorKind::Agy, false });
        }
        for (size_t i = 0; i < st.all_dag_tasks.size() && i < 3; ++i) {
            const auto& tk = st.all_dag_tasks[i];
            items.push_back({ L"@" + utf8_w(tk.code), utf8_w(tk.label), "@" + tk.code + " ", icons::VendorKind::Codex, false });
        }
    } else {
        items = {
            { L"/room 拉起内部讨论室", L"跨端完整上下文 4 轮协商", "room",     icons::VendorKind::Agy, false },
            { L"/task 新建长任务室",   L"绑定工单常驻多方协作",   "task",     icons::VendorKind::Agy, false },
            { L"/mode 切换执行模式",   L"Auto · Review · Plan",   "mode",     icons::VendorKind::Agy, false },
            { L"/diff 检视未提交变更", L"展开当前席位多文件 Diff", "diff",     icons::VendorKind::Agy, false },
            { L"/fold 存入记忆锚点",   L"沉淀当前要点至 Vault",   "fold",     icons::VendorKind::Agy, false },
            { L"/pulse 全员脉搏流",    L"打开实时跨端动态时间线", "pulse",    icons::VendorKind::Agy, false },
            { L"/settings 司天设置",   L"账号、配额、防呆与门禁", "settings", icons::VendorKind::Agy, false }
        };
    }
    if (items.empty()) return;

    const float item_h = 34.0f;
    float mh = static_cast<float>(items.size()) * item_h + 10.0f;
    D2D1_RECT_F mrc = D2D1::RectF(box.left, box.top - mh - 6.0f, std::min(box.right, box.left + 392.0f), box.top - 6.0f);
    gpu.draw_frosted_block(mrc, 0.94f, 0.90f);
    for (size_t i = 0; i < items.size(); ++i) {
        float ry = mrc.top + 5.0f + static_cast<float>(i) * item_h;
        D2D1_RECT_F irc = D2D1::RectF(mrc.left + 1, ry, mrc.right - 1, ry + item_h);
        if (pt_in_rect(st.cursor_x, st.cursor_y, irc)) {
            dc->FillRectangle(irc, solid(dc, rgba(115, 204, 255, 0.14f)).Get());
        }
        float lx = irc.left + 14.0f;
        if (items[i].has_icon) {
            icons::draw_vendor_astrolabe(dc, items[i].vk, lx + 6.0f, ry + item_h * 0.5f, 13.0f, false, false, 0.95f);
            lx += 20.0f;
        }
        gpu.draw_tracked_text(items[i].label, f.serif_small.Get(), D2D1::RectF(lx, ry + 7.0f, irc.left + 228.0f, irc.bottom),
                              solid(dc, rgba(232, 244, 255)).Get(), 0.03f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(items[i].sub, f.mono_xs.Get(), D2D1::RectF(irc.left + 220.0f, ry + 10.0f, irc.right - 12.0f, irc.bottom),
                              solid(dc, rgba(150, 188, 222, 0.72f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_TRAILING, false, true);
        add_hit(st, irc, HitKind::IntentItem, items[i].arg, st.intent_mode);
    }
}

} // namespace shuji
