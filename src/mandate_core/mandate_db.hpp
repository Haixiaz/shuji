#pragma once
// Cleanroom SQLite WAL Orbital Task Ledger Database Interface (<= 75L, UTF-8 LF)
#include "mandate_types.hpp"
#include <string>

namespace shuji::mandate {

std::string resolve_mandate_db_path(const std::string& cli_override = "");
std::wstring resolve_mandate_sync_event_name();
void signal_mandate_ledger_changed();

class MandateDb {
public:
    explicit MandateDb(std::string db_path = "");

    const std::string& path() const { return db_path_; }
    bool ensure_schema_and_migrate();
    bool read_sync_clock(int64_t& out_rev, int64_t& out_dver, int64_t& out_ms, std::string& out_writer) const;
    bool load_snapshot(MandateSnapshot& out, const std::string& active_id = "") const;

    bool submit_five_question_audit(
        const std::string& mandate_id,
        const bool q_pass[5],
        const std::string q_proof[5],
        const std::string& author_seat,
        const std::string& verifier_seat,
        std::string& out_audit_id,
        std::string& out_err);

    bool submit_lead_signoff(
        const std::string& mandate_id,
        const std::string& decision_code,
        const std::string& signer_seat,
        std::string& out_err);

    bool kickback_task(
        const std::string& mandate_id,
        const std::string& reason,
        const std::string& by_actor,
        std::string& out_err);

    bool submit_feedback(
        const std::string& mandate_id,
        const std::string& profile_id,
        const std::string& reporter_seat,
        const std::string& kind,
        const std::string& detail,
        const std::string& proposed_change,
        std::string& out_err);

    bool compile_scoped_card(const std::string& mandate_id, std::string& out_markdown) const;

private:
    std::string db_path_;
};

} // namespace shuji::mandate
