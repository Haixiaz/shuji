#pragma once
// Deterministic Isolated Demo Telemetry for Cleanroom Screenshot & Sandbox Mode (SHUJI_ISOLATED_DEMO=1)
#include "live_bridge.hpp"
#include "../common/win_util.hpp"
#include <vector>

namespace shuji::lb_detail {

inline std::vector<LiveEngineQuota> make_isolated_demo_quotas(bool codex_disabled, double* out_global_kv_hit) {
    if (out_global_kv_hit) *out_global_kv_hit = 96.4;
    int64_t now_ms = now_epoch_ms();

    LiveEngineQuota agy;
    agy.key = "AGY"; agy.quota_mode = "dual_5h_7d"; agy.plan_tier = "Google AI Ultra";
    agy.account_name = "Studio Lead"; agy.account_email = "director@shuji.local";
    agy.has_5h = true; agy.has_7d = true; agy.online = true; agy.freshness = "fresh";
    agy.quota_5h_pct = 12; agy.quota_7d_pct = 28; agy.rem_5h_pct = 88; agy.rem_7d_pct = 72;
    agy.kv_hit_pct = 96.4; agy.credits_prompt = 1850; agy.credits_flow = 920; agy.probe_ts_ms = now_ms;
    agy.detail = "[Google AI Ultra] 5H余88% · 7D余72% · 缓存命中 96.4%";

    LiveEngineQuota cdx;
    cdx.key = "Codex"; cdx.quota_mode = "single_7d"; cdx.plan_tier = "Pro";
    cdx.account_name = "Studio Lead"; cdx.account_email = "director@shuji.local";
    cdx.has_5h = false; cdx.has_7d = true; cdx.online = !codex_disabled; cdx.disabled = codex_disabled;
    cdx.freshness = "fresh"; cdx.quota_7d_pct = 24; cdx.rem_7d_pct = 76; cdx.probe_ts_ms = now_ms;
    cdx.detail = "[Pro · 仅7D] 7天余量 76% (已用24%) · 3活跃";

    LiveEngineQuota dsh;
    dsh.key = "DSH"; dsh.quota_mode = "balance_only"; dsh.plan_tier = "DeepSeek API";
    dsh.account_name = "Studio Lead"; dsh.account_email = "~/.dsh · desktop";
    dsh.has_5h = false; dsh.has_7d = false; dsh.has_balance = true; dsh.online = true;
    dsh.freshness = "fresh"; dsh.balance_cny = 128.50; dsh.today_used_cny = 2.40; dsh.probe_ts_ms = now_ms;
    dsh.detail = "账户实时余额 ¥128.50 · 今日消耗 ¥2.40";

    return { agy, cdx, dsh };
}

} // namespace shuji::lb_detail
