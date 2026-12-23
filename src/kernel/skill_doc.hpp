#pragma once
// Binary-Locked Skill Definition for ShuJi Kernel v1.0.0 (`shujid.exe --skill-doc`)
#include <string>

namespace shuji {

inline constexpr const char* kShujiVersion = "1.0.1";

inline std::string build_embedded_skill_doc() {
    return std::string(R"MD(---
name: shuji
description: 使用「枢机 (ShuJi Kernel v1.0.1)」纯 Windows 原生跨端协同微内核（shujid.exe）的 5 个统一高频 MCP 接口（hub_pull / hub_ask / hub_submit / hub_plan / hub_adopt）与星弧海澜原生指挥台（shuji-studio.exe / shuji-tide.exe），实现 Antigravity、Codex 与 DeepSeek 三端实时配额总账、因果任务 DAG、潮汐接棒与原生物理门禁验收。
---

# 枢机 (ShuJi Kernel v1.0.1) · 纯 Windows 原生跨端协同微内核指南

- **内核版本**：`1.0.1`（由 `shujid.exe --skill-doc` 直接导出，与二进制 100% 锁定一致）

## 一、5 个统一高频 MCP 协同接口（`shujid.exe --mcp`）

1. `hub_pull`：单次无状态拉取指定席位的任务 DAG（`shuji.db` WAL 双向同步，保留真实 `deps`）、最新 `HandoffCard`、角色职责 Markdown 与 `SpendLock` 列表。
2. `hub_ask`：向当前对话流插入结构化拍板选项卡片（`<= 3` 项），并可通过 `:18792` AES-256-GCM 加密网关实时推送至已配对伴侣端。
3. `hub_submit`：提交阶段交付物 SHA-256 与交接摘要；涉及付费生成时传入 `spend_lock` 自动执行 SQLite 原子防重扣点锁（重入返回 `SPEND_LOCK_ALREADY_HELD`）。
4. `hub_plan`：**主控席专用（带外身份 + HMAC-SHA256 权杖硬锁 `CALLER_UNAUTHORIZED_LOCK`）**。支持 `upsert_task`、`trigger_handoff`（动态席位 + 真实 `git worktree` 隔离接棒）、`set_engine_off`、`emergency_room`。
5. `hub_adopt`：**主控席专用（HMAC 权杖硬锁 + `TreeHash` 前后一致性校验）**。内置代码门禁（单文件 `<= 500` 行棘轮 + `git write-tree` TreeHash）、三维门禁（无头 Blender 流形拓扑 + KTX2）、成片门禁（Media Foundation 24fps + FFmpeg `-14 LUFS / <= -1.0 dBTP`）、二维门禁（Windows WIC 分辨率与纯灰底框）与真实 `git revert` 安全回滚。

## 二、纯原生二进制组件与 PreToolUse 内核守卫

- **无头微内核 (`shujid.exe`)**：支持 `--daemon` / `--mcp` / `--guard-check` / `--hook-heartbeat` / `--skill-doc` / `--e2ee-selftest` / `--status`。
- **星弧海澜指挥台 (`shuji-studio.exe`)**：100% 纯 C++20 + D3D11/HLSL SM5.0 + Direct2D 1.3 + DirectComposition，0 WebView2/Electron/JS，内置 ConPTY 实时终端流、双向高危确认卡与三段式审阅裁决台。
- **4px 底缘星弧伴侣 (`shuji-tide.exe`)**：静止 `~3 FPS` 超低功耗呼吸光丝，光标贴底缘 `180ms` 零抢焦秒唤主窗。
- **IDE `PreToolUse` 物理防呆 (`shujid.exe --guard-check`)**：内置密钥与自定义隐私目录硬锁（`guard_policy.json`）、无干扰后台外部浏览器拦截（`EXT_BROWSER_LOCK`）、纯净三端引擎防火墙（仅准入 Antigravity / Codex / DeepSeek）与高危操作内联确认卡。
)MD");
}

} // namespace shuji
