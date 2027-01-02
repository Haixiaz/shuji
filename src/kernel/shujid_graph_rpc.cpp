// ShuJi v1.3.0 — Auxiliary RPCs (Pulse Events, Shared Contracts, Gatekeeper, Toast Test, Clipboard/Files/Vault)
#include <winsock2.h>
#include <ws2tcpip.h>
#include "shujid_kernel.hpp"
#include "board_lock.hpp"
#include "lb_internal.hpp"
#include <fstream>

namespace shuji {

Json ShujiKernel::handle_graph_util_rpc(const std::string& method, const Json& params) {
    if (method == "list_team_events") {
        ingest_external_pulse_sources(false);
        return db_.list_team_events(
            params.get_int("before_seq", 0),
            static_cast<int>(params.get_int("limit", 40)),
            params.get_str("seat_filter", params.get_str("actor_seat")),
            params.get_str("task_filter"));
    }
    if (method == "hook_sync_pull") {
        return handle_hook_sync_pull(params);
    }
    if (method == "record_team_event") {
        Json r = db_.record_team_event(
            params.get_str("event_uid"), params.get_str("actor_seat", "pm"),
            params.get_str("actor_session_id"), params.get_str("stage", "进展"),
            params.get_str("task_code"), params.get_str("room_id"),
            params.get_str("summary"), params.get_str("next_step"),
            params.at_or_null("target_mentions"), params.get_str("ws_id"));
        bump_revision();
        return r;
    }
    if (method == "register_shared_contract") {
        Json r = db_.upsert_shared_contract(
            params.get_str("ws_id"), params.get_str("module_path"),
            params.at_or_null("exported_symbols"), params.get_str("invariants_md"),
            params.get_str("owner_seat"));
        bump_revision();
        return r;
    }
    if (method == "list_shared_contracts") {
        Json out = Json::object();
        out["ok"] = true;
        out["contracts"] = db_.list_shared_contracts(params.get_str("ws_id"), static_cast<int>(params.get_int("limit", 50)));
        return out;
    }
    if (method == "gatekeeper_antireinvent") {
        std::vector<std::string> files;
        if (params.at_or_null("files").is_array()) {
            for (const auto& f : params.at_or_null("files").as_array()) if (f.is_string()) files.push_back(f.as_string());
        }
        Json contracts = params.at_or_null("shared_contracts").is_array()
            ? params.at_or_null("shared_contracts")
            : db_.list_shared_contracts(params.get_str("ws_id", params.get_str("repo_dir")), 60);
        return Gatekeeper::verify_anti_reinvention(
            params.get_str("repo_dir"), files, contracts, params.get_str("consensus_room_id"));
    }
    if (method == "trigger_blocker_toast_test") {
        std::string rid = params.get_str("room_id", "CR-toast");
        std::string title = params.get_str("title", "阻碍弹窗实测房间");
        std::string sum = params.get_str("summary", "已触发 4 轮硬熔断待总监裁决");
        push_blocker_alert(rid, title, sum);
        bump_revision();
        Json out = Json::object();
        out["ok"] = true; out["room_id"] = rid; out["title"] = title; out["summary"] = sum; out["toast_queued"] = true;
        return out;
    }
    if (method == "save_clipboard_image") {
        std::string b64 = params.get_str("base64");
        std::string name = params.get_str("name", "clipboard.png");
        std::vector<uint8_t> bytes;
        if (!base64_decode(b64, bytes) || bytes.empty() || bytes.size() > 16u * 1024u * 1024u) {
            Json e = Json::object(); e["ok"] = false; e["error"] = "INVALID_BASE64"; return e;
        }
        std::string ov = get_env_utf8(L"SHUJI_UPLOADS_DIR_OVERRIDE");
        std::filesystem::path up_root = !ov.empty() ? std::filesystem::path(utf8_to_wide(ov)) : (resolve_dsh_root() / L".collab-uploads");
        std::filesystem::path dst_dir = up_root / utf8_to_wide(now_iso8601().substr(0, 10));
        std::error_code ec;
        std::filesystem::create_directories(dst_dir, ec);
        std::string fname = "clip_" + std::to_string(now_epoch_ms()) + "_" + generate_uuid_v4().substr(0, 6) + ".png";
        std::filesystem::path dst = dst_dir / utf8_to_wide(fname);
        auto pg = GuardHook::check_path(wide_to_utf8(dst.wstring()));
        if (!pg.allowed) { Json e = pg.to_json(); e["ok"] = false; return e; }
        std::ofstream ofs(dst, std::ios::binary | std::ios::trunc);
        ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        Json out = Json::object();
        out["ok"] = ofs.good(); out["path"] = wide_to_utf8(dst.wstring()); out["name"] = name; out["bytes"] = static_cast<int64_t>(bytes.size());
        return out;
    }
    if (method == "list_workspace_files") {
        std::string dir = WorkspaceIsolation::resolve_target_path(params.get_str("dir"));
        if (dir.empty()) dir = db_.get_seat_info(params.get_str("seat_id", "maint")).get_str("repo_path");
        Json files = Json::array();
        std::error_code ec;
        std::filesystem::path root(utf8_to_wide(dir));
        if (!dir.empty() && GuardHook::check_path(dir).allowed && std::filesystem::exists(root, ec)) {
            for (auto it = std::filesystem::recursive_directory_iterator(root, std::filesystem::directory_options::skip_permission_denied, ec);
                 it != std::filesystem::recursive_directory_iterator() && files.as_array().size() < 40; ++it) {
                std::string fn = wide_to_utf8(it->path().filename().wstring());
                if (it->is_directory(ec)) {
                    if (fn == ".git" || fn == "node_modules" || fn == ".cache" || fn == "dist" || fn == "build" || fn == "bin") {
                        it.disable_recursion_pending();
                    }
                    continue;
                }
                if (it.depth() > 3 || !it->is_regular_file(ec)) continue;
                files.push_back(wide_to_utf8(std::filesystem::relative(it->path(), root, ec).wstring()));
            }
        }
        Json out = Json::object(); out["ok"] = true; out["files"] = std::move(files);
        return out;
    }
    if (method == "save_vault_anchor") {
        std::string title = lb_detail::trim_ws(params.get_str("title", "枢机对话记忆锚点"));
        std::string summary = lb_detail::trim_ws(params.get_str("summary"));
        std::string cid = params.get_str("session_id", params.get_str("thread_id", "shuji"));
        if (summary.empty()) { Json e = Json::object(); e["ok"] = false; e["error"] = "EMPTY_SUMMARY"; return e; }
        std::string ov = get_env_utf8(L"SHUJI_VAULT_PATH_OVERRIDE");
        std::filesystem::path vp = !ov.empty() ? std::filesystem::path(utf8_to_wide(ov))
            : (resolve_collab_board_path().parent_path() / L"ctx-vault.json");
        BoardFileLock lk(vp);
        Json root = std::filesystem::exists(vp) ? Json::parse_or_null(read_text_file(vp, 4 * 1024 * 1024)) : Json::object();
        if (!root.is_object()) root = Json::object();
        if (!root["folds"].is_array()) root["folds"] = Json::array();
        Json f = Json::object();
        f["id"] = "VAULT-" + generate_uuid_v4().substr(0, 8);
        f["conversationId"] = cid;
        f["title"] = title;
        f["summary"] = summary;
        f["createdAt"] = now_iso8601();
        root["folds"].push_back(f);
        write_text_file(vp, root.dump() + "\n");
        bump_revision();
        Json out = Json::object(); out["ok"] = true; out["anchor"] = std::move(f);
        return out;
    }
    return Json(nullptr);
}

} // namespace shuji
