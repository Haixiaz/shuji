#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"
#include "workspace_filter.hpp"
#include "gatekeeper.hpp"
#include <mutex>
#include <regex>

namespace shuji {

using namespace lb_detail;

namespace {

// Accurate seat resolution: explicit seat_id -> bound session UUID -> specific 2D/3D subdirs before parent dir!
std::string resolve_task_seat(const Json& task_obj, const std::vector<Json>& bound_seats) {
    std::string explicit_seat = task_obj.get_str("seat_id", task_obj.get_str("assigneeSeat"));
    if (!explicit_seat.empty()) return explicit_seat;

    std::string linked_cid = task_obj.get_str("linkedConversationId",
                             task_obj.get_str("assigneeConversationId", task_obj.get_str("targetSessionId")));
    if (!linked_cid.empty()) {
        for (const auto& s : bound_seats) {
            std::string sid = s.get_str("id");
            std::string prim = s.get_str("primary_session_id");
            std::string cur = s.get_str("session_id");
            std::string wrk = s.get_str("active_worker_session_id");
            if ((!prim.empty() && (prim == linked_cid || prim.rfind(linked_cid, 0) == 0)) ||
                (!cur.empty() && (cur == linked_cid || cur.rfind(linked_cid, 0) == 0)) ||
                (!wrk.empty() && (wrk == linked_cid || wrk.rfind(linked_cid, 0) == 0))) {
                return sid;
            }
        }
    }

    std::string title_lo = to_lower_ascii(task_obj.get_str("title") + " " + task_obj.get_str("workspace"));
    if (title_lo.find("shuji") != std::string::npos || title_lo.find("枢机") != std::string::npos ||
        title_lo.find("plugin") != std::string::npos || title_lo.find("installer") != std::string::npos) return "maint";
    if (title_lo.find("3d") != std::string::npos || title_lo.find("ktx2") != std::string::npos ||
        title_lo.find("blender") != std::string::npos || title_lo.find("glb") != std::string::npos) return "art3d";
    if (title_lo.find("2d") != std::string::npos || title_lo.find("concept") != std::string::npos ||
        title_lo.find("wic") != std::string::npos) return "art2d";
    if (title_lo.find("media") != std::string::npos || title_lo.find("24fps") != std::string::npos ||
        title_lo.find("lufs") != std::string::npos || title_lo.find("分镜") != std::string::npos) return "media";
    if (title_lo.find("shader") != std::string::npos || title_lo.find("hlsl") != std::string::npos ||
        title_lo.find("frontend") != std::string::npos) return "frontend";
    if (title_lo.find("core") != std::string::npos || title_lo.find("engine") != std::string::npos ||
        title_lo.find("state") != std::string::npos) return "core";
    return "pm";
}

Json extract_real_task_deps(const Json& t, const std::set<std::string>& known_ids) {
    Json deps = Json::array();
    std::set<std::string> seen;
    std::string self_id = t.get_str("id");
    auto add_dep = [&](const std::string& d) {
        if (!d.empty() && d != self_id && !seen.count(d) && (known_ids.empty() || known_ids.count(d))) {
            seen.insert(d);
            deps.push_back(d);
        }
    };
    for (const char* k : { "deps", "dependsOn", "blockedBy" }) {
        const Json& arr = t.at_or_null(k);
        if (arr.is_array()) {
            for (const auto& v : arr.as_array()) if (v.is_string()) add_dep(v.as_string());
        }
    }
    std::string up = t.get_str("upstreamContext");
    if (!up.empty()) {
        static const std::regex re_tid(R"(\b(T-[0-9A-Fa-f]{4})\b)");
        auto begin = std::sregex_iterator(up.begin(), up.end(), re_tid);
        auto end = std::sregex_iterator();
        for (auto it = begin; it != end; ++it) add_dep(it->str(1));
    }
    return deps;
}

} // namespace

Json LiveBridge::read_collab_bus_snapshot(const std::vector<Json>& bound_seats) {
    if (WorkspaceIsolation::is_active() && get_env_utf8(L"SHUJI_BOARD_PATH_OVERRIDE").empty()) {
        Json e = Json::object(); e["ok"] = true; e["tasks"] = Json::array(); e["visual_deliverables"] = Json::array(); e["file_locks"] = Json::array(); return e;
    }
    Json out = Json::object();
    out["tasks"] = Json::array();
    out["visual_deliverables"] = Json::array();
    out["file_locks"] = Json::array();

    auto board_path = resolve_collab_board_path();
    auto bus_dir = board_path.parent_path();
    if (std::filesystem::exists(board_path)) {
        Json b = Json::parse_or_null(read_text_file(board_path, 8 * 1024 * 1024));
        const auto& tasks = b.at_or_null("tasks");
        if (tasks.is_array()) {
            std::set<std::string> known_ids;
            struct Row { Json obj; std::string updated; int rank; };
            std::vector<Row> active;
            for (const auto& t : tasks.as_array()) {
                std::string id = t.get_str("id");
                if (!id.empty()) known_ids.insert(id);
                std::string st = to_lower_ascii(t.get_str("status"));
                if (st == "done" || st == "archived" || st == "cancelled" || st == "completed") continue;
                int rank = (st == "in_progress") ? 0 : (st == "review" ? 1 : (st == "blocked" ? 2 : 3));
                active.push_back({ t, t.get_str("updatedAt"), rank });
            }
            std::sort(active.begin(), active.end(), [](const Row& a, const Row& b) {
                if (a.rank != b.rank) return a.rank < b.rank;
                return a.updated > b.updated;
            });

            Json arr = Json::array();
            for (const auto& r : active) {
                const auto& t = r.obj;
                std::string id = t.get_str("id");
                std::string title = t.get_str("title");
                std::string st = to_lower_ascii(t.get_str("status"));
                std::string ws = t.get_str("workspace");

                Json item = Json::object();
                item["code"] = id;
                item["seat_id"] = resolve_task_seat(t, bound_seats);
                item["label"] = utf8_truncate(title, 58);
                item["full_title"] = title;
                item["status"] = st;
                item["mode"] = (st == "in_progress") ? "live" : (st == "review" || st == "blocked" ? "warm" : "locked");
                item["worktree_path"] = ws;
                item["deps"] = extract_real_task_deps(t, known_ids);
                item["updated_at"] = r.updated;
                item["source"] = t.get_str("source", "collab-bus");
                arr.push_back(std::move(item));
            }
            out["tasks"] = std::move(arr);
        }
        if (b.at_or_null("locks").is_array()) out["file_locks"] = b.at_or_null("locks");
        else if (b.at_or_null("locks").is_object()) {
            Json lk_arr = Json::array();
            for (const auto& [k, v] : b.at_or_null("locks").as_object()) {
                Json lk = v.is_object() ? v : Json::object();
                lk["path"] = k;
                lk_arr.push_back(std::move(lk));
            }
            out["file_locks"] = std::move(lk_arr);
        }
    }

    auto vg_path = bus_dir / L"visual-and-groups.json";
    if (std::filesystem::exists(vg_path)) {
        Json vg = Json::parse_or_null(read_text_file(vg_path, 4 * 1024 * 1024));
        const Json& vds = vg.contains("visualDeliverables") ? vg.at_or_null("visualDeliverables") : vg.at_or_null("deliverables");
        if (vds.is_array()) {
            out["visual_deliverables"] = vds;
        }
    }
    return out;
}

Json LiveBridge::read_collab_bus_tasks(int max_tasks, const std::vector<Json>& bound_seats) {
    Json all = read_collab_bus_snapshot(bound_seats).at_or_null("tasks");
    if (!all.is_array() || max_tasks <= 0 || static_cast<int>(all.as_array().size()) <= max_tasks) return all;
    Json trimmed = Json::array();
    for (int i = 0; i < max_tasks; ++i) trimmed.push_back(all.as_array()[i]);
    return trimmed;
}

Json LiveBridge::read_ctx_vault_folds() {
    if (WorkspaceIsolation::is_active()) return Json::array();
    static std::mutex mu;
    static int64_t last_ms = 0;
    static Json cached = Json::array();
    int64_t now = now_epoch_ms();
    {
        std::lock_guard<std::mutex> lk(mu);
        if (last_ms > 0 && (now - last_ms) < 30000LL) return cached;
    }

    Json arr = Json::array();
    auto vdir = resolve_dsh_root() / L".cache" / L"context-vault";
    if (!std::filesystem::exists(vdir)) return arr;

    std::error_code ec;
    for (const auto& ent : std::filesystem::directory_iterator(vdir, ec)) {
        if (ent.path().extension() != L".json") continue;
        Json j = Json::parse_or_null(read_text_file(ent.path(), 512 * 1024));
        if (!j.is_object()) continue;
        std::string full_cid = j.get_str("conversationId", wide_to_utf8(ent.path().stem().wstring()));
        const auto& folds = j.at_or_null("folds");
        if (folds.is_array()) {
            for (const auto& f : folds.as_array()) {
                Json row = Json::object();
                row["full_cid"] = full_cid;
                row["cid"] = full_cid.substr(0, std::min<size_t>(full_cid.size(), 8));
                row["id"] = f.get_str("id");
                row["title"] = utf8_truncate(sanitize_one_line(f.get_str("title")), 64);
                row["step_range"] = f.get_str("stepRange");
                row["summary"] = utf8_truncate(sanitize_one_line(f.get_str("summary")), 140);
                row["updated_at"] = f.get_str("updatedAt", j.get_str("updatedAt"));
                arr.push_back(std::move(row));
            }
        }
    }
    std::lock_guard<std::mutex> lk(mu);
    cached = arr;
    last_ms = now;
    return arr;
}

Json LiveBridge::read_timeline_review_cues() {
    if (WorkspaceIsolation::is_active()) { Json e = Json::object(); e["ok"] = true; e["cues"] = Json::array(); return e; }
    static std::mutex mu;
    static int64_t last_ms = 0;
    static Json cached;
    int64_t now = now_epoch_ms();
    {
        std::lock_guard<std::mutex> lk(mu);
        if (last_ms > 0 && (now - last_ms) < 60000LL && cached.is_object()) return cached;
    }
    auto arch_root = resolve_dsh_root() / L"workspaces" / L"media-reviews";
    std::filesystem::path newest_md;
    std::filesystem::file_time_type newest_mt{};
    bool found_md = false;
    std::error_code ec;
    if (std::filesystem::exists(arch_root, ec)) {
        for (auto it = std::filesystem::recursive_directory_iterator(arch_root, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            if (it.depth() > 3 || !it->is_regular_file(ec)) continue;
            std::string fn = wide_to_utf8(it->path().filename().wstring());
            if (fn.find("审片") != std::string::npos && it->path().extension() == L".md") {
                auto mt = it->last_write_time(ec);
                if (!found_md || mt > newest_mt) { found_md = true; newest_mt = mt; newest_md = it->path(); }
            }
        }
    }

    Json cues = Json::array();
    auto push_cue = [&](double t, const std::string& txt, const std::string& tag) {
        Json c = Json::object();
        c["t"] = t; c["text"] = txt; c["tag"] = tag;
        cues.push_back(std::move(c));
    };

    if (found_md) {
        std::string md_txt = read_text_file(newest_md, 131072);
        std::istringstream iss(md_txt);
        std::string ln;
        static const std::regex re_ts(R"(([0-9]+\.[0-9]{1,2})\s*s\b)");
        while (std::getline(iss, ln) && cues.as_array().size() < 10) {
            std::smatch m;
            if (std::regex_search(ln, m, re_ts)) {
                double t = std::stod(m.str(1));
                std::string clean = utf8_truncate(sanitize_one_line(ln), 64);
                push_cue(t, clean, m.str(1) + "s");
            }
        }
    }
    if (cues.as_array().empty()) {
        push_cue(0.00, "开场首帧核验（零底部伪字幕 · 构图基线）", "0.00s");
        push_cue(0.76, "首句台词口型起音帧对齐", "0.76s");
        push_cue(3.83, "中段停顿与环境音闪避切点", "3.83s");
        push_cue(7.33, "切点 A 止点（微怔注视收镜）", "切点A 7.33s");
        push_cue(7.83, "切点 B 止点（完整尾韵收镜）", "切点B 7.83s");
    }

    Json out = Json::object();
    out["source_exists"] = found_md;
    out["source_path"] = found_md ? wide_to_utf8(newest_md.wstring()) : "";
    out["cues"] = std::move(cues);
    {
        std::lock_guard<std::mutex> lk(mu);
        cached = out;
        last_ms = now;
    }
    return out;
}

// Multi-root recursive dynamic asset scanner
Json LiveBridge::list_workspace_media(int max_items) {
    static std::mutex mu;
    static int64_t last_ms = 0;
    static int last_max = 0;
    static Json cached = Json::array();
    int64_t now = now_epoch_ms();
    {
        std::lock_guard<std::mutex> lk(mu);
        if (last_ms > 0 && (now - last_ms) < 45000LL && last_max >= max_items) {
            if (static_cast<int>(cached.as_array().size()) <= max_items) return cached;
            Json trimmed = Json::array();
            for (int i = 0; i < max_items; ++i) trimmed.push_back(cached.as_array()[i]);
            return trimmed;
        }
    }

    Json arr = Json::array();
    struct ScanRoot { std::wstring dir; std::string tag; int max_depth; };
    std::vector<ScanRoot> roots;
    if (WorkspaceIsolation::is_active()) {
        roots.push_back({ utf8_to_wide(WorkspaceIsolation::workspace_dir()), WorkspaceIsolation::workspace_basename(), 4 });
    } else {
        roots = {
            { (resolve_dsh_root() / L"workspaces").wstring(), "工作区资产", 3 },
            { (resolve_dsh_root() / L"media").wstring(), "制片归档", 3 }
        };
    }

    struct Entry {
        std::filesystem::path p;
        std::string tag;
        bool is_video;
        std::filesystem::file_time_type mt;
        uint64_t bytes;
    };
    std::vector<Entry> found;
    std::set<std::wstring> seen_paths;
    std::error_code ec;

    for (const auto& rt : roots) {
        if (!std::filesystem::exists(rt.dir, ec)) continue;
        for (auto it = std::filesystem::recursive_directory_iterator(rt.dir, std::filesystem::directory_options::skip_permission_denied, ec);
             it != std::filesystem::recursive_directory_iterator(); ++it) {
            if (it.depth() > rt.max_depth) { it.disable_recursion_pending(); continue; }
            std::wstring fn = it->path().filename().wstring();
            if (!fn.empty() && (fn[0] == L'.' || fn == L"node_modules" || fn == L"venv" || fn == L"__pycache__")) {
                if (it->is_directory(ec)) it.disable_recursion_pending();
                continue;
            }
            if (!it->is_regular_file(ec)) continue;
            std::string ext = to_lower_ascii(wide_to_utf8(it->path().extension().wstring()));
            if (ext != ".mp4" && ext != ".png" && ext != ".jpg" && ext != ".jpeg") continue;
            uint64_t fsz = it->file_size(ec);
            if (fsz < 2048) continue;
            std::wstring full_w = it->path().wstring();
            if (seen_paths.count(full_w)) continue;
            seen_paths.insert(full_w);
            found.push_back({ it->path(), rt.tag, ext == ".mp4", it->last_write_time(ec), fsz });
        }
    }

    std::sort(found.begin(), found.end(), [](const Entry& a, const Entry& b) { return a.mt > b.mt; });

    int cnt = 0;
    for (const auto& e : found) {
        if (cnt >= max_items) break;
        Json m = Json::object();
        m["path"] = wide_to_utf8(e.p.wstring());
        m["name"] = wide_to_utf8(e.p.filename().wstring());
        m["tag"] = e.tag;
        m["kind"] = e.is_video ? "video" : "image";
        m["bytes"] = static_cast<int64_t>(e.bytes);
        arr.push_back(std::move(m));
        ++cnt;
    }
    {
        std::lock_guard<std::mutex> lk(mu);
        cached = arr;
        last_max = max_items;
        last_ms = now;
    }
    return arr;
}

} // namespace shuji
