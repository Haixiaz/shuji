#include <winsock2.h>
#include <ws2tcpip.h>
#include "lb_internal.hpp"
#include "local_accounts.hpp"
#include "lb_demo_data.hpp"
#include <mutex>
#include <regex>
#include <unordered_map>

namespace shuji {
using namespace lb_detail;

namespace {

double compute_elapsed_burn_rate(int used_pct, int64_t reset_ms, int64_t now_ms,
                                 double win_hours, double min_elapsed_hr, bool& out_is_est) {
    if (reset_ms > now_ms) {
        double rem_hr = static_cast<double>(reset_ms - now_ms) / 3600000.0;
        double elapsed = std::clamp(win_hours - rem_hr, min_elapsed_hr, win_hours);
        out_is_est = false;
        return static_cast<double>(used_pct) / elapsed;
    }
    out_is_est = true;
    return static_cast<double>(used_pct) / win_hours;
}

struct KvSampleCache {
    int64_t mtime_ns = 0;
    uint64_t file_size = 0;
    int64_t tot_in = 0;
    int64_t tot_cache = 0;
};
std::mutex g_kv_mu;
std::unordered_map<std::string, KvSampleCache> g_kv_cache;

void probe_codex_auth_and_ratelimits(
    const std::filesystem::path& user_home,
    const std::string& plan_override,
    int64_t now_ms,
    LiveEngineQuota& cdx,
    bool& out_found_rl)
{
    out_found_rl = false;
    std::error_code ec;
    std::string raw_plan = "pro";
    auto auth_p = user_home / L".codex" / L"auth.json";
    if (std::filesystem::exists(auth_p, ec)) {
        Json aj = Json::parse_or_null(read_text_file(auth_p, 65536));
        std::string mode = to_lower_ascii(aj.get_str("auth_mode"));
        std::string id_tok = aj.at_or_null("tokens").get_str("id_token");
        if (!id_tok.empty()) {
            Json claims = decode_jwt_payload_claims(id_tok);
            cdx.account_name = claims.get_str("name", "Studio Lead");
            cdx.account_email = claims.get_str("email");
            std::string pt = claims.at_or_null("https://api.openai.com/auth").get_str("chatgpt_plan_type");
            if (!pt.empty()) raw_plan = to_lower_ascii(pt);
        } else if (mode == "api_key" || !aj.get_str("OPENAI_API_KEY").empty()) {
            raw_plan = "api";
        }
    }

    // Scan newest rollout JSONL files under ~/.codex/sessions (or sandbox override) for "limit_id":"codex"
    std::string sess_ov = get_env_utf8(L"SHUJI_CODEX_SESSIONS_DIR_OVERRIDE");
    auto sess_root = !sess_ov.empty() ? std::filesystem::path(utf8_to_wide(sess_ov)) : (user_home / L".codex" / L"sessions");
    struct RollFile { std::filesystem::path p; std::filesystem::file_time_type mt; };
    std::vector<RollFile> rolls;
    if (std::filesystem::exists(sess_root, ec)) {
        for (const auto& y : std::filesystem::directory_iterator(sess_root, ec)) {
            if (!y.is_directory()) continue;
            for (const auto& mo : std::filesystem::directory_iterator(y.path(), ec)) {
                if (!mo.is_directory()) continue;
                for (const auto& dy : std::filesystem::directory_iterator(mo.path(), ec)) {
                    if (!dy.is_directory()) continue;
                    for (const auto& f : std::filesystem::directory_iterator(dy.path(), ec)) {
                        if (f.is_regular_file() && f.path().extension() == L".jsonl") {
                            rolls.push_back({ f.path(), std::filesystem::last_write_time(f.path(), ec) });
                        }
                    }
                }
            }
        }
    }
    std::sort(rolls.begin(), rolls.end(), [](const RollFile& a, const RollFile& b) { return a.mt > b.mt; });

    bool saw_5h_win = false;
    bool saw_7d_win = false;
    int best_5h_used = 0;
    int64_t best_5h_rst_ms = 0;
    int best_7d_used = 0;
    int64_t best_7d_rst_ms = 0;
    bool plan_set_from_latest = false;

    for (size_t i = 0; i < rolls.size() && i < 32; ++i) {
        std::string tail = read_tail_file(rolls[i].p, 192 * 1024);
        if (tail.find("\"limit_id\":\"codex\"") == std::string::npos) continue;
        std::vector<std::string> lines;
        {
            std::istringstream iss(tail);
            std::string ln;
            while (std::getline(iss, ln)) {
                if (ln.find("\"limit_id\":\"codex\"") != std::string::npos) lines.push_back(std::move(ln));
            }
        }
        bool file_applied = false;
        for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
            Json ev = Json::parse_or_null(*it);
            const Json& rl = ev.at_or_null("payload").at_or_null("rate_limits");
            if (!rl.is_object() || rl.get_str("limit_id") != "codex") continue;
            std::string rl_plan = to_lower_ascii(rl.get_str("plan_type"));
            if (!rl_plan.empty() && !plan_set_from_latest) {
                raw_plan = rl_plan;
                plan_set_from_latest = true;
            }
            bool rl_exhausted = rl.get_bool("rate_limit_reached", false) ||
                                rl.get_bool("spend_control_reached", false) ||
                                !rl.get_str("rate_limit_reached_type").empty();

            auto merge_win = [&](const Json& w) {
                if (!w.is_object()) return;
                int wmin = static_cast<int>(w.get_int("window_minutes", 0));
                int used = std::clamp(static_cast<int>(std::round(w.get_double("used_percent", 0.0))), 0, 100);
                if (rl_exhausted) used = 100;
                int64_t rst_s = w.get_int("resets_at", 0);
                int64_t rst_ms = (rst_s > 10000000000LL) ? rst_s : (rst_s * 1000LL);
                bool active_win = (rst_ms <= 0 || rst_ms > now_ms);
                int eff_used = active_win ? used : 0;
                int64_t eff_rst = active_win ? rst_ms : 0;
                if (wmin > 0 && wmin <= 360) {
                    saw_5h_win = true;
                    if (eff_rst > best_5h_rst_ms + 60000LL) {
                        best_5h_rst_ms = eff_rst;
                        best_5h_used = eff_used;
                    } else if (std::abs(eff_rst - best_5h_rst_ms) <= 60000LL || best_5h_rst_ms == 0) {
                        if (eff_rst > best_5h_rst_ms) best_5h_rst_ms = eff_rst;
                        best_5h_used = std::max(best_5h_used, eff_used);
                    }
                    file_applied = true;
                } else if (wmin >= 1440) {
                    saw_7d_win = true;
                    if (eff_rst > best_7d_rst_ms + 60000LL) {
                        best_7d_rst_ms = eff_rst;
                        best_7d_used = eff_used;
                    } else if (std::abs(eff_rst - best_7d_rst_ms) <= 60000LL || best_7d_rst_ms == 0) {
                        if (eff_rst > best_7d_rst_ms) best_7d_rst_ms = eff_rst;
                        best_7d_used = std::max(best_7d_used, eff_used);
                    }
                    file_applied = true;
                }
            };
            merge_win(rl.at_or_null("primary"));
            merge_win(rl.at_or_null("secondary"));
            if (file_applied) {
                out_found_rl = true;
                break;
            }
        }
    }
    if (saw_5h_win) { cdx.quota_5h_pct = best_5h_used; cdx.reset_5h_ms = best_5h_rst_ms; }
    if (saw_7d_win) { cdx.quota_7d_pct = best_7d_used; cdx.reset_7d_ms = best_7d_rst_ms; }

    std::string eff_plan = (plan_override == "pro" || plan_override == "plus") ? plan_override : raw_plan;
    if (eff_plan == "plus") {
        cdx.plan_tier = "Plus";
        cdx.quota_mode = "dual_5h_7d";
        cdx.has_5h = true;
        cdx.has_7d = true;
    } else if (eff_plan == "api") {
        cdx.plan_tier = "API";
        cdx.quota_mode = "single_7d";
        cdx.has_5h = false;
        cdx.has_7d = true;
    } else {
        // Pro / prolite / team: 7D window ONLY (unless explicit 5h window was present & no override)
        cdx.plan_tier = (eff_plan == "team") ? "Team" : "Pro";
        bool dual = (plan_override == "auto" && saw_5h_win);
        cdx.quota_mode = dual ? "dual_5h_7d" : "single_7d";
        cdx.has_5h = dual;
        cdx.has_7d = true;
        if (!cdx.has_5h) cdx.quota_5h_pct = 0;
    }
}

} // namespace

std::vector<LiveEngineQuota> LiveBridge::probe_all_engines(
    bool codex_disabled, const std::vector<std::string>& active_agy_cids, double* out_global_kv_hit) {
    if (get_env_utf8(L"SHUJI_ISOLATED_DEMO") == "1") return make_isolated_demo_quotas(codex_disabled, out_global_kv_hit);
    std::vector<LiveEngineQuota> res;
    int64_t now_ms = now_epoch_ms();
    auto kcfg_p = resolve_state_dir() / L"kernel_settings.json";
    KernelSettings kcfg = std::filesystem::exists(kcfg_p)
        ? KernelSettings::from_json(Json::parse_or_null(read_text_file(kcfg_p, 65536)))
        : KernelSettings{};

    // 1. AGY (All tiers: 5H + 7D Dual Window + AI Credits + 7D Pacing)
    AgyLsEndpoint ep = discover_agy_ls();
    LiveEngineQuota agy;
    agy.key = "AGY";
    agy.quota_mode = "dual_5h_7d";
    agy.has_5h = true;
    agy.has_7d = true;
    agy.has_balance = false;
    agy.account_name = kcfg.director_name;
    agy.account_email = kcfg.director_email;
    agy.plan_tier = resolve_agy_plan_tier_label("", "");
    agy.probe_ts_ms = now_ms;
    agy.cooldown_until_ms = read_persisted_cooldown_ms("AGY");
    agy.detail = "AGY LS 未连接";
    agy.freshness = ep.found ? "fresh" : "expired";
    double global_kv = 0.0;

    if (ep.found) {
        agy.online = true;
        auto hdrs = make_agy_headers(ep);
        auto qres = winhttp_post_json(L"127.0.0.1", ep.http_port,
            L"/exa.language_server_pb.LanguageServerService/RetrieveUserQuotaSummary",
            Json::object(), hdrs, 3000);
        if (qres.ok && qres.json.is_object()) {
            std::map<std::string, double> rem;
            std::map<std::string, int64_t> rst;
            extract_quota_windows_ex(qres.json, rem, &rst);
            auto pick_win = [&](const std::vector<std::string>& keys, int& out_used, int64_t& out_rst) {
                for (const auto& k : keys) {
                    for (const auto& [rk, rv] : rem) {
                        if (rk == k || rk.find(k) != std::string::npos) {
                            out_used = std::clamp(static_cast<int>(std::round((1.0 - rv) * 100.0)), 0, 100);
                            if (rst.count(rk)) out_rst = rst[rk];
                            return;
                        }
                    }
                }
            };
            pick_win({ "gemini-5h", "gemini_5h", "5h" }, agy.quota_5h_pct, agy.reset_5h_ms);
            pick_win({ "gemini-weekly", "gemini_weekly", "gemini-7d", "weekly" }, agy.quota_7d_pct, agy.reset_7d_ms);
        }
        agy.rem_5h_pct = std::clamp(100 - agy.quota_5h_pct, 0, 100);
        agy.rem_7d_pct = std::clamp(100 - agy.quota_7d_pct, 0, 100);
        agy.pacing_7d_fast = compute_7d_pacing_fast(agy.quota_7d_pct, agy.reset_7d_ms, now_ms);

        auto ures = winhttp_post_json(L"127.0.0.1", ep.http_port,
            L"/exa.language_server_pb.LanguageServerService/GetUserStatus",
            Json::object(), hdrs, 2500);
        if (ures.ok && ures.json.is_object()) {
            const auto& us = ures.json.at_or_null("userStatus");
            if (us.is_object()) {
                if (!us.get_str("name").empty()) agy.account_name = us.get_str("name");
                if (!us.get_str("email").empty()) agy.account_email = us.get_str("email");
                const auto& ps = us.at_or_null("planStatus");
                if (ps.is_object()) {
                    agy.credits_prompt = ps.get_double("availablePromptCredits", 0.0);
                    agy.credits_flow = ps.get_double("availableFlowCredits", 0.0);
                    std::string raw_p = ps.at_or_null("planInfo").get_str("planName");
                    agy.plan_tier = resolve_agy_plan_tier_label(agy.account_email, raw_p);
                }
            }
        }

        auto brain_dir = resolve_gemini_root() / L"antigravity" / L"brain";
        std::vector<std::string> probe_cids;
        std::set<std::string> seen_cids;
        for (const auto& c : active_agy_cids) {
            if (!c.empty() && !seen_cids.count(c)) { seen_cids.insert(c); probe_cids.push_back(c); }
        }
        std::error_code ec;
        if (std::filesystem::exists(brain_dir, ec)) {
            struct BrainCand { std::string cid; std::filesystem::file_time_type mt; };
            std::vector<BrainCand> recent;
            for (const auto& ent : std::filesystem::directory_iterator(brain_dir, ec)) {
                if (!ent.is_directory()) continue;
                auto tr = ent.path() / L".system_generated" / L"logs" / L"transcript.jsonl";
                if (std::filesystem::exists(tr, ec)) {
                    recent.push_back({ wide_to_utf8(ent.path().filename().wstring()), std::filesystem::last_write_time(tr, ec) });
                }
            }
            std::sort(recent.begin(), recent.end(), [](const BrainCand& a, const BrainCand& b) { return a.mt > b.mt; });
            for (size_t i = 0; i < recent.size() && i < 6; ++i) {
                if (!seen_cids.count(recent[i].cid)) { seen_cids.insert(recent[i].cid); probe_cids.push_back(recent[i].cid); }
            }
        }

        int64_t tot_in = 0, tot_cache = 0;
        for (const auto& cid : probe_cids) {
            auto tr = brain_dir / utf8_to_wide(cid) / L".system_generated" / L"logs" / L"transcript.jsonl";
            WIN32_FILE_ATTRIBUTE_DATA fad{};
            if (!GetFileAttributesExW(tr.c_str(), GetFileExInfoStandard, &fad)) continue;
            ULARGE_INTEGER mt{}, sz{};
            mt.LowPart = fad.ftLastWriteTime.dwLowDateTime; mt.HighPart = fad.ftLastWriteTime.dwHighDateTime;
            sz.LowPart = fad.nFileSizeLow; sz.HighPart = fad.nFileSizeHigh;
            int64_t mt_ns = static_cast<int64_t>(mt.QuadPart) * 100LL;
            uint64_t fsz = sz.QuadPart;
            {
                std::lock_guard<std::mutex> lk(g_kv_mu);
                auto it = g_kv_cache.find(cid);
                if (it != g_kv_cache.end() && it->second.mtime_ns == mt_ns && it->second.file_size == fsz) {
                    tot_in += it->second.tot_in;
                    tot_cache += it->second.tot_cache;
                    continue;
                }
            }
            int64_t cin = 0, ccache = 0;
            std::string tail = read_tail_file(tr, 160 * 1024);
            std::istringstream iss(tail);
            std::string ln;
            int seen = 0;
            while (std::getline(iss, ln)) {
                if (ln.find("\"cache_read_tokens\"") == std::string::npos) continue;
                Json j = Json::parse_or_null(ln);
                int64_t cr = j.get_int("cache_read_tokens", 0);
                int64_t it = j.get_int("input_tokens", 0);
                if (cr > 0 || it > 0) { ccache += cr; cin += it; if (++seen >= 24) break; }
            }
            {
                std::lock_guard<std::mutex> lk(g_kv_mu);
                g_kv_cache[cid] = { mt_ns, fsz, cin, ccache };
            }
            tot_in += cin;
            tot_cache += ccache;
        }
        if (tot_in + tot_cache > 0) {
            global_kv = (static_cast<double>(tot_cache) / static_cast<double>(tot_in + tot_cache)) * 100.0;
            agy.kv_hit_pct = global_kv;
        }

        // True elapsed-window burn-rate calculation based on reset_5h_ms / reset_7d_ms
        agy.burn_rate_5h_pct_hr = compute_elapsed_burn_rate(agy.quota_5h_pct, agy.reset_5h_ms, now_ms, 5.0, 0.25, agy.burn_rate_5h_est);
        agy.burn_rate_7d_pct_hr = compute_elapsed_burn_rate(agy.quota_7d_pct, agy.reset_7d_ms, now_ms, 168.0, 1.0, agy.burn_rate_7d_est);
        if (agy.quota_5h_pct >= 100 || agy.quota_7d_pct >= 100 || agy.cooldown_until_ms > now_ms) {
            agy.disabled = true; agy.online = false; agy.est_exhaust_min = 0;
        } else {
            int est5 = (agy.burn_rate_5h_pct_hr > 0.2)
                ? static_cast<int>(std::round(((100.0 - agy.quota_5h_pct) / agy.burn_rate_5h_pct_hr) * 60.0)) : -1;
            int est7 = (agy.burn_rate_7d_pct_hr > 0.05)
                ? static_cast<int>(std::round(((100.0 - agy.quota_7d_pct) / agy.burn_rate_7d_pct_hr) * 60.0)) : -1;
            if (est5 >= 0 && est7 >= 0) agy.est_exhaust_min = std::min(est5, est7);
            else agy.est_exhaust_min = (est5 >= 0) ? est5 : est7;
        }

        char dbuf[220];
        std::snprintf(dbuf, sizeof(dbuf), "[%s] 5H余%d%% · 7D余%d%%%s · 积分 %.0f · LS:%d",
            agy.plan_tier.c_str(), agy.rem_5h_pct, agy.rem_7d_pct,
            agy.pacing_7d_fast ? " (7D偏快)" : "", agy.credits_prompt + agy.credits_flow, ep.http_port);
        agy.detail = dbuf;
    }

    // 2. Codex (Pro = 7D Only; Plus = 5H + 7D Dual Window)
    LiveEngineQuota cdx;
    cdx.key = "Codex";
    cdx.account_name = kcfg.director_name;
    cdx.account_email = kcfg.director_email;
    cdx.probe_ts_ms = now_ms;
    cdx.cooldown_until_ms = read_persisted_cooldown_ms("Codex");
    cdx.disabled = codex_disabled;
    cdx.freshness = "expired";
    cdx.detail = "Codex 本地会话未发现";
    {
        auto user_home = std::filesystem::path(utf8_to_wide(get_env_utf8(L"USERPROFILE")));
        bool has_sess_ov = !get_env_utf8(L"SHUJI_CODEX_SESSIONS_DIR_OVERRIDE").empty();
        auto tui_log = user_home / L".codex" / L"log" / L"codex-tui.log";
        std::error_code ec;
        if (!has_sess_ov && cdx.cooldown_until_ms <= now_ms && std::filesystem::exists(tui_log, ec)) {
            std::string log_tail = read_tail_file(tui_log, 96 * 1024);
            int64_t log_cd = parse_rate_limit_cooldown_ms(log_tail, now_ms);
            if (log_cd > now_ms && (log_tail.find("resets_at") != std::string::npos || log_tail.find("limit reached|") != std::string::npos)) {
                cdx.cooldown_until_ms = log_cd;
            }
        }
        bool found_real_rl = false;
        probe_codex_auth_and_ratelimits(user_home, kcfg.codex_plan_override, now_ms, cdx, found_real_rl);
        int active_cnt = 0;
        int64_t tokens_5h = 0, tokens_7d = 0;
        auto codex_db = user_home / L".codex" / L"state_5.sqlite";
        if (!has_sess_ov && std::filesystem::exists(codex_db, ec)) {
            sqlite3* ro = nullptr;
            if (sqlite3_open_v2(wide_to_utf8(codex_db.wstring()).c_str(), &ro, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK) {
                sqlite3_busy_timeout(ro, 150);
                int64_t now_s = now_ms / 1000LL;
                sqlite3_stmt* st = nullptr;
                const char* sql =
                    "SELECT COUNT(*), "
                    "COALESCE(SUM(CASE WHEN updated_at >= ? THEN tokens_used ELSE 0 END), 0), "
                    "COALESCE(SUM(CASE WHEN updated_at >= ? THEN tokens_used ELSE 0 END), 0) "
                    "FROM threads WHERE archived=0;";
                if (sqlite3_prepare_v2(ro, sql, -1, &st, nullptr) == SQLITE_OK) {
                    sqlite3_bind_int64(st, 1, now_s - 5 * 3600);
                    sqlite3_bind_int64(st, 2, now_s - 7 * 86400);
                    if (sqlite3_step(st) == SQLITE_ROW) {
                        active_cnt = sqlite3_column_int(st, 0);
                        tokens_5h = sqlite3_column_int64(st, 1);
                        tokens_7d = sqlite3_column_int64(st, 2);
                        if (!found_real_rl) {
                            if (cdx.has_5h) cdx.quota_5h_pct = std::clamp(static_cast<int>(std::round((tokens_5h / 25000000.0) * 100.0)), 0, 100);
                            cdx.quota_7d_pct = std::clamp(static_cast<int>(std::round((tokens_7d / 180000000.0) * 100.0)), 0, 100);
                        }
                        cdx.freshness = "fresh";
                    }
                    sqlite3_finalize(st);
                }
                sqlite3_close(ro);
            }
        }
        if (found_real_rl) cdx.freshness = "fresh";
        cdx.rem_5h_pct = cdx.has_5h ? std::clamp(100 - cdx.quota_5h_pct, 0, 100) : 100;
        cdx.rem_7d_pct = std::clamp(100 - cdx.quota_7d_pct, 0, 100);
        cdx.pacing_7d_fast = compute_7d_pacing_fast(cdx.quota_7d_pct, cdx.reset_7d_ms, now_ms);
        cdx.burn_rate_7d_pct_hr = compute_elapsed_burn_rate(cdx.quota_7d_pct, cdx.reset_7d_ms, now_ms, 168.0, 1.0, cdx.burn_rate_7d_est);
        cdx.burn_rate_5h_pct_hr = cdx.has_5h
            ? compute_elapsed_burn_rate(cdx.quota_5h_pct, cdx.reset_5h_ms, now_ms, 5.0, 0.25, cdx.burn_rate_5h_est)
            : cdx.burn_rate_7d_pct_hr;
        if (!cdx.has_5h) cdx.burn_rate_5h_est = cdx.burn_rate_7d_est;

        bool exhausted = ((cdx.has_5h && cdx.quota_5h_pct >= 100) || (cdx.has_7d && cdx.quota_7d_pct >= 100) || cdx.cooldown_until_ms > now_ms);
        cdx.disabled = codex_disabled || exhausted;
        cdx.online = !cdx.disabled && (found_real_rl || active_cnt > 0);
        if (exhausted) {
            cdx.est_exhaust_min = 0;
        } else if (cdx.has_5h && cdx.burn_rate_5h_pct_hr > 0.2) {
            cdx.est_exhaust_min = static_cast<int>(std::round(((100.0 - cdx.quota_5h_pct) / cdx.burn_rate_5h_pct_hr) * 60.0));
        } else if (cdx.burn_rate_7d_pct_hr > 0.05) {
            cdx.est_exhaust_min = static_cast<int>(std::round(((100.0 - cdx.quota_7d_pct) / cdx.burn_rate_7d_pct_hr) * 60.0));
        }

        std::string prefix;
        if (cdx.cooldown_until_ms > now_ms) prefix = "429冷却至 " + epoch_ms_to_hhmm(cdx.cooldown_until_ms) + " · ";
        else if (cdx.quota_7d_pct >= 100) prefix = "7D周额耗尽熔断 · ";
        else if (cdx.has_5h && cdx.quota_5h_pct >= 100) prefix = "5H额度耗尽熔断 · ";
        else if (codex_disabled) prefix = "已手动停用 · ";

        char buf[200];
        if (cdx.has_5h) {
            std::snprintf(buf, sizeof(buf), "[%s] 5H余%d%% · 7D余%d%% · %d活跃",
                          cdx.plan_tier.c_str(), cdx.rem_5h_pct, cdx.rem_7d_pct, active_cnt);
        } else {
            std::snprintf(buf, sizeof(buf), "[%s · 仅7D] 7天余量 %d%% (已用%d%%) · %d活跃",
                          cdx.plan_tier.c_str(), cdx.rem_7d_pct, cdx.quota_7d_pct, active_cnt);
        }
        cdx.detail = prefix + buf;
    }

    // 3. DSH (Balance & Today Spend ONLY — NO 5H/7D Quota Percentage!)
    LiveEngineQuota dsh;
    dsh.key = "DSH";
    dsh.quota_mode = "balance_only";
    dsh.plan_tier = "DeepSeek API";
    dsh.account_name = kcfg.director_name;
    dsh.account_email = wide_to_utf8(resolve_dsh_home().wstring());
    dsh.has_5h = false;
    dsh.has_7d = false;
    dsh.has_balance = true;
    dsh.low_balance_warn_cny = kcfg.dsh_low_balance_cny;
    dsh.probe_ts_ms = now_ms;
    dsh.cooldown_until_ms = read_persisted_cooldown_ms("DSH");
    dsh.detail = "DSH 本地余额未读取";
    dsh.freshness = "expired";
    {
        bool push_up = probe_localhost_tcp(47833, 200);
        auto dsh_root = resolve_dsh_home();
        auto f1 = dsh_root / L"balance-sticker-usage.json";
        auto f2 = dsh_root / L".dshw-usage.json";
        Json u;
        if (std::filesystem::exists(f1)) u = Json::parse_or_null(read_text_file(f1, 65536));
        if (!u.is_object() && std::filesystem::exists(f2)) u = Json::parse_or_null(read_text_file(f2, 65536));
        auto f_probe = resolve_state_dir() / L"dsh_live_balance_probe.json";
        Json bp = std::filesystem::exists(f_probe) ? Json::parse_or_null(read_text_file(f_probe, 16384)) : Json::object();
        double bal = u.is_object() ? u.get_double("lastBalance", 0.0) : 0.0;
        double used = u.is_object() ? (u.contains("used") ? u.get_double("used", 0.0) : u.get_double("todayUsage", 0.0)) : 0.0;
        if (bp.is_object() && bp.contains("balance_cny")) { bal = bp.get_double("balance_cny", bal); dsh.online = true; }

        dsh.online = (push_up || u.is_object() || bp.contains("balance_cny")) && (dsh.cooldown_until_ms <= now_ms);
        dsh.disabled = (dsh.cooldown_until_ms > now_ms);
        dsh.freshness = (push_up || bp.contains("balance_cny")) ? "fresh" : (u.is_object() ? "old" : "expired");
        if (u.is_object() || bp.contains("balance_cny")) {
            dsh.balance_cny = bal;
            dsh.today_used_cny = used;
            dsh.quota_5h_pct = 0;
            dsh.quota_7d_pct = 0;
            if (bal <= 0.0 && used > 0.0) {
                dsh.disabled = true;
                dsh.online = false;
                dsh.est_exhaust_min = 0;
            }
            char buf[180];
            std::snprintf(buf, sizeof(buf), "余额 ¥%.2f · 今日 ¥%.2f%s · :47833 %s",
                bal, used, (bal > 0.0 && bal < dsh.low_balance_warn_cny) ? " (低额预警)" : "",
                push_up ? "在线" : "就绪");
            dsh.detail = buf;
        } else if (push_up) {
            dsh.detail = "DSH :47833 推送端在线";
        }
    }

    if (out_global_kv_hit) *out_global_kv_hit = global_kv;
    res.push_back(std::move(agy));
    res.push_back(std::move(cdx));
    res.push_back(std::move(dsh));
    return res;
}

} // namespace shuji
