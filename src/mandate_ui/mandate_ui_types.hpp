#pragma once
// Cleanroom Orbital Task UI State & Hit Enums (<= 135L, UTF-8 LF)
#include "../mandate_core/mandate_types.hpp"
#include <d2d1_3.h>
#include <string>
#include <unordered_set>
#include <vector>

namespace shuji::mandate_ui {

enum class UiHitKind : int {
    None = 0,
    PartitionTab,
    GaugeFilter,
    SearchBox,
    SyncNow,
    TaskCard,
    ToggleDeferredGroup,
    ToggleSteps,
    CardJumpConv,
    PresetToggle,
    ResetMesh,
    RightTab,
    CopyText,
    OpenAuditDrawer,
    CloseAuditDrawer,
    ToggleAuditQ,
    SubmitAudit,
    OpenSignoffDrawer,
    CloseSignoffDrawer,
    SubmitSignoff,
    OpenKickback,
    CancelKickback,
    SubmitKickback,
    CompileCard,
    ToggleFeedbackDrawer,
    ToggleFeedbackScope,
    SubmitFeedback,
    FieldFocus,
    NodeHudJump,
    NodeHudClose,
    NodeHudCopy
};

struct UiHit {
    D2D1_RECT_F rc{};
    UiHitKind kind = UiHitKind::None;
    std::string sarg;
    int iarg = 0;
    bool ibeam = false;
};

struct UiFilterState {
    mandate::MandatePartition partition = mandate::MandatePartition::All;
    bool only_verified = false;
    bool only_producer = false;
    bool only_alerts = false;
    bool only_deferred = false;
    bool only_archived = false;
    std::wstring query_w;
};

struct UiAuditDraft {
    bool initialized = false;
    std::string mandate_id;
    bool q_pass[5] = { false, false, false, false, false };
    std::wstring q_proof[5];
    std::wstring author_seat;
    std::wstring verifier_seat;
    std::wstring signer_seat;
    std::wstring producer_d_id;
};

struct UiFeedbackDraft {
    std::string kind = "suggestion";
    std::wstring reporter = L"主理人";
    std::wstring detail;
    std::wstring proposed;
};

struct MandateUiState {
    bool deferred_expanded = false;
    std::string selected_mandate_id;
    std::string selected_event_id;
    std::string hovered_viz_id;
    std::string hovered_viz_tooltip;
    float hovered_viz_x = 0.0f;
    float hovered_viz_y = 0.0f;
    std::string right_tab = "detail";
    bool audit_drawer_open = false;
    bool signoff_drawer_open = false;
    bool kickback_open = false;
    bool feedback_open = false;
    bool feedback_show_all = false;
    std::wstring kickback_reason;
    std::string compiled_card_md;
    std::string toast_text;
    float toast_timer = 0.0f;
    float cursor_x = -1000.0f;
    float cursor_y = -1000.0f;
    float cards_scroll = 0.0f;
    float cards_max_scroll = 0.0f;
    float right_scroll = 0.0f;
    float right_max_scroll = 0.0f;
    std::string active_field;
    std::wstring ime_comp;
    std::unordered_set<std::string> expanded_steps;
    UiFilterState filter;
    UiAuditDraft audit_draft;
    UiFeedbackDraft fb_draft;
    mandate::MandateMeshCamera mesh_cam;
    std::vector<mandate::MandateVizHitRect> viz_hits;
    std::vector<UiHit> hits;
};

} // namespace shuji::mandate_ui
