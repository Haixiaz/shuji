#pragma once
// ShuJi v1.3.0 Studio State Extensions: Dual-Section Collab Rooms, Blocker Alerts,
// Pulse Timeline, Multiline Composer Drafts, Quote Chips & Queue/Steer Mode.
#include <d2d1_3.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>
#include "ui_text_edit.hpp"

namespace shuji {

struct CollabRoomMemberUiItem {
    std::string seat_id;
    std::string platform;
    std::string session_id;
    std::string role_label;
};

struct CollabRoomUiItem {
    std::string room_id;
    std::string room_kind;        // "temp_discuss" | "task_long"
    std::string ws_id;
    std::string title;
    std::string linked_task_code;
    std::string initiator_seat;
    std::string status;           // "ACTIVE" | "CONCLUDED_UNREAD" | "BLOCKED_ALERT" | "ARCHIVED"
    int auto_turn_count = 0;
    int max_auto_turns = 4;
    std::string conclusion_plan_md;
    std::vector<std::pair<std::string, std::string>> division;
    std::string blocker_summary;
    int director_read = 0;
    int message_count = 0;
    std::string preview;
    int64_t updated_ms = 0;
    std::vector<CollabRoomMemberUiItem> members;
};

struct CollabRoomMsgUiItem {
    int64_t id = 0;
    std::string role;             // "agent" | "director" | "system"
    std::string author_seat;
    std::string platform;
    std::string body_md;
    std::string kind;             // "open_topic" | "turn" | "director_turn" | "consensus_card" | "blocker_card"
    std::string ts_label;
    std::string plan_summary;
    std::vector<std::pair<std::string, std::string>> division;
};

struct TeamEventUiItem {
    int64_t seq = 0;
    std::string actor_seat;
    std::string stage;
    std::string task_code;
    std::string room_id;
    std::string summary;
    std::string next_step;
    int64_t created_ms = 0;
};

struct BlockerAlertUiItem {
    std::string alert_id;
    std::string room_id;
    std::string title;
    std::string summary;
    int64_t created_ms = 0;
};

struct QuoteChipUiItem {
    std::string author;
    std::string text;
};

struct StudioV14State {
    // Module 1: Physical Dual-Section Switcher (0 = 单独对话 Solo Seats, 1 = 任务协同 Task & Rooms)
    int left_section = 0;
    std::unordered_set<std::string> collapsed_room_groups;
    std::string active_room_id;

    // Module 2: Collab Rooms & Blocker Alerts + Windows Toast State
    std::vector<CollabRoomUiItem> collab_rooms;
    CollabRoomUiItem active_room_detail;
    std::vector<CollabRoomMsgUiItem> active_room_msgs;
    float room_scroll = 0.0f;
    float room_scroll_target = 0.0f;
    float room_max_scroll = 0.0f;
    std::vector<BlockerAlertUiItem> blocker_alerts;
    std::unordered_set<std::string> notified_blocker_ids;
    std::string last_toast_room_id;

    // New Collab Room Modal
    bool new_room_open = false;
    int new_room_kind = 0; // 0 = temp_discuss, 1 = task_long
    std::wstring new_room_title;
    std::wstring new_room_topic;
    std::unordered_set<std::string> new_room_members;
    D2D1_RECT_F new_room_title_rc{};
    D2D1_RECT_F new_room_topic_rc{};
    textedit::CursorState cur_new_room_title;
    textedit::CursorState cur_new_room_topic;

    // Module 3: Unified Best-of-3 Composer State
    std::string send_mode = "queue"; // "queue" | "steer"
    std::vector<QuoteChipUiItem> quote_chips[2];
    float composer_box_h[2] = { 80.0f, 80.0f };
    float composer_scroll_y[2] = { 0.0f, 0.0f };
    std::string draft_target_key[2];
    std::unordered_map<std::string, std::wstring> drafts_by_target;
    bool drafts_loaded = false;
    std::vector<std::string> ws_recent_files;

    // Module 4: Built-In Pulse Sync Timeline (Observatory Tab 5)
    std::vector<TeamEventUiItem> pulse_events;
    int64_t pulse_latest_seq = 0;
    int shared_contracts_count = 0;
    std::string pulse_filter_seat;
};

} // namespace shuji
