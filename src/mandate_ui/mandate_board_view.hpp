#pragma once
// Lightweight Cleanroom Orbital Ledger View Controller for shuji-studio (<= 65L, UTF-8 LF)
#include "../mandate_core/mandate_sync_bus.hpp"
#include "mandate_ui_types.hpp"
#include <string>

namespace shuji::mandate_ui {

class MandateBoardView {
public:
    void init(mandate::MandateSyncBus* bus);
    void apply_snapshot(const mandate::MandateSnapshot& snap);
    void select_task(const std::string& mandate_id);
    void set_partition(mandate::MandatePartition p);
    void set_only_archived(bool archived);
    void show_toast(const std::string& msg);
    bool has_active_field() const { return !st_.active_field.empty(); }

    void dispatch_ui_hit(const UiHit& h);
    void dispatch_viz_click(const mandate::MandateVizHitRect& vr);
    bool on_key_down(WPARAM vk, bool ctrl);
    bool on_char(wchar_t ch);
    void on_ime(const std::wstring& comp, bool finalized);

    const MandateUiState& ui_state() const { return st_; }
    MandateUiState& ui_state_mut() { return st_; }
    const mandate::MandateSnapshot& snapshot() const { return snap_; }

private:
    std::wstring* active_field_ptr();
    void sync_audit_draft_from_snapshot(const mandate::MandateTask* task);
    void copy_to_clipboard(const std::string& text);

    MandateUiState st_;
    mandate::MandateSyncBus* bus_ = nullptr;
    mandate::MandateSnapshot snap_;
};

} // namespace shuji::mandate_ui
