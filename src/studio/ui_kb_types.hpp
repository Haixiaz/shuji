#pragma once
// ShuJi v1.4.1 Celestial Codex (星典) 4th View, Translucent Monograph Scroll & Whisper Review Guide State (<= 135 lines)
#include <d2d1_3.h>
#include <string>
#include <vector>
#include "ui_text_edit.hpp"

namespace shuji {

struct KbFlashcardUiItem {
    std::string id;
    std::string title;
    std::string display_title;
    std::string short_title;
    std::string shelf_name;
    std::string tier;
    std::string depth_layer;
    std::vector<std::string> placard_3lines;
    std::string wrong_img;
    std::string wrong_caption;
    std::string right_img;
    std::string right_caption;
};

struct KbConflictUiItem {
    std::string decision_id;
    std::string existing_node_id;
    std::string existing_title;
    std::string existing_body;
    std::string proposed_title;
    std::string proposed_body;
    std::string conflict_reason;
    std::string actor;
};

struct KbGraphNodeUiItem {
    std::string id;
    std::string title;
    std::string display_title;
    std::string short_title;
    std::string category;
    std::string shelf_name;
    std::string tier;
    std::string depth_layer;
    std::string status;
    std::vector<std::string> placard_3lines;
    std::string wrong_img;
    std::string right_img;
    std::string wrong_caption;
    std::string right_caption;
};

struct KbGraphEdgeUiItem {
    std::string source;
    std::string type;
    std::string target;
    std::string note;
};

struct KbCheatSheetUiItem {
    bool loaded = false;
    std::string target_code;
    std::string node_id;
    std::string node_title;
    std::string display_title;
    std::string shelf_name;
    std::string tier;
    std::vector<std::string> placard_3lines;
    std::string wrong_img;
    std::string right_img;
    std::string wrong_caption;
    std::string right_caption;
};

struct StudioKbState {
    int active_nodes_count = 0;
    int tier_s_count = 0;
    int superseded_count = 0;
    int raw_core_count = 0;
    int flashcard_idx = 0;
    bool show_superseded_edges = false;
    bool graph_loaded = false;
    int last_label_overlaps = 0;

    std::vector<KbFlashcardUiItem> flashcards;
    std::vector<KbConflictUiItem> pending_conflicts;
    std::vector<KbGraphNodeUiItem> graph_nodes;
    std::vector<KbGraphEdgeUiItem> graph_edges;

    // Full-Canvas 「星典」 Translucent Monograph Reader Scroll
    bool reader_open = false;
    float reader_anim = 0.0f;
    float reader_scroll = 0.0f;
    float reader_scroll_target = 0.0f;
    float reader_max_scroll = 0.0f;
    bool reader_show_raw_core = false;
    bool reader_show_provenance = false;

    std::string expanded_node_id;
    std::string expanded_title;
    std::string expanded_display_title;
    std::string expanded_shelf_name;
    std::string expanded_tier;
    std::string expanded_depth_layer;
    std::string expanded_sha256;
    std::string expanded_updated_at;
    std::string expanded_roles;
    std::string expanded_body;
    std::string expanded_raw_core;
    std::string expanded_wrong_img;
    std::string expanded_right_img;
    std::string expanded_wrong_cap;
    std::string expanded_right_cap;
    std::vector<std::string> expanded_placard_3lines;
    std::vector<std::string> expanded_keyframe_paths;
    int expanded_raw_bytes = 0;
    int expanded_keyframes_count = 0;

    // Minimal Deep-Sky Search & Quick Drop Veil + Conflict Modal inside 「星典」
    bool search_veil_open = false;
    bool conflict_modal_open = false;
    std::wstring codex_search_text;
    D2D1_RECT_F codex_search_rect{};
    textedit::CursorState cur_codex_search;

    // Frameless Whisper Review Guide cache for Observatory Orbit review card
    KbCheatSheetUiItem cheat_sheet;

    // Quick Drop input state
    std::wstring quick_drop_text;
    D2D1_RECT_F quick_drop_rect{};
    textedit::CursorState cur_quick_drop;
};

} // namespace shuji
