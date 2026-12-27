#pragma once
// ShuJi v1.4.0 Studio Knowledge Graph Library, 10s Review Cheat Sheet & Tier-S Conflict UI State
#include <d2d1_3.h>
#include <string>
#include <vector>
#include "ui_text_edit.hpp"

namespace shuji {

struct KbFlashcardUiItem {
    std::string id;
    std::string title;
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
    std::string tier;
    std::string depth_layer;
    std::string status;
    std::vector<std::string> placard_3lines;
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

    std::vector<KbFlashcardUiItem> flashcards;
    std::vector<KbConflictUiItem> pending_conflicts;
    std::vector<KbGraphNodeUiItem> graph_nodes;
    std::vector<KbGraphEdgeUiItem> graph_edges;

    // Expanded lossless node inspection drawer
    std::string expanded_node_id;
    std::string expanded_title;
    std::string expanded_body;
    int expanded_raw_bytes = 0;
    int expanded_keyframes_count = 0;

    // 10-Second Review Cheat Sheet cache for currently expanded review card
    KbCheatSheetUiItem cheat_sheet;

    // Quick Drop inline input box
    std::wstring quick_drop_text;
    D2D1_RECT_F quick_drop_rect{};
    textedit::CursorState cur_quick_drop;
};

} // namespace shuji
