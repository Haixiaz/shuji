#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#include "local_accounts.hpp"
#include "review_triage.hpp"
#include "lb_internal.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <fstream>

namespace shuji {

std::string resolve_agy_plan_tier_label(const std::string& email, const std::string& raw_plan) {
    std::filesystem::path cands[2] = {
        lb_detail::resolve_gemini_root() / L"antigravity" / L"custom_plan_v1.json",
        std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE"))) / L".gemini" / L"antigravity" / L"custom_plan_v1.json"
    };
    for (const auto& p : cands) {
        if (!std::filesystem::exists(p)) continue;
        Json j = Json::parse_or_null(read_text_file(p, 32768));
        if (!j.is_object()) continue;
        std::string em = email.empty() ? j.get_str("lastAccount") : email;
        std::string ov = j.at_or_null("accounts").at_or_null(em).get_str("planTierOverride");
        std::string lo = to_lower_ascii(ov);
        if (lo.find("ultra") != std::string::npos) return "Google AI Ultra";
        if (lo.find("pro") != std::string::npos) return "Google AI Pro";
        if (lo.find("team") != std::string::npos) return "Google Workspace Team";
    }
    std::string rlo = to_lower_ascii(raw_plan);
    if (rlo.find("ultra") != std::string::npos) return "Google AI Ultra";
    if (rlo.find("pro") != std::string::npos) return "Google AI Pro";
    if (rlo.find("team") != std::string::npos) return "Google Workspace Team";
    if (rlo.find("free") != std::string::npos) return "Free";
    return raw_plan.empty() ? "Google AI Ultra" : raw_plan;
}

bool compute_7d_pacing_fast(int used_7d_pct, int64_t reset_7d_ms, int64_t now_ms) {
    if (used_7d_pct <= 8 || reset_7d_ms <= now_ms) return false;
    constexpr double kWeekMs = 7.0 * 86400.0 * 1000.0;
    double rem_frac = std::clamp(static_cast<double>(reset_7d_ms - now_ms) / kWeekMs, 0.0, 1.0);
    double elapsed_pct = (1.0 - rem_frac) * 100.0;
    return static_cast<double>(used_7d_pct) > (elapsed_pct + 5.0);
}

std::vector<uint8_t> decode_base64_any(const std::string& in) {
    static const int8_t T[256] = {
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1, -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,62,-1,62,-1,63, 52,53,54,55,56,57,58,59,60,61,-1,-1,-1,-2,-1,-1,
        -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9,10,11,12,13,14, 15,16,17,18,19,20,21,22,23,24,25,-1,-1,-1,-1,63,
        -1,26,27,28,29,30,31,32,33,34,35,36,37,38,39,40, 41,42,43,44,45,46,47,48,49,50,51,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1, -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1, -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1, -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,
        -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1, -1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1,-1
    };
    std::vector<uint8_t> out;
    out.reserve((in.size() * 3) / 4 + 4);
    uint32_t val = 0;
    int bits = -8;
    for (unsigned char c : in) {
        int8_t d = T[c];
        if (d == -1) continue;
        if (d == -2) break;
        val = (val << 6) | static_cast<uint32_t>(d);
        bits += 6;
        if (bits >= 0) {
            out.push_back(static_cast<uint8_t>((val >> bits) & 0xFF));
            bits -= 8;
        }
    }
    return out;
}

Json decode_jwt_payload_claims(const std::string& jwt_token) {
    size_t d1 = jwt_token.find('.');
    if (d1 == std::string::npos) return Json::object();
    size_t d2 = jwt_token.find('.', d1 + 1);
    if (d2 == std::string::npos || d2 <= d1 + 1) return Json::object();
    auto raw = decode_base64_any(jwt_token.substr(d1 + 1, d2 - d1 - 1));
    if (raw.empty()) return Json::object();
    std::string s(reinterpret_cast<const char*>(raw.data()), raw.size());
    Json j = Json::parse_or_null(s);
    return j.is_object() ? j : Json::object();
}

Json PendingApprovalRecord::to_json() const {
    Json j = Json::object();
    j["id"] = id;
    j["thread_id"] = thread_id;
    j["seat_name"] = seat_name;
    j["platform"] = platform;
    j["action_title"] = action_title;
    j["rule_id"] = rule_id;
    j["rule_label"] = rule_label;
    j["command_preview"] = command_preview;
    j["status"] = status;
    j["redirect_note"] = redirect_note;
    j["created_ms"] = created_ms;
    j["resolved_ms"] = resolved_ms;
    return j;
}

Json LocalAccountManager::enqueue_approval(
    const std::string& thread_id, const std::string& seat_name,
    const std::string& platform, const GuardAskMatch& match,
    const std::string& session_id, const std::string& source,
    uint64_t initial_transcript_bytes)
{
    std::lock_guard<std::mutex> lk(mu_);
    std::string chash = sha256_hex(match.command_preview.data(), match.command_preview.size()).substr(0, 16);
    for (const auto& ex : approvals_) {
        if (ex.status == "pending" && ex.command_hash == chash && ex.thread_id == thread_id) {
            Json out = ex.to_json();
            out["ok"] = true;
            out["deduped"] = true;
            return out;
        }
    }
    PendingApprovalRecord rec;
    rec.id = "appr_" + std::to_string(now_epoch_ms()) + "_" + chash.substr(0, 6);
    rec.thread_id = thread_id.empty() ? "maint" : thread_id;
    rec.seat_name = seat_name.empty() ? "执行专席" : seat_name;
    rec.platform = platform.empty() ? "AGY" : platform;
    rec.session_id = session_id;
    rec.source = source.empty() ? "manual" : source;
    rec.initial_transcript_bytes = initial_transcript_bytes;
    rec.action_title = match.action_title;
    rec.rule_id = match.rule_id;
    rec.rule_label = match.rule_label;
    rec.command_preview = match.command_preview;
    rec.command_hash = chash;
    rec.status = "pending";
    rec.created_ms = now_epoch_ms();
    if (approvals_.size() >= 24) approvals_.erase(approvals_.begin());
    approvals_.push_back(rec);

    Json out = rec.to_json();
    out["ok"] = true;
    return out;
}

int LocalAccountManager::reconcile_host_decided_approvals(const std::vector<Json>& bound_seats) {
    struct ProbeCand { std::string id; std::string plat; std::string sid; uint64_t init_b; int64_t created; };
    std::vector<ProbeCand> cands;
    int64_t now = now_epoch_ms();
    {
        std::lock_guard<std::mutex> lk(mu_);
        for (const auto& r : approvals_) {
            if (r.status != "pending" || r.source != "hook") continue;
            std::string sid = r.session_id;
            std::string plat = r.platform;
            if (sid.empty()) {
                for (const auto& s : bound_seats) {
                    if (s.get_str("id") == r.thread_id) {
                        std::string w = s.get_str("active_worker_session_id");
                        sid = !w.empty() ? w : s.get_str("primary_session_id", s.get_str("session_id"));
                        plat = s.get_str("platform", plat);
                        break;
                    }
                }
            }
            cands.push_back({ r.id, plat, sid, r.initial_transcript_bytes, r.created_ms });
        }
    }
    if (cands.empty()) return 0;

    std::vector<std::string> resolved_ids;
    for (const auto& c : cands) {
        if (now - c.created > 20 * 60 * 1000LL) {
            resolved_ids.push_back(c.id);
            continue;
        }
        if (now - c.created < 2200) continue;

        // Fast real-time LS trajectory probe for Antigravity (<100ms after host click, even during long builds!)
        if ((c.plat == "AGY" || c.plat == "Antigravity") && !c.sid.empty()) {
            int wst = LiveBridge::probe_agy_waiting_step(c.sid);
            if (wst == 0) {
                resolved_ids.push_back(c.id);
                continue;
            }
        }
        uint64_t cur_bytes = ReviewTriageManager::probe_session_transcript_bytes(c.plat, c.sid);
        if (c.init_b > 0 && cur_bytes > c.init_b + 48) {
            resolved_ids.push_back(c.id);
        }
    }
    if (resolved_ids.empty()) return 0;

    std::lock_guard<std::mutex> lk(mu_);
    int synced = 0;
    for (auto& r : approvals_) {
        if (r.status == "pending" &&
            std::find(resolved_ids.begin(), resolved_ids.end(), r.id) != resolved_ids.end()) {
            r.status = "synced_host";
            r.resolved_ms = now;
            ++synced;
        }
    }
    return synced;
}

bool LocalAccountManager::is_preapproved_command(const std::string& cmd) {
    std::lock_guard<std::mutex> lk(mu_);
    int64_t now = now_epoch_ms();
    std::string chash = sha256_hex(cmd.data(), cmd.size()).substr(0, 16);
    for (auto it = allow_once_hashes_.begin(); it != allow_once_hashes_.end(); ) {
        if (it->second <= now) {
            it = allow_once_hashes_.erase(it);
        } else if (it->first == chash) {
            allow_once_hashes_.erase(it);
            return true;
        } else {
            ++it;
        }
    }
    return false;
}

Json LocalAccountManager::list_pending_approvals() const {
    std::lock_guard<std::mutex> lk(mu_);
    Json arr = Json::array();
    for (const auto& r : approvals_) {
        if (r.status == "pending") arr.push_back(r.to_json());
    }
    return arr;
}

Json LocalAccountManager::resolve_approval(
    const std::string& approval_id, const std::string& decision,
    const std::string& redirect_note, PendingApprovalRecord* out_rec)
{
    std::lock_guard<std::mutex> lk(mu_);
    for (auto& r : approvals_) {
        if (!approval_id.empty() && r.id != approval_id) continue;
        if (r.status != "pending") continue;
        r.resolved_ms = now_epoch_ms();
        if (decision == "allow_once") {
            r.status = "approved";
            allow_once_hashes_.push_back({ r.command_hash, r.resolved_ms + 120 * 1000LL });
        } else if (decision == "deny_redirect") {
            r.status = "rejected";
            r.redirect_note = redirect_note;
        } else {
            r.status = "skipped";
        }
        if (out_rec) *out_rec = r;
        Json out = r.to_json();
        out["ok"] = true;
        return out;
    }
    Json e = Json::object();
    e["ok"] = false;
    e["error"] = "pending approval not found";
    return e;
}

Json LocalAccountManager::clear_demo_approvals() {
    std::lock_guard<std::mutex> lk(mu_);
    approvals_.clear();
    Json out = Json::object();
    out["ok"] = true;
    return out;
}

namespace {
bool fetch_https_avatar_bytes(const std::string& url, std::vector<uint8_t>& out_bytes, std::string& out_ext) {
    if (url.rfind("https://", 0) != 0) return false;
    std::wstring wurl = utf8_to_wide(url);
    URL_COMPONENTS uc{};
    uc.dwStructSize = sizeof(uc);
    wchar_t host[256] = {}, path[1024] = {};
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 1023;
    if (!WinHttpCrackUrl(wurl.c_str(), static_cast<DWORD>(wurl.size()), 0, &uc)) return false;

    HINTERNET hSess = WinHttpOpen(L"ShuJiNativeAvatar/1.2", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                                  WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hSess) return false;
    WinHttpSetTimeouts(hSess, 900, 900, 1200, 1500);
    HINTERNET hConn = WinHttpConnect(hSess, host, uc.nPort ? uc.nPort : INTERNET_DEFAULT_HTTPS_PORT, 0);
    if (!hConn) { WinHttpCloseHandle(hSess); return false; }
    HINTERNET hReq = WinHttpOpenRequest(hConn, L"GET", path, nullptr, WINHTTP_NO_REFERER,
                                        WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
    if (!hReq) { WinHttpCloseHandle(hConn); WinHttpCloseHandle(hSess); return false; }

    bool ok = false;
    if (WinHttpSendRequest(hReq, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) &&
        WinHttpReceiveResponse(hReq, nullptr)) {
        DWORD status = 0, ssz = sizeof(status);
        WinHttpQueryHeaders(hReq, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX, &status, &ssz, WINHTTP_NO_HEADER_INDEX);
        if (status == 200) {
            out_bytes.clear();
            DWORD avail = 0;
            while (WinHttpQueryDataAvailable(hReq, &avail) && avail > 0 && out_bytes.size() < 2 * 1024 * 1024) {
                size_t old_sz = out_bytes.size();
                out_bytes.resize(old_sz + avail);
                DWORD rd = 0;
                if (!WinHttpReadData(hReq, out_bytes.data() + old_sz, avail, &rd)) break;
                out_bytes.resize(old_sz + rd);
            }
            if (out_bytes.size() >= 32) {
                if (out_bytes[0] == 0x89 && out_bytes[1] == 'P' && out_bytes[2] == 'N' && out_bytes[3] == 'G') {
                    out_ext = ".png"; ok = true;
                } else if (out_bytes[0] == 0xFF && out_bytes[1] == 0xD8) {
                    out_ext = ".jpg"; ok = true;
                } else if (out_bytes.size() > 12 && out_bytes[0] == 'R' && out_bytes[1] == 'I' &&
                           out_bytes[8] == 'W' && out_bytes[9] == 'E') {
                    out_ext = ".webp"; ok = true;
                }
            }
        }
    }
    WinHttpCloseHandle(hReq);
    WinHttpCloseHandle(hConn);
    WinHttpCloseHandle(hSess);
    return ok;
}
} // namespace

std::string LocalAccountManager::extract_codex_auth_picture(const std::filesystem::path& auth_file) {
    std::error_code ec;
    if (!std::filesystem::exists(auth_file, ec)) return {};
    Json aj = Json::parse_or_null(read_text_file(auth_file, 65536));
    if (!aj.is_object()) return {};
    for (const char* tkey : { "id_token", "access_token" }) {
        std::string tok = aj.at_or_null("tokens").get_str(tkey);
        if (tok.empty()) continue;
        Json cl = decode_jwt_payload_claims(tok);
        if (!cl.is_object()) continue;
        for (const char* pkey : { "picture", "avatar_url", "avatar", "image" }) {
            std::string u = cl.get_str(pkey);
            if (!u.empty()) return u;
        }
        const Json& prof = cl.at_or_null("https://api.openai.com/profile");
        if (prof.is_object()) {
            for (const char* pkey : { "picture", "avatar_url", "image" }) {
                std::string u = prof.get_str(pkey);
                if (!u.empty()) return u;
            }
        }
    }
    return aj.get_str("picture", aj.get_str("avatar_url"));
}

std::string LocalAccountManager::discover_dsh_profile_avatar(const std::string& profile_name) {
    std::error_code ec;
    auto prof_dir = lb_detail::resolve_dsh_home() / L"profiles" / utf8_to_wide(profile_name);
    for (const wchar_t* fn : { L"avatar.png", L"avatar.jpg", L"avatar.jpeg", L"avatar.webp" }) {
        auto cand = prof_dir / fn;
        if (std::filesystem::exists(cand, ec) && std::filesystem::is_regular_file(cand, ec)) {
            return wide_to_utf8(cand.wstring());
        }
    }
    auto pjson = prof_dir / L"profile.json";
    if (std::filesystem::exists(pjson, ec)) {
        Json pj = Json::parse_or_null(read_text_file(pjson, 65536));
        std::string av = pj.get_str("avatar", pj.get_str("avatarUrl"));
        if (!av.empty()) return av;
    }
    return {};
}

std::string LocalAccountManager::cache_data_uri_avatar_locked(const std::string& key_tag, const std::string& data_uri) const {
    size_t b64_pos = data_uri.find("base64,");
    if (b64_pos == std::string::npos) return {};
    std::string ext = (data_uri.find("image/png") != std::string::npos) ? ".png" : ".jpg";
    std::string safe_tag = sha256_hex(key_tag.data(), key_tag.size()).substr(0, 14);
    auto out_p = avatar_dir() / utf8_to_wide("av_" + safe_tag + ext);
    std::error_code ec;
    if (!std::filesystem::exists(out_p, ec) || std::filesystem::file_size(out_p, ec) < 32) {
        auto bytes = decode_base64_any(data_uri.substr(b64_pos + 7));
        if (bytes.size() >= 32) {
            std::ofstream ofs(out_p, std::ios::binary | std::ios::trunc);
            if (ofs) ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        }
    }
    return std::filesystem::exists(out_p, ec) ? wide_to_utf8(out_p.wstring()) : std::string();
}

std::string LocalAccountManager::resolve_account_avatar_locked(const std::string& key_tag, const std::string& raw_src) const {
    if (raw_src.empty()) return {};
    if (raw_src.rfind("data:image/", 0) == 0) return cache_data_uri_avatar_locked(key_tag, raw_src);
    std::error_code ec;
    if (raw_src.rfind("https://", 0) == 0) {
        std::string safe_tag = sha256_hex((key_tag + "|" + raw_src).data(), key_tag.size() + 1 + raw_src.size()).substr(0, 14);
        for (const char* ext : { ".png", ".jpg", ".webp" }) {
            auto existing = avatar_dir() / utf8_to_wide("av_" + safe_tag + ext);
            if (std::filesystem::exists(existing, ec) && std::filesystem::file_size(existing, ec) >= 32) {
                return wide_to_utf8(existing.wstring());
            }
        }
        auto neg_marker = avatar_dir() / utf8_to_wide("av_" + safe_tag + ".miss");
        if (std::filesystem::exists(neg_marker, ec)) return {};
        std::vector<uint8_t> bytes;
        std::string ext;
        if (fetch_https_avatar_bytes(raw_src, bytes, ext) && !bytes.empty()) {
            auto out_p = avatar_dir() / utf8_to_wide("av_" + safe_tag + ext);
            std::ofstream ofs(out_p, std::ios::binary | std::ios::trunc);
            if (ofs) ofs.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            if (std::filesystem::exists(out_p, ec)) return wide_to_utf8(out_p.wstring());
        } else {
            write_text_file(neg_marker, "0");
        }
        return {};
    }
    auto lp = std::filesystem::path(utf8_to_wide(raw_src));
    return (std::filesystem::exists(lp, ec) && std::filesystem::is_regular_file(lp, ec)) ? wide_to_utf8(lp.wstring()) : std::string();
}

} // namespace shuji
