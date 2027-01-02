// Lightweight Cleanroom Orbital Ledger View Controller Implementation (<= 230L, UTF-8 LF)
#include "mandate_board_view.hpp"
#include "../common/win_str_fs.hpp"
#include <algorithm>
#include <cstring>

namespace shuji::mandate_ui {

namespace {
std::vector<const mandate::MandateTask*> filter_tasks(const mandate::MandateSnapshot& snap, const UiFilterState& f) {
    std::string q = to_lower_ascii(wide_to_utf8(f.query_w));
    std::vector<const mandate::MandateTask*> out;
    for (const auto& t : snap.tasks) {
        if (f.only_archived) { if (!t.is_archived) continue; }
        else { if (t.is_archived) continue; }
        if (f.partition != mandate::MandatePartition::All && t.partition != f.partition) continue;
        if (f.only_verified && t.checkbox_locked) continue;
        if (f.only_producer && t.route_health != "awaiting_producer_signoff") continue;
        if (f.only_alerts && t.route_health != "stalled_timeout" && t.route_health != "paused_network" && t.route_health != "blocked_gate") continue;
        if (f.only_deferred && t.route_health != "deferred_backlog") continue;
        if (!q.empty()) {
            std::string hay = to_lower_ascii(t.mandate_id + " " + t.parent_d_id + " " + t.title + " " + t.actual_executor);
            if (hay.find(q) == std::string::npos) continue;
        }
        out.push_back(&t);
    }
    return out;
}
} // namespace

void MandateBoardView::init(mandate::MandateSyncBus* bus) {
    bus_ = bus;
}

void MandateBoardView::show_toast(const std::string& msg) {
    st_.toast_text = msg;
    st_.toast_timer = 2.6f;
}

void MandateBoardView::set_partition(mandate::MandatePartition p) {
    st_.filter.partition = p;
    st_.filter.only_archived = false;
    st_.filter.only_verified = false;
    st_.filter.only_producer = false;
    st_.filter.only_alerts = false;
    st_.filter.only_deferred = false;
    st_.cards_scroll = 0.0f;
    auto vis = filter_tasks(snap_, st_.filter);
    bool sel_vis = false;
    for (const auto* t : vis) if (t->mandate_id == st_.selected_mandate_id) { sel_vis = true; break; }
    if (!sel_vis && !vis.empty()) select_task(vis[0]->mandate_id);
}

void MandateBoardView::set_only_archived(bool archived) {
    st_.filter.only_archived = archived;
    st_.cards_scroll = 0.0f;
    auto vis = filter_tasks(snap_, st_.filter);
    if (!vis.empty()) select_task(vis[0]->mandate_id);
}

void MandateBoardView::apply_snapshot(const mandate::MandateSnapshot& snap) {
    snap_ = snap;
    auto vis = filter_tasks(snap_, st_.filter);
    const mandate::MandateTask* sel = nullptr;
    for (const auto* t : vis) if (t->mandate_id == st_.selected_mandate_id) { sel = t; break; }
    if (!sel && !vis.empty()) {
        sel = vis[0];
        st_.selected_mandate_id = sel->mandate_id;
        if (bus_) bus_->set_active_mandate(st_.selected_mandate_id);
    } else if (!sel && !snap_.tasks.empty()) {
        for (const auto& t : snap_.tasks) if (t.mandate_id == st_.selected_mandate_id) { sel = &t; break; }
    }
    if (sel && (!st_.audit_draft.initialized || st_.audit_draft.mandate_id != sel->mandate_id)) {
        sync_audit_draft_from_snapshot(sel);
    }
}

void MandateBoardView::select_task(const std::string& mandate_id) {
    if (mandate_id.empty()) return;
    st_.selected_mandate_id = mandate_id;
    st_.selected_event_id.clear();
    st_.audit_drawer_open = st_.signoff_drawer_open = st_.kickback_open = false;
    st_.compiled_card_md.clear();
    st_.right_scroll = 0.0f;
    if (bus_) bus_->set_active_mandate(mandate_id);
    for (const auto& t : snap_.tasks) if (t.mandate_id == mandate_id) { sync_audit_draft_from_snapshot(&t); break; }
}

void MandateBoardView::sync_audit_draft_from_snapshot(const mandate::MandateTask* task) {
    st_.audit_draft = UiAuditDraft{};
    st_.audit_draft.initialized = true;
    if (!task) return;
    st_.audit_draft.mandate_id = task->mandate_id;
    st_.audit_draft.author_seat = utf8_to_wide(task->actual_executor);
    st_.audit_draft.producer_d_id = utf8_to_wide(task->producer_decision_d_id);
    const mandate::MandateAudit* latest = nullptr;
    for (const auto& a : snap_.audits) {
        if (a.mandate_id != task->mandate_id) continue;
        if (!latest || a.audited_at_ms >= latest->audited_at_ms) latest = &a;
    }
    if (latest) {
        for (int i = 0; i < 5; ++i) { st_.audit_draft.q_pass[i] = latest->q_pass[i]; st_.audit_draft.q_proof[i] = utf8_to_wide(latest->q_proof[i]); }
        if (!latest->author_seat.empty()) st_.audit_draft.author_seat = utf8_to_wide(latest->author_seat);
        st_.audit_draft.verifier_seat = utf8_to_wide(latest->verifier_seat);
    }
}

void MandateBoardView::copy_to_clipboard(const std::string& text) {
    std::wstring w = utf8_to_wide(text);
    if (!OpenClipboard(nullptr)) return;
    EmptyClipboard();
    HGLOBAL hg = GlobalAlloc(GMEM_MOVEABLE, (w.size() + 1) * sizeof(wchar_t));
    if (hg) {
        if (void* ptr = GlobalLock(hg)) { std::memcpy(ptr, w.c_str(), (w.size() + 1) * sizeof(wchar_t)); GlobalUnlock(hg); }
        SetClipboardData(CF_UNICODETEXT, hg);
    }
    CloseClipboard();
}

void MandateBoardView::dispatch_viz_click(const mandate::MandateVizHitRect& vr) {
    if (vr.kind == "mesh_node") st_.selected_event_id = vr.id;
}

void MandateBoardView::dispatch_ui_hit(const UiHit& h) {
    switch (h.kind) {
    case UiHitKind::PartitionTab:
        set_partition(static_cast<mandate::MandatePartition>(h.iarg));
        return;
    case UiHitKind::GaugeFilter:
        st_.filter.only_verified = (h.sarg == "verified");
        st_.filter.only_producer = (h.sarg == "producer");
        st_.filter.only_alerts = (h.sarg == "alert");
        st_.filter.only_deferred = (h.sarg == "deferred");
        st_.filter.only_archived = (h.sarg == "archive");
        st_.cards_scroll = 0.0f;
        return;
    case UiHitKind::SearchBox:
        st_.active_field = "search";
        return;
    case UiHitKind::SyncNow:
        if (bus_) bus_->request_immediate_refresh();
        show_toast("已刷新星轨任务快照");
        return;
    case UiHitKind::TaskCard:
        select_task(h.sarg);
        return;
    case UiHitKind::ToggleDeferredGroup:
        st_.deferred_expanded = !st_.deferred_expanded;
        return;
    case UiHitKind::ToggleSteps:
        if (st_.expanded_steps.count(h.sarg)) st_.expanded_steps.erase(h.sarg);
        else st_.expanded_steps.insert(h.sarg);
        return;
    case UiHitKind::PresetToggle:
        st_.mesh_cam.timeline_mode = (h.sarg == "timeline");
        return;
    case UiHitKind::ResetMesh:
        st_.mesh_cam = mandate::MandateMeshCamera{};
        return;
    case UiHitKind::RightTab:
        st_.right_tab = h.sarg;
        st_.right_scroll = 0.0f;
        return;
    case UiHitKind::CopyText:
    case UiHitKind::NodeHudCopy:
        copy_to_clipboard(h.sarg);
        show_toast("已复制到剪贴板");
        return;
    case UiHitKind::NodeHudClose:
        st_.selected_event_id.clear();
        return;
    case UiHitKind::OpenAuditDrawer:
        st_.audit_drawer_open = true; st_.signoff_drawer_open = st_.kickback_open = false; return;
    case UiHitKind::CloseAuditDrawer:
        st_.audit_drawer_open = false; return;
    case UiHitKind::ToggleAuditQ:
        if (h.iarg >= 0 && h.iarg < 5) st_.audit_draft.q_pass[h.iarg] = !st_.audit_draft.q_pass[h.iarg];
        return;
    case UiHitKind::SubmitAudit:
        if (bus_) {
            std::string proofs[5], aid, err;
            for (int i = 0; i < 5; ++i) proofs[i] = wide_to_utf8(st_.audit_draft.q_proof[i]);
            if (bus_->db().submit_five_question_audit(st_.selected_mandate_id, st_.audit_draft.q_pass, proofs,
                    wide_to_utf8(st_.audit_draft.author_seat), wide_to_utf8(st_.audit_draft.verifier_seat), aid, err)) {
                st_.audit_drawer_open = false; bus_->request_immediate_refresh(); show_toast("五问核销已落盘：" + aid);
            } else { show_toast(err); }
        }
        return;
    case UiHitKind::OpenSignoffDrawer:
        st_.signoff_drawer_open = true; st_.audit_drawer_open = st_.kickback_open = false; return;
    case UiHitKind::CloseSignoffDrawer:
        st_.signoff_drawer_open = false; return;
    case UiHitKind::SubmitSignoff:
        if (bus_) {
            std::string err;
            if (bus_->db().submit_lead_signoff(st_.selected_mandate_id, wide_to_utf8(st_.audit_draft.producer_d_id), wide_to_utf8(st_.audit_draft.signer_seat), err)) {
                st_.signoff_drawer_open = false; bus_->request_immediate_refresh(); show_toast("已完成主理人拍板归档");
            } else { show_toast(err); }
        }
        return;
    case UiHitKind::OpenKickback:
        st_.kickback_open = true; st_.active_field = "kickback_reason"; return;
    case UiHitKind::CancelKickback:
        st_.kickback_open = false; st_.active_field.clear(); return;
    case UiHitKind::SubmitKickback:
        if (bus_) {
            std::string err;
            if (bus_->db().kickback_task(st_.selected_mandate_id, wide_to_utf8(st_.kickback_reason), "主理人", err)) {
                st_.kickback_open = false; st_.kickback_reason.clear(); bus_->request_immediate_refresh(); show_toast("已打回重做");
            } else { show_toast(err); }
        }
        return;
    case UiHitKind::CompileCard:
        if (bus_) {
            std::string md;
            if (bus_->db().compile_scoped_card(st_.selected_mandate_id, md)) { st_.compiled_card_md = md; show_toast("已编译执行契约卡"); }
        }
        return;
    case UiHitKind::ToggleFeedbackDrawer:
        st_.feedback_open = !st_.feedback_open; return;
    case UiHitKind::ToggleFeedbackScope:
        st_.feedback_show_all = !st_.feedback_show_all; return;
    case UiHitKind::SubmitFeedback:
        if (bus_) {
            std::string err;
            if (bus_->db().submit_feedback(st_.selected_mandate_id, "", wide_to_utf8(st_.fb_draft.reporter), st_.fb_draft.kind, wide_to_utf8(st_.fb_draft.detail), wide_to_utf8(st_.fb_draft.proposed), err)) {
                st_.fb_draft.detail.clear(); st_.fb_draft.proposed.clear(); st_.feedback_open = false;
                bus_->request_immediate_refresh(); show_toast("已提交流程反馈");
            } else { show_toast(err); }
        }
        return;
    case UiHitKind::FieldFocus:
        st_.active_field = h.sarg; return;
    default: return;
    }
}

std::wstring* MandateBoardView::active_field_ptr() {
    if (st_.active_field == "search") return &st_.filter.query_w;
    if (st_.active_field == "audit_author") return &st_.audit_draft.author_seat;
    if (st_.active_field == "audit_verifier") return &st_.audit_draft.verifier_seat;
    if (st_.active_field == "audit_signer") return &st_.audit_draft.signer_seat;
    if (st_.active_field == "producer_did") return &st_.audit_draft.producer_d_id;
    if (st_.active_field == "kickback_reason") return &st_.kickback_reason;
    if (st_.active_field == "fb_detail") return &st_.fb_draft.detail;
    if (st_.active_field == "fb_proposed") return &st_.fb_draft.proposed;
    if (st_.active_field.rfind("q_proof_", 0) == 0 && st_.active_field.size() == 9) {
        int i = st_.active_field[8] - '0';
        if (i >= 0 && i < 5) return &st_.audit_draft.q_proof[i];
    }
    return nullptr;
}

bool MandateBoardView::on_key_down(WPARAM vk, bool /*ctrl*/) {
    if (vk == VK_ESCAPE && !st_.active_field.empty()) { st_.active_field.clear(); st_.ime_comp.clear(); return true; }
    std::wstring* f = active_field_ptr();
    if (!f) return false;
    if (vk == VK_BACK && !f->empty()) { f->pop_back(); return true; }
    return false;
}

bool MandateBoardView::on_char(wchar_t ch) {
    std::wstring* f = active_field_ptr();
    if (!f || ch < 32) return false;
    if (f->size() < 240) f->push_back(ch);
    return true;
}

void MandateBoardView::on_ime(const std::wstring& comp, bool finalized) {
    std::wstring* f = active_field_ptr();
    if (!f) return;
    if (finalized) { st_.ime_comp.clear(); if (f->size() + comp.size() <= 240) *f += comp; }
    else { st_.ime_comp = comp; }
}

} // namespace shuji::mandate_ui
