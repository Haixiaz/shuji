#include <winsock2.h>
#include "lb_internal.hpp"
#include "local_accounts.hpp"
#include "guard_hook.hpp"
#include "../common/win_util.hpp"
#include <algorithm>
#include <cstdio>

namespace shuji {

Json KernelSettings::to_json() const {
    Json j = Json::object();
    j["director_name"] = director_name;
    j["director_handle"] = director_handle;
    j["director_email"] = director_email;
    j["director_title"] = director_title;
    j["quota_display_mode"] = quota_display_mode;
    j["codex_plan_override"] = codex_plan_override;
    j["dsh_low_balance_cny"] = dsh_low_balance_cny;
    j["relay_5h_pct"] = relay_5h_pct;
    j["relay_7d_pct"] = relay_7d_pct;
    j["send_key_mode"] = send_key_mode;
    j["queue_mode"] = queue_mode;
    j["default_exec_mode"] = default_exec_mode;
    j["prevent_sleep"] = prevent_sleep;
    j["close_to_tray"] = close_to_tray;
    j["tide_companion_enabled"] = tide_companion_enabled;
    j["play_intro_on_launch"] = play_intro_on_launch;
    j["ui_language"] = ui_language;
    j["guard_ask_enabled"] = guard_ask.enabled;
    j["ask_recursive_delete"] = guard_ask.ask_recursive_delete;
    j["ask_git_destructive"] = guard_ask.ask_git_destructive;
    j["ask_remote_pipe_exec"] = guard_ask.ask_remote_pipe_exec;
    j["ask_sys_reg_proc"] = guard_ask.ask_sys_reg_proc;
    return j;
}

KernelSettings KernelSettings::from_json(const Json& j) {
    KernelSettings s;
    if (!j.is_object()) return s;
    s.director_name = j.get_str("director_name", s.director_name);
    s.director_handle = j.get_str("director_handle", s.director_handle);
    s.director_email = j.get_str("director_email", s.director_email);
    s.director_title = j.get_str("director_title", s.director_title);
    s.quota_display_mode = j.get_str("quota_display_mode", s.quota_display_mode);
    if (s.quota_display_mode != "remaining" && s.quota_display_mode != "used") s.quota_display_mode = "remaining";
    s.codex_plan_override = j.get_str("codex_plan_override", s.codex_plan_override);
    if (s.codex_plan_override != "auto" && s.codex_plan_override != "pro" && s.codex_plan_override != "plus") s.codex_plan_override = "auto";
    s.dsh_low_balance_cny = std::clamp(j.get_double("dsh_low_balance_cny", s.dsh_low_balance_cny), 1.0, 500.0);
    s.relay_5h_pct = std::clamp(static_cast<int>(j.get_int("relay_5h_pct", s.relay_5h_pct)), 50, 100);
    s.relay_7d_pct = std::clamp(static_cast<int>(j.get_int("relay_7d_pct", s.relay_7d_pct)), 60, 100);
    s.send_key_mode = j.get_str("send_key_mode", s.send_key_mode);
    s.queue_mode = j.get_str("queue_mode", s.queue_mode);
    s.default_exec_mode = j.get_str("default_exec_mode", s.default_exec_mode);
    s.prevent_sleep = j.get_bool("prevent_sleep", s.prevent_sleep);
    s.close_to_tray = j.get_bool("close_to_tray", s.close_to_tray);
    s.tide_companion_enabled = j.get_bool("tide_companion_enabled", s.tide_companion_enabled);
    s.play_intro_on_launch = j.get_bool("play_intro_on_launch", s.play_intro_on_launch);
    s.ui_language = j.get_str("ui_language", (GetUserDefaultUILanguage() == 0x0804) ? "zh-CN" : "en-US");
    if (s.ui_language != "zh-CN" && s.ui_language != "en-US") s.ui_language = "en-US";
    s.guard_ask.enabled = j.get_bool("guard_ask_enabled", true);
    s.guard_ask.ask_recursive_delete = j.get_bool("ask_recursive_delete", true);
    s.guard_ask.ask_git_destructive = j.get_bool("ask_git_destructive", true);
    s.guard_ask.ask_remote_pipe_exec = j.get_bool("ask_remote_pipe_exec", true);
    s.guard_ask.ask_sys_reg_proc = j.get_bool("ask_sys_reg_proc", true);
    return s;
}

void LocalAccountManager::init(const std::filesystem::path& state_dir) {
    std::lock_guard<std::mutex> lk(mu_);
    state_dir_ = state_dir;
    std::error_code ec;
    std::filesystem::create_directories(vault_dir(), ec);
    std::filesystem::create_directories(avatar_dir(), ec);
    load_from_disk_locked();
}

void LocalAccountManager::load_from_disk_locked() {
    if (std::filesystem::exists(settings_path())) {
        settings_ = KernelSettings::from_json(Json::parse_or_null(read_text_file(settings_path(), 65536)));
    } else {
        save_settings_locked();
    }
    if (std::filesystem::exists(accounts_path())) {
        accounts_store_ = Json::parse_or_null(read_text_file(accounts_path(), 256 * 1024));
    }
    if (!accounts_store_.is_object()) {
        accounts_store_ = Json::object();
        accounts_store_["saved_accounts"] = Json::array();
    }
    // Plan A : purge dead legacy AGY fake override key if present
    if (accounts_store_.contains("active_override_AGY")) {
        Json clean = Json::object();
        for (const auto& [k, v] : accounts_store_.as_object()) {
            if (k != "active_override_AGY") clean[k] = v;
        }
        accounts_store_ = std::move(clean);
    }
    ensure_builtin_backups_locked();
}

void LocalAccountManager::save_settings_locked() const {
    write_text_file(settings_path(), settings_.to_json().dump() + "\n");
}

void LocalAccountManager::save_accounts_locked() const {
    write_text_file(accounts_path(), accounts_store_.dump() + "\n");
}

KernelSettings LocalAccountManager::get_settings() const {
    std::lock_guard<std::mutex> lk(mu_);
    return settings_;
}

Json LocalAccountManager::update_settings(const Json& patch) {
    std::lock_guard<std::mutex> lk(mu_);
    if (!patch.is_object()) {
        Json r = settings_.to_json(); r["ok"] = true; return r;
    }
    for (const auto& [k, v] : patch.as_object()) {
        if (v.is_string() && GuardHook::is_claude_token(v.as_string())) {
            Json e = Json::object();
            e["ok"] = false;
            e["rule_id"] = "CLAUDE_FIREWALL_BLOCK";
            e["error"] = "命中三端纯净引擎防火墙：设置项仅支持 AGY / Codex / DSH。";
            return e;
        }
    }
    Json cur = settings_.to_json();
    for (const auto& [k, v] : patch.as_object()) cur[k] = v;
    settings_ = KernelSettings::from_json(cur);
    save_settings_locked();
    Json out = settings_.to_json();
    out["ok"] = true;
    return out;
}

Json LocalAccountManager::sync_and_list_accounts(const std::vector<LiveEngineQuota>& live_tel) {
    std::lock_guard<std::mutex> lk(mu_);
    ensure_builtin_backups_locked();
    auto find_tel = [&](const std::string& k) -> const LiveEngineQuota* {
        for (const auto& t : live_tel) if (t.key == k) return &t;
        return nullptr;
    };

    Json out_arr = Json::array();
    std::vector<std::string> seen_ids;
    auto push_acc = [&](Json a) {
        std::string aid = a.get_str("id");
        if (aid.empty() || std::find(seen_ids.begin(), seen_ids.end(), aid) != seen_ids.end()) return;
        if (GuardHook::is_claude_token(a.get_str("platform")) || GuardHook::is_claude_token(a.get_str("plan_tier"))) return;
        seen_ids.push_back(aid);
        out_arr.push_back(std::move(a));
    };

    // 1. Discover AGY accounts (each account pulls its own Google OAuth profilePictureUrl!)
    const LiveEngineQuota* t_agy = find_tel("AGY");
    auto ui_acc_p = resolve_dsh_root() / L".cache" / L"ui-shell-state" / L"accounts_v1.json";
    Json ui_acc = std::filesystem::exists(ui_acc_p) ? Json::parse_or_null(read_text_file(ui_acc_p, 512 * 1024)) : Json::object();
    std::string active_agy_email = ui_acc.get_str("activeAccountEmail", t_agy ? t_agy->account_email : settings_.director_email);
    if (ui_acc.at_or_null("accounts").is_object()) {
        for (const auto& [em, obj] : ui_acc.at_or_null("accounts").as_object()) {
            if (!obj.is_object()) continue;
            std::string av = resolve_account_avatar_locked("agy:" + em, obj.get_str("profilePictureUrl"));
            bool is_act = (to_lower_ascii(em) == to_lower_ascii(active_agy_email));
            Json a = Json::object();
            a["id"] = "agy_" + sha256_hex(em.data(), em.size()).substr(0, 10);
            a["platform"] = "AGY";
            a["name"] = obj.get_str("name", t_agy && !t_agy->account_name.empty() ? t_agy->account_name : settings_.director_name);
            a["email"] = em;
            a["plan_tier"] = (is_act && t_agy && !t_agy->plan_tier.empty()) ? t_agy->plan_tier : obj.get_str("tierName", "Google AI Ultra");
            a["quota_mode"] = "dual_5h_7d";
            a["active"] = is_act;
            a["online"] = is_act ? (t_agy ? t_agy->online : true) : false;
            a["used_5h_pct"] = is_act && t_agy ? t_agy->quota_5h_pct : 0;
            a["used_7d_pct"] = is_act && t_agy ? t_agy->quota_7d_pct : 0;
            a["rem_5h_pct"] = is_act && t_agy ? t_agy->rem_5h_pct : 100;
            a["rem_7d_pct"] = is_act && t_agy ? t_agy->rem_7d_pct : 100;
            a["pacing_7d_fast"] = is_act && t_agy ? t_agy->pacing_7d_fast : false;
            a["credits"] = is_act && t_agy ? (t_agy->credits_prompt + t_agy->credits_flow) : 0.0;
            a["avatar_path"] = av;
            a["builtin_live"] = true;
            a["readonly_host_managed"] = true;
            a["switchable"] = false;
            a["switch_mode"] = "host_readonly";
            a["host_note"] = "宿主当前登录（只读跟随）";
            push_acc(std::move(a));
        }
    }
    if (seen_ids.empty()) {
        Json a = Json::object();
        std::string em = (t_agy && !t_agy->account_email.empty()) ? t_agy->account_email : settings_.director_email;
        a["id"] = "agy_" + sha256_hex(em.data(), em.size()).substr(0, 10);
        a["platform"] = "AGY";
        a["name"] = (t_agy && !t_agy->account_name.empty()) ? t_agy->account_name : settings_.director_name;
        a["email"] = em;
        a["plan_tier"] = (t_agy && !t_agy->plan_tier.empty()) ? t_agy->plan_tier : "Google AI Ultra";
        a["quota_mode"] = "dual_5h_7d";
        a["active"] = true;
        a["online"] = t_agy ? t_agy->online : false;
        a["used_5h_pct"] = t_agy ? t_agy->quota_5h_pct : 0;
        a["used_7d_pct"] = t_agy ? t_agy->quota_7d_pct : 0;
        a["rem_5h_pct"] = t_agy ? t_agy->rem_5h_pct : 100;
        a["rem_7d_pct"] = t_agy ? t_agy->rem_7d_pct : 100;
        a["pacing_7d_fast"] = t_agy ? t_agy->pacing_7d_fast : false;
        a["credits"] = t_agy ? (t_agy->credits_prompt + t_agy->credits_flow) : 0.0;
        a["avatar_path"] = "";
        a["builtin_live"] = true;
        a["readonly_host_managed"] = true;
        a["switchable"] = false;
        a["switch_mode"] = "host_readonly";
        a["host_note"] = "宿主当前登录（只读跟随）";
        push_acc(std::move(a));
    }

    // 2. Discover Codex builtin_live account (~/.codex/auth.json & immutable backup state/codex_builtin_live_auth.json)
    std::string live_cdx_raw = read_text_file(resolve_codex_live_auth_path(), 256 * 1024);
    std::string live_cdx_sha = live_cdx_raw.empty() ? std::string() : sha256_hex(live_cdx_raw.data(), live_cdx_raw.size());
    std::string bak_cdx_raw = read_text_file(codex_builtin_backup_path(), 256 * 1024);
    std::string bak_cdx_sha = bak_cdx_raw.empty() ? std::string() : sha256_hex(bak_cdx_raw.data(), bak_cdx_raw.size());
    bool cdx_builtin_active = (bak_cdx_sha.empty() || live_cdx_sha == bak_cdx_sha);
    const LiveEngineQuota* t_cdx = find_tel("Codex");
    {
        auto cdx_auth = std::filesystem::exists(codex_builtin_backup_path()) ? codex_builtin_backup_path() : resolve_codex_live_auth_path();
        std::string b_acc, b_em;
        parse_codex_auth_identity(cdx_auth, b_acc, b_em);
        std::string em = !b_em.empty() ? b_em : ((t_cdx && !t_cdx->account_email.empty()) ? t_cdx->account_email : settings_.director_email);
        std::string nm = (t_cdx && !t_cdx->account_name.empty()) ? t_cdx->account_name : settings_.director_name;
        std::string tier = (t_cdx && !t_cdx->plan_tier.empty()) ? t_cdx->plan_tier : "Pro";
        std::string qmode = (t_cdx && !t_cdx->quota_mode.empty()) ? t_cdx->quota_mode : "single_7d";
        std::string cdx_pic = resolve_account_avatar_locked("codex:" + em, extract_codex_auth_picture(cdx_auth));
        Json c = Json::object();
        c["id"] = "codex_builtin_live";
        c["platform"] = "Codex";
        c["name"] = nm;
        c["email"] = em;
        c["account_id"] = b_acc;
        c["plan_tier"] = tier;
        c["quota_mode"] = qmode;
        c["active"] = cdx_builtin_active;
        c["online"] = t_cdx ? (t_cdx->online && !t_cdx->disabled) : false;
        c["disabled"] = t_cdx ? t_cdx->disabled : false;
        c["used_5h_pct"] = t_cdx ? t_cdx->quota_5h_pct : 0;
        c["used_7d_pct"] = t_cdx ? t_cdx->quota_7d_pct : 0;
        c["rem_5h_pct"] = t_cdx ? t_cdx->rem_5h_pct : 100;
        c["rem_7d_pct"] = t_cdx ? t_cdx->rem_7d_pct : 100;
        c["pacing_7d_fast"] = t_cdx ? t_cdx->pacing_7d_fast : false;
        c["avatar_path"] = cdx_pic;
        c["builtin_live"] = true;
        c["readonly_host_managed"] = false;
        c["switchable"] = true;
        c["switch_mode"] = "real_file_swap";
        push_acc(std::move(c));
    }

    // 3. Discover DSH builtin_live balance account (immutable backup state/dsh_builtin_live_credentials.yaml)
    std::string live_dsh_raw = read_text_file(resolve_dsh_live_creds_path(), 256 * 1024);
    std::string live_dsh_sha = live_dsh_raw.empty() ? std::string() : sha256_hex(live_dsh_raw.data(), live_dsh_raw.size());
    std::string bak_dsh_raw = read_text_file(dsh_builtin_backup_path(), 256 * 1024);
    std::string bak_dsh_sha = bak_dsh_raw.empty() ? std::string() : sha256_hex(bak_dsh_raw.data(), bak_dsh_raw.size());
    bool dsh_builtin_active = (bak_dsh_sha.empty() || live_dsh_sha == bak_dsh_sha);
    const LiveEngineQuota* t_dsh = find_tel("DSH");
    {
        std::string active_dsh_prof = accounts_store_.get_str("active_dsh_profile", "desktop");
        std::string dsh_pic = resolve_account_avatar_locked("dsh:desktop", discover_dsh_profile_avatar("desktop"));
        Json d = Json::object();
        d["id"] = "dsh_builtin_live";
        d["platform"] = "DSH";
        d["name"] = settings_.director_name;
        d["email"] = (get_env_utf8(L"SHUJI_ISOLATED_DEMO") == "1")
            ? std::string("~/.dsh · desktop")
            : (wide_to_utf8(lb_detail::resolve_dsh_home().wstring()) + " · " + (dsh_builtin_active ? active_dsh_prof : std::string("desktop")));
        d["plan_tier"] = "DeepSeek API";
        d["quota_mode"] = "balance_only";
        d["active"] = dsh_builtin_active;
        d["online"] = t_dsh ? t_dsh->online : false;
        d["balance_cny"] = t_dsh ? t_dsh->balance_cny : 0.0;
        d["today_used_cny"] = t_dsh ? t_dsh->today_used_cny : 0.0;
        d["low_balance_warn"] = t_dsh ? (t_dsh->balance_cny > 0.0 && t_dsh->balance_cny < settings_.dsh_low_balance_cny) : false;
        d["avatar_path"] = dsh_pic;
        d["builtin_live"] = true;
        d["readonly_host_managed"] = false;
        d["switchable"] = true;
        d["switch_mode"] = "real_yaml_swap";
        push_acc(std::move(d));
    }

    // 4. Append user-saved Codex / DSH local account snapshots (active state reflects live file SHA-256!)
    const Json& saved = accounts_store_.at_or_null("saved_accounts");
    if (saved.is_array()) {
        for (const auto& sa : saved.as_array()) {
            if (!sa.is_object()) continue;
            std::string plat = sa.get_str("platform");
            if (plat != "Codex" && plat != "DSH") continue;
            Json item = sa;
            std::string vf = item.get_str("vault_file");
            bool is_act = false;
            if (!vf.empty()) {
                std::string vraw = read_text_file(utf8_to_wide(vf), 256 * 1024);
                std::string vsha = vraw.empty() ? std::string() : sha256_hex(vraw.data(), vraw.size());
                if (plat == "Codex" && !live_cdx_sha.empty() && vsha == live_cdx_sha) is_act = true;
                if (plat == "DSH" && !live_dsh_sha.empty() && vsha == live_dsh_sha) is_act = true;
            }
            item["active"] = is_act;
            item["builtin_live"] = false;
            item["readonly_host_managed"] = false;
            item["switchable"] = true;
            item["switch_mode"] = (plat == "Codex") ? "real_file_swap" : "real_yaml_swap";
            if (is_act && plat == "Codex" && t_cdx) {
                item["online"] = t_cdx->online && !t_cdx->disabled;
                item["used_5h_pct"] = t_cdx->quota_5h_pct;
                item["used_7d_pct"] = t_cdx->quota_7d_pct;
                item["rem_5h_pct"] = t_cdx->rem_5h_pct;
                item["rem_7d_pct"] = t_cdx->rem_7d_pct;
            } else if (is_act && plat == "DSH" && t_dsh) {
                item["online"] = t_dsh->online;
                item["balance_cny"] = t_dsh->balance_cny;
                item["today_used_cny"] = t_dsh->today_used_cny;
            }
            std::string av = item.get_str("avatar_path");
            if (av.empty() && plat == "Codex" && !vf.empty()) {
                av = resolve_account_avatar_locked("codex_snap:" + item.get_str("id"), extract_codex_auth_picture(utf8_to_wide(vf)));
            }
            item["avatar_path"] = av;
            push_acc(std::move(item));
        }
    }

    accounts_store_["last_synced_accounts"] = out_arr;
    save_accounts_locked();
    return out_arr;
}

Json LocalAccountManager::list_accounts_cached() const {
    std::lock_guard<std::mutex> lk(mu_);
    const Json& arr = accounts_store_.at_or_null("last_synced_accounts");
    return arr.is_array() ? arr : Json::array();
}

Json LocalAccountManager::snapshot_or_add_account(const Json& params, const std::vector<LiveEngineQuota>& live_tel) {
    std::string plat = params.get_str("platform", "Codex");
    std::string label = params.get_str("name");
    std::string email = params.get_str("email");
    std::string tier = params.get_str("plan_tier");
    auto cw = GuardHook::check_claude_wall("local_account_add", plat + " " + label + " " + email + " " + tier);
    if (!cw.allowed || (plat != "AGY" && plat != "Codex" && plat != "DSH")) {
        Json e = Json::object();
        e["ok"] = false;
        e["rule_id"] = "CLAUDE_FIREWALL_BLOCK";
        e["error"] = "本地账号库物理锁死仅支持 AGY / Codex / DSH 三端。";
        return e;
    }
    if (plat == "AGY") {
        Json e = Json::object();
        e["ok"] = false;
        e["error_code"] = "HOST_MANAGED_READONLY";
        e["error"] = "Antigravity 账号由宿主进程加密托管（只读跟随），无需在枢机登记伪快照；请直接聚焦宿主窗口切号。";
        return e;
    }

    std::lock_guard<std::mutex> lk(mu_);
    ensure_builtin_backups_locked();
    const LiveEngineQuota* tel = nullptr;
    for (const auto& t : live_tel) if (t.key == plat) tel = &t;

    if (label.empty()) label = (tel && !tel->account_name.empty()) ? (tel->account_name + " (快照)") : (settings_.director_name + " 备用槽");
    if (email.empty()) {
        if (plat == "DSH") email = wide_to_utf8(lb_detail::resolve_dsh_home().wstring()) + " · " + label;
        else email = (tel && !tel->account_email.empty()) ? tel->account_email : settings_.director_email;
    }
    if (tier.empty()) {
        tier = (plat == "Codex") ? ((tel && !tel->plan_tier.empty()) ? tel->plan_tier : "Plus") : "DeepSeek API";
    }

    std::string raw_key = plat + "|" + email + "|" + label + "|" + std::to_string(now_epoch_ms());
    std::string slot_id = to_lower_ascii(plat) + "_snap_" + sha256_hex(raw_key.data(), raw_key.size()).substr(0, 8);

    std::string vault_file, av_path;
    std::error_code ec;
    if (plat == "Codex") {
        auto dst = vault_dir() / utf8_to_wide(slot_id + "_codex_auth.json");
        if (params.at_or_null("auth_json").is_object()) {
            write_text_file(dst, params.at_or_null("auth_json").dump() + "\n");
        } else if (!params.get_str("auth_json").empty()) {
            write_text_file(dst, params.get_str("auth_json"));
        } else {
            auto src = !params.get_str("source_auth_path").empty()
                ? std::filesystem::path(utf8_to_wide(params.get_str("source_auth_path")))
                : resolve_codex_live_auth_path();
            if (std::filesystem::exists(src, ec)) {
                std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
            }
        }
        if (std::filesystem::exists(dst, ec)) {
            vault_file = wide_to_utf8(dst.wstring());
            av_path = resolve_account_avatar_locked("codex_snap:" + slot_id, extract_codex_auth_picture(dst));
            std::string p_acc, p_em;
            if (parse_codex_auth_identity(dst, p_acc, p_em) && !p_em.empty() && params.get_str("email").empty()) {
                email = p_em;
            }
        }
    } else if (plat == "DSH") {
        auto dst = vault_dir() / utf8_to_wide(slot_id + "_dsh_credentials.yaml");
        std::string explicit_yaml = params.get_str("credentials_yaml");
        std::string explicit_key = params.get_str("api_key");
        if (!explicit_yaml.empty()) {
            write_text_file(dst, explicit_yaml);
        } else if (!explicit_key.empty()) {
            std::string base = read_text_file(resolve_dsh_live_creds_path(), 128 * 1024);
            write_text_file(dst, patch_dsh_yaml_key(base, explicit_key));
        } else {
            auto src = resolve_dsh_live_creds_path();
            if (std::filesystem::exists(src, ec)) {
                std::filesystem::copy_file(src, dst, std::filesystem::copy_options::overwrite_existing, ec);
            }
        }
        if (std::filesystem::exists(dst, ec)) vault_file = wide_to_utf8(dst.wstring());
    }
    if (!params.get_str("avatar_url").empty()) {
        av_path = resolve_account_avatar_locked(slot_id, params.get_str("avatar_url"));
    }

    Json rec = Json::object();
    rec["id"] = slot_id;
    rec["platform"] = plat;
    rec["name"] = label;
    rec["email"] = email;
    rec["plan_tier"] = tier;
    rec["quota_mode"] = (plat == "DSH") ? "balance_only" : ((to_lower_ascii(tier) == "pro") ? "single_7d" : "dual_5h_7d");
    rec["used_5h_pct"] = tel ? tel->quota_5h_pct : 0;
    rec["used_7d_pct"] = tel ? tel->quota_7d_pct : 0;
    rec["rem_5h_pct"] = tel ? tel->rem_5h_pct : 100;
    rec["rem_7d_pct"] = tel ? tel->rem_7d_pct : 100;
    rec["balance_cny"] = tel ? tel->balance_cny : 0.0;
    rec["today_used_cny"] = tel ? tel->today_used_cny : 0.0;
    rec["avatar_path"] = av_path;
    rec["vault_file"] = vault_file;
    rec["switchable"] = true;
    rec["readonly_host_managed"] = false;
    rec["saved_at"] = now_iso8601();

    Json arr = accounts_store_.at_or_null("saved_accounts");
    if (!arr.is_array()) arr = Json::array();
    arr.push_back(rec);
    accounts_store_["saved_accounts"] = std::move(arr);
    save_accounts_locked();

    Json out = Json::object();
    out["ok"] = true;
    out["account"] = rec;
    return out;
}

Json LocalAccountManager::remove_account(const std::string& account_id) {
    std::lock_guard<std::mutex> lk(mu_);
    const Json& saved = accounts_store_.at_or_null("saved_accounts");
    if (!saved.is_array()) {
        Json e = Json::object(); e["ok"] = false; e["error"] = "no saved snapshots"; return e;
    }
    Json next = Json::array();
    bool removed = false;
    for (const auto& sa : saved.as_array()) {
        if (sa.get_str("id") == account_id) {
            std::string vf = sa.get_str("vault_file");
            if (!vf.empty()) { std::error_code ec; std::filesystem::remove(utf8_to_wide(vf), ec); }
            removed = true;
        } else {
            next.push_back(sa);
        }
    }
    accounts_store_["saved_accounts"] = std::move(next);
    save_accounts_locked();
    Json out = Json::object();
    out["ok"] = removed;
    return out;
}

} // namespace shuji
