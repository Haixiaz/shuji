#pragma once
// Cleanroom Orbital Task Ledger Types & Generic 4-Partition Metadata (<= 280L, UTF-8 LF, 0 Private Leaks)
#include <windows.h>
#include <d2d1_3.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

namespace shuji::mandate {

constexpr int64_t kDefaultStallThresholdMs = 600000;
constexpr int64_t kActiveActivityWindowMs  = 300000;

enum class MandatePartition : int {
    All = 0,
    EngineCore = 1,
    NativeUi = 2,
    Toolchain = 3,
    DocsRelease = 4
};

inline const char* partition_key(MandatePartition p) {
    switch (p) {
    case MandatePartition::EngineCore:  return "ENGINE_CORE";
    case MandatePartition::NativeUi:    return "NATIVE_UI";
    case MandatePartition::Toolchain:   return "TOOLCHAIN";
    case MandatePartition::DocsRelease: return "DOCS_RELEASE";
    default: return "ALL";
    }
}

inline const char* partition_label_zh(MandatePartition p) {
    switch (p) {
    case MandatePartition::EngineCore:  return "核心引擎";
    case MandatePartition::NativeUi:    return "原生界面";
    case MandatePartition::Toolchain:   return "插件工具链";
    case MandatePartition::DocsRelease: return "文档发布";
    default: return "全分区";
    }
}

inline MandatePartition partition_from_key(const std::string& k) {
    if (k == "ENGINE_CORE") return MandatePartition::EngineCore;
    if (k == "NATIVE_UI") return MandatePartition::NativeUi;
    if (k == "TOOLCHAIN") return MandatePartition::Toolchain;
    if (k == "DOCS_RELEASE") return MandatePartition::DocsRelease;
    return MandatePartition::All;
}

inline std::string sanitize_utf8_no_fffd(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    const size_t n = raw.size();
    size_t i = 0;
    while (i < n) {
        unsigned char c = static_cast<unsigned char>(raw[i]);
        if (c < 0x80) {
            if (c >= 0x20 || c == '\n' || c == '\r' || c == '\t') out.push_back(static_cast<char>(c));
            ++i;
            continue;
        }
        if (c == 0xEF && i + 2 < n &&
            static_cast<unsigned char>(raw[i + 1]) == 0xBF &&
            static_cast<unsigned char>(raw[i + 2]) == 0xBD) {
            i += 3;
            continue;
        }
        size_t seq = 0;
        if ((c & 0xE0) == 0xC0 && c >= 0xC2) seq = 2;
        else if ((c & 0xF0) == 0xE0) seq = 3;
        else if ((c & 0xF8) == 0xF0 && c <= 0xF4) seq = 4;
        if (seq > 0 && i + seq <= n) {
            bool ok = true;
            for (size_t k = 1; k < seq; ++k) {
                if ((static_cast<unsigned char>(raw[i + k]) & 0xC0) != 0x80) { ok = false; break; }
            }
            if (ok) {
                out.append(raw, i, seq);
                i += seq;
                continue;
            }
        }
        ++i;
    }
    return out;
}

inline std::string alias_seat_zh(const std::string& raw) {
    std::string s = sanitize_utf8_no_fffd(raw);
    if (s.empty()) return "待分配";
    const char* prefixes[] = { "link_codex_", "link_agy_", "link_dsh_", "link_", "session-", "session_" };
    for (const char* pre : prefixes) {
        size_t plen = std::char_traits<char>::length(pre);
        if (s.rfind(pre, 0) == 0 && s.size() > plen) {
            s = s.substr(plen);
            break;
        }
    }
    if (s == "director" || s == "lead" || s == "pm") return "主理人";
    if (s == "core") return "核心引擎席";
    if (s == "frontend" || s == "ui") return "原生界面席";
    if (s == "maint" || s == "toolchain") return "插件工具链席";
    if (s == "qa" || s == "verifier") return "独立复核席";
    if (s == "docs" || s == "release") return "文档发布席";
    return s;
}

inline std::string health_label_zh(const std::string& h) {
    if (h == "flowing") return "流转中";
    if (h == "stalled_timeout") return "超时待检";
    if (h == "paused_network") return "网络暂挂";
    if (h == "deferred_backlog") return "延后待办";
    if (h == "blocked_gate") return "门禁拦截";
    if (h == "reopened_kickback") return "打回返修";
    if (h == "awaiting_producer_signoff") return "待主理人拍板";
    if (h == "completed_verified") return "已验收归档";
    return h.empty() ? "流转中" : h;
}

inline bool requires_lead_signoff(const std::string& tier) {
    return tier == "REQUIRES_LEAD_SIGNOFF" || tier == "REQUIRES_PRODUCER_SIGNOFF"
        || tier == "PRODUCER_SIGNOFF_REQUIRED" || tier == "LEAD_SIGNOFF_REQUIRED";
}

inline std::string signoff_tier_zh(const std::string& tier) {
    if (requires_lead_signoff(tier)) return "须主理人拍板";
    return "架构席可结";
}

inline std::string profile_label_zh(const std::string& pid) {
    if (pid == "ENGINE_MICROKERNEL") return "核心微内核管线";
    if (pid == "NATIVE_GPU_UI") return "原生 D3D11/D2D 界面管线";
    if (pid == "PLUGIN_TOOLCHAIN") return "插件沙盒与门禁工具链";
    if (pid == "DOCS_CLEANROOM_RELEASE") return "文档双语与净室发布流";
    return "标准工程流水线";
}

inline std::string normalize_human_title(const std::string& raw) {
    std::string s = sanitize_utf8_no_fffd(raw);
    size_t p = 0;
    while (p < s.size() && (s[p] == ' ' || s[p] == '\t')) ++p;
    if (p < s.size() && s[p] == '[') {
        size_t cb = s.find(']', p + 1);
        if (cb != std::string::npos && cb - p < 24 && cb + 1 < s.size()) {
            s = s.substr(cb + 1);
        }
    }
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t' || s.front() == '-')) s.erase(s.begin());
    return s.empty() ? raw : s;
}

inline int resolve_pipeline_stage_index(
    const std::vector<std::string>& stages,
    const std::string& raw_stage,
    int overall_pct,
    bool completed) {
    if (stages.empty()) return 0;
    if (completed) return static_cast<int>(stages.size()) - 1;
    if (!raw_stage.empty()) {
        for (size_t i = 0; i < stages.size(); ++i) {
            if (stages[i] == raw_stage) return static_cast<int>(i);
        }
        for (size_t i = 0; i < stages.size(); ++i) {
            if (stages[i].find(raw_stage) != std::string::npos || raw_stage.find(stages[i]) != std::string::npos) {
                return static_cast<int>(i);
            }
        }
    }
    int n = static_cast<int>(stages.size());
    int pct = std::clamp(overall_pct, 0, 100);
    return std::clamp((pct * n) / 100, 0, n - 1);
}

struct MandateUtterance {
    std::string d_id;
    std::string conversation_id;
    std::string verbatim;
    std::vector<std::string> attachments;
    int64_t recorded_at_ms = 0;
    std::string decomposed_status;
};

struct MandateSubitem {
    std::string subitem_id;
    std::string mandate_id;
    int seq = 0;
    std::string clause;
    std::string status = "open";
    std::string evidence_path;
    std::string evidence_sha256;
};

struct MandateLiveStep {
    std::string title;
    std::string status;
};

struct MandateLiveStepsSummary {
    bool present = false;
    int done = 0;
    int total = 0;
    int elapsed_sec = 0;
    std::vector<MandateLiveStep> steps;
};

struct MandateTask {
    std::string mandate_id;
    std::string parent_d_id;
    std::string title;
    std::string partition_key;
    MandatePartition partition = MandatePartition::EngineCore;
    std::string sub_category;
    std::string pipeline_stage;
    std::string dispatched_to;
    std::string actual_executor;
    int overall_pct = 0;
    MandateLiveStepsSummary live_steps;
    std::string route_health = "flowing";
    int64_t last_heartbeat_ms = 0;
    std::string final_destination;
    bool checkbox_locked = true;
    int64_t checked_at_ms = 0;
    std::string signoff_tier = "DIRECTOR_CAN_SIGNOFF";
    std::string producer_decision_d_id;
    std::string profile_id;
    std::string profile_zh;
    std::vector<std::string> stages;
    std::vector<std::string> five_questions;
    MandateUtterance utterance;
    std::vector<MandateSubitem> subitems;
    bool is_archived = false;
    int64_t archived_at_ms = 0;
    std::string defer_reason;
    bool bg_task_active = false;
    bool rework_active = false;
    std::string active_activity_note;
    std::string effective_health_zh;
};

inline bool is_true_alert_task(const MandateTask& t) {
    if (t.is_archived) return false;
    return t.route_health == "stalled_timeout"
        || t.route_health == "paused_network"
        || t.route_health == "blocked_gate"
        || (t.route_health == "reopened_kickback" && !t.rework_active);
}

inline std::string health_label_zh(const MandateTask& t) {
    if (!t.effective_health_zh.empty()) return t.effective_health_zh;
    return health_label_zh(t.route_health);
}

struct MandateEvent {
    std::string event_id;
    std::string mandate_id;
    std::string parent_event_id;
    std::vector<std::string> parent_event_ids;
    std::string lane_key = "main";
    int64_t ts_ms = 0;
    std::string event_kind;
    std::string from_actor;
    std::string to_actor;
    std::string route_state = "flowing";
    int64_t pause_ms = 0;
    std::string detail_summary;
    std::string ref_anchor;
    bool is_active_focus = false;
};

struct MandateAudit {
    std::string audit_id;
    std::string mandate_id;
    std::string partition;
    bool q_pass[5] = { false, false, false, false, false };
    std::string q_proof[5];
    std::string author_seat;
    std::string verifier_seat;
    int64_t audited_at_ms = 0;
};

struct MandateFeedback {
    std::string feedback_id;
    std::string mandate_id;
    std::string profile_id;
    std::string reporter_seat;
    std::string kind;
    std::string detail;
    std::string proposed_change;
    std::string status = "open";
    int64_t created_at_ms = 0;
    int64_t resolved_at_ms = 0;
};

struct MandateSummary {
    int total = 0;
    int verified = 0;
    int locked = 0;
    int awaiting_producer = 0;
    int deferred = 0;
    int stalled = 0;
    int paused = 0;
    int blocked = 0;
    int rework_active = 0;
    int true_alerts = 0;
    int open_feedback = 0;
    int archived_count = 0;
    int deferred_count = 0;
    int count_engine = 0;
    int count_ui = 0;
    int count_toolchain = 0;
    int count_docs = 0;
};

struct MandateSnapshot {
    int64_t revision = 0;
    int64_t updated_at_ms = 0;
    std::string last_writer;
    std::string db_path;
    MandateSummary summary;
    std::vector<MandateTask> tasks;
    std::string active_mandate_id;
    std::vector<MandateEvent> active_events;
    std::vector<MandateAudit> audits;
    std::vector<MandateFeedback> feedback;
};

struct MandateMeshCamera {
    float mesh_yaw = -0.34f;
    float mesh_pitch = 0.24f;
    float mesh_zoom = 1.0f;
    float mesh_pan_x = 0.0f;
    float mesh_pan_y = 0.0f;
    float vel_yaw = 0.0f;
    float vel_pitch = 0.0f;
    bool timeline_mode = false;
};

struct MandateVizHitRect {
    D2D1_RECT_F rc{};
    std::string kind;
    std::string id;
    std::string tooltip;
};

} // namespace shuji::mandate
