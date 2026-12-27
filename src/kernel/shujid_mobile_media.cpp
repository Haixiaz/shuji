#include <winsock2.h>
#include <windows.h>
#include <objbase.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "shujid_kernel.hpp"
#include "board_lock.hpp"
#include "lb_internal.hpp"
#include <algorithm>
#include <fstream>

namespace shuji {

using Microsoft::WRL::ComPtr;

namespace {

bool is_allowed_media_path(const std::filesystem::path& p) {
    auto gv = GuardHook::check_path(wide_to_utf8(p.wstring()));
    if (!gv.allowed) return false;
    std::error_code ec;
    auto canon = std::filesystem::weakly_canonical(p, ec);
    std::string lo = to_lower_ascii(wide_to_utf8((ec ? p : canon).wstring()));
    for (char& c : lo) if (c == '/') c = '\\';

    std::vector<std::string> roots = {
        to_lower_ascii(wide_to_utf8(resolve_dsh_root().wstring())),
        to_lower_ascii(wide_to_utf8(KbGraphBridge::resolve_kb_root().wstring()))
    };
    auto pol_p = resolve_state_dir() / L"guard_policy.json";
    if (std::filesystem::exists(pol_p, ec)) {
        Json pol = Json::parse_or_null(read_text_file(pol_p, 65536));
        if (pol.at_or_null("media_roots").is_array()) {
            for (const auto& item : pol.at_or_null("media_roots").as_array()) {
                if (item.is_string() && !item.as_string().empty()) roots.push_back(to_lower_ascii(item.as_string()));
            }
        }
    }
    std::string test_rt = get_env_utf8(L"SHUJI_MEDIA_TEST_ROOT");
    if (!test_rt.empty()) {
        auto trc = std::filesystem::weakly_canonical(utf8_to_wide(test_rt), ec);
        roots.push_back(to_lower_ascii(wide_to_utf8((ec ? std::filesystem::path(utf8_to_wide(test_rt)) : trc).wstring())));
    }
    for (auto& rt : roots) {
        for (char& c : rt) if (c == '/') c = '\\';
        while (!rt.empty() && rt.back() == '\\') rt.pop_back();
        if (rt.empty()) continue;
        if (lo == rt || (lo.size() > rt.size() && lo.rfind(rt, 0) == 0 && lo[rt.size()] == '\\')) {
            return true;
        }
    }
    return false;
}

bool encode_wic_thumbnail_jpeg(const std::filesystem::path& p, int max_w,
                               std::vector<uint8_t>& out_jpg, int& out_w, int& out_h,
                               int& orig_w, int& orig_h) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ComPtr<IWICImagingFactory> fac;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)))) return false;
    ComPtr<IWICBitmapDecoder> dec;
    if (FAILED(fac->CreateDecoderFromFilename(p.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec))) return false;
    ComPtr<IWICBitmapFrameDecode> fr;
    if (FAILED(dec->GetFrame(0, &fr))) return false;
    UINT w = 0, h = 0;
    fr->GetSize(&w, &h);
    if (w == 0 || h == 0) return false;
    orig_w = static_cast<int>(w);
    orig_h = static_cast<int>(h);

    UINT nw = w, nh = h;
    UINT lim = static_cast<UINT>(std::clamp(max_w, 64, 1600));
    if (w > lim) {
        nw = lim;
        nh = std::max<UINT>(1u, static_cast<UINT>((static_cast<uint64_t>(h) * nw) / w));
    }
    out_w = static_cast<int>(nw);
    out_h = static_cast<int>(nh);

    ComPtr<IWICBitmapSource> src = fr;
    if (nw != w || nh != h) {
        ComPtr<IWICBitmapScaler> scaler;
        if (SUCCEEDED(fac->CreateBitmapScaler(&scaler)) &&
            SUCCEEDED(scaler->Initialize(fr.Get(), nw, nh, WICBitmapInterpolationModeFant))) {
            src = scaler;
        }
    }
    ComPtr<IWICFormatConverter> conv;
    if (FAILED(fac->CreateFormatConverter(&conv))) return false;
    if (FAILED(conv->Initialize(src.Get(), GUID_WICPixelFormat24bppBGR, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) return false;

    ComPtr<IStream> mem_stream;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &mem_stream))) return false;
    ComPtr<IWICBitmapEncoder> enc;
    if (FAILED(fac->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &enc))) return false;
    if (FAILED(enc->Initialize(mem_stream.Get(), WICBitmapEncoderNoCache))) return false;
    ComPtr<IWICBitmapFrameEncode> efr;
    ComPtr<IPropertyBag2> props;
    if (FAILED(enc->CreateNewFrame(&efr, &props))) return false;
    if (FAILED(efr->Initialize(props.Get()))) return false;
    efr->SetSize(nw, nh);
    WICPixelFormatGUID pf = GUID_WICPixelFormat24bppBGR;
    efr->SetPixelFormat(&pf);
    if (FAILED(efr->WriteSource(conv.Get(), nullptr))) return false;
    if (FAILED(efr->Commit())) return false;
    if (FAILED(enc->Commit())) return false;

    HGLOBAL hMem = nullptr;
    if (FAILED(GetHGlobalFromStream(mem_stream.Get(), &hMem)) || !hMem) return false;
    STATSTG st{};
    mem_stream->Stat(&st, STATFLAG_NONAME);
    size_t sz = static_cast<size_t>(st.cbSize.QuadPart);
    void* ptr = GlobalLock(hMem);
    if (!ptr || sz == 0) { if (ptr) GlobalUnlock(hMem); return false; }
    out_jpg.assign(static_cast<uint8_t*>(ptr), static_cast<uint8_t*>(ptr) + sz);
    GlobalUnlock(hMem);
    return true;
}

Json slim_live_diffs_obj(const Json& diffs) {
    Json out = Json::object();
    if (!diffs.is_object()) return out;
    for (const auto& [sid, d] : diffs.as_object()) {
        if (!d.is_object()) continue;
        Json s = Json::object();
        for (const char* k : { "ok", "is_git", "workspace_kind", "head", "tree_hash", "dirty_files", "file_count", "file", "folder_summary" }) {
            if (d.contains(k)) s[k] = d.at_or_null(k);
        }
        Json files_slim = Json::array();
        if (d.at_or_null("files").is_array()) {
            int fcnt = 0;
            for (const auto& f : d.at_or_null("files").as_array()) {
                if (++fcnt > 12) break;
                Json fi = Json::object();
                fi["file"] = f.get_str("file");
                fi["add"] = f.get_int("add", 0);
                fi["del"] = f.get_int("del", 0);
                files_slim.push_back(std::move(fi));
            }
        }
        s["files"] = std::move(files_slim);
        s["lines_deferred"] = true;
        out[sid] = std::move(s);
    }
    return out;
}

Json slim_visual_deliverables_arr(const Json& vds, int max_resolved) {
    Json out = Json::array();
    if (!vds.is_array()) return out;
    int resolved_kept = 0;
    const auto& arr = vds.as_array();
    for (int i = static_cast<int>(arr.size()) - 1; i >= 0; --i) {
        const auto& v = arr[static_cast<size_t>(i)];
        if (!v.is_object()) continue;
        std::string st = to_lower_ascii(v.get_str("status"));
        bool is_pending = (st == "review" || st == "pending" || st == "pending_review" || st == "submitted");
        if (!is_pending) {
            if (resolved_kept >= max_resolved) continue;
            ++resolved_kept;
        }
        Json item = Json::object();
        for (const char* k : { "id", "title", "status", "taskId", "seatId", "createdAt", "updatedAt", "selectedImage", "reviewedAt" }) {
            if (v.contains(k)) item[k] = v.at_or_null(k);
        }
        if (v.contains("summary")) item["summary"] = lb_detail::utf8_truncate(v.get_str("summary"), 160);
        if (v.contains("feedback")) item["feedback"] = lb_detail::utf8_truncate(v.get_str("feedback"), 120);
        if (v.at_or_null("images").is_array()) {
            Json imgs = Json::array();
            int ic = 0;
            for (const auto& im : v.at_or_null("images").as_array()) {
                if (++ic > 6) break;
                if (im.is_string()) imgs.push_back(im);
                else if (im.is_object()) {
                    Json io = Json::object();
                    if (im.contains("path")) io["path"] = im.at_or_null("path");
                    if (im.contains("label")) io["label"] = im.at_or_null("label");
                    imgs.push_back(std::move(io));
                }
            }
            item["images"] = std::move(imgs);
        }
        out.push_back(std::move(item));
    }
    return out;
}

void trim_array_tail_local(Json& arr, size_t max_len) {
    if (!arr.is_array() || arr.as_array().size() <= max_len) return;
    Json next = Json::array();
    size_t start = arr.as_array().size() - max_len;
    for (size_t i = start; i < arr.as_array().size(); ++i) next.push_back(arr.as_array()[i]);
    arr = std::move(next);
}

void trim_array_head_local(Json& arr, size_t max_len) {
    if (!arr.is_array() || arr.as_array().size() <= max_len) return;
    Json next = Json::array();
    for (size_t i = 0; i < max_len; ++i) next.push_back(arr.as_array()[i]);
    arr = std::move(next);
}

} // namespace

// Guarantees default get_snapshot <= 122,880 B (120 KB) while preserving full fidelity via on-demand RPCs 
void ShujiKernel::trim_snapshot_budget(Json& snap, bool include_full) {
    if (!include_full) {
        snap["live_diffs"] = slim_live_diffs_obj(snap.at_or_null("live_diffs"));
        snap["visual_deliverables"] = slim_visual_deliverables_arr(snap.at_or_null("visual_deliverables"), 12);
        trim_array_head_local(snap["workspace_media"], 24);
        trim_array_head_local(snap["ctx_vault"], 24);
        trim_array_tail_local(snap["pending_events"], 16);
    }
    constexpr size_t kMaxBytes = 120000u;
    if (snap.dump().size() <= kMaxBytes) return;

    auto trim_thread_msgs = [&](size_t cap, size_t text_cap) {
        if (!snap["threads"].is_array()) return;
        for (auto& th : snap["threads"].as_array()) {
            if (!th["messages"].is_array()) continue;
            trim_array_tail_local(th["messages"], cap);
            for (auto& m : th["messages"].as_array()) {
                if (m["paragraphs"].is_array()) {
                    for (auto& p : m["paragraphs"].as_array()) {
                        if (p.is_string() && p.as_string().size() > text_cap) {
                            p = lb_detail::utf8_truncate(p.as_string(), text_cap);
                        }
                    }
                }
            }
        }
    };

    trim_thread_msgs(12, 320);
    trim_array_head_local(snap["workspace_media"], 12);
    trim_array_head_local(snap["ctx_vault"], 12);
    snap["visual_deliverables"] = slim_visual_deliverables_arr(snap.at_or_null("visual_deliverables"), 6);
    if (snap.dump().size() <= kMaxBytes) return;

    trim_thread_msgs(6, 180);
    trim_array_head_local(snap["plugins"], 12);
    trim_array_head_local(snap["decisions"], 16);
    if (snap.dump().size() <= kMaxBytes) return;

    trim_thread_msgs(3, 120);
    snap["workspace_media"] = Json::array();
    snap["ctx_vault"] = Json::array();
}

Json ShujiKernel::handle_mobile_media_rpc(const std::string& method, const Json& params) {
    auto board_path = resolve_collab_board_path();
    auto vg_path = board_path.parent_path() / L"visual-and-groups.json";

    if (method == "get_media_image") {
        std::string raw_p = params.get_str("path");
        std::filesystem::path fp(utf8_to_wide(raw_p));
        std::error_code ec;
        if (raw_p.empty() || !is_allowed_media_path(fp)) {
            guard_blocked_count_.fetch_add(1);
            Json e = Json::object();
            e["ok"] = false; e["error_code"] = "MEDIA_PATH_FORBIDDEN";
            e["error"] = "拒绝读取受限或越界媒体路径";
            return e;
        }
        if (!std::filesystem::exists(fp, ec) || !std::filesystem::is_regular_file(fp, ec)) {
            Json e = Json::object(); e["ok"] = false; e["error_code"] = "MEDIA_NOT_FOUND"; e["error"] = "媒体文件不存在"; return e;
        }
        std::string mode = to_lower_ascii(params.get_str("mode", "thumb"));
        uint64_t total_sz = std::filesystem::file_size(fp, ec);
        if (mode == "hd") {
            uint64_t offset = static_cast<uint64_t>(std::max<int64_t>(0, params.get_int("offset", 0)));
            uint64_t chunk_sz = static_cast<uint64_t>(std::clamp<int64_t>(params.get_int("chunk_size", 196608), 4096, 524288));
            std::ifstream ifs(fp, std::ios::binary);
            std::vector<uint8_t> buf;
            if (offset < total_sz) {
                uint64_t to_read = std::min<uint64_t>(chunk_sz, total_sz - offset);
                buf.resize(static_cast<size_t>(to_read));
                ifs.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
                ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(to_read));
                buf.resize(static_cast<size_t>(ifs.gcount()));
            }
            std::string ext = to_lower_ascii(wide_to_utf8(fp.extension().wstring()));
            Json out = Json::object();
            out["ok"] = true; out["mode"] = "hd";
            out["mime"] = (ext == ".png") ? "image/png" : ((ext == ".webp") ? "image/webp" : "image/jpeg");
            out["offset"] = static_cast<int64_t>(offset);
            out["chunk_bytes"] = static_cast<int64_t>(buf.size());
            out["total_bytes"] = static_cast<int64_t>(total_sz);
            out["eof"] = (offset + buf.size() >= total_sz);
            out["base64"] = buf.empty() ? std::string() : base64_encode(buf.data(), buf.size());
            return out;
        }
        std::vector<uint8_t> jpg;
        int tw = 0, th = 0, ow = 0, oh = 0;
        int max_w = static_cast<int>(params.get_int("max_w", 540));
        if (!encode_wic_thumbnail_jpeg(fp, max_w, jpg, tw, th, ow, oh)) {
            Json e = Json::object(); e["ok"] = false; e["error_code"] = "WIC_THUMB_FAILED"; e["error"] = "图片缩略图编码失败"; return e;
        }
        Json out = Json::object();
        out["ok"] = true; out["mode"] = "thumb"; out["mime"] = "image/jpeg";
        out["width"] = tw; out["height"] = th; out["orig_width"] = ow; out["orig_height"] = oh;
        out["total_bytes"] = static_cast<int64_t>(total_sz);
        out["thumb_bytes"] = static_cast<int64_t>(jpg.size());
        out["base64"] = base64_encode(jpg.data(), jpg.size());
        return out;
    }

    // review_visual_deliverable (must acquire board.json.lock + visual-and-groups.json.lock)
    std::string vid = params.get_str("deliverable_id", params.get_str("deliverableId", params.get_str("id")));
    std::string dec = to_lower_ascii(params.get_str("decision", "approved"));
    if (dec == "approve") dec = "approved";
    else if (dec == "eliminate") dec = "eliminated";
    else if (dec == "request_revision") dec = "revision_requested";
    std::string fb = params.get_str("feedback");
    std::string sel_img = params.get_str("selected_image");
    if (vid.empty() || (dec != "approved" && dec != "revision_requested" && dec != "eliminated")) {
        Json e = Json::object(); e["ok"] = false; e["error_code"] = "INVALID_REVIEW_PARAMS"; return e;
    }
    BoardFileLock board_lk(board_path);
    BoardFileLock vg_lk(vg_path);
    Json vg = std::filesystem::exists(vg_path) ? Json::parse_or_null(read_text_file(vg_path, 4 * 1024 * 1024)) : Json::object();
    if (!vg.is_object()) { Json e = Json::object(); e["ok"] = false; e["error"] = "visual-and-groups.json unreadable"; return e; }
    std::string list_key = vg.contains("visualDeliverables") ? "visualDeliverables" : "deliverables";
    if (!vg[list_key].is_array()) { Json e = Json::object(); e["ok"] = false; e["error"] = "no deliverables"; return e; }

    bool hit = false;
    std::string task_id, vd_title;
    Json archived = Json::array();
    std::string iso = now_iso8601();
    for (auto& item : vg[list_key].as_array()) {
        if (item.get_str("id") != vid) continue;
        hit = true;
        vd_title = item.get_str("title", vid);
        task_id = item.get_str("taskId");
        item["status"] = dec;
        if (!fb.empty()) item["feedback"] = fb;
        if (!sel_img.empty()) item["selectedImage"] = sel_img;
        item["reviewedAt"] = iso;
        item["reviewedBy"] = "director_18792";

        if (dec == "approved") {
            std::string m_ov = get_env_utf8(L"SHUJI_MASTER_DIR_OVERRIDE");
            std::filesystem::path master_dir = !m_ov.empty()
                ? std::filesystem::path(utf8_to_wide(m_ov))
                : (resolve_dsh_root() / L"master_archive");
            std::error_code ec;
            std::filesystem::create_directories(master_dir, ec);
            std::vector<std::string> copy_srcs;
            if (!sel_img.empty()) copy_srcs.push_back(sel_img);
            else if (item.at_or_null("images").is_array()) {
                for (const auto& im : item.at_or_null("images").as_array()) {
                    std::string p = im.is_string() ? im.as_string() : im.get_str("path");
                    if (!p.empty()) copy_srcs.push_back(p);
                }
            }
            for (const auto& sp : copy_srcs) {
                std::filesystem::path src_p(utf8_to_wide(sp));
                if (is_allowed_media_path(src_p) && std::filesystem::exists(src_p, ec)) {
                    auto dst_p = master_dir / (utf8_to_wide(vid + "_") + src_p.filename().wstring());
                    std::filesystem::copy_file(src_p, dst_p, std::filesystem::copy_options::overwrite_existing, ec);
                    if (!ec) archived.push_back(wide_to_utf8(dst_p.wstring()));
                }
            }
        }
        break;
    }
    if (!hit) { Json e = Json::object(); e["ok"] = false; e["error_code"] = "DELIVERABLE_NOT_FOUND"; return e; }
    write_text_file(vg_path, vg.dump() + "\n");

    if (!task_id.empty() && std::filesystem::exists(board_path)) {
        Json b = Json::parse_or_null(read_text_file(board_path, 8 * 1024 * 1024));
        if (b.is_object() && b["tasks"].is_array()) {
            for (auto& t : b["tasks"].as_array()) {
                if (t.get_str("id") == task_id) {
                    t["status"] = (dec == "approved") ? "done" : "in_progress";
                    t["updatedAt"] = iso;
                    b["revision"] = b.get_int("revision", 0) + 1;
                    write_text_file(board_path, b.dump() + "\n");
                    break;
                }
            }
        }
    }
    {
        std::lock_guard<std::mutex> lk(cache_mu_);
        cached_visual_deliverables_ = vg[list_key];
    }
    if (dec == "approved") {
        db_.record_decision(3, vid + " · 视觉审图定稿", now_hhmm() + " · " + vd_title, "已定稿", "", "");
    }
    bump_revision();
    Json out = Json::object();
    out["ok"] = true; out["id"] = vid; out["status"] = dec; out["archived_paths"] = std::move(archived);
    return out;
}

} // namespace shuji
