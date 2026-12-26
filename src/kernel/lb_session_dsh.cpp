#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"
#include "zstd.h"
#include <mutex>
#include <unordered_map>

namespace shuji::lb_detail {

namespace {
struct DshZstdCache {
    std::filesystem::path zf_path;
    int64_t mtime_ns = 0;
    uint64_t file_size = 0;
    int64_t last_scan_ms = 0;
    Json cached_out;
};
std::mutex g_dsh_cache_mu;
std::unordered_map<std::string, DshZstdCache> g_dsh_cache;

bool stat_file_sig(const std::filesystem::path& p, int64_t& mtime_ns, uint64_t& fsz) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &fad)) return false;
    ULARGE_INTEGER mt{}, sz{};
    mt.LowPart = fad.ftLastWriteTime.dwLowDateTime;
    mt.HighPart = fad.ftLastWriteTime.dwHighDateTime;
    sz.LowPart = fad.nFileSizeLow;
    sz.HighPart = fad.nFileSizeHigh;
    mtime_ns = static_cast<int64_t>(mt.QuadPart) * 100LL;
    fsz = sz.QuadPart;
    return true;
}
} // namespace

std::filesystem::path find_dsh_session_zstd(const std::string& session_id) {
    auto root = resolve_dsh_home() / L"sessions";
    std::error_code ec;
    if (!std::filesystem::exists(root, ec) || session_id.empty()) return {};
    std::string clean = session_id;
    if (clean.rfind("session-", 0) == 0) clean = clean.substr(8);
    std::filesystem::path best;
    std::filesystem::file_time_type best_t{};
    bool found = false;
    for (const auto& slug : std::filesystem::directory_iterator(root, ec)) {
        if (!slug.is_directory(ec)) continue;
        for (const auto& sub : std::filesystem::directory_iterator(slug.path(), ec)) {
            if (!sub.is_directory(ec)) continue;
            std::string dn = wide_to_utf8(sub.path().filename().wstring());
            if (dn.find(clean) == std::string::npos) continue;
            auto zf = sub.path() / L"session.v4.jsonl.zstd";
            if (std::filesystem::exists(zf, ec)) {
                auto mt = std::filesystem::last_write_time(zf, ec);
                if (!found || mt > best_t) { best = zf; best_t = mt; found = true; }
            }
        }
    }
    return best;
}

std::vector<std::string> decode_dsh_zstd_tail_lines(const std::filesystem::path& zf, size_t max_tail_bytes) {
    std::vector<std::string> lines;
    std::ifstream ifs(zf, std::ios::binary | std::ios::ate);
    if (!ifs) return lines;
    std::streamoff total = ifs.tellg();
    if (total < 8) return lines;

    size_t read_len = static_cast<size_t>(std::min<std::streamoff>(total, static_cast<std::streamoff>(max_tail_bytes)));
    std::streamoff start_off = total - static_cast<std::streamoff>(read_len);
    ifs.seekg(start_off, std::ios::beg);
    std::vector<uint8_t> buf(read_len);
    ifs.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(read_len));
    size_t got = static_cast<size_t>(ifs.gcount());
    buf.resize(got);
    if (buf.size() < 8) return lines;

    // Locate first valid Zstd frame chain that runs cleanly to EOF
    auto scan_frames = [&](size_t start_pos, std::vector<std::pair<size_t, size_t>>& out_frames) -> size_t {
        out_frames.clear();
        size_t off = start_pos;
        while (off + 4 <= buf.size()) {
            uint32_t magic = static_cast<uint32_t>(buf[off]) | (static_cast<uint32_t>(buf[off + 1]) << 8)
                           | (static_cast<uint32_t>(buf[off + 2]) << 16) | (static_cast<uint32_t>(buf[off + 3]) << 24);
            if (magic != 0xFD2FB528u) break;
            size_t p = off + 4;
            if (p >= buf.size()) break;
            uint8_t fhd = buf[p++];
            uint8_t fcs_flag = fhd >> 6;
            uint8_t single_seg = (fhd >> 5) & 1u;
            uint8_t checksum = (fhd >> 2) & 1u;
            uint8_t dict_flag = fhd & 3u;
            if (!single_seg) ++p;
            if (dict_flag == 1) p += 1;
            else if (dict_flag == 2) p += 2;
            else if (dict_flag == 3) p += 4;
            size_t fcs_sz = (fcs_flag == 0) ? (single_seg ? 1 : 0) : (fcs_flag == 1 ? 2 : (fcs_flag == 2 ? 4 : 8));
            p += fcs_sz;
            bool ok = true, saw_last = false;
            while (p + 3 <= buf.size()) {
                uint32_t h = static_cast<uint32_t>(buf[p]) | (static_cast<uint32_t>(buf[p + 1]) << 8)
                           | (static_cast<uint32_t>(buf[p + 2]) << 16);
                p += 3;
                uint32_t last = h & 1u;
                uint32_t btype = (h >> 1) & 3u;
                uint32_t bsize = h >> 3;
                if (btype == 3) { ok = false; break; }
                p += (btype == 1) ? 1u : static_cast<size_t>(bsize);
                if (p > buf.size()) { ok = false; break; }
                if (last) { saw_last = true; break; }
            }
            if (!ok || !saw_last) break;
            if (checksum) p += 4;
            if (p > buf.size() || p <= off) break;
            out_frames.push_back({ off, p });
            off = p;
        }
        return off;
    };

    std::vector<std::pair<size_t, size_t>> frames;
    if (start_off == 0) {
        scan_frames(0, frames);
    } else {
        for (size_t i = 0; i + 8 <= buf.size(); ++i) {
            if (buf[i] == 0x28 && buf[i + 1] == 0xB5 && buf[i + 2] == 0x2F && buf[i + 3] == 0xFD) {
                std::vector<std::pair<size_t, size_t>> cand;
                size_t end_off = scan_frames(i, cand);
                if (!cand.empty() && end_off == buf.size()) {
                    frames = std::move(cand);
                    break;
                }
            }
        }
    }
    if (frames.empty()) return lines;

    ZSTD_DCtx* dctx = ZSTD_createDCtx();
    if (!dctx) return lines;
    std::string out_chunk(65536, '\0');
    std::string carry;
    for (const auto& [fs, fe] : frames) {
        ZSTD_DCtx_reset(dctx, ZSTD_reset_session_only);
        ZSTD_inBuffer zin{ buf.data() + fs, fe - fs, 0 };
        size_t total_out_frame = 0;
        while (zin.pos < zin.size) {
            ZSTD_outBuffer zout{ out_chunk.data(), out_chunk.size(), 0 };
            size_t r = ZSTD_decompressStream(dctx, &zout, &zin);
            if (ZSTD_isError(r)) break;
            if (zout.pos > 0) {
                carry.append(out_chunk.data(), zout.pos);
                total_out_frame += zout.pos;
                size_t nl = 0, prev = 0;
                while ((nl = carry.find('\n', prev)) != std::string::npos) {
                    size_t len = nl - prev;
                    if (len > 0 && carry[prev + len - 1] == '\r') --len;
                    if (len > 2) lines.emplace_back(carry.data() + prev, len);
                    prev = nl + 1;
                }
                if (prev > 0) carry.erase(0, prev);
            }
            if (total_out_frame > 16 * 1024 * 1024) break;
        }
    }
    if (carry.size() > 2) lines.push_back(std::move(carry));
    ZSTD_freeDCtx(dctx);
    return lines;
}

Json read_dsh_live_session_state(const std::string& session_id, int max_msgs) {
    Json out = Json::object();
    out["ok"] = false;
    out["platform"] = "DSH";
    out["session_id"] = session_id;
    out["messages"] = Json::array();
    out["steps"] = Json::array();
    out["focus"] = "";
    out["running"] = false;
    out["started_ms"] = static_cast<int64_t>(0);
    out["kv_hit_pct"] = 0.0;
    std::filesystem::path zf;
    int64_t cur_mt = 0;
    uint64_t cur_sz = 0;
    {
        std::lock_guard<std::mutex> lk(g_dsh_cache_mu);
        auto it = g_dsh_cache.find(session_id);
        if (it != g_dsh_cache.end() && !it->second.zf_path.empty() && stat_file_sig(it->second.zf_path, cur_mt, cur_sz)) {
            if (cur_mt == it->second.mtime_ns && cur_sz == it->second.file_size && it->second.cached_out.is_object()) {
                Json c = it->second.cached_out;
                c["cache_hit"] = true;
                return c;
            }
            zf = it->second.zf_path;
        }
    }
    if (zf.empty()) {
        zf = find_dsh_session_zstd(session_id);
        if (zf.empty()) return out;
        stat_file_sig(zf, cur_mt, cur_sz);
    }

        auto lines = decode_dsh_zstd_tail_lines(zf, 2600000);
        if (lines.empty()) return out;

        struct DshMsg {
            std::string ext_key;
            std::string role;
            std::string text;
            int64_t time_ms = 0;
            Json extra;
        };
        std::vector<DshMsg> msgs;
        Json pending_ef = Json::array();
        std::set<std::string> seen_ef;
        int64_t last_turn_start = -1, last_turn_end = -1;
        int64_t last_user_ms = 0, last_time_ms = 0;
        int64_t sum_in = 0, sum_cache = 0;
        int latest_turn = 0;

        auto extract_dsh_text = [](const Json& content) -> std::string {
            if (content.is_string()) return content.as_string();
            if (!content.is_array()) return {};
            std::string acc;
            for (const auto& blk : content.as_array()) {
                if (!blk.is_object()) continue;
                if (blk.get_str("type") == "text") {
                    std::string t = blk.get_str("text");
                    if (!t.empty()) {
                        if (!acc.empty()) acc += "\n";
                        acc += t;
                    }
                }
            }
            return acc;
        };

        for (size_t idx = 0; idx < lines.size(); ++idx) {
            const auto& ln = lines[idx];
            if (ln.size() < 12 || ln[0] != '{') continue;
            Json ev = Json::parse_or_null(ln);
            if (!ev.is_object()) continue;
            std::string typ = ev.get_str("type");
            int64_t seq = ev.get_int("seq", static_cast<int64_t>(idx));
            int64_t tms = ev.get_int("time", 0);
            if (tms > last_time_ms) last_time_ms = tms;

            if (typ == "turn/start") {
                last_turn_start = static_cast<int64_t>(idx);
                latest_turn = static_cast<int>(ev.at_or_null("data").get_int("turn", latest_turn));
            } else if (typ == "turn/end") {
                last_turn_end = static_cast<int64_t>(idx);
            } else if (typ == "workspace/changes") {
                const auto& files = ev.at_or_null("data").at_or_null("files");
                if (files.is_array()) {
                    for (const auto& fv : files.as_array()) {
                        std::string fp = fv.get_str("path", fv.get_str("file"));
                        if (!fp.empty() && !seen_ef.count(fp)) {
                            seen_ef.insert(fp);
                            Json fi = Json::object();
                            fi["path"] = fp;
                            fi["add"] = fv.get_int("additions", fv.get_int("added", 0));
                            fi["del"] = fv.get_int("deletions", fv.get_int("removed", 0));
                            fi["op"] = "edit";
                            pending_ef.push_back(std::move(fi));
                        }
                    }
                }
                // If last message is an assistant message from this same turn, attach edited files directly!
                if (!msgs.empty() && msgs.back().role == "agent" && !pending_ef.as_array().empty()) {
                    msgs.back().extra["editedFiles"] = pending_ef;
                    pending_ef = Json::array();
                    seen_ef.clear();
                }
            } else if (typ == "tool/call") {
                std::string tname = to_lower_ascii(ev.at_or_null("data").get_str("name"));
                if (tname.find("edit") != std::string::npos || tname.find("write") != std::string::npos || tname.find("patch") != std::string::npos) {
                    const auto& args = ev.at_or_null("data").at_or_null("arguments");
                    Json aobj = args.is_string() ? Json::parse_or_null(args.as_string()) : args;
                    std::string fp = aobj.get_str("path", aobj.get_str("file_path", aobj.get_str("filePath")));
                    if (!fp.empty() && !seen_ef.count(fp)) {
                        seen_ef.insert(fp);
                        Json fi = Json::object();
                        fi["path"] = fp;
                        fi["op"] = "edit";
                        pending_ef.push_back(std::move(fi));
                    }
                }
            } else if (typ == "user/message") {
                std::string txt = extract_dsh_text(ev.at_or_null("data").at_or_null("content"));
                for (;;) {
                    size_t p1 = txt.find("<system-reminder>");
                    if (p1 == std::string::npos) break;
                    size_t p2 = txt.find("</system-reminder>", p1);
                    if (p2 == std::string::npos) { txt.erase(p1); break; }
                    txt.erase(p1, (p2 + 18) - p1);
                }
                txt = trim_ws(txt);
                if (!txt.empty() && txt.find("[DSH-POST-COMPACT-REHYDRATION") == std::string::npos) {
                    last_user_ms = tms;
                    pending_ef = Json::array();
                    seen_ef.clear();
                    Json ex = Json::object();
                    std::string img = extract_first_existing_image(txt);
                    if (!img.empty()) ex["imagePath"] = img;
                    msgs.push_back({ "dsh:" + session_id + ":" + std::to_string(seq), "user",
                                     utf8_truncate(txt, 14000), tms, std::move(ex) });
                }
            } else if (typ == "assistant/message") {
                const auto& data = ev.at_or_null("data");
                const auto& usage = data.at_or_null("usage");
                if (usage.is_object()) {
                    int64_t cr = usage.get_int("cacheReadInputTokens", usage.get_int("prompt_cache_hit_tokens", 0));
                    int64_t it = usage.get_int("inputTokens", usage.get_int("prompt_tokens", 0));
                    if (cr > 0 || it > 0) { sum_cache += cr; sum_in += it; }
                }
                std::string txt = trim_ws(extract_dsh_text(data.at_or_null("message").at_or_null("content")));
                if (!txt.empty()) {
                    Json ex = Json::object();
                    std::string img = extract_first_existing_image(txt);
                    if (!img.empty()) {
                        ex["imagePath"] = img;
                        ex["imageCaption"] = wide_to_utf8(std::filesystem::path(utf8_to_wide(img)).filename().wstring());
                    }
                    if (!pending_ef.as_array().empty()) {
                        ex["editedFiles"] = pending_ef;
                        pending_ef = Json::array();
                        seen_ef.clear();
                    }
                    msgs.push_back({ "dsh:" + session_id + ":" + std::to_string(seq), "agent",
                                     utf8_truncate(txt, 14000), tms, std::move(ex) });
                }
            }
        }

        size_t start = (msgs.size() > static_cast<size_t>(max_msgs)) ? (msgs.size() - static_cast<size_t>(max_msgs)) : 0;
        Json m_arr = Json::array();
        for (size_t i = start; i < msgs.size(); ++i) {
            Json m = Json::object();
            m["external_key"] = msgs[i].ext_key;
            m["role"] = msgs[i].role;
            m["text"] = msgs[i].text;
            m["ts_label"] = epoch_ms_to_hhmm(msgs[i].time_ms);
            m["created_ms"] = msgs[i].time_ms;
            m["model"] = "DeepSeek-V4.1";
            m["extra"] = msgs[i].extra;
            m_arr.push_back(std::move(m));
        }

        bool running = (last_turn_start > last_turn_end) && ((now_epoch_ms() - last_time_ms) < 60000LL);
        out["ok"] = true;
        out["messages"] = std::move(m_arr);
        out["running"] = running;
        out["started_ms"] = last_user_ms > 0 ? last_user_ms : last_time_ms;
        if (running) out["focus"] = "DSH 第 " + std::to_string(std::max(1, latest_turn)) + " 轮工具执行与门禁核验中";
        if (sum_in + sum_cache > 0) {
            out["kv_hit_pct"] = (static_cast<double>(sum_cache) / static_cast<double>(sum_in + sum_cache)) * 100.0;
        }
        out["cache_hit"] = false;
        {
            std::lock_guard<std::mutex> lk(g_dsh_cache_mu);
            g_dsh_cache[session_id] = { zf, cur_mt, cur_sz, now_epoch_ms(), out };
        }
        return out;
}

} // namespace shuji::lb_detail
