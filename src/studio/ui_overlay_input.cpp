// ShuJi v1.0.0 Mouse, Keyboard, IME & Kernel Sync Dispatcher for Risk Approval, Account Popover & Settings Modal
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "../common/win_util.hpp"
#include <algorithm>

namespace shuji {

using namespace uidraw;

bool StudioChrome::handle_v12_mouse_down(StudioState& st, const HitRect& hr, float /*x*/, float /*y*/) {
    switch (hr.kind) {
        case HitKind::WsToggleCollapse:
            if (st.ov.collapsed_ws_ids.count(hr.str_arg)) st.ov.collapsed_ws_ids.erase(hr.str_arg);
            else st.ov.collapsed_ws_ids.insert(hr.str_arg);
            st.prefs_dirty = true;
            return true;
        case HitKind::WsCollapseAll:
            if (hr.int_arg != 0) {
                for (const auto& w : st.workspaces) st.ov.collapsed_ws_ids.insert(w.id);
                show_toast(st, "已折叠全部星域分类（悬停或点击任意分类即可展开）");
            } else {
                st.ov.collapsed_ws_ids.clear();
                show_toast(st, "已展开全部星域分类");
            }
            st.prefs_dirty = true;
            return true;

        // Inline High-Risk Approval Card (Image 1)
        case HitKind::ApprovalChoice1:
            st.ov.approval_choice = 1;
            st.focus = StudioState::FocusTarget::Composer;
            return true;
        case HitKind::ApprovalChoice2:
            st.ov.approval_choice = 2;
            st.focus = StudioState::FocusTarget::ApprovalInput;
            return true;
        case HitKind::ApprovalSkip:
            submit_risk_approval(st, hr.str_arg, "skip");
            return true;
        case HitKind::ApprovalSubmit: {
            std::string dec = (st.ov.approval_choice == 2 || !st.ov.approval_redirect_text.empty())
                ? "deny_redirect" : "allow_once";
            submit_risk_approval(st, hr.str_arg, dec);
            return true;
        }

        // Bottom-Left Account Capsule & Floating Popover (Images 3, 4, 6)
        case HitKind::AccountCapsuleToggle:
            st.ov.account_popover_open = !st.ov.account_popover_open;
            if (st.ov.account_popover_open) st.left_open = true;
            return true;
        case HitKind::AccountPopoverBackdrop:
            st.ov.account_popover_open = false;
            return true;
        case HitKind::AccountPopoverBody:
            return true;
        case HitKind::AccountFilterTab:
            st.ov.account_filter_tab = std::clamp(hr.int_arg, 0, 3);
            st.ov.account_popover_scroll = 0.0f;
            return true;
        case HitKind::AccountSwitchCard: {
            auto bar = hr.str_arg.find('|');
            std::string aid = (bar != std::string::npos) ? hr.str_arg.substr(0, bar) : hr.str_arg;
            std::string plat = (bar != std::string::npos) ? hr.str_arg.substr(bar + 1) : "AGY";
            if (pipe_call_) {
                Json p = Json::object();
                p["account_id"] = aid;
                Json resp;
                if (pipe_call_("switch_account", p, resp) && resp.is_object()) {
                    apply_daemon_snapshot(st, resp);
                }
            }
            show_toast(st, "已切换并同步 [" + ui_platform_full_name(plat) + "] 本地账号状态");
            return true;
        }
        case HitKind::AccountRemoveSlot:
            if (pipe_call_) {
                Json p = Json::object();
                p["account_id"] = hr.str_arg;
                Json resp;
                if (pipe_call_("remove_account", p, resp) && resp.is_object()) {
                    apply_daemon_snapshot(st, resp);
                    show_toast(st, "已移除该本地账号备份快照");
                }
            }
            return true;
        case HitKind::AccountRefreshNow:
            if (pipe_call_) {
                Json resp;
                if (pipe_call_("refresh_accounts", Json::object(), resp) && resp.is_object()) {
                    apply_daemon_snapshot(st, resp);
                    show_toast(st, "已实时刷新 Antigravity / Codex / DeepSeek 三端配额与账户余额");
                }
            }
            return true;
        case HitKind::AccountSnapshotAdd:
            open_settings_modal(st, 0);
            st.ov.add_account_form_open = true;
            st.focus = StudioState::FocusTarget::SettingsAddAccName;
            return true;
        case HitKind::AccountToggleTide:
            push_kernel_setting(st, "tide_companion_enabled", !st.ov.tide_companion_enabled);
            show_toast(st, st.ov.tide_companion_enabled ? "已开启底部灵汐智能伴侣" : "已关闭底部灵汐智能伴侣");
            return true;

        // Flagship Two-Column Settings Modal (Images 5, 7)
        case HitKind::OpenSettingsModal:
            open_settings_modal(st, hr.int_arg);
            return true;
        case HitKind::SettingsBackdrop:
        case HitKind::SettingsClose:
            st.ov.settings_open = false;
            st.ov.editing_profile_key.clear();
            st.focus = StudioState::FocusTarget::Composer;
            return true;
        case HitKind::SettingsModalBody:
            return true;
        case HitKind::SettingsSearchBox:
            st.focus = StudioState::FocusTarget::SettingsSearch;
            return true;
        case HitKind::SettingsSearchClear:
            st.ov.settings_search.clear();
            st.ov.settings_scroll = 0.0f;
            st.ov.settings_scroll_target = 0.0f;
            return true;
        case HitKind::SettingsNavTab:
            st.ov.settings_tab = std::clamp(hr.int_arg, 0, 6);
            st.ov.settings_search.clear();
            st.ov.settings_scroll = 0.0f;
            st.ov.settings_scroll_target = 0.0f;
            st.ov.editing_profile_key.clear();
            if (st.focus == StudioState::FocusTarget::SettingsSearch) st.focus = StudioState::FocusTarget::Composer;
            return true;
        case HitKind::SettingsSetSegment: {
            auto bar = hr.str_arg.find('|');
            if (bar == std::string::npos) return true;
            std::string k = hr.str_arg.substr(0, bar);
            std::string v = hr.str_arg.substr(bar + 1);
            if (k == "view_mode") {
                set_view_mode(st, std::clamp(std::stoi(v), 0, 2));
                st.prefs_dirty = true;
            } else if (k == "rail_pinned") {
                st.rail_pinned = (v == "1");
                st.left_open = st.rail_pinned;
                st.prefs_dirty = true;
            } else if (k == "dsh_low_balance_cny") {
                push_kernel_setting(st, k, std::stod(v));
            } else if (k == "relay_5h_pct" || k == "relay_7d_pct") {
                push_kernel_setting(st, k, static_cast<int64_t>(std::stoi(v)));
            } else {
                push_kernel_setting(st, k, v);
            }
            return true;
        }
        case HitKind::SettingsToggleBool: {
            const std::string& k = hr.str_arg;
            if (k == "codex_disabled") { toggle_codex(st); return true; }
            bool cur = false;
            if (k == "prevent_sleep") cur = st.ov.prevent_sleep;
            else if (k == "close_to_tray") cur = st.ov.close_to_tray;
            else if (k == "tide_companion_enabled") cur = st.ov.tide_companion_enabled;
            else if (k == "play_intro_on_launch") cur = st.ov.play_intro_on_launch;
            else if (k == "guard_ask_enabled") cur = st.ov.guard_ask_enabled;
            else if (k == "ask_recursive_delete") cur = st.ov.ask_recursive_delete;
            else if (k == "ask_git_destructive") cur = st.ov.ask_git_destructive;
            else if (k == "ask_remote_pipe_exec") cur = st.ov.ask_remote_pipe_exec;
            else if (k == "ask_sys_reg_proc") cur = st.ov.ask_sys_reg_proc;
            push_kernel_setting(st, k, !cur);
            return true;
        }
        case HitKind::SettingsEditProfileField:
            st.ov.editing_profile_key = hr.str_arg;
            if (hr.str_arg == "director_name") st.ov.editing_profile_val = utf8_w(st.ov.director_name);
            else if (hr.str_arg == "director_handle") st.ov.editing_profile_val = utf8_w(st.ov.director_handle);
            else if (hr.str_arg == "director_email") st.ov.editing_profile_val = utf8_w(st.ov.director_email);
            else if (hr.str_arg == "director_title") st.ov.editing_profile_val = utf8_w(st.ov.director_title);
            st.focus = StudioState::FocusTarget::SettingsProfileField;
            return true;
        case HitKind::SettingsCommitProfileField:
            if (!st.ov.editing_profile_key.empty()) {
                std::string val = wide_to_utf8(st.ov.editing_profile_val);
                if (!val.empty()) {
                    if (st.ov.editing_profile_key == "director_name") st.ov.director_name = val;
                    else if (st.ov.editing_profile_key == "director_handle") st.ov.director_handle = val;
                    else if (st.ov.editing_profile_key == "director_email") st.ov.director_email = val;
                    else if (st.ov.editing_profile_key == "director_title") st.ov.director_title = val;
                    push_kernel_setting(st, st.ov.editing_profile_key, val);
                    show_toast(st, "已保存星籍个人名片：" + val);
                }
                st.ov.editing_profile_key.clear();
                st.focus = StudioState::FocusTarget::Composer;
            }
            return true;
        case HitKind::SettingsAddAccountPlatform:
            st.ov.add_account_plat_idx = std::clamp(hr.int_arg, 0, 2);
            return true;
        case HitKind::SettingsAddAccountInput:
            st.focus = (hr.int_arg == 0) ? StudioState::FocusTarget::SettingsAddAccName
                     : (hr.int_arg == 1 ? StudioState::FocusTarget::SettingsAddAccEmail
                                         : StudioState::FocusTarget::SettingsAddAccTier);
            return true;
        case HitKind::SettingsAddAccountSubmit: {
            const char* plats[3] = { "AGY", "Codex", "DSH" };
            Json p = Json::object();
            p["platform"] = plats[std::clamp(st.ov.add_account_plat_idx, 0, 2)];
            p["name"] = wide_to_utf8(st.ov.add_acc_name);
            p["email"] = wide_to_utf8(st.ov.add_acc_email);
            p["plan_tier"] = wide_to_utf8(st.ov.add_acc_tier);
            if (pipe_call_) {
                Json resp;
                if (pipe_call_("snapshot_account", p, resp) && resp.is_object()) {
                    if (resp.get_str("rule_id") == "CLAUDE_FIREWALL_BLOCK") {
                        show_toast(st, "[三端纯净防火墙] 严禁登记非 Antigravity / Codex / DeepSeek 账号");
                        return true;
                    }
                    apply_daemon_snapshot(st, resp);
                }
            }
            st.ov.add_acc_name.clear();
            st.ov.add_acc_email.clear();
            st.ov.add_acc_tier.clear();
            st.ov.add_account_form_open = false;
            st.focus = StudioState::FocusTarget::Composer;
            show_toast(st, "已快照并登记本地账号至三端星籍库");
            return true;
        }
        case HitKind::SettingsActionBtn:
            if (hr.str_arg == "toggle_add_account") {
                st.ov.add_account_form_open = !st.ov.add_account_form_open;
            } else if (hr.str_arg == "spawn_demo_approval") {
                if (pipe_call_) {
                    Json p = Json::object();
                    p["thread_id"] = st.active_thread_id.empty() ? "maint" : st.active_thread_id;
                    p["action_title"] = "hot-reload binary and clean temporary verify sandbox";
                    p["rule_id"] = "ASK_RECURSIVE_DELETE";
                    p["rule_label"] = "递归或强制删除文件/目录 (rm -rf / Remove-Item -Recurse / rd /s)";
                    p["command_preview"] =
                        "$env:TEMP = 'D:\\ShuJi\\.cache\\tmp'\n"
                        "Remove-Item -LiteralPath 'D:\\ShuJi\\.cache\\tmp\\verify_sandbox' -Recurse -Force -ErrorAction SilentlyContinue\n"
                        "cmake --build ./build --config Release --target shujid shuji-studio shuji-tide --parallel";
                    Json resp;
                    if (pipe_call_("enqueue_approval", p, resp)) apply_daemon_snapshot(st, resp);
                }
                st.ov.settings_open = false;
                set_view_mode(st, kViewStage);
                show_toast(st, "已在发令框上方弹出 GuardHook 高危确认卡");
            } else if (hr.str_arg == "e2ee_selftest") {
                if (pipe_call_) {
                    Json p = Json::object();
                    p["seat_id"] = "maint";
                    p["label"] = "E2EE :18792 Loopback Selftest";
                    p["cwd"] = wide_to_utf8(resolve_dsh_root().wstring());
                    p["cmd"] = "\"" + wide_to_utf8((resolve_install_bin_dir() / L"shujid.exe").wstring()) + "\" --e2ee-selftest";
                    p["async"] = true;
                    Json resp;
                    if (pipe_call_("run_conpty_cmd", p, resp)) {
                        refresh_snapshot_now(st);
                        st.ov.settings_open = false;
                        st.lens_tab = 4;
                        st.right_open = true;
                        show_toast(st, "已启动 :18792 AES-256-GCM 环回自检，可在右侧终端流查看");
                    }
                }
            }
            return true;

        // v1.2.1 Star-Orbit Causal Topology & Full-Spectrum Review Triage Workbench
        case HitKind::ReviewTriageTab:
            // Auto-fold previously inspected review card when leaving tab 0 so viewed items never stay hanging!
            if (st.ov.review_triage_tab == 0 && hr.int_arg != 0 && !st.ov.last_viewed_review_code.empty()) {
                for (const auto& n : st.all_dag_tasks) {
                    if (n.code == st.ov.last_viewed_review_code && n.status == "review" && n.triage_bucket == "active") {
                        execute_review_triage(st, n.code, "fold_viewed");
                        break;
                    }
                }
                st.ov.last_viewed_review_code.clear();
            }
            st.ov.review_triage_tab = std::clamp(hr.int_arg, 0, 2);
            st.ov.expanded_review_code.clear();
            st.lens_scroll = 0.0f;
            return true;

        case HitKind::ReviewCardToggle: {
            const std::string& clicked = hr.str_arg;
            if (st.ov.expanded_review_code == clicked) {
                // Collapsing an already-inspected active review item automatically tucks it into 已阅暂挂!
                for (const auto& n : st.all_dag_tasks) {
                    if (n.code == clicked && n.status == "review" && n.triage_bucket == "active") {
                        execute_review_triage(st, clicked, "fold_viewed");
                        return true;
                    }
                }
                st.ov.expanded_review_code.clear();
                st.focus = StudioState::FocusTarget::Composer;
                return true;
            }
            // Switching from one inspected review item to another also auto-folds the previous one!
            if (!st.ov.expanded_review_code.empty() && st.ov.expanded_review_code != clicked) {
                std::string prev = st.ov.expanded_review_code;
                for (const auto& n : st.all_dag_tasks) {
                    if (n.code == prev && n.status == "review" && n.triage_bucket == "active") {
                        execute_review_triage(st, prev, "fold_viewed");
                        break;
                    }
                }
            }
            st.ov.expanded_review_code = clicked;
            st.ov.last_viewed_review_code = clicked;
            st.ov.review_note_text.clear();
            for (const auto& n : st.all_dag_tasks) {
                if (n.code == clicked && n.status == "review") {
                    execute_review_triage(st, clicked, "mark_viewed");
                    break;
                }
            }
            return true;
        }
        case HitKind::ReviewNoteInput:
            st.focus = StudioState::FocusTarget::ReviewNote;
            return true;
        case HitKind::ReviewQuickChip:
            st.ov.review_note_text = utf8_w(hr.str_arg);
            st.focus = StudioState::FocusTarget::ReviewNote;
            return true;
        case HitKind::ReviewActionDecide: {
            auto bar = hr.str_arg.find('|');
            std::string code = (bar != std::string::npos) ? hr.str_arg.substr(0, bar) : "";
            std::string act  = (bar != std::string::npos) ? hr.str_arg.substr(bar + 1) : hr.str_arg;
            execute_review_triage(st, code, act, wide_to_utf8(st.ov.review_note_text));
            return true;
        }
        case HitKind::ReviewJumpThread:
            set_view_mode(st, kViewStage);
            select_thread(st, hr.str_arg);
            return true;
        case HitKind::ReviewPreviewMedia:
            open_lightbox(st, "", "", "");
            return true;
        case HitKind::ReviewOpenFolder: {
            std::string dir = hr.str_arg;
            auto tit = st.threads.find(dir);
            if (tit != st.threads.end() && !tit->second.repo_path.empty()) dir = tit->second.repo_path;
            if (dir.empty() || dir.find(':') == std::string::npos) dir = wide_to_utf8(resolve_dsh_root().wstring());
            open_in_explorer(st, dir);
            return true;
        }
        default:
            return false;
    }
}

bool StudioChrome::handle_v12_char(StudioState& st, wchar_t ch) {
    if (ch < 32) return false;
    if (st.ov.settings_open) {
        if (st.focus == StudioState::FocusTarget::SettingsProfileField) {
            if (st.ov.editing_profile_val.size() < 64) st.ov.editing_profile_val.push_back(ch);
            return true;
        }
        if (st.focus == StudioState::FocusTarget::SettingsAddAccName) {
            if (st.ov.add_acc_name.size() < 40) st.ov.add_acc_name.push_back(ch);
            return true;
        }
        if (st.focus == StudioState::FocusTarget::SettingsAddAccEmail) {
            if (st.ov.add_acc_email.size() < 64) st.ov.add_acc_email.push_back(ch);
            return true;
        }
        if (st.focus == StudioState::FocusTarget::SettingsAddAccTier) {
            if (st.ov.add_acc_tier.size() < 32) st.ov.add_acc_tier.push_back(ch);
            return true;
        }
        st.focus = StudioState::FocusTarget::SettingsSearch;
        if (st.ov.settings_search.size() < 48) {
            st.ov.settings_search.push_back(ch);
            st.ov.settings_scroll = 0.0f;
            st.ov.settings_scroll_target = 0.0f;
        }
        return true;
    }
    if (st.focus == StudioState::FocusTarget::ReviewNote) {
        if (st.ov.review_note_text.size() < 240) st.ov.review_note_text.push_back(ch);
        return true;
    }
    if (st.focus == StudioState::FocusTarget::ApprovalInput) {
        st.ov.approval_choice = 2;
        if (st.ov.approval_redirect_text.size() < 240) st.ov.approval_redirect_text.push_back(ch);
        return true;
    }
    if (!st.ov.pending_approvals.empty() && st.focus != StudioState::FocusTarget::Composer &&
        (ch == L'1' || ch == L'2')) {
        st.ov.approval_choice = (ch == L'2') ? 2 : 1;
        if (st.ov.approval_choice == 2) st.focus = StudioState::FocusTarget::ApprovalInput;
        return true;
    }
    return false;
}

bool StudioChrome::handle_v12_ime(StudioState& st, const std::wstring& comp, bool finalized) {
    auto is_v12_focus = (st.focus == StudioState::FocusTarget::ApprovalInput ||
                         st.focus == StudioState::FocusTarget::ReviewNote ||
                         st.focus == StudioState::FocusTarget::SettingsSearch ||
                         st.focus == StudioState::FocusTarget::SettingsProfileField ||
                         st.focus == StudioState::FocusTarget::SettingsAddAccName ||
                         st.focus == StudioState::FocusTarget::SettingsAddAccEmail ||
                         st.focus == StudioState::FocusTarget::SettingsAddAccTier);
    if (!st.ov.settings_open && !is_v12_focus) return false;
    if (!finalized) { st.ime_comp = comp; return true; }
    st.ime_comp.clear();
    if (st.focus == StudioState::FocusTarget::ApprovalInput) {
        st.ov.approval_choice = 2;
        st.ov.approval_redirect_text += comp;
    } else if (st.focus == StudioState::FocusTarget::ReviewNote) {
        st.ov.review_note_text += comp;
    } else if (st.focus == StudioState::FocusTarget::SettingsProfileField) {
        st.ov.editing_profile_val += comp;
    } else if (st.focus == StudioState::FocusTarget::SettingsAddAccName) {
        st.ov.add_acc_name += comp;
    } else if (st.focus == StudioState::FocusTarget::SettingsAddAccEmail) {
        st.ov.add_acc_email += comp;
    } else if (st.focus == StudioState::FocusTarget::SettingsAddAccTier) {
        st.ov.add_acc_tier += comp;
    } else if (st.ov.settings_open) {
        st.focus = StudioState::FocusTarget::SettingsSearch;
        st.ov.settings_search += comp;
    }
    return true;
}

bool StudioChrome::handle_v12_key_down(StudioState& st, WPARAM vk, bool shift, bool ctrl) {
    if (ctrl && (vk == VK_OEM_COMMA || vk == 188)) {
        if (st.ov.settings_open) { st.ov.settings_open = false; st.focus = StudioState::FocusTarget::Composer; }
        else open_settings_modal(st, 2);
        return true;
    }
    if (vk == VK_ESCAPE) {
        if (st.ov.settings_open) {
            if (!st.ov.editing_profile_key.empty()) { st.ov.editing_profile_key.clear(); return true; }
            if (!st.ov.settings_search.empty()) { st.ov.settings_search.clear(); return true; }
            st.ov.settings_open = false;
            st.focus = StudioState::FocusTarget::Composer;
            return true;
        }
        if (st.ov.account_popover_open) { st.ov.account_popover_open = false; return true; }
        if (st.focus == StudioState::FocusTarget::ApprovalInput || st.focus == StudioState::FocusTarget::ReviewNote) {
            st.focus = StudioState::FocusTarget::Composer;
            return true;
        }
    }
    if (st.ov.settings_open) {
        if (vk == VK_BACK) {
            if (st.focus == StudioState::FocusTarget::SettingsProfileField && !st.ov.editing_profile_val.empty()) st.ov.editing_profile_val.pop_back();
            else if (st.focus == StudioState::FocusTarget::SettingsAddAccName && !st.ov.add_acc_name.empty()) st.ov.add_acc_name.pop_back();
            else if (st.focus == StudioState::FocusTarget::SettingsAddAccEmail && !st.ov.add_acc_email.empty()) st.ov.add_acc_email.pop_back();
            else if (st.focus == StudioState::FocusTarget::SettingsAddAccTier && !st.ov.add_acc_tier.empty()) st.ov.add_acc_tier.pop_back();
            else if (!st.ov.settings_search.empty()) st.ov.settings_search.pop_back();
        } else if (vk == VK_RETURN && !shift) {
            if (st.focus == StudioState::FocusTarget::SettingsProfileField && !st.ov.editing_profile_key.empty()) {
                HitRect dummy{}; dummy.kind = HitKind::SettingsCommitProfileField;
                handle_v12_mouse_down(st, dummy, 0, 0);
            } else if (st.ov.add_account_form_open) {
                HitRect dummy{}; dummy.kind = HitKind::SettingsAddAccountSubmit;
                handle_v12_mouse_down(st, dummy, 0, 0);
            }
        }
        return true;
    }
    if (st.focus == StudioState::FocusTarget::ReviewNote) {
        if (vk == VK_BACK) { if (!st.ov.review_note_text.empty()) st.ov.review_note_text.pop_back(); return true; }
        if (vk == VK_RETURN && !shift && !st.ov.expanded_review_code.empty()) {
            execute_review_triage(st, st.ov.expanded_review_code, "request_changes", wide_to_utf8(st.ov.review_note_text));
            return true;
        }
    }
    if (st.focus == StudioState::FocusTarget::ApprovalInput) {
        if (vk == VK_BACK) { if (!st.ov.approval_redirect_text.empty()) st.ov.approval_redirect_text.pop_back(); return true; }
        if (vk == VK_RETURN && !shift) {
            int p_idx = (st.split_open && st.active_pane == 1) ? 1 : 0;
            if (const auto* ap = active_pane_approval(st, p_idx)) {
                submit_risk_approval(st, ap->id, st.ov.approval_redirect_text.empty() ? "allow_once" : "deny_redirect");
            }
            return true;
        }
    }
    if (vk == VK_RETURN && st.focus == StudioState::FocusTarget::Composer && st.ov.send_key_mode == "ctrl_enter") {
        int p_idx = (st.split_open && st.active_pane == 1) ? 1 : 0;
        if (ctrl) send_composer_message(st, p_idx);
        else st.composer_text[p_idx].push_back(L'\n');
        return true;
    }
    return false;
}

} // namespace shuji
