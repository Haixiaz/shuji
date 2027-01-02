#include "ui_types.hpp"
#include "../common/win_util.hpp"
#include "../kernel/guard_hook.hpp"
#include "../kernel/workspace_filter.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>

namespace shuji {

namespace {

bool is_builtin_thread_id(const std::string& id) {
    return id == "core" || id == "pm" || id == "frontend" || id == "art2d" || id == "art3d" || id == "media" || id == "maint";
}

std::string clean_preview_line(const std::string& raw) {
    std::string out;
    out.reserve(raw.size());
    bool prev_sp = true;
    for (char c : raw) {
        if (c == '\r' || c == '\n' || c == '\t' || c == '#' || c == '*') {
            if (!prev_sp) { out.push_back(' '); prev_sp = true; }
        } else if (c == ' ') {
            if (!prev_sp) { out.push_back(' '); prev_sp = true; }
        } else {
            out.push_back(c);
            prev_sp = false;
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    return out;
}

void parse_diff_object(const Json& diff, MessageItem& m) {
    if (!diff.is_object()) return;
    m.tree_hash = diff.get_str("tree_hash", diff.get_str("treeHash"));
    m.diff_files.clear();
    const Json& files = diff.at_or_null("files");
    if (files.is_array() && !files.as_array().empty()) {
        for (const auto& fj : files.as_array()) {
            DiffFileEntry fe;
            fe.file = fj.get_str("file");
            fe.add = static_cast<int>(fj.get_int("add", 0));
            fe.del = static_cast<int>(fj.get_int("del", 0));
            const Json& dls = fj.at_or_null("lines");
            if (dls.is_array()) {
                for (const auto& dl : dls.as_array()) {
                    fe.lines.push_back({ static_cast<int>(dl.get_int("ln", 0)), dl.get_str("type", "ctx"), dl.get_str("code") });
                }
            }
            if (!fe.lines.empty() || !fe.file.empty()) m.diff_files.push_back(std::move(fe));
        }
    } else {
        const Json& dls = diff.at_or_null("lines");
        if (dls.is_array() && !dls.as_array().empty()) {
            DiffFileEntry fe;
            fe.file = diff.get_str("file");
            for (const auto& dl : dls.as_array()) {
                std::string tp = dl.get_str("type", "ctx");
                if (tp == "add") ++fe.add; else if (tp == "del") ++fe.del;
                fe.lines.push_back({ static_cast<int>(dl.get_int("ln", 0)), tp, dl.get_str("code") });
            }
            m.diff_files.push_back(std::move(fe));
        }
    }
    if (!m.diff_files.empty()) {
        m.has_diff = true;
        m.diff_file = m.diff_files[0].file;
        m.diff_lines = m.diff_files[0].lines;
    }
}

MessageItem parse_db_message(const Json& mj, StudioState& st) {
    MessageItem m;
    m.msg_id = mj.get_int("id", 0);
    m.role = mj.get_str("role", "agent");
    m.author = mj.get_str("author");
    m.engine_tag = mj.get_str("engine_tag");
    m.is_relay = mj.get_bool("is_relay", false);
    m.time = mj.get_str("ts_label", mj.get_str("time"));
    m.kind = mj.get_str("kind");

    const Json& ps = mj.at_or_null("paragraphs");
    if (ps.is_array()) {
        for (const auto& p : ps.as_array()) {
            if (p.is_string() && !p.as_string().empty()) m.paragraphs.push_back(p.as_string());
        }
    }

    const Json& ex = mj.at_or_null("extra");
    if (ex.is_object()) {
        if (m.kind == "handoff") {
            m.worktree = ex.get_str("worktree");
            m.sha = ex.get_str("sha");
            m.vault = ex.get_str("vault");
            st.handoff_triggered = true;
        }
        if (ex.get_bool("shotReview", false)) {
            m.shot_review = true;
            m.video_path = ex.get_str("videoPath");
        }
        if (!ex.get_str("imagePath").empty()) {
            m.image_path = ex.get_str("imagePath");
            m.image_caption = ex.get_str("imageCaption");
        }
        const Json& efs = ex.at_or_null("editedFiles");
        if (efs.is_array()) {
            for (const auto& ef : efs.as_array()) {
                if (ef.is_object() && !ef.get_str("path").empty()) {
                    m.edited_files.push_back({
                        ef.get_str("path"),
                        static_cast<int>(ef.get_int("add", 0)),
                        static_cast<int>(ef.get_int("del", 0)),
                        ef.get_str("op", "edit")
                    });
                }
            }
        }
        const Json& opts = ex.at_or_null("options");
        if (opts.is_array()) {
            for (const auto& o : opts.as_array()) if (o.is_string()) m.ask_options.push_back(o.as_string());
        }
        const Json& dels = ex.at_or_null("delegations");
        if (dels.is_array()) {
            for (const auto& d : dels.as_array()) {
                if (d.is_object()) m.delegations.push_back({ d.get_str("target"), d.get_str("seat"), d.get_str("status"), d.get_str("desc") });
            }
        }
        parse_diff_object(ex.at_or_null("diff"), m);
    }
    return m;
}

} // namespace

void init_default_studio_state(StudioState& st) {
    if (WorkspaceIsolation::is_active()) {
        st.ov.workspace_only_active = true;
        st.ov.workspace_only_name = WorkspaceIsolation::workspace_basename();
        st.ov.privacy_mask = WorkspaceIsolation::is_privacy_mask_enabled();
        st.workspaces = { { "ws_isolated", st.ov.workspace_only_name, "Isolated Workspace" } };
        st.thread_order.clear(); st.threads.clear(); st.active_thread_id.clear(); st.split_thread_id.clear();
        st.onboarded = true;
        if (st.ov.privacy_mask) { st.ov.director_name = "Studio Lead"; st.ov.director_handle = "@lead"; st.ov.director_email = "lead@studio.local"; }
        st.ov.accounts = {
            { "agy_default", "AGY", st.ov.director_name, st.ov.director_email, "Google AI Ultra", "dual_5h_7d", "", true, true, false, true, true, false, 0, 0, 100, 100, false, 0.0, 0.0, 0.0, false },
            { "codex_builtin_live", "Codex", st.ov.director_name, st.ov.director_email, "Pro", "single_7d", "", true, true, false, true, false, true, 0, 0, 100, 100, false, 0.0, 0.0, 0.0, false },
            { "dsh_builtin_live", "DSH", st.ov.director_name, "~/.dsh · desktop", "官方 API", "balance_only", "", true, true, false, true, false, true, 0, 0, 100, 100, false, 0.0, 0.0, 0.0, false }
        };
        return;
    }
    st.workspaces = {
        { "ws_core", "核心引擎与系统底座", "Git Worktree" },
        { "ws_art",  "视觉设计与三维资产", "Folder Workspace" },
        { "ws_reel", "多模态制片与发布管线", "Independent Pipeline" }
    };
    st.thread_order = { "core", "pm", "frontend", "art2d", "art3d", "media", "maint" };
    st.threads.clear();

    auto add_seed = [&](const char* id, const char* ws, const char* seat, const char* spec,
                        const char* title, const char* eng, const char* short_e, const char* plat) {
        ThreadState th;
        th.id = id; th.ws_id = ws; th.seat = seat; th.role_spec = spec;
        th.title = title; th.engine = eng; th.short_eng = short_e; th.platform = plat;
        th.dot = "live"; th.vault_ref = "等待 shujid 实机同步…"; th.preview = "正在连接本地微内核…";
        st.threads[th.id] = std::move(th);
    };
    add_seed("core",     "ws_core", "核心引擎攻坚席",   "确定性状态机 · Codex",         "微内核状态机与回归套件", "Codex · 待同步",       "Codex", "Codex");
    add_seed("pm",       "ws_core", "主控架构席",       "旗舰重脑锁 · 5 MCP",           "跨席因果 DAG 编排终审",  "Antigravity · 待同步", "AGY",   "AGY");
    add_seed("frontend", "ws_core", "前端与渲染交互席", "HLSL 着色器 · DeepSeek",       "深海焦散光学与视图同步", "DeepSeek · 待同步",    "DSH",   "DSH");
    add_seed("art2d",    "ws_art",  "2D 视觉定调席",    "WIC 纯灰底光学门禁",           "正交视觉设定母版体检",   "Antigravity · 待同步", "AGY",   "AGY");
    add_seed("art3d",    "ws_art",  "3D 几何与资产席",  "无头 Blender 流形门禁",        "水密拓扑精修与 KTX2 烘焙","Antigravity · 待同步","AGY",   "AGY");
    add_seed("media",    "ws_reel", "多模态分镜制片席", "24fps 帧级时间轴 · SpendLock", "分镜合成与 -14 LUFS 校音","Antigravity · 待同步","AGY",   "AGY");
    add_seed("maint",    "ws_core", "原生工具底座席",   "纯原生 C++20 · 零C盘污染",     "枢机 v1.2.0 与工具链维护", "Antigravity · 待同步", "AGY",   "AGY");
    st.ov.accounts = {
        { "agy_default",        "AGY",   "Studio Lead", "director@shuji.local", "Google AI Ultra", "dual_5h_7d",   "", true, true, false, true, true,  false, 12, 28, 88, 72, false, 1850.0, 0.0,   0.0,  false },
        { "codex_builtin_live", "Codex", "Studio Lead", "director@shuji.local", "Pro",             "single_7d",    "", true, true, false, true, false, true,  0,  24, 100, 76, false, 0.0,   0.0,   0.0,  false },
        { "dsh_builtin_live",   "DSH",   "Studio Lead", "~/.dsh · desktop",     "官方 API",        "balance_only", "", true, true, false, true, false, true,  0,  0,  100, 100, false, 0.0, 128.50, 2.40, false }
    };
    st.ov.dsh_balance_cny = 128.50;
    st.ov.dsh_today_cny = 2.40;
}

void apply_daemon_snapshot(StudioState& st, const Json& snap) {
    if (!snap.is_object() || snap.get_bool("unchanged", false)) return;
    st.daemon_connected = true;

    const Json& ws_arr = snap.at_or_null("workspaces");
    if (ws_arr.is_array() && !ws_arr.as_array().empty()) {
        st.workspaces.clear();
        for (const auto& w : ws_arr.as_array()) {
            st.workspaces.push_back({ w.get_str("id"), w.get_str("name"), w.get_str("tag") });
        }
    }

    const Json& tel = snap.at_or_null("telemetry");
    if (tel.is_array()) {
        st.engine_tel.clear();
        for (const auto& t : tel.as_array()) {
            EngineTelemetryItem item;
            item.key = t.get_str("key");
            if (GuardHook::is_claude_token(item.key)) continue;
            item.quota_5h = static_cast<int>(t.get_int("quota_5h_pct", 0));
            item.quota_7d = static_cast<int>(t.get_int("quota_7d_pct", 0));
            item.online = t.get_bool("online", false);
            item.disabled = t.get_bool("disabled", false);
            item.credits_prompt = static_cast<int>(t.get_int("credits_prompt", 0));
            item.credits_flow = static_cast<int>(t.get_int("credits_flow", 0));
            item.kv_hit_pct = t.get_double("kv_hit_pct", 0.0);
            item.burn_rate_5h = t.get_double("burn_rate_5h_pct_hr", 0.0);
            item.est_exhaust_min = static_cast<int>(t.get_int("est_exhaust_min", -1));
            item.cooldown_until_ms = t.get_int("cooldown_until_ms", 0);
            item.freshness = t.get_str("freshness", "fresh");
            item.detail = t.get_str("detail");

            if (item.key == "AGY") { st.agy_pct = item.quota_5h; st.agy_7d_pct = item.quota_7d; st.agy_online = item.online; }
            else if (item.key == "Codex") { st.codex_pct = item.quota_5h; st.codex_7d_pct = item.quota_7d; st.codex_online = item.online; st.codex_disabled = item.disabled; }
            else if (item.key == "DSH") { st.dsh_pct = item.quota_5h; st.dsh_7d_pct = item.quota_7d; st.dsh_online = item.online; }
            st.engine_tel[item.key] = std::move(item);
        }
    }
    if (snap.contains("codex_disabled")) {
        st.codex_disabled = snap.get_bool("codex_disabled", st.codex_disabled);
    }

    const Json& gs = snap.at_or_null("guard_stats");
    if (gs.is_object()) {
        st.guard_blocked_count = static_cast<int>(gs.get_int("blocked_count", 0));
        st.spend_lock_count = static_cast<int>(gs.get_int("spend_lock_count", 0));
        double kv = gs.get_double("kv_hit_pct", 0.0);
        if (kv > 0.01) {
            char buf[32]; std::snprintf(buf, sizeof(buf), "%.1f%%", kv); st.kv_hit_pct = buf;
        } else {
            st.kv_hit_pct = "待采样";
        }
    }
    const Json& sls = snap.at_or_null("spend_locks");
    if (sls.is_array()) {
        st.spend_lock_count = static_cast<int>(sls.as_array().size());
        st.top_spend_lock.clear();
        if (!sls.as_array().empty()) {
            const auto& first = sls.as_array()[0];
            std::string lk = first.get_str("domain_asset") + ":" + first.get_str("shot_or_step");
            if (lk != ":") st.top_spend_lock = lk;
        }
    }
    const Json& e2 = snap.at_or_null("e2ee");
    if (e2.is_object()) {
        st.e2ee_port = static_cast<int>(e2.get_int("port", 18792));
        const Json& devs = e2.at_or_null("devices");
        st.e2ee_device_count = devs.is_array() ? static_cast<int>(devs.as_array().size()) : 0;
    }

    std::unordered_map<std::string, Json> seat_map;
    const Json& seats_arr = snap.at_or_null("seats");
    if (seats_arr.is_array()) {
        for (const auto& s : seats_arr.as_array()) {
            std::string sid = s.get_str("id");
            if (!sid.empty()) seat_map[sid] = s;
        }
    }

    const Json& live_diffs = snap.at_or_null("live_diffs");
    const Json& th_arr = snap.at_or_null("threads");
    if (th_arr.is_array() && th_arr.as_array().empty() && snap.get_bool("workspace_only_active", false)) {
        st.threads.clear(); st.thread_order.clear(); st.active_thread_id.clear(); st.split_thread_id.clear();
    } else if (th_arr.is_array() && !th_arr.as_array().empty()) {
        std::vector<std::string> new_order;
        std::set<std::string> present_ids;

        for (const auto& tj : th_arr.as_array()) {
            std::string tid = tj.get_str("id");
            if (tid.empty()) continue;
            std::string sid = tj.get_str("seat_id", tid);
            const Json* sj = seat_map.count(sid) ? &seat_map[sid] : nullptr;

            ThreadState th;
            th.id = tid;
            th.ws_id = tj.get_str("ws_id", "ws_core");
            th.title = tj.get_str("title", tid);
            th.vault_ref = GuardHook::sanitize_claude_label(tj.get_str("vault_ref"));
            th.preview = GuardHook::sanitize_claude_label(clean_preview_line(tj.get_str("preview")));
            th.is_custom = !is_builtin_thread_id(tid);
            if (tid == "media" && !tj.get_str("selected_cut").empty()) st.selected_cut = tj.get_str("selected_cut");

            if (sj) {
                if (GuardHook::is_claude_token(sj->get_str("platform"))) continue;
                th.seat = GuardHook::sanitize_claude_label(sj->get_str("name", th.title));
                th.role_spec = GuardHook::sanitize_claude_label(sj->get_str("role_spec"));
                th.engine = GuardHook::sanitize_claude_label(sj->get_str("engine", "AGY"));
                th.short_eng = GuardHook::sanitize_claude_label(sj->get_str("short_eng", "AGY"));
                th.quota = static_cast<int>(sj->get_int("quota_pct", 0));
                th.quota_7d = static_cast<int>(sj->get_int("quota_7d_pct", 0));
                th.warn = sj->get_bool("warn", th.quota >= 85 || th.quota_7d >= 85);
                th.dot = sj->get_str("dot", "live");
                th.platform = sj->get_str("platform", "AGY");
                th.session_id = sj->get_str("primary_session_id", sj->get_str("session_id"));
                if (th.session_id.empty()) th.session_id = sj->get_str("session_id");
                th.active_worker_session_id = sj->get_str("active_worker_session_id");
                th.repo_path = sj->get_str("repo_path");
                th.online = sj->get_bool("online", true);
            } else {
                th.seat = th.title; th.engine = "Antigravity · 实时连接"; th.short_eng = "AGY"; th.platform = "AGY"; th.dot = "live";
            }

            const Json& msgs = tj.at_or_null("messages");
            if (msgs.is_array()) {
                for (const auto& mj : msgs.as_array()) th.messages.push_back(parse_db_message(mj, st));
            }

            if (live_diffs.is_object() && live_diffs.contains(tid)) {
                const Json& ld = live_diffs.at_or_null(tid);
                if (ld.get_bool("ok") && ld.get_bool("is_git", false) && !ld.at_or_null("files").as_array().empty()) {
                    MessageItem* target_msg = nullptr;
                    for (auto& mm : th.messages) if (mm.has_diff) { target_msg = &mm; break; }
                    if (!target_msg) {
                        MessageItem dm;
                        dm.role = "agent";
                        dm.author = th.seat;
                        dm.engine_tag = ui_platform_full_name(th.platform) + " · 多文件完整 Git Diff (HEAD " + ld.get_str("head") + ")";
                        dm.time = "LIVE";
                        dm.paragraphs = { "实时读取本地仓库 `" + ld.get_str("repo_dir") + "`（共 " + std::to_string(ld.get_int("file_count", 1)) + " 个变更文件），可点击文件标签切换或点击任意代码行批注：" };
                        th.messages.push_back(std::move(dm));
                        target_msg = &th.messages.back();
                    }
                    parse_diff_object(ld, *target_msg);
                }
            }

            th.sort_order = static_cast<int>(tj.get_int("sort_order", static_cast<int>(new_order.size())));
            auto prev_it = st.threads.find(tid);
            if (prev_it != st.threads.end()) {
                th.last_seen_msg_count = prev_it->second.last_seen_msg_count;
                th.has_unread = prev_it->second.has_unread;
                bool is_viewing = (st.view_mode == kViewStage) &&
                                  (tid == st.active_thread_id || (st.split_open && tid == st.split_thread_id));
                if (is_viewing) { th.last_seen_msg_count = th.messages.size(); th.has_unread = false; }
                else if (th.last_seen_msg_count > 0 && th.messages.size() > th.last_seen_msg_count) th.has_unread = true;
                else if (th.last_seen_msg_count == 0) th.last_seen_msg_count = th.messages.size();
            } else {
                th.last_seen_msg_count = th.messages.size();
            }

            st.threads[tid] = std::move(th);
            new_order.push_back(tid);
            present_ids.insert(tid);
        }

        std::stable_sort(new_order.begin(), new_order.end(), [&](const std::string& a, const std::string& b) {
            return st.threads[a].sort_order < st.threads[b].sort_order;
        });
        st.thread_order = std::move(new_order);
        if (!present_ids.count(st.active_thread_id) && !st.thread_order.empty()) st.active_thread_id = st.thread_order[0];
        if (!present_ids.count(st.split_thread_id) && !st.thread_order.empty()) {
            st.split_thread_id = (st.thread_order.size() > 1 && st.thread_order[0] == st.active_thread_id)
                ? st.thread_order[1] : st.thread_order[0];
        }
    }

    const Json& dag = snap.at_or_null("dag");
    if (dag.is_array()) layout_dag_astrolabe(st.dag_nodes, st.dag_edges, st.all_dag_tasks, dag);

    const Json& res_arr = snap.at_or_null("recent_resolved_tasks");
    if (res_arr.is_array()) {
        st.ov.recent_resolved_tasks.clear();
        for (const auto& rj : res_arr.as_array()) {
            st.ov.recent_resolved_tasks.push_back({
                rj.get_str("code"), rj.get_str("title"), rj.get_str("status"),
                rj.get_str("seat_name"), rj.get_str("platform", "AGY"), rj.get_str("age_label")
            });
        }
    }

    const Json& decs = snap.at_or_null("decisions");
    if (decs.is_array()) {
        st.decisions.clear();
        for (const auto& dj : decs.as_array()) {
            st.decisions.push_back({
                dj.get_str("id"), static_cast<int>(dj.get_int("tier", 1)),
                dj.get_str("title"), dj.get_str("meta"), dj.get_bool("reverted", false),
                dj.get_str("status"), dj.get_str("repo_path"), dj.get_str("revert_point")
            });
        }
    }

    const Json& cv = snap.at_or_null("ctx_vault");
    if (cv.is_array()) {
        st.vault_folds.clear();
        for (const auto& f : cv.as_array()) {
            st.vault_folds.push_back({ f.get_str("cid"), f.get_str("id"), f.get_str("title"),
                                       f.get_str("step_range"), f.get_str("summary"), f.get_str("updated_at") });
        }
    }

    const Json& sc = snap.at_or_null("shot_cues");
    if (sc.is_object() && sc.at_or_null("cues").is_array() && !sc.at_or_null("cues").as_array().empty()) {
        st.shot_cues.clear();
        for (const auto& c : sc.at_or_null("cues").as_array()) {
            st.shot_cues.push_back({ c.get_double("t", 0.0), c.get_str("text"), c.get_str("tag") });
        }
    }

    const Json& plugs = snap.at_or_null("plugins");
    if (plugs.is_array()) {
        st.plugins.clear();
        for (const auto& p : plugs.as_array()) {
            st.plugins.push_back({
                p.get_str("dir"), p.get_str("name", p.get_str("dir")), p.get_str("version", "1.0.0"),
                p.get_str("description"), p.get_str("mcp_status", "SKILL"), p.get_str("fs_path"),
                p.get_bool("disabled", false), p.get_bool("has_hooks", false), p.get_bool("has_mcp", false),
                p.get_bool("mirror_synced", true), p.get_bool("protected", false),
                static_cast<int>(p.get_int("tool_count", 0))
            });
        }
    }

    const Json& wmed = snap.at_or_null("workspace_media");
    if (wmed.is_array()) {
        st.workspace_media.clear();
        for (const auto& m : wmed.as_array()) {
            std::string kind = m.get_str("kind", "image");
            std::string mp = m.get_str("path");
            if (st.active_video_path.empty() && kind == "video" && !mp.empty()) {
                st.active_video_path = mp;
            }
            st.workspace_media.push_back({ mp, m.get_str("name"), m.get_str("tag"), kind, m.get_int("bytes", 0) });
        }
    }

    const Json& es = snap.at_or_null("execution_steps");
    if (es.is_object()) {
        st.exec_progress.clear();
        for (const auto& [tid, obj] : es.as_object()) {
            ExecutionProgressState ep;
            ep.thread_id = tid; ep.platform = obj.get_str("platform"); ep.session_id = obj.get_str("session_id");
            ep.focus = obj.get_str("focus"); ep.running = obj.get_bool("running", false);
            ep.started_ms = obj.get_int("started_ms", 0); ep.kv_hit_pct = obj.get_double("kv_hit_pct", 0.0);
            const Json& steps = obj.at_or_null("steps");
            if (steps.is_array()) {
                for (const auto& item : steps.as_array()) ep.steps.push_back({ item.get_str("title"), item.get_str("status", "pending") });
            }
            if (!ep.steps.empty() || !ep.focus.empty()) st.exec_progress[tid] = std::move(ep);
        }
    }

    const Json& pty = snap.at_or_null("conpty_streams");
    if (pty.is_array()) {
        st.conpty_streams.clear();
        for (const auto& s : pty.as_array()) {
            ConPtyStreamItem item;
            item.stream_id = s.get_str("stream_id");
            item.seat_id = s.get_str("seat_id");
            item.label = s.get_str("label");
            item.cmdline = s.get_str("cmdline");
            item.running = s.get_bool("running", false);
            item.exit_code = static_cast<int>(s.get_int("exit_code", -1));
            const Json& lns = s.at_or_null("lines");
            if (lns.is_array()) {
                for (const auto& l : lns.as_array()) if (l.is_string()) item.lines.push_back(l.as_string());
            }
            st.conpty_streams.push_back(std::move(item));
        }
    }
    apply_pulse_snapshot_fields(st, snap);
}

} // namespace shuji
