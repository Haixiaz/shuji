#include <winsock2.h>
#include <windows.h>
#include <tlhelp32.h>
#include "shujid_kernel.hpp"
#include "board_lock.hpp"
#include "lb_internal.hpp"
#include <algorithm>
#include <fstream>

namespace shuji {

namespace {

bool is_legal_group_room(const std::string& room_id) {
    return room_id == "director_room" || room_id == "maint_room" ||
           room_id == "art_2d" || room_id == "model_3d";
}

void trim_array_tail_rpc(Json& arr, size_t max_len) {
    if (!arr.is_array() || arr.as_array().size() <= max_len) return;
    Json next = Json::array();
    size_t start = arr.as_array().size() - max_len;
    for (size_t i = start; i < arr.as_array().size(); ++i) next.push_back(arr.as_array()[i]);
    arr = std::move(next);
}

bool save_group_chat_image_attachment(
    const std::string& raw_name, const std::string& data_url,
    Json& out_att, std::string& out_err)
{
    if (data_url.empty()) return false;
    std::string mime = "image/jpeg";
    std::string b64 = data_url;
    if (data_url.rfind("data:", 0) == 0) {
        size_t comma = data_url.find(',');
        if (comma == std::string::npos) { out_err = "INVALID_DATA_URL"; return false; }
        std::string meta = to_lower_ascii(data_url.substr(5, comma - 5));
        size_t semi = meta.find(';');
        if (semi != std::string::npos && semi > 0) mime = meta.substr(0, semi);
        b64 = data_url.substr(comma + 1);
    }
    std::vector<uint8_t> bytes;
    if (!base64_decode(b64, bytes) || bytes.empty() || bytes.size() > 16u * 1024u * 1024u) {
        out_err = "INVALID_IMAGE_BASE64";
        return false;
    }
    std::string ext = ".jpg";
    if (mime == "image/png") ext = ".png";
    else if (mime == "image/webp") ext = ".webp";
    else if (mime == "image/gif") ext = ".gif";

    std::string base_name;
    for (unsigned char c : raw_name) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.') {
            base_name.push_back(static_cast<char>(c));
        }
    }
    while (!base_name.empty() && base_name.front() == '.') base_name.erase(base_name.begin());
    if (base_name.empty()) base_name = "mobile_upload" + ext;
    if (base_name.size() > 64) base_name = base_name.substr(base_name.size() - 64);
    if (base_name.find('.') == std::string::npos) base_name += ext;

    std::string safe_fname = "grp_" + std::to_string(now_epoch_ms()) + "_" + generate_uuid_v4().substr(0, 6) + "_" + base_name;
    std::string ov = get_env_utf8(L"SHUJI_UPLOADS_DIR_OVERRIDE");
    std::filesystem::path up_root = !ov.empty()
        ? std::filesystem::path(utf8_to_wide(ov))
        : (resolve_dsh_root() / L".collab-uploads");
    std::filesystem::path dst_dir = up_root / utf8_to_wide(now_iso8601().substr(0, 10));
    std::error_code ec;
    std::filesystem::create_directories(dst_dir, ec);
    std::filesystem::path dst = dst_dir / utf8_to_wide(safe_fname);
    auto gv = GuardHook::check_path(wide_to_utf8(dst.wstring()));
    if (!gv.allowed) { out_err = gv.rule_id; return false; }
    {
        std::ofstream ofs(dst, std::ios::binary | std::ios::trunc);
        if (!ofs) { out_err = "UPLOAD_WRITE_FAILED"; return false; }
        ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!ofs.good()) { out_err = "UPLOAD_WRITE_FAILED"; return false; }
    }
    out_att = Json::object();
    out_att["name"] = base_name;
    out_att["path"] = wide_to_utf8(dst.wstring());
    out_att["mime"] = mime;
    out_att["bytes"] = static_cast<int64_t>(bytes.size());
    return true;
}

} // namespace

void ShujiKernel::stop_tide_companion_window() {
    if ((!get_env_utf8(L"SHUJI_STATE_DIR_OVERRIDE").empty() || !get_env_utf8(L"SHUJI_PIPE_NAME_OVERRIDE").empty()) &&
        get_env_utf8(L"SHUJI_ALLOW_TIDE_CONTROL_IN_SANDBOX") != "1") {
        return;
    }
    HWND hwnd = FindWindowW(L"ShuJiTideBarV1", nullptr);
    DWORD pid = 0;
    if (hwnd) {
        GetWindowThreadProcessId(hwnd, &pid);
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
        Sleep(160);
    }
    if (pid != 0 && is_process_alive(pid)) {
        HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pid);
        if (hp) {
            TerminateProcess(hp, 0);
            CloseHandle(hp);
        }
    }
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe{};
        pe.dwSize = sizeof(pe);
        if (Process32FirstW(snap, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, L"shuji-tide.exe") == 0) {
                    HANDLE hp = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                    if (hp) {
                        TerminateProcess(hp, 0);
                        CloseHandle(hp);
                    }
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
    }
}

Json ShujiKernel::handle_mobile_and_ext_rpc(
    const std::string& method, const Json& params, const std::string& /*e2ee_dev_id*/)
{
    auto board_path = resolve_collab_board_path();
    auto vg_path = board_path.parent_path() / L"visual-and-groups.json";

    if (method == "get_media_image" || method == "review_visual_deliverable") {
        return handle_mobile_media_rpc(method, params);
    }
    if (method == "get_seat_diff") {
        std::string repo = params.get_str("repo_dir");
        std::string sid = params.get_str("seat_id", "core");
        if (repo.empty()) repo = db_.get_seat_info(sid).get_str("repo_path");
        return LiveBridge::read_repo_diff(repo, static_cast<int>(params.get_int("max_lines", 400)));
    }
    if (method == "list_visual_deliverables") {
        Json out = Json::object();
        out["ok"] = true;
        std::string status_filter = to_lower_ascii(params.get_str("status"));
        int limit = static_cast<int>(std::clamp<int64_t>(params.get_int("limit", 64), 1, 200));
        Json vds = Json::array();
        if (std::filesystem::exists(vg_path)) {
            Json vg = Json::parse_or_null(read_text_file(vg_path, 4 * 1024 * 1024));
            const Json& raw = vg.contains("visualDeliverables") ? vg.at_or_null("visualDeliverables") : vg.at_or_null("deliverables");
            if (raw.is_array()) {
                for (const auto& item : raw.as_array()) {
                    if (!status_filter.empty() && to_lower_ascii(item.get_str("status")) != status_filter) continue;
                    vds.push_back(item);
                    if (static_cast<int>(vds.as_array().size()) >= limit) break;
                }
            }
        }
        out["visual_deliverables"] = std::move(vds);
        return out;
    }
    if (method == "get_thread_history") {
        return db_.get_thread_history(
            params.get_str("thread_id", "pm"),
            params.get_int("before_id", 0),
            static_cast<int>(params.get_int("limit", 30)));
    }
    if (method == "focus_agy_host") {
        return LocalAccountManager::focus_agy_host_window();
    }
    if (method == "kill_conpty_session") {
        Json r = ConPtyHub::instance().kill_session(params.get_str("stream_id"));
        if (r.get_bool("ok")) bump_revision();
        return r;
    }
    if (method == "send_conpty_input") {
        return ConPtyHub::instance().send_input(params.get_str("stream_id"), params.get_str("input"));
    }
    if (method == "read_group_chat" || method == "post_group_chat") {
        std::string room = params.get_str("roomId", params.get_str("room_id"));
        if (!is_legal_group_room(room)) {
            Json e = Json::object();
            e["ok"] = false;
            e["error_code"] = "INVALID_ROOM_ID";
            e["error"] = "非法群聊室 ID：" + room + "（仅允许 director_room / maint_room / art_2d / model_3d）";
            return e;
        }
        if (method == "read_group_chat") {
            int limit = static_cast<int>(std::clamp<int64_t>(params.get_int("limit", 40), 1, 200));
            Json msgs = Json::array();
            int total = 0;
            if (std::filesystem::exists(vg_path)) {
                Json vg = Json::parse_or_null(read_text_file(vg_path, 4 * 1024 * 1024));
                const Json& arr = vg.at_or_null("groupChats").at_or_null(room);
                if (arr.is_array()) {
                    total = static_cast<int>(arr.as_array().size());
                    size_t start = (arr.as_array().size() > static_cast<size_t>(limit)) ? (arr.as_array().size() - static_cast<size_t>(limit)) : 0;
                    for (size_t i = start; i < arr.as_array().size(); ++i) msgs.push_back(arr.as_array()[i]);
                }
            }
            Json out = Json::object();
            out["ok"] = true; out["roomId"] = room; out["total"] = total; out["messages"] = std::move(msgs);
            return out;
        }
        std::string text = lb_detail::trim_ws(params.get_str("text", params.get_str("message")));
        std::string img_data_url = params.get_str("imageDataUrl", params.get_str("image_data_url"));
        std::string img_name = params.get_str("imageName", params.get_str("image_name", "mobile_upload.jpg"));
        bool has_img = !img_data_url.empty();
        if (text.empty() && !has_img) {
            Json e = Json::object(); e["ok"] = false; e["error_code"] = "EMPTY_MESSAGE"; e["error"] = "消息内容不能为空"; return e;
        }
        Json attachments = Json::array();
        Json file_paths = Json::array();
        if (has_img) {
            Json att;
            std::string uerr;
            if (!save_group_chat_image_attachment(img_name, img_data_url, att, uerr)) {
                Json e = Json::object();
                e["ok"] = false;
                e["error_code"] = uerr.empty() ? "IMAGE_UPLOAD_FAILED" : uerr;
                e["error"] = "群聊附图解码或落盘失败：" + e.get_str("error_code");
                return e;
            }
            if (text.empty()) text = "[附图: " + att.get_str("name") + "]";
            file_paths.push_back(att.get_str("path"));
            attachments.push_back(std::move(att));
        }
        BoardFileLock vg_lk(vg_path);
        Json vg = std::filesystem::exists(vg_path) ? Json::parse_or_null(read_text_file(vg_path, 4 * 1024 * 1024)) : Json::object();
        if (!vg.is_object()) vg = Json::object();
        if (!vg["groupChats"].is_object()) vg["groupChats"] = Json::object();
        if (!vg["groupChats"][room].is_array()) vg["groupChats"][room] = Json::array();
        Json m = Json::object();
        m["id"] = "G-" + generate_uuid_v4().substr(0, 8);
        m["roomId"] = room;
        m["sender"] = params.get_str("sender", accounts_.get_settings().director_name);
        m["senderPlatform"] = "DIRECTOR_18792";
        m["text"] = text;
        if (!params.get_str("quoteMessageId").empty()) m["quoteMessageId"] = params.get_str("quoteMessageId");
        if (params.at_or_null("mentions").is_array() && !params.at_or_null("mentions").as_array().empty()) {
            m["mentions"] = params.at_or_null("mentions");
        }
        if (!attachments.as_array().empty()) {
            m["attachments"] = attachments;
            m["filePaths"] = std::move(file_paths);
        }
        m["timestamp"] = now_iso8601();
        vg["groupChats"][room].push_back(m);
        if (vg["groupChats"][room].as_array().size() > 300) trim_array_tail_rpc(vg["groupChats"][room], 300);
        write_text_file(vg_path, vg.dump() + "\n");
        bump_revision();
        Json out = Json::object();
        out["ok"] = true; out["roomId"] = room; out["message"] = std::move(m);
        if (!attachments.as_array().empty()) out["attachments"] = std::move(attachments);
        return out;
    }
    if (method == "list_board_tasks") {
        Json out = Json::object(); out["ok"] = true; out["tasks"] = Json::array();
        if (std::filesystem::exists(board_path)) {
            Json b = Json::parse_or_null(read_text_file(board_path, 8 * 1024 * 1024));
            if (b.is_object() && b.at_or_null("tasks").is_array()) {
                out["revision"] = b.get_int("revision", 0);
                out["tasks"] = b.at_or_null("tasks");
            }
        }
        return out;
    }
    if (method == "update_board_task") {
        std::string id = params.get_str("id", params.get_str("task_id"));
        std::string st = to_lower_ascii(params.get_str("status"));
        if (id.empty() || st.empty()) { Json e = Json::object(); e["ok"] = false; e["error"] = "id and status required"; return e; }
        BoardFileLock lk(board_path);
        Json b = Json::parse_or_null(read_text_file(board_path, 8 * 1024 * 1024));
        if (!b.is_object() || !b["tasks"].is_array()) { Json e = Json::object(); e["ok"] = false; e["error"] = "board unreadable"; return e; }
        bool hit = false;
        for (auto& t : b["tasks"].as_array()) {
            if (t.get_str("id") == id) {
                t["status"] = st;
                if (!params.get_str("note").empty()) t["note"] = params.get_str("note");
                t["updatedAt"] = now_iso8601();
                hit = true;
                break;
            }
        }
        if (!hit) { Json e = Json::object(); e["ok"] = false; e["error"] = "task not found"; return e; }
        b["revision"] = b.get_int("revision", 0) + 1;
        write_text_file(board_path, b.dump() + "\n");
        auto bus = LiveBridge::read_collab_bus_snapshot(db_.list_bound_seats());
        if (bus.at_or_null("tasks").is_array()) db_.sync_collab_tasks_to_dag(bus.at_or_null("tasks"));
        bump_revision();
        Json out = Json::object(); out["ok"] = true; out["id"] = id; out["status"] = st;
        return out;
    }
    if (method.rfind("kb_", 0) == 0 || method == "get_kb_flashcards") {
        Json kr = handle_kb_rpc(method, params);
        if (!kr.is_null()) return kr;
    }
    if (false && (method == "kb_query" || method == "kb_read")) {
        std::string kb_env = get_env_utf8(L"SHUJI_KB_ROOT");
        std::filesystem::path kb_root = !kb_env.empty() ? std::filesystem::path(utf8_to_wide(kb_env)) : (resolve_dsh_root() / L"knowledge_base");
        if (method == "kb_read") {
            std::filesystem::path fp = kb_root / utf8_to_wide(params.get_str("path"));
            auto gv = GuardHook::check_path(wide_to_utf8(fp.wstring()));
            if (!gv.allowed || !std::filesystem::exists(fp)) { Json e = Json::object(); e["ok"] = false; e["error"] = "kb note not found"; return e; }
            Json out = Json::object(); out["ok"] = true; out["path"] = params.get_str("path");
            out["content"] = lb_detail::utf8_truncate(read_text_file(fp, 65536), 24000);
            return out;
        }
        std::string q = to_lower_ascii(params.get_str("query"));
        Json hits = Json::array();
        std::error_code ec;
        if (std::filesystem::exists(kb_root, ec)) {
            for (auto it = std::filesystem::recursive_directory_iterator(kb_root, std::filesystem::directory_options::skip_permission_denied, ec);
                 it != std::filesystem::recursive_directory_iterator() && hits.as_array().size() < 24; ++it) {
                if (it.depth() > 3 || !it->is_regular_file(ec) || it->path().extension() != L".md") continue;
                std::string rel = wide_to_utf8(std::filesystem::relative(it->path(), kb_root, ec).wstring());
                std::string body = read_text_file(it->path(), 16384);
                if (q.empty() || to_lower_ascii(rel).find(q) != std::string::npos || to_lower_ascii(body).find(q) != std::string::npos) {
                    Json r = Json::object();
                    r["path"] = rel; r["snippet"] = lb_detail::utf8_truncate(lb_detail::sanitize_one_line(body), 140);
                    hits.push_back(std::move(r));
                }
            }
        }
        Json out = Json::object(); out["ok"] = true; out["items"] = std::move(hits);
        return out;
    }
    if (method == "ctx_vault_list" || method == "ctx_search" || method == "ctx_restore") {
        Json folds = LiveBridge::read_ctx_vault_folds();
        std::string q = to_lower_ascii(params.get_str("query", params.get_str("id")));
        Json hits = Json::array();
        if (folds.is_array()) {
            for (const auto& f : folds.as_array()) {
                if (q.empty() || to_lower_ascii(f.dump()).find(q) != std::string::npos) hits.push_back(f);
            }
        }
        Json out = Json::object(); out["ok"] = true; out["folds"] = std::move(hits);
        return out;
    }
    if (method == "pc_screen_privacy") {
        std::string act = to_lower_ascii(params.get_str("action", "toggle"));
        bool dry = params.get_bool("dry_run", false);
        bool next_black = (act == "on" || act == "blackout") ? true : ((act == "off" || act == "wake") ? false : !screen_privacy_on_.load());
        screen_privacy_on_.store(next_black);
        if (!dry) {
            SendMessageTimeoutW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER, next_black ? 2 : -1, SMTO_ABORTIFHUNG, 500, nullptr);
        }
        Json out = Json::object(); out["ok"] = true; out["privacy_on"] = next_black;
        return out;
    }
    if (method == "get_telemetry_snapshot") {
        std::lock_guard<std::mutex> lk(cache_mu_);
        Json out = Json::object(); out["ok"] = true; out["version"] = kShujiVersion;
        out["telemetry"] = cached_telemetry_.is_array() ? cached_telemetry_ : Json::array();
        out["accounts"] = accounts_.list_accounts_cached();
        return out;
    }

    Json err = Json::object();
    err["ok"] = false;
    err["error"] = "unknown RPC method: " + method;
    return err;
}

} // namespace shuji
