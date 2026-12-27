// ShuJi v1.4.1 Knowledge Graph Data Sync, Frameless Whisper Review Guide & Codex Interaction Handlers (<= 310 lines)
// Completely removes legacy 320px narrow-drawer plastic library boxes and empty red/green wireframes.
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include "../kernel/kb_title_clean.hpp"
#include <algorithm>
#include <cstdio>

namespace shuji {

using namespace uidraw;

namespace {

std::filesystem::path resolve_kb_root_studio() {
    std::string ov = get_env_utf8(L"SHUJI_KB_ROOT_OVERRIDE");
    if (!ov.empty()) return std::filesystem::path(utf8_to_wide(ov));
    std::string ev = get_env_utf8(L"KB_ROOT_DIR");
    if (!ev.empty()) return std::filesystem::path(utf8_to_wide(ev));
    return resolve_dsh_root() / L"knowledge-base";
}

std::string resolve_kb_img_abs(const std::string& rel_or_abs) {
    if (rel_or_abs.empty()) return {};
    if (rel_or_abs.size() > 2 && rel_or_abs[1] == ':') return rel_or_abs;
    auto p = resolve_kb_root_studio() / utf8_to_wide(rel_or_abs);
    return wide_to_utf8(p.wstring());
}

KbFlashcardUiItem parse_flashcard(const Json& j) {
    KbFlashcardUiItem fc;
    fc.id = j.get_str("id");
    fc.title = j.get_str("title", fc.id);
    fc.display_title = j.get_str("displayTitle", kb_clean::clean_human_title(fc.title));
    fc.short_title = j.get_str("shortTitle", kb_clean::make_short_constellation_title(fc.title, 10));
    fc.shelf_name = j.get_str("shelfName", kb_clean::map_shelf_name(j.get_str("category"), j.get_str("tier", "Tier-A")));
    fc.tier = j.get_str("tier", "Tier-A");
    fc.depth_layer = j.get_str("depthLayer", "L2_domain");
    if (j.at_or_null("placard3Lines").is_array()) {
        for (const auto& s : j.at_or_null("placard3Lines").as_array()) {
            if (s.is_string() && !s.as_string().empty()) fc.placard_3lines.push_back(s.as_string());
        }
    }
    const Json& wvr = j.at_or_null("wrongVsRight");
    if (wvr.is_object()) {
        fc.wrong_img = resolve_kb_img_abs(wvr.get_str("wrong_img"));
        fc.wrong_caption = wvr.get_str("wrong_caption");
        fc.right_img = resolve_kb_img_abs(wvr.get_str("right_img"));
        fc.right_caption = wvr.get_str("right_caption");
    }
    return fc;
}

} // namespace

void apply_kb_snapshot_fields(StudioState& st, const Json& snap) {
    const Json& ks = snap.at_or_null("kb_summary");
    if (!ks.is_object()) return;
    st.ov.kb.active_nodes_count = static_cast<int>(ks.get_int("active_nodes", 0));
    st.ov.kb.tier_s_count = static_cast<int>(ks.get_int("tier_s_count", 0));
    st.ov.kb.superseded_count = static_cast<int>(ks.get_int("superseded_count", 0));
    st.ov.kb.raw_core_count = static_cast<int>(ks.get_int("raw_core_count", 0));

    if (ks.at_or_null("pending_conflicts").is_array()) {
        st.ov.kb.pending_conflicts.clear();
        for (const auto& cj : ks.at_or_null("pending_conflicts").as_array()) {
            st.ov.kb.pending_conflicts.push_back({
                cj.get_str("decision_id"), cj.get_str("existing_node_id"),
                cj.get_str("existing_title"), cj.get_str("existing_body"),
                cj.get_str("proposed_title"), cj.get_str("proposed_body"),
                cj.get_str("conflict_reason"), cj.get_str("actor")
            });
        }
    }
    if (ks.at_or_null("flashcards").is_array() && !ks.at_or_null("flashcards").as_array().empty()) {
        st.ov.kb.flashcards.clear();
        for (const auto& fj : ks.at_or_null("flashcards").as_array()) {
            st.ov.kb.flashcards.push_back(parse_flashcard(fj));
        }
        if (st.ov.kb.flashcard_idx >= static_cast<int>(st.ov.kb.flashcards.size())) st.ov.kb.flashcard_idx = 0;
    }
}

void StudioChrome::refresh_kb_library(StudioState& st) {
    if (!pipe_call_) return;
    Json p = Json::object();
    p["include_superseded"] = st.ov.kb.show_superseded_edges;
    Json resp;
    if (pipe_call_("kb_graph_overview", p, resp) && resp.get_bool("ok")) {
        st.ov.kb.graph_loaded = true;
        st.ov.kb.graph_nodes.clear();
        if (resp.at_or_null("nodes").is_array()) {
            for (const auto& nj : resp.at_or_null("nodes").as_array()) {
                KbGraphNodeUiItem gn;
                gn.id = nj.get_str("id");
                gn.title = nj.get_str("title");
                gn.display_title = nj.get_str("displayTitle", kb_clean::clean_human_title(gn.title));
                gn.short_title = nj.get_str("shortTitle", kb_clean::make_short_constellation_title(gn.title, 10));
                gn.category = nj.get_str("category");
                gn.tier = nj.get_str("tier", "Tier-A");
                gn.shelf_name = nj.get_str("shelfName", kb_clean::map_shelf_name(gn.category, gn.tier));
                gn.depth_layer = nj.get_str("depthLayer", "L2_domain");
                gn.status = nj.get_str("status", "active");
                if (nj.at_or_null("placard3Lines").is_array()) {
                    for (const auto& l : nj.at_or_null("placard3Lines").as_array()) gn.placard_3lines.push_back(l.as_string());
                }
                const Json& wvr = nj.at_or_null("wrongVsRight");
                if (wvr.is_object()) {
                    gn.wrong_img = resolve_kb_img_abs(wvr.get_str("wrong_img"));
                    gn.right_img = resolve_kb_img_abs(wvr.get_str("right_img"));
                    gn.wrong_caption = wvr.get_str("wrong_caption");
                    gn.right_caption = wvr.get_str("right_caption");
                }
                st.ov.kb.graph_nodes.push_back(std::move(gn));
            }
        }
        st.ov.kb.graph_edges.clear();
        if (resp.at_or_null("edges").is_array()) {
            for (const auto& ej : resp.at_or_null("edges").as_array()) {
                st.ov.kb.graph_edges.push_back({ ej.get_str("source"), ej.get_str("type"), ej.get_str("target"), ej.get_str("note") });
            }
        }
    }
    Json fc_resp;
    if (pipe_call_("get_kb_flashcards", Json::object(), fc_resp) && fc_resp.get_bool("ok") && fc_resp.at_or_null("flashcards").is_array()) {
        st.ov.kb.flashcards.clear();
        for (const auto& fj : fc_resp.at_or_null("flashcards").as_array()) st.ov.kb.flashcards.push_back(parse_flashcard(fj));
    }
}

void StudioChrome::open_codex_monograph(StudioState& st, const std::string& node_id) {
    if (node_id.empty()) return;
    Json resp;
    if (pipe_call_) {
        Json p = Json::object();
        p["node_id"] = node_id;
        pipe_call_("kb_expand_node", p, resp);
    }
    if (!resp.get_bool("ok")) return;

    auto& kb = st.ov.kb;
    kb.expanded_node_id = resp.get_str("id", node_id);
    kb.expanded_title = resp.get_str("title");
    kb.expanded_display_title = resp.get_str("displayTitle", kb_clean::clean_human_title(kb.expanded_title));
    kb.expanded_tier = resp.get_str("tier", "Tier-A");
    kb.expanded_shelf_name = resp.get_str("shelfName", kb_clean::map_shelf_name(resp.get_str("category"), kb.expanded_tier));
    kb.expanded_depth_layer = resp.get_str("depthLayer", "L2_domain");
    kb.expanded_sha256 = resp.get_str("canonicalBodySha256");
    kb.expanded_updated_at = resp.get_str("updatedAt");
    kb.expanded_body = resp.get_str("canonicalBody");
    kb.expanded_raw_core = resp.get_str("rawCore");
    kb.expanded_raw_bytes = static_cast<int>(resp.get_int("rawCoreBytes", 0));

    kb.expanded_roles.clear();
    if (resp.at_or_null("roleScopes").is_array()) {
        for (const auto& r : resp.at_or_null("roleScopes").as_array()) {
            if (!kb.expanded_roles.empty()) kb.expanded_roles += ", ";
            kb.expanded_roles += r.as_string();
        }
    }
    kb.expanded_placard_3lines.clear();
    if (resp.at_or_null("placard3Lines").is_array()) {
        for (const auto& l : resp.at_or_null("placard3Lines").as_array()) kb.expanded_placard_3lines.push_back(l.as_string());
    }
    kb.expanded_wrong_img.clear(); kb.expanded_right_img.clear();
    kb.expanded_wrong_cap.clear(); kb.expanded_right_cap.clear();
    const Json& wvr = resp.at_or_null("wrongVsRight");
    if (wvr.is_object()) {
        kb.expanded_wrong_img = resolve_kb_img_abs(wvr.get_str("wrong_img"));
        kb.expanded_right_img = resolve_kb_img_abs(wvr.get_str("right_img"));
        kb.expanded_wrong_cap = wvr.get_str("wrong_caption");
        kb.expanded_right_cap = wvr.get_str("right_caption");
    }
    kb.expanded_keyframe_paths.clear();
    if (resp.at_or_null("keyframes").is_array()) {
        for (const auto& kf : resp.at_or_null("keyframes").as_array()) {
            std::string ap = kf.get_str("absPath");
            if (!ap.empty()) kb.expanded_keyframe_paths.push_back(ap);
        }
    }
    kb.expanded_keyframes_count = static_cast<int>(kb.expanded_keyframe_paths.size());
    kb.reader_open = true;
    kb.reader_show_raw_core = false;
    kb.reader_show_provenance = false;
    kb.reader_scroll = 0.0f;
    kb.reader_scroll_target = 0.0f;
    kb.search_veil_open = false;
}

void StudioChrome::refresh_review_cheatsheet(StudioState& st, const std::string& code, const std::string& title) {
    if (code.empty() || !pipe_call_ || (st.ov.kb.cheat_sheet.loaded && st.ov.kb.cheat_sheet.target_code == code)) return;
    Json resp;
    Json p = Json::object();
    p["title"] = title; p["task_id"] = code;
    pipe_call_("kb_review_cheatsheet", p, resp);
    if (!resp.get_bool("ok") || !resp.at_or_null("primaryNode").is_object()) return;
    const Json& pn = resp.at_or_null("primaryNode");
    KbCheatSheetUiItem cs;
    cs.loaded = true;
    cs.target_code = code;
    cs.node_id = pn.get_str("id");
    cs.node_title = pn.get_str("title");
    cs.display_title = pn.get_str("displayTitle", kb_clean::clean_human_title(cs.node_title));
    cs.tier = pn.get_str("tier", "Tier-S");
    cs.shelf_name = pn.get_str("shelfName", kb_clean::map_shelf_name(pn.get_str("category"), cs.tier));
    if (pn.at_or_null("placard3Lines").is_array()) {
        for (const auto& l : pn.at_or_null("placard3Lines").as_array()) cs.placard_3lines.push_back(l.as_string());
    }
    if (pn.at_or_null("wrongVsRight").is_object()) {
        const auto& w = pn.at_or_null("wrongVsRight");
        cs.wrong_img = resolve_kb_img_abs(w.get_str("wrong_img"));
        cs.right_img = resolve_kb_img_abs(w.get_str("right_img"));
        cs.wrong_caption = w.get_str("wrong_caption");
        cs.right_caption = w.get_str("right_caption");
    }
    st.ov.kb.cheat_sheet = std::move(cs);
}

// Frameless antique-gold whisper review guide inside Observatory Orbit review cards (0 plastic boxes, 0 empty frames!)
float StudioChrome::measure_review_cheatsheet_height(GpuRenderer& gpu, const StudioState& st) {
    const auto& cs = st.ov.kb.cheat_sheet;
    if (!cs.loaded || cs.node_id.empty()) return 0.0f;
    auto* dc = gpu.d2d();
    bool has_bmp = (!cs.wrong_img.empty() && load_wic_bitmap(cs.wrong_img, dc) != nullptr) ||
                   (!cs.right_img.empty() && load_wic_bitmap(cs.right_img, dc) != nullptr);
    int lines = std::min<int>(static_cast<int>(cs.placard_3lines.size()), 3);
    return 28.0f + static_cast<float>(std::max(1, lines)) * 18.0f + (has_bmp ? 54.0f : 0.0f) + 8.0f;
}

void StudioChrome::render_review_cheatsheet_strip(GpuRenderer& gpu, StudioState& st, float x0, float x1, float& y) {
    const auto& cs = st.ov.kb.cheat_sheet;
    if (!cs.loaded || cs.node_id.empty()) return;
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();

    draw_horiz_fade_line(dc, x0, x1, y + 1.0f, rgba(244, 214, 174, 0.34f), 0.65f);
    y += 7.0f;

    std::string stitle = cs.display_title.empty() ? kb_clean::make_short_constellation_title(cs.node_title, 12) : kb_clean::make_short_constellation_title(cs.display_title, 12);
    gpu.draw_tracked_text(utf8_w("审单要义 · " + stitle), f.serif_micro.Get(),
                          D2D1::RectF(x0 + 2.0f, y, x1 - 86.0f, y + 16.0f),
                          solid(dc, rgba(246, 218, 178, 0.92f)).Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

    D2D1_RECT_F jmp = D2D1::RectF(x1 - 86.0f, y - 1.0f, x1, y + 17.0f);
    bool jh = pt_in_rect(st.cursor_x, st.cursor_y, jmp);
    gpu.draw_tracked_text(L"入星典展卷 ↗", f.serif_micro.Get(), jmp,
                          solid(dc, jh ? rgba(255, 240, 210) : rgba(244, 214, 174, 0.80f)).Get(),
                          0.06f, DWRITE_TEXT_ALIGNMENT_TRAILING);
    if (jh) draw_horiz_fade_line(dc, jmp.left + 8.0f, jmp.right, jmp.bottom, rgba(244, 214, 174, 0.82f), 0.7f);
    add_hit(st, jmp, HitKind::CodexJumpFromReview, cs.node_id);
    y += 20.0f;

    for (size_t i = 0; i < cs.placard_3lines.size() && i < 3; ++i) {
        std::string ln = std::to_string(i + 1) + ". " + cs.placard_3lines[i];
        gpu.draw_tracked_text(utf8_w(ln), f.body_micro.Get(),
                              D2D1::RectF(x0 + 2.0f, y, x1 - 2.0f, y + 17.0f),
                              solid(dc, rgba(214, 226, 240, 0.84f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        y += 18.0f;
    }

    // Frameless micro-plates ONLY if actual bitmaps decode (0 empty wireframes!)
    ID2D1Bitmap1* bw = !cs.wrong_img.empty() ? load_wic_bitmap(cs.wrong_img, dc) : nullptr;
    ID2D1Bitmap1* br = !cs.right_img.empty() ? load_wic_bitmap(cs.right_img, dc) : nullptr;
    if (bw || br) {
        y += 4.0f;
        float tw = 86.0f, th = 46.0f;
        float tx = x0 + 2.0f;
        if (bw) {
            D2D1_RECT_F tr = D2D1::RectF(tx, y, tx + tw, y + th);
            dc->DrawBitmap(bw, tr, 0.94f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            dc->DrawRectangle(tr, solid(dc, rgba(244, 214, 174, 0.20f)).Get(), 0.6f);
            add_hit(st, tr, HitKind::OpenLightbox, "image|" + cs.wrong_img + "|反例对照");
            tx += tw + 8.0f;
        }
        if (br) {
            D2D1_RECT_F tr = D2D1::RectF(tx, y, tx + tw, y + th);
            dc->DrawBitmap(br, tr, 0.94f, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
            dc->DrawRectangle(tr, solid(dc, rgba(244, 214, 174, 0.24f)).Get(), 0.6f);
            add_hit(st, tr, HitKind::OpenLightbox, "image|" + cs.right_img + "|标杆范式");
        }
        y += th + 4.0f;
    }
    y += 6.0f;
}

bool StudioChrome::handle_kb_mouse_down(StudioState& st, const HitRect& hr) {
    if (hr.kind == HitKind::KbFlashcardNav) {
        if (!st.ov.kb.flashcards.empty()) {
            int n = static_cast<int>(st.ov.kb.flashcards.size());
            st.ov.kb.flashcard_idx = (st.ov.kb.flashcard_idx + hr.int_arg + n) % n;
        }
        return true;
    }
    if (hr.kind == HitKind::KbToggleSuperseded) {
        st.ov.kb.show_superseded_edges = !st.ov.kb.show_superseded_edges;
        refresh_kb_library(st);
        return true;
    }
    if (hr.kind == HitKind::CodexStar || hr.kind == HitKind::KbExpandNode || hr.kind == HitKind::CodexJumpFromReview) {
        if (st.view_mode != kViewCodex) set_view_mode(st, kViewCodex);
        open_codex_monograph(st, hr.str_arg);
        return true;
    }
    if (hr.kind == HitKind::CodexCloseReader) {
        st.ov.kb.reader_open = false;
        return true;
    }
    if (hr.kind == HitKind::CodexToggleRawCore) {
        st.ov.kb.reader_show_raw_core = !st.ov.kb.reader_show_raw_core;
        return true;
    }
    if (hr.kind == HitKind::CodexToggleProvenance) {
        st.ov.kb.reader_show_provenance = !st.ov.kb.reader_show_provenance;
        return true;
    }
    if (hr.kind == HitKind::CodexToggleSearch) {
        st.ov.kb.search_veil_open = !st.ov.kb.search_veil_open;
        if (st.ov.kb.search_veil_open) {
            st.focus = StudioState::FocusTarget::CodexSearch;
            st.ov.kb.cur_codex_search.move_to_end(st.ov.kb.codex_search_text);
        }
        return true;
    }
    if (hr.kind == HitKind::CodexSearchInput) {
        st.focus = StudioState::FocusTarget::CodexSearch;
        st.ov.kb.cur_codex_search.move_to_end(st.ov.kb.codex_search_text);
        return true;
    }
    if (hr.kind == HitKind::CodexToggleConflicts) {
        st.ov.kb.conflict_modal_open = !st.ov.kb.conflict_modal_open;
        return true;
    }
    if (hr.kind == HitKind::KbResolveConflict) {
        auto bar = hr.str_arg.find('|');
        std::string did = (bar != std::string::npos) ? hr.str_arg.substr(0, bar) : hr.str_arg;
        std::string choice = (bar != std::string::npos) ? hr.str_arg.substr(bar + 1) : "keep_tier_s";
        if (pipe_call_) {
            Json p = Json::object(); p["decision_id"] = did; p["choice"] = choice;
            Json resp;
            if (pipe_call_("kb_resolve_conflict", p, resp) && resp.get_bool("ok")) {
                st.ov.kb.conflict_modal_open = false;
                refresh_snapshot_now(st);
                refresh_kb_library(st);
                show_toast(st, choice == "approve_new_rule" ? "已采纳新规替代原铁律" : "已维持现行最高铁律");
            }
        }
        return true;
    }
    if (hr.kind == HitKind::KbQuickDropSubmit) {
        std::wstring raw_w = st.ov.kb.search_veil_open ? st.ov.kb.codex_search_text : st.ov.kb.quick_drop_text;
        std::string txt = wide_to_utf8(raw_w);
        if (!txt.empty() && pipe_call_) {
            Json p = Json::object(); p["input"] = txt;
            Json resp;
            if (pipe_call_("kb_quick_drop", p, resp) && resp.get_bool("ok")) {
                st.ov.kb.codex_search_text.clear();
                st.ov.kb.quick_drop_text.clear();
                st.ov.kb.search_veil_open = false;
                refresh_snapshot_now(st);
                refresh_kb_library(st);
                show_toast(st, "已离线归架至星典藏书阁");
            }
        }
        return true;
    }
    return false;
}

bool StudioChrome::handle_kb_key_input(StudioState& st, WPARAM vk, bool shift, bool ctrl) {
    if (st.focus != StudioState::FocusTarget::CodexSearch && st.focus != StudioState::FocusTarget::KbQuickDrop) return false;
    if (vk == VK_ESCAPE) { st.ov.kb.search_veil_open = false; st.focus = StudioState::FocusTarget::None; return true; }
    if (vk == VK_RETURN && !shift) {
        HitRect dummy{}; dummy.kind = HitKind::KbQuickDropSubmit;
        handle_kb_mouse_down(st, dummy);
        return true;
    }
    auto& buf = (st.focus == StudioState::FocusTarget::CodexSearch) ? st.ov.kb.codex_search_text : st.ov.kb.quick_drop_text;
    auto& cur = (st.focus == StudioState::FocusTarget::CodexSearch) ? st.ov.kb.cur_codex_search : st.ov.kb.cur_quick_drop;
    return textedit::handle_edit_key(buf, cur, vk, shift, ctrl, false, 512);
}

bool StudioChrome::handle_kb_char(StudioState& st, wchar_t ch) {
    if (st.focus != StudioState::FocusTarget::CodexSearch && st.focus != StudioState::FocusTarget::KbQuickDrop) return false;
    auto& buf = (st.focus == StudioState::FocusTarget::CodexSearch) ? st.ov.kb.codex_search_text : st.ov.kb.quick_drop_text;
    auto& cur = (st.focus == StudioState::FocusTarget::CodexSearch) ? st.ov.kb.cur_codex_search : st.ov.kb.cur_quick_drop;
    textedit::insert_char(buf, cur, ch, 512);
    return true;
}

bool StudioChrome::handle_kb_ime(StudioState& st, const std::wstring& comp, bool finalized) {
    if (st.focus != StudioState::FocusTarget::CodexSearch && st.focus != StudioState::FocusTarget::KbQuickDrop) return false;
    auto& buf = (st.focus == StudioState::FocusTarget::CodexSearch) ? st.ov.kb.codex_search_text : st.ov.kb.quick_drop_text;
    auto& cur = (st.focus == StudioState::FocusTarget::CodexSearch) ? st.ov.kb.cur_codex_search : st.ov.kb.cur_quick_drop;
    if (finalized) { st.ime_comp.clear(); textedit::insert_text(buf, cur, comp, 512); }
    else { st.ime_comp = comp; }
    return true;
}

} // namespace shuji
