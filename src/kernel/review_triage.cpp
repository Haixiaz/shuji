#include <winsock2.h>
#include <windows.h>
#include "review_triage.hpp"
#include "workspace_filter.hpp"
#include "board_lock.hpp"
#include "db.hpp"
#include "lb_internal.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cstdio>
#include <regex>
#include <set>

namespace shuji {

namespace {

std::string format_relative_age(int64_t updated_ms, int64_t now_ms) {
    if (updated_ms <= 0 || updated_ms > now_ms + 60000) return "实时";
    int64_t diff_min = std::max<int64_t>(0, (now_ms - updated_ms) / 60000LL);
    if (diff_min < 2) return "刚刚";
    if (diff_min < 60) return std::to_string(diff_min) + " 分钟前";
    int64_t diff_hr = diff_min / 60;
    if (diff_hr < 24) return std::to_string(diff_hr) + " 小时前";
    int64_t diff_day = diff_hr / 24;
    return std::to_string(diff_day) + " 天前";
}

std::set<std::string> extract_asset_anchors(const std::string& title) {
    static const std::regex re_anchor(R"((AST-[0-9A-Fa-f]{4}|VD-[0-9A-Fa-f]{4}|MOD-[0-9]{3}|STAGE-[0-9]{2}))", std::regex::icase);
    std::set<std::string> out;
    for (auto it = std::sregex_iterator(title.begin(), title.end(), re_anchor); it != std::sregex_iterator(); ++it) {
        out.insert(to_lower_ascii(it->str(1)));
    }
    return out;
}

} // namespace

void ReviewTriageManager::init(const std::filesystem::path& state_dir) {
    std::lock_guard<std::mutex> lk(mu_);
    state_dir_ = state_dir;
    std::error_code ec;
    std::filesystem::create_directories(state_dir_, ec);
    load_locked();
}

void ReviewTriageManager::load_locked() {
    entries_.clear();
    std::error_code ec;
    if (!std::filesystem::exists(store_path(), ec)) return;
    Json j = Json::parse_or_null(read_text_file(store_path(), 512 * 1024));
    if (!j.is_object() || !j.at_or_null("entries").is_object()) return;
    for (const auto& [code, obj] : j.at_or_null("entries").as_object()) {
        if (!obj.is_object()) continue;
        TaskTriageEntry e;
        e.viewed_ms = obj.get_int("viewed_ms", 0);
        e.folded_viewed = obj.get_bool("folded_viewed", false);
        e.seen_updated_at = obj.get_str("seen_updated_at");
        e.last_note = obj.get_str("last_note");
        entries_[code] = std::move(e);
    }
}

void ReviewTriageManager::save_locked() const {
    if (state_dir_.empty()) return;
    Json root = Json::object();
    Json ent = Json::object();
    for (const auto& [code, e] : entries_) {
        Json o = Json::object();
        o["viewed_ms"] = e.viewed_ms;
        o["folded_viewed"] = e.folded_viewed;
        o["seen_updated_at"] = e.seen_updated_at;
        o["last_note"] = e.last_note;
        ent[code] = std::move(o);
    }
    root["entries"] = std::move(ent);
    write_text_file(store_path(), root.dump() + "\n");
}

bool ReviewTriageManager::update_collab_board_status(const std::string& code, const std::string& new_status) {
    auto board_path = resolve_collab_board_path();
    std::error_code ec;
    if (!std::filesystem::exists(board_path, ec)) return false;
    BoardFileLock flk(board_path);
    Json board = Json::parse_or_null(read_text_file(board_path, 8 * 1024 * 1024));
    if (!board.is_object() || !board.at_or_null("tasks").is_array()) return false;
    bool hit = false;
    std::string iso = now_iso8601();
    for (auto& t : board["tasks"].as_array()) {
        if (t.get_str("id") == code) {
            t["status"] = new_status;
            t["updatedAt"] = iso;
            hit = true;
            break;
        }
    }
    if (hit) {
        board["revision"] = board.get_int("revision", 0) + 1;
        write_text_file(board_path, board.dump() + "\n");
    }
    return hit;
}

Json ReviewTriageManager::enrich_dag_and_reviews(const Json& raw_dag, const Json& seats_arr, int64_t now_ms) const {
    if (!raw_dag.is_array()) return Json::array();
    std::unordered_map<std::string, Json> seat_by_id;
    if (seats_arr.is_array()) {
        for (const auto& s : seats_arr.as_array()) seat_by_id[s.get_str("id")] = s;
    }

    // Read updatedAt timestamps from board.json so multi-day stale reviews auto-triage cleanly
    std::unordered_map<std::string, std::string> board_updated;
    std::unordered_map<std::string, std::string> board_full_title;
    auto board_path = resolve_collab_board_path();
    if (std::filesystem::exists(board_path)) {
        Json b = Json::parse_or_null(read_text_file(board_path, 8 * 1024 * 1024));
        if (b.at_or_null("tasks").is_array()) {
            for (const auto& t : b.at_or_null("tasks").as_array()) {
                std::string id = t.get_str("id");
                if (!id.empty()) {
                    board_updated[id] = t.get_str("updatedAt");
                    board_full_title[id] = t.get_str("title");
                }
            }
        }
    }

    std::unordered_map<std::string, TaskTriageEntry> snap_entries;
    {
        std::lock_guard<std::mutex> lk(mu_);
        snap_entries = entries_;
    }

    constexpr int64_t kStaleReviewWindowMs = 36LL * 3600LL * 1000LL;
    std::vector<Json> enriched;
    std::set<std::string> all_codes;
    for (const auto& d : raw_dag.as_array()) all_codes.insert(d.get_str("code"));

    for (const auto& d : raw_dag.as_array()) {
        std::string code = d.get_str("code");
        if (code.empty()) continue;
        std::string st = to_lower_ascii(d.get_str("status", "in_progress"));
        if (st == "done" || st == "archived" || st == "cancelled") continue;

        Json item = d;
        std::string upd_iso = board_updated.count(code) ? board_updated[code] : "";
        int64_t upd_ms = upd_iso.empty() ? now_ms : parse_iso8601_to_epoch_ms(upd_iso);
        if (upd_ms <= 0) upd_ms = now_ms;
        if (board_full_title.count(code) && !board_full_title[code].empty()) {
            item["full_title"] = board_full_title[code];
        }

        std::string sid = d.get_str("seat_id", "pm");
        if (seat_by_id.count(sid)) {
            item["seat_name"] = seat_by_id[sid].get_str("name", sid);
            item["platform"] = seat_by_id[sid].get_str("platform", "AGY");
        } else {
            item["seat_name"] = sid;
            item["platform"] = "AGY";
        }

        bool is_viewed = false;
        bool is_folded = false;
        std::string last_note;
        auto eit = snap_entries.find(code);
        if (eit != snap_entries.end()) {
            const auto& te = eit->second;
            last_note = te.last_note;
            bool newer_push = (!upd_iso.empty() && !te.seen_updated_at.empty() && upd_iso > te.seen_updated_at);
            if (!newer_push) {
                is_viewed = (te.viewed_ms > 0);
                is_folded = te.folded_viewed;
            }
        }

        bool auto_aged = (st == "review") && ((now_ms - upd_ms) > kStaleReviewWindowMs);
        std::string bucket = "active";
        if (st == "review" && (is_folded || auto_aged)) {
            bucket = "viewed";
        }

        item["triage_bucket"] = bucket; // "active" (在途与新审) | "viewed" (已阅暂挂)
        item["is_viewed"] = is_viewed || auto_aged;
        item["is_stale_backlog"] = auto_aged;
        item["updated_ms_epoch"] = upd_ms;
        item["updated_iso"] = upd_iso;
        item["age_label"] = format_relative_age(upd_ms, now_ms);
        if (!last_note.empty()) item["director_note"] = last_note;
        enriched.push_back(std::move(item));
    }

    // Causal Cross-Reference Inference (stored in separate `causal_links` field so authoritative `deps` stays 100% exact):
    // 1) Explicit T-XXXX mentions in title/full_title
    // 2) Upstream 2D (art2d) -> 3D asset (art3d) -> Runtime integration (in_progress) pipeline links among non-stale tasks
    static const std::regex re_tid(R"(\b(T-[0-9A-Fa-f]{4})\b)");
    for (size_t i = 0; i < enriched.size(); ++i) {
        Json raw_deps = enriched[i].at_or_null("deps").is_array() ? enriched[i].at_or_null("deps") : Json::array();
        std::set<std::string> has_link;
        for (const auto& v : raw_deps.as_array()) if (v.is_string()) has_link.insert(v.as_string());

        Json causal = Json::array();
        std::string self_code = enriched[i].get_str("code");
        std::string title = enriched[i].get_str("full_title", enriched[i].get_str("label"));
        for (auto it = std::sregex_iterator(title.begin(), title.end(), re_tid); it != std::sregex_iterator(); ++it) {
            std::string ref = it->str(1);
            if (ref != self_code && all_codes.count(ref) && !has_link.count(ref)) {
                has_link.insert(ref);
                causal.push_back(ref);
            }
        }

        if (!enriched[i].get_bool("is_stale_backlog", false)) {
            std::string self_seat = enriched[i].get_str("seat_id");
            std::string self_st = enriched[i].get_str("status");
            auto self_anchors = extract_asset_anchors(title);
            for (size_t j = 0; j < enriched.size(); ++j) {
                if (i == j || enriched[j].get_bool("is_stale_backlog", false)) continue;
                std::string other_code = enriched[j].get_str("code");
                std::string other_seat = enriched[j].get_str("seat_id");
                std::string other_title = enriched[j].get_str("full_title", enriched[j].get_str("label"));
                auto other_anchors = extract_asset_anchors(other_title);
                bool share_anchor = false;
                for (const auto& a : self_anchors) {
                    if (other_anchors.count(a)) { share_anchor = true; break; }
                }
                if (share_anchor && other_seat == "art2d" && self_seat == "art3d") {
                    if (!has_link.count(other_code)) { has_link.insert(other_code); causal.push_back(other_code); }
                } else if (self_st == "in_progress" && self_seat == "art3d" && other_seat == "art3d" &&
                           enriched[j].get_str("status") == "review") {
                    if (!has_link.count(other_code)) { has_link.insert(other_code); causal.push_back(other_code); }
                }
            }
        }
        enriched[i]["deps"] = std::move(raw_deps);
        enriched[i]["causal_links"] = std::move(causal);
    }

    std::stable_sort(enriched.begin(), enriched.end(), [](const Json& a, const Json& b) {
        int ba = (a.get_str("triage_bucket") == "active") ? 0 : 1;
        int bb = (b.get_str("triage_bucket") == "active") ? 0 : 1;
        if (ba != bb) return ba < bb;
        int sa = (a.get_str("status") == "in_progress") ? 0 : 1;
        int sb = (b.get_str("status") == "in_progress") ? 0 : 1;
        if (sa != sb) return sa < sb;
        return a.get_int("updated_ms_epoch", 0) > b.get_int("updated_ms_epoch", 0);
    });

    Json out = Json::array();
    for (auto& e : enriched) out.push_back(std::move(e));
    return out;
}

Json ReviewTriageManager::read_recent_resolved_tasks(const std::vector<Json>& bound_seats, int limit) const {
    if (WorkspaceIsolation::is_active() && get_env_utf8(L"SHUJI_BOARD_PATH_OVERRIDE").empty()) return Json::array();
    Json arr = Json::array();
    auto board_path = resolve_collab_board_path();
    if (!std::filesystem::exists(board_path)) return arr;
    Json b = Json::parse_or_null(read_text_file(board_path, 8 * 1024 * 1024));
    if (!b.at_or_null("tasks").is_array()) return arr;

    struct Row { Json obj; std::string upd; };
    std::vector<Row> done_rows;
    for (const auto& t : b.at_or_null("tasks").as_array()) {
        std::string st = to_lower_ascii(t.get_str("status"));
        if (st == "done" || st == "archived") {
            done_rows.push_back({ t, t.get_str("updatedAt") });
        }
    }
    std::sort(done_rows.begin(), done_rows.end(), [](const Row& a, const Row& b) { return a.upd > b.upd; });

    int64_t now = now_epoch_ms();
    for (int i = 0; i < static_cast<int>(done_rows.size()) && i < limit; ++i) {
        const auto& t = done_rows[static_cast<size_t>(i)].obj;
        Json o = Json::object();
        o["code"] = t.get_str("id");
        o["title"] = t.get_str("title");
        o["status"] = to_lower_ascii(t.get_str("status"));
        int64_t ums = parse_iso8601_to_epoch_ms(done_rows[static_cast<size_t>(i)].upd);
        o["age_label"] = format_relative_age(ums, now);
        std::string seat_name = "已完成归档";
        std::string plat = "AGY";
        std::string lcid = t.get_str("linkedConversationId");
        for (const auto& s : bound_seats) {
            std::string p = s.get_str("primary_session_id", s.get_str("session_id"));
            if (!lcid.empty() && !p.empty() && p.rfind(lcid.substr(0, 8), 0) == 0) {
                seat_name = s.get_str("name");
                plat = s.get_str("platform", "AGY");
                break;
            }
        }
        o["seat_name"] = seat_name;
        o["platform"] = plat;
        arr.push_back(std::move(o));
    }
    return arr;
}

Json ReviewTriageManager::execute_triage_action(ShujiDb& db, const Json& params) {
    std::string code = params.get_str("code");
    std::string act = params.get_str("action");
    std::string note = params.get_str("note");
    std::string upd_iso = params.get_str("updated_iso");
    int64_t now = now_epoch_ms();

    Json res = Json::object();
    res["ok"] = true;
    res["code"] = code;
    res["action"] = act;

    if (act == "batch_archive_stale") {
        auto board_path = resolve_collab_board_path();
        int archived = 0;
        if (std::filesystem::exists(board_path)) {
            BoardFileLock flk(board_path);
            Json board = Json::parse_or_null(read_text_file(board_path, 8 * 1024 * 1024));
            if (board.is_object() && board.at_or_null("tasks").is_array()) {
                std::lock_guard<std::mutex> lk(mu_);
                std::string iso = now_iso8601();
                for (auto& t : board["tasks"].as_array()) {
                    if (to_lower_ascii(t.get_str("status")) != "review") continue;
                    std::string id = t.get_str("id");
                    int64_t ums = parse_iso8601_to_epoch_ms(t.get_str("updatedAt"));
                    bool is_old = (ums > 0 && (now - ums) > 36LL * 3600LL * 1000LL);
                    bool is_folded = (entries_.count(id) && entries_[id].folded_viewed);
                    if (is_old || is_folded) {
                        t["status"] = "archived";
                        t["updatedAt"] = iso;
                        ++archived;
                    }
                }
                if (archived > 0) {
                    board["revision"] = board.get_int("revision", 0) + 1;
                    write_text_file(board_path, board.dump() + "\n");
                }
            }
        }
        res["archived_count"] = archived;
        return res;
    }

    if (code.empty()) {
        res["ok"] = false;
        res["error"] = "missing task code";
        return res;
    }

    {
        std::lock_guard<std::mutex> lk(mu_);
        auto& e = entries_[code];
        if (act == "mark_viewed") {
            e.viewed_ms = now;
            if (!upd_iso.empty()) e.seen_updated_at = upd_iso;
        } else if (act == "fold_viewed") {
            e.viewed_ms = now;
            e.folded_viewed = true;
            if (!upd_iso.empty()) e.seen_updated_at = upd_iso;
            if (!note.empty()) e.last_note = note;
        } else if (act == "reopen_review") {
            e.folded_viewed = false;
            e.viewed_ms = 0;
        } else if (!note.empty()) {
            e.last_note = note;
        }
        save_locked();
    }

    if (act == "reopen_review") {
        update_collab_board_status(code, "review");
        Json ut = Json::object();
        ut["code"] = code;
        ut["seat_id"] = params.get_str("seat_id", "pm");
        ut["label"] = params.get_str("title", code);
        ut["status"] = "review";
        db.upsert_task(ut);
    } else if (act == "approve_done") {
        update_collab_board_status(code, "done");
        Json ut = Json::object();
        ut["code"] = code;
        ut["seat_id"] = params.get_str("seat_id", "pm");
        ut["label"] = params.get_str("title", code);
        ut["status"] = "done";
        db.upsert_task(ut);
        db.record_decision(3, code + " · 审阅通过结单",
                           now_hhmm() + (note.empty() ? " · 总监人工验收放行" : (" · " + note)), "已结单", "", "");
    } else if (act == "archive_dismiss") {
        update_collab_board_status(code, "archived");
        Json ut = Json::object();
        ut["code"] = code;
        ut["seat_id"] = params.get_str("seat_id", "pm");
        ut["label"] = params.get_str("title", code);
        ut["status"] = "archived";
        db.upsert_task(ut);
    } else if (act == "request_changes") {
        {
            std::lock_guard<std::mutex> lk(mu_);
            entries_[code].folded_viewed = false;
            entries_[code].viewed_ms = 0;
            save_locked();
        }
        update_collab_board_status(code, "in_progress");
        db.increment_rework(code);
        Json ut = Json::object();
        ut["code"] = code;
        ut["seat_id"] = params.get_str("seat_id", "pm");
        ut["label"] = params.get_str("title", code);
        ut["status"] = "in_progress";
        db.upsert_task(ut);
        res["dispatch_revision"] = true;
        res["seat_id"] = params.get_str("seat_id", "pm");
        res["revision_prompt"] = "【总监审阅退回重修 · " + code + "】\n" +
            (note.empty() ? "当前提交未达验收标准，请复核细节与门禁后重新提审。" : note);
    }
    return res;
}

uint64_t ReviewTriageManager::probe_session_transcript_bytes(const std::string& platform, const std::string& session_id) {
    if (session_id.empty()) return 0;
    std::error_code ec;
    if (platform == "AGY" || platform == "Antigravity") {
        auto tr = lb_detail::resolve_gemini_root() / L"antigravity" / L"brain"
                  / utf8_to_wide(session_id) / L".system_generated" / L"logs" / L"transcript.jsonl";
        if (std::filesystem::exists(tr, ec)) return static_cast<uint64_t>(std::filesystem::file_size(tr, ec));
    } else if (platform == "Codex") {
        auto croot = std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE"))) / L".codex" / L"sessions";
        if (std::filesystem::exists(croot, ec)) {
            std::wstring wsid = utf8_to_wide(session_id.substr(0, std::min<size_t>(session_id.size(), 12)));
            for (auto it = std::filesystem::recursive_directory_iterator(croot, std::filesystem::directory_options::skip_permission_denied, ec);
                 it != std::filesystem::recursive_directory_iterator(); ++it) {
                if (it->is_regular_file(ec) && it->path().filename().wstring().find(wsid) != std::wstring::npos) {
                    return static_cast<uint64_t>(it->file_size(ec));
                }
            }
        }
    }
    return 0;
}

} // namespace shuji
