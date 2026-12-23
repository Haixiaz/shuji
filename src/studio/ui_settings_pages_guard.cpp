// ShuJi v1.0.0 Flagship Settings Pages 3..6 (Composer, Risk/Redlines, Tide Relay & Gateway)
#include "ui_chrome.hpp"
#include "ui_draw_util.hpp"
#include "ui_vector_icons.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace shuji {

using namespace uidraw;
using uivec::UiIcon;

namespace settings_ui {
bool match_q(const std::wstring& query, const wchar_t* text);
void draw_slab(ID2D1DeviceContext2* dc, float x0, float y0, float x1, float y1);
void draw_switch(ID2D1DeviceContext2* dc, D2D1_RECT_F rc, bool on, bool hov);
void draw_action_btn(GpuRenderer& gpu, D2D1_RECT_F rc, UiIcon ic, const wchar_t* label, bool warm, bool hov);
}

void StudioChrome::render_settings_guard_pages(
    GpuRenderer& gpu, StudioState& st, D2D1_RECT_F body_rc, float& y, float /*t*/)
{
    auto* dc = gpu.d2d();
    const auto& f = gpu.fonts();
    const float x0 = body_rc.left;
    const float x1 = body_rc.right - 8.0f;
    const std::wstring& q = st.ov.settings_search;
    const bool searching = !q.empty();
    const int tab = st.ov.settings_tab;

    auto page_header = [&](const wchar_t* title, const wchar_t* sub) {
        auto pbr = make_vgrad(dc, y, y + 28.0f, rgba(255, 255, 255), rgba(230, 244, 255), rgba(182, 216, 244));
        gpu.draw_tracked_text(title, f.serif_h1.Get(), D2D1::RectF(x0, y, x1 - 44.0f, y + 32.0f),
                              pbr.Get(), 0.08f, DWRITE_TEXT_ALIGNMENT_LEADING, true);
        y += 33.0f;
        gpu.draw_tracked_text(sub, f.body_sub.Get(), D2D1::RectF(x0, y, x1, y + 20.0f),
                              solid(dc, rgba(146, 182, 216, 0.76f)).Get());
        y += 28.0f;
    };

    auto sec_title = [&](const wchar_t* label) {
        y += 6.0f;
        gpu.draw_tracked_text(label, f.serif_nav.Get(), D2D1::RectF(x0 + 2.0f, y, x1, y + 22.0f),
                              solid(dc, rgba(226, 240, 255, 0.92f)).Get(), 0.08f);
        y += 27.0f;
    };

    auto row_divider = [&](float ry) {
        draw_horiz_fade_line(dc, x0 + 18.0f, x1 - 18.0f, ry, rgba(164, 210, 248, 0.12f), 0.68f);
    };

    auto toggle_row = [&](const wchar_t* title, const wchar_t* desc, bool val, const char* key, bool has_next) {
        D2D1_RECT_F rrc = D2D1::RectF(x0, y, x1, y + 58.0f);
        if (pt_in_rect(st.cursor_x, st.cursor_y, rrc)) {
            dc->FillRoundedRectangle(D2D1::RoundedRect(D2D1::RectF(x0 + 4.0f, y + 2.0f, x1 - 4.0f, y + 56.0f), 8.0f, 8.0f),
                                     solid(dc, rgba(132, 204, 255, 0.035f)).Get());
        }
        gpu.draw_tracked_text(title, f.serif_act.Get(), D2D1::RectF(x0 + 18.0f, y + 9.0f, x1 - 78.0f, y + 29.0f),
                              solid(dc, rgba(242, 248, 255, 0.96f)).Get(), 0.01f);
        gpu.draw_tracked_text(desc, f.body_micro.Get(), D2D1::RectF(x0 + 18.0f, y + 31.5f, x1 - 78.0f, y + 50.0f),
                              solid(dc, rgba(140, 176, 210, 0.68f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        D2D1_RECT_F sw = D2D1::RectF(x1 - 56.0f, y + 19.5f, x1 - 18.0f, y + 38.5f);
        settings_ui::draw_switch(dc, sw, val, pt_in_rect(st.cursor_x, st.cursor_y, rrc));
        add_hit(st, rrc, HitKind::SettingsToggleBool, key);
        y += 58.0f;
        if (has_next) row_divider(y);
    };

    struct SegOpt { const wchar_t* label; const char* val; };
    auto segment_row = [&](const wchar_t* title, const wchar_t* desc, const char* key,
                           const std::string& cur_val, const std::vector<SegOpt>& opts, bool has_next) {
        float pill_total_w = static_cast<float>(opts.size()) * 76.0f + 5.0f;
        gpu.draw_tracked_text(title, f.serif_act.Get(), D2D1::RectF(x0 + 18.0f, y + 9.5f, x1 - pill_total_w - 24.0f, y + 29.5f),
                              solid(dc, rgba(242, 248, 255, 0.96f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);
        gpu.draw_tracked_text(desc, f.body_micro.Get(), D2D1::RectF(x0 + 18.0f, y + 32.0f, x1 - pill_total_w - 24.0f, y + 51.0f),
                              solid(dc, rgba(140, 176, 210, 0.68f)).Get(), 0.0f, DWRITE_TEXT_ALIGNMENT_LEADING, false, true);

        D2D1_RECT_F grp = D2D1::RectF(x1 - 16.0f - pill_total_w, y + 16.0f, x1 - 16.0f, y + 44.0f);
        dc->FillRoundedRectangle(D2D1::RoundedRect(grp, 7.0f, 7.0f), solid(dc, rgba(2, 6, 15, 0.68f)).Get());
        dc->DrawRoundedRectangle(D2D1::RoundedRect(grp, 7.0f, 7.0f), solid(dc, rgba(154, 198, 236, 0.15f)).Get(), 0.68f);
        float ow = (pill_total_w - 5.0f) / std::max<size_t>(1, opts.size());
        for (size_t i = 0; i < opts.size(); ++i) {
            D2D1_RECT_F orc = D2D1::RectF(grp.left + 2.5f + ow * i, grp.top + 2.5f, grp.left + 2.5f + ow * (i + 1), grp.bottom - 2.5f);
            bool act = (cur_val == opts[i].val);
            bool hov = pt_in_rect(st.cursor_x, st.cursor_y, orc);
            if (act || hov) {
                dc->FillRoundedRectangle(D2D1::RoundedRect(orc, 5.2f, 5.2f),
                                         solid(dc, act ? rgba(118, 196, 255, 0.18f) : rgba(118, 196, 255, 0.07f)).Get());
                if (act) dc->DrawRoundedRectangle(D2D1::RoundedRect(orc, 5.2f, 5.2f), solid(dc, rgba(182, 228, 255, 0.38f)).Get(), 0.68f);
            }
            gpu.draw_tracked_text(opts[i].label, act ? f.serif_ws.Get() : f.serif_micro.Get(),
                                  D2D1::RectF(orc.left, orc.top + 3.5f, orc.right, orc.bottom),
                                  solid(dc, act ? rgba(248, 252, 255) : rgba(154, 190, 224, 0.72f)).Get(), 0.01f, DWRITE_TEXT_ALIGNMENT_CENTER);
            add_hit(st, orc, HitKind::SettingsSetSegment, std::string(key) + "|" + opts[i].val);
        }
        y += 60.0f;
        if (has_next) row_divider(y);
    };

    // ---------------- PAGE 3: 发令框与快捷键 ----------------
    if (searching || tab == 3) {
        if (!searching) page_header(L"发令框与快捷键", L"配置多席位并发追问时机、发送按键绑定、执行约束模式与全局快捷键");
        if (settings_ui::match_q(q, L"发令 排队 发送 Enter Auto Review Plan")) {
            sec_title(L"发令框交互策略");
            settings_ui::draw_slab(dc, x0, y, x1, y + 180.0f);
            segment_row(L"忙碌席位追问策略", L"配置目标席位正在执行工具时后续追问指令的投递时机。",
                        "queue_mode", st.ov.queue_mode, { { L"排队等待", "queue" }, { L"立即直发", "immediate" } }, true);
            segment_row(L"发送消息按键", L"选择在底部发令框中按 Enter 直接发送，或按 Ctrl+Enter 发送。",
                        "send_key_mode", st.ov.send_key_mode, { { L"Enter", "enter" }, { L"Ctrl+Enter", "ctrl_enter" } }, true);
            segment_row(L"默认发令执行模式", L"Auto 允许实机改码；Review 锁定只读审计；Plan 仅输出方案不写盘。",
                        "default_exec_mode", st.exec_mode, { { L"Auto", "Auto" }, { L"Review", "Review" }, { L"Plan", "Plan" } }, false);
            y += 12.0f;
        }
        if (settings_ui::match_q(q, L"快捷键 Ctrl Alt 扇出 透视")) {
            sec_title(L"枢机全局快捷键星盘");
            const wchar_t* keys[6][2] = {
                { L"打开 / 关闭司天仪枢台设置中心", L"Ctrl + ," },
                { L"快速切换 星海 / 主座 / 星轨 三大视界", L"Ctrl + 1 / 2 / 3" },
                { L"按住开启 X-Ray 隐性交互热区蓝图", L"Alt (按住)" },
                { L"唤起全量已绑席位跨端 @ 扇出菜单", L"输入框键入 @" },
                { L"调出流内接棒 / 分屏 / ConPTY 主令面板", L"输入框键入 /" },
                { L"高危确认卡快捷放行或改派提交", L"1 / 2 / Enter" }
            };
            settings_ui::draw_slab(dc, x0, y, x1, y + 6.0f * 40.0f);
            for (int i = 0; i < 6; ++i) {
                gpu.draw_tracked_text(keys[i][0], f.body_sub.Get(), D2D1::RectF(x0 + 18.0f, y + 10.0f, x1 - 160.0f, y + 30.0f),
                                      solid(dc, rgba(226, 240, 252, 0.92f)).Get());
                gpu.draw_tracked_text(keys[i][1], f.mono_xs.Get(), D2D1::RectF(x1 - 158.0f, y + 11.0f, x1 - 18.0f, y + 29.0f),
                                      solid(dc, rgba(244, 214, 180, 0.88f)).Get(), 0.03f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                y += 40.0f;
                if (i < 5) row_divider(y);
            }
            y += 10.0f;
        }
    }

    // ---------------- PAGE 4: 风险确认与红线 ----------------
    if (searching || tab == 4) {
        if (!searching) page_header(L"GuardHook 风险确认与物理红线", L"管理发令框上方高危指令人工确认卡及不可绕过的内核硬红线");
        if (settings_ui::match_q(q, L"风险 高危 删除 Git 强杀 GuardHook 演练 红线 隐私 浏览器")) {
            sec_title(L"高危操作内联人工确认卡");
            settings_ui::draw_slab(dc, x0, y, x1, y + 4.0f * 58.0f);
            toggle_row(L"启用高危操作内联确认卡 (GuardHook Ask)", L"命中删除、强推或杀进程规则时在发令框上方弹出确认卡，支持仅本次放行或改派。",
                       st.ov.guard_ask_enabled, "guard_ask_enabled", true);
            toggle_row(L"拦截递归或强制删除 (rm -rf / Remove-Item -Recurse)", L"防止误删工作区目录、构建产物或未备份缓存。",
                       st.ov.ask_recursive_delete, "ask_recursive_delete", true);
            toggle_row(L"拦截高危 Git 覆写 (push --force / reset --hard / clean -f)", L"保护本地未提交工作树与远端分支历史不被强行抹除。",
                       st.ov.ask_git_destructive, "ask_git_destructive", true);
            toggle_row(L"拦截系统进程强杀与网络注册表变更 (Stop-Process / reg / netsh)", L"对修改系统服务、防火墙与强杀守护进程要求人工确认。",
                       st.ov.ask_sys_reg_proc, "ask_sys_reg_proc", false);
            y += 12.0f;

            D2D1_RECT_F demo_b = D2D1::RectF(x0, y, x0 + 242.0f, y + 32.0f);
            settings_ui::draw_action_btn(gpu, demo_b, UiIcon::Spark, L"注入演练确认卡预览（回主座查看）",
                                         true, pt_in_rect(st.cursor_x, st.cursor_y, demo_b));
            add_hit(st, demo_b, HitKind::SettingsActionBtn, "spawn_demo_approval");
            y += 42.0f;

            sec_title(L"内核级硬锁红线（Fail-Closed · 物理锁定不可关闭）");
            wchar_t blk_s[64]; std::swprintf(blk_s, 64, L"ARMED · 累计拦截 %d 次", st.guard_blocked_count);
            const wchar_t* locks[4][2] = {
                { L"密钥库与自定义隐私目录硬锁 (guard_policy.json)", blk_s },
                { L"无干扰后台策略：禁绝外部可见浏览器弹窗", L"ARMED · 强制内置侧栏" },
                { L"三端纯净引擎防火墙 (仅准入 Antigravity / Codex / DeepSeek)", L"ARMED · 0 越界准入" },
                { L"主控 hub_plan / hub_adopt HMAC-SHA256 权杖硬锁", L"ARMED · 常量时间校验" }
            };
            settings_ui::draw_slab(dc, x0, y, x1, y + 4.0f * 42.0f);
            for (int i = 0; i < 4; ++i) {
                dc->FillEllipse(D2D1::Ellipse({ x0 + 22.0f, y + 21.0f }, 2.4f, 2.4f), solid(dc, rgba(96, 228, 186, 0.92f)).Get());
                gpu.draw_tracked_text(locks[i][0], f.body_sub.Get(), D2D1::RectF(x0 + 34.0f, y + 11.0f, x1 - 196.0f, y + 32.0f),
                                      solid(dc, rgba(226, 240, 252, 0.92f)).Get());
                gpu.draw_tracked_text(locks[i][1], f.mono_xs.Get(), D2D1::RectF(x1 - 194.0f, y + 12.0f, x1 - 18.0f, y + 30.0f),
                                      solid(dc, rgba(138, 234, 202, 0.90f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                y += 42.0f;
                if (i < 3) row_divider(y);
            }
            y += 10.0f;
        }
    }

    // ---------------- PAGE 5: 潮汐接棒与门禁 ----------------
    if (searching || tab == 5) {
        if (!searching) page_header(L"潮汐接棒与原生物理门禁", L"配置额度触顶自动隔离 Worktree 接力阈值与四大交付物硬件门禁");
        if (settings_ui::match_q(q, L"潮汐 接棒 5H 7D Codex 熔断 Gatekeeper 物理门禁")) {
            sec_title(L"潮汐自动预警与隔离接棒阈值");
            settings_ui::draw_slab(dc, x0, y, x1, y + 120.0f + 58.0f);
            segment_row(L"5H 窗口预警锚点水位", L"Antigravity 与 Codex Plus 5 小时窗口已用比例达到该阈值时写入预警锚点。",
                        "relay_5h_pct", std::to_string(st.ov.relay_5h_pct),
                        { { L"80%", "80" }, { L"85%", "85" }, { L"90%", "90" } }, true);
            segment_row(L"7D 周额自动接棒水位", L"7 天周窗口接近耗尽时自动拉起独立 Git Worktree 备选引擎续接。",
                        "relay_7d_pct", std::to_string(st.ov.relay_7d_pct),
                        { { L"90%", "90" }, { L"95%", "95" }, { L"100%", "100" } }, true);
            toggle_row(L"暂停 Codex 席位派单（熔断保护开关）", L"手动或 7D 周额耗尽熔断后暂停向 Codex 派单，一键交由 Antigravity / DeepSeek 接力。",
                       st.codex_disabled, "codex_disabled", false);
            y += 12.0f;

            sec_title(L"Gatekeeper 四大工业级物理门禁在线状态");
            const wchar_t* gates[4][2] = {
                { L"代码门禁 (ES5 词法 + 单文件 <=500 行棘轮 + TreeHash 票据)", L"ONLINE · 0 漂移放行" },
                { L"成片门禁 (Media Foundation 24fps + FFmpeg -14 LUFS / -1 dBTP)", L"ONLINE · 硬件校音" },
                { L"三维门禁 (无头 Blender 洁净拓扑 + KTX2 + SpendLock 锁)", L"ONLINE · 0 非流形" },
                { L"二维门禁 (Windows WIC #2A2C30 纯灰框 + 零边缘伪字校验)", L"ONLINE · 光学像素检" }
            };
            settings_ui::draw_slab(dc, x0, y, x1, y + 4.0f * 42.0f);
            for (int i = 0; i < 4; ++i) {
                dc->FillEllipse(D2D1::Ellipse({ x0 + 22.0f, y + 21.0f }, 2.4f, 2.4f), solid(dc, rgba(132, 214, 255, 0.92f)).Get());
                gpu.draw_tracked_text(gates[i][0], f.body_sub.Get(), D2D1::RectF(x0 + 34.0f, y + 11.0f, x1 - 170.0f, y + 32.0f),
                                      solid(dc, rgba(226, 240, 252, 0.92f)).Get());
                gpu.draw_tracked_text(gates[i][1], f.mono_xs.Get(), D2D1::RectF(x1 - 168.0f, y + 12.0f, x1 - 18.0f, y + 30.0f),
                                      solid(dc, rgba(154, 220, 255, 0.90f)).Get(), 0.02f, DWRITE_TEXT_ALIGNMENT_TRAILING);
                y += 42.0f;
                if (i < 3) row_divider(y);
            }
            y += 10.0f;
        }
    }

    // ---------------- PAGE 6: 灵汐伴侣与网关 ----------------
    if (searching || tab == 6) {
        if (!searching) page_header(L"灵汐伴侣与移动加密网关", L"管理屏幕底缘 4px 零抢焦星弧光丝、:18792 手机端加密信道与内核版本档案");
        if (settings_ui::match_q(q, L"灵汐 4px 光丝 E2EE 18792 手机 网关 版本 1.0.1 tide gateway version")) {
            sec_title(L"桌面伴侣与局域网 E2EE 网关");
            settings_ui::draw_slab(dc, x0, y, x1, y + 58.0f + 72.0f);
            toggle_row(L"守护屏幕底缘 4px 星弧灵汐光丝 (shuji-tide.exe)", L"静止 ~3 FPS 超低功耗呼吸细线（严禁胶囊遮挡），贴底缘 180ms 置前秒唤主窗。",
                       st.ov.tide_companion_enabled, "tide_companion_enabled", true);

            wchar_t etitle[128];
            std::swprintf(etitle, 128, L"ShuJi Companion 统一加密网关  ·  0.0.0.0:%d  ·  已配对 %d 台设备", st.e2ee_port, st.e2ee_device_count);
            gpu.draw_tracked_text(etitle, f.serif_act.Get(), D2D1::RectF(x0 + 18.0f, y + 12.0f, x1 - 156.0f, y + 32.0f),
                                  solid(dc, rgba(242, 248, 255, 0.96f)).Get());
            gpu.draw_tracked_text(L"AES-256-GCM + AAD 硬件加密  ·  256 滑窗防重放  ·  hub_ask 拍板卡实时直推手机端", f.mono_xs.Get(),
                                  D2D1::RectF(x0 + 18.0f, y + 38.0f, x1 - 156.0f, y + 58.0f), solid(dc, rgba(142, 182, 218, 0.72f)).Get());
            D2D1_RECT_F tb = D2D1::RectF(x1 - 140.0f, y + 20.0f, x1 - 18.0f, y + 52.0f);
            settings_ui::draw_action_btn(gpu, tb, UiIcon::Gateway, L"E2EE 环回自检", false, pt_in_rect(st.cursor_x, st.cursor_y, tb));
            add_hit(st, tb, HitKind::SettingsActionBtn, "e2ee_selftest");
            y += 84.0f;

            sec_title(L"版本信息与纯原生底座规格");
            settings_ui::draw_slab(dc, x0, y, x1, y + 68.0f);
            gpu.draw_tracked_text(L"枢机 · 星弧海澜   ShuJi Native Workstation v1.0.1  ·  github.com/Haixiaz/shuji", f.serif_nav.Get(),
                                  D2D1::RectF(x0 + 18.0f, y + 12.0f, x1 - 18.0f, y + 33.0f),
                                  solid(dc, rgba(246, 224, 192, 0.96f)).Get(), 0.06f);
            gpu.draw_tracked_text(L"100% Pure Compiled Windows C++20  ·  D3D11 / HLSL SM5.0 / Direct2D 1.3 / DirectWrite 3 / SQLite WAL  ·  0 WebView  ·  0 C盘缓存",
                                  f.mono_xs.Get(), D2D1::RectF(x0 + 18.0f, y + 38.0f, x1 - 18.0f, y + 58.0f),
                                  solid(dc, rgba(142, 182, 218, 0.74f)).Get());
            y += 78.0f;
        }
    }
}

} // namespace shuji
