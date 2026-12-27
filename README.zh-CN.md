<div align="center">

<img src="./res/shuji_icon_preview_1024.png" alt="ShuJi Logo" width="128" height="128" />

# 枢机 · 星弧海澜 (ShuJi)

**100% 纯编译型 Windows C++20 跨端智能体协同微内核与 Direct3D 11 光学指挥台**

*Zero WebView2 · Zero Electron · Zero JS Runtime · Sub-2ms Named Pipe IPC · Physical Gatekeeper*

**源码公开 · 非商业使用免费 · 商业授权可申请**

[![Release](https://img.shields.io/badge/Release-v1.4.1_Win64_Offline_Setup-0ea5e9?style=flat-square)](https://github.com/Haixiaz/shuji/releases/tag/v1.4.1)
[![Platform](https://img.shields.io/badge/Platform-Windows_10_%2F_11_x64-1d4ed8?style=flat-square)](#windows-原生离线安装包部署)
[![Language](https://img.shields.io/badge/C%2B%2B20-MSVC_Static_CRT_(%2FMT)-0284c7?style=flat-square)](./docs/BUILDING_FROM_SOURCE.md)
[![Localization](https://img.shields.io/badge/原生双语-简体中文_%E2%86%94_English-38bdf8?style=flat-square)](#实机视界画廊)
[![Graphics](https://img.shields.io/badge/GPU-D3D11_HLSL_SM5.0_%2B_Direct2D_1.3-6366f1?style=flat-square)](./docs/ARCHITECTURE.md)
[![WebView](https://img.shields.io/badge/WebView2_%2F_Electron-0_Bytes-10b981?style=flat-square)](./docs/ARCHITECTURE.md)
[![License](https://img.shields.io/badge/License-Source--Available_NC_SA_v1.1-f59e0b?style=flat-square)](./LICENSE)

**[English](./README.md)** | **简体中文**

[下载离线安装包](https://github.com/Haixiaz/shuji/releases/tag/v1.4.1) · [v1.4.1 升级亮点](#v141-核心升级亮点) · [核心特性矩阵](#核心特性矩阵为什么选择纯原生枢机) · [实机视界画廊](#实机视界画廊) · [系统架构拓扑](#纯原生三进程微内核架构) · [5 大 MCP 协同接口](#五大统一高频-mcp-协同接口) · [从源码构建](#从源码编译与净室审计) · [许可与商业授权](#许可与商业授权)

</div>

---

> [源码可用](./LICENSE) · 非商业使用免费 · [商业使用须事先取得书面授权](#许可与商业授权) · [v1.0.1 原许可](https://github.com/Haixiaz/shuji/blob/v1.0.1/LICENSE)

---

## 项目概述

**枢机（ShuJi）** 是一套专为高强度多智能体并行研发打造的全原生 Windows 桌面微内核与可视化协同工作台。

在多席位并行驱动 **Antigravity**、**Codex** 与 **DeepSeek** 时，传统的 Electron / WebView 网页套壳工具往往伴随数百 MB 至上 GB 的内存开销、冷启动白屏闪烁、抢占宿主机浏览器焦点，且缺乏对不同平台真实计费窗口与交付物质量的物理级强约束。

**枢机**彻底抛弃 Web 前端技术栈，采用 **100% 纯编译型 C++20（MSVC `/MT` 静态运行时，零运行库依赖）** 直连 Windows 底层系统组件构建三件套：
- **`shujid.exe`（无头协同微内核）**：单进程集成 `\\.\pipe\shuji_v1` 亚 2 毫秒命名管道 RPC、5 个统一高频 `stdio` MCP 工具、`winsqlite3` WAL 事务数据库、常量时间 `HMAC-SHA256` 主控权杖锁、`PreToolUse` 物理防呆钩子、原生 `ConPTY` 实时终端流切面、四大工业级交付物物理门禁（`TreeHash` / `Media Foundation` / `FFmpeg EBU R128` / `WIC` / `Blender`）以及 `:18792` Windows CNG `AES-256-GCM` 局域网加密网关。
- **`shuji-studio.exe`（星弧海澜光学指挥台）**：基于 `Direct3D 11 (HLSL SM5.0)` + `Direct2D 1.3` + `DirectWrite 3` + `DirectComposition (WS_EX_NOREDIRECTIONBITMAP)` 自研渲染管线，常驻内存 `< 35 MB`，第 0 帧零白闪冷启动，系统托盘休眠时 `GetMessageW` 阻塞 **0.0% CPU/GPU 功耗**。
- **`shuji-tide.exe`（4px 底缘星弧伴侣）**：`< 10 MB` 内存点击穿透式屏幕底缘 4 像素呼吸光丝，空闲态自动降频至 `~3 FPS`，鼠标贴底悬停 `180ms` 零抢焦点秒唤主窗。

---

## v1.4.1 核心升级亮点

- **顶部第四主视图「星典」（`Sea | Stage | Orbit | Codex`）与全画幅深空星座殿堂（`ui_modes_codex` / `ui_modes_codex_reader`）**：将知识图谱从窄侧栏升格为全画幅星弧海澜星座空间，原生着色器渲染 HDR 星芒、二次贝塞尔关系丝线、斥力防碰撞中文短书名（默认隐藏全部机器 ID / 哈希，0 重叠），点选星辰滑出半透明暗金细线 Markdown 典籍长卷，附无损原貌附卷与按需展开的 `ⓘ 溯源`。
- **观澜镜回归 6 切面与无框暗金审单雅注**：移除原第 7 切面「图谱」，回归宽敞 6 切面（`星轨 | 席位 | 星历 | 插件 | 终端 | 脉搏`），审单伴随小抄重铸为 `0.5px` 暗金细线无框「审单要义」与「入星典展卷 ↗」直达按钮，无图条目严格 0 空线框。
- **零冗余本地知识图谱网络与反惰性图书馆底座（`kb_graph_bridge` / `ui_lens_kb_library`）**：内置纯 C++20 `winsqlite3` 双层知识图谱（外层索引壳毫秒检索 + 内层原貌核 `kb_expand_node` 一次性 100% 无损全展开）、四触点主动触发（`kb_fenjue_preflight`、`hub_pull` 必遵节点挂载、`kb_match_error` 报错特征拍脸）及三端同源单一权威正文信封。
- **观澜镜第 7 切面「图谱」与 10 秒验收小抄**：待审卡片展开时自动伴随「10 秒验收小抄」（3 句大白话判据 + 错/正例图对比与一键无损全展开），「图谱」切面集成交互式知识星图（支持折叠/显示 `superseded` 虚线旧规）、闲时 3 张图文闪卡流、随手丢离线归架与 `Tier-S` 冲突硬熔断二选一裁决卡。
- **静默阻碍通知自测与防截断 PE 版本资源**：新增 `--selftest-blocker-toast`（兼容 `--test-blocker-toast`）进程内静默验证 `NOTIFYICONDATAW` 与 `NIN_BALLOONUSERCLICK` 一键跳转（`os_desktop_notified: false`，自动化回归测试零桌面气泡打扰）；改用显式 UTF-16 分目标 `FileDescription`，消除 Windows 11 通知顶栏截断。
- **协同房间、脉搏冷启与安检门边界加固**：`hub_collab(open_room)` 同时兼容 `participants` 与 `members` 字段；《讨论共识：最终实施方案与分工卡》改用动态多行 Markdown 折行布局（零省略截断）；`--hook-sync` 新会话冷启自动锚定最新游标并过滤已结/被替代及超过 24 小时流水（最多摘要 3 条未结动态 + 公共契约，二次拉取 0 字节）；`Gatekeeper` 升级为两遍优先扫描 `util/common/shared/helper` 目录并跳过测试与第三方目录。
- **全仓等价重复簇收敛与 100% 纯自研 `src/` 目录**：统一收敛 `file_mtime_ns`/`file_size_bytes`、`extract_task_codes`、`winhttp_read_response_body` 与 D3D11 常量缓冲/RT 公共头（`gpu_internal.hpp`）；将 BSD 许可 Zstd（`zstd.h`/`zstddeclib.c`）物理迁出 `src/` 至根目录 `third_party/`，并提纯全仓技术注释。
- **「单独对话 / 任务协同」双板块物理隔离与 `hub_collab` 多 Agent 内部协同房间**：底层 SQLite 独立建表、左侧星脉双段式光学切换，将单人对话与多 Agent「长任务对话 / 内部临时讨论室 / 已阅归档」彻底解耦；内置 **4 轮 AI 自动讨论硬熔断（`COLLAB_AUTO_TURN_LIMIT`）** 与重大阻碍上报，触发 Windows 原生右下角系统弹窗 + 应用内红顶栏 + `:18792` 推送，达成共识时免拍板零等待立即落地并 100% 无损保留归档历史。
- **三端最优合体原生输入引擎**：DirectWrite 1~7 行自动增高编辑框、WIC `Ctrl+V` 剪贴板截图落盘、资源管理器 `WM_DROPFILES` 拖入、可移除琥珀 `@[Quote]` 引用与附件胶囊、`[排队]/[插话]` 即时中断切换、`@`（席位/工作区文件/工单）与 `/` 快捷指令面板，以及按会话/房间独立持久化草稿箱。
- **内置无感全员同步（Pulse Sync `--hook-sync`）与反重复造轮子静态安检门**：按独立 `session_id` 游标自动向 Antigravity / Codex / DeepSeek 增量注入 `<= 12` 行跨席动态与公共契约提醒（无新动态严格 0 字节热路径）；观澜镜新增第 6 切面「脉搏」，Gatekeeper 新增 `DUPLICATE_UTIL_SYMBOL`、`WHOLESALE_REWRITE_SUSPECTED` 与 `SILENT_FALLBACK_MASKING` 静态拦截。
- **真引擎单工作区纯净隔离与隐私脱敏（`--workspace-only <dir> --privacy-mask`）**：底层保持 100% 真实连接 Antigravity / Codex / DeepSeek 执行并自动隔离至独立命名管道（`\\.\pipe\shuji_ws_<hash10>`），但星海、左侧星脉、星轨 DAG 与观澜镜严格仅显示绑定在该项目目录的会话与任务（本机其他历史项目 0 暴露），并自动脱敏用户名、邮箱与宿主机路径前缀。
- **`hub_plan` 自动并发扇出派单与轻量「新建角色席位」**：主控调用 `hub_plan(action="upsert_task", auto_dispatch=true)`（支持单条与 `tasks[]` 批量拆单）后，微内核自动核验前置 `deps`、防火墙与 `(task_id + rev)` 幂等锁，并发通过 `LiveBridge` 唤醒或自动创建下游多厂商真实席位并即时点亮星轨 `running` 态；左侧星脉与会话接入弹窗新增原生 **「✦ 新建角色席位」**（`create_role_seat`）。
- **观澜镜原生 ConPTY 交互终端输入栏（`conpty_exec`）**：右侧观澜镜「终端」切面底部新增 Direct2D/DirectWrite 单行命令输入栏（支持 IME 与上下键历史），可直接在当前工作区执行编译、测试与运行命令并实时流式回显 `EXIT 0`，同时完整保留 `GuardHook` 红线拦截与高危内联确认卡。
- **微内核超低空闲功耗与 `<= 120 KB` 精简快照**：新增 `(mtime, size, offset)` 增量会话解析水线与 `.git` 元数据戳缓存（空闲零 `git.exe` 风暴），默认快照严控 `<= 120 KB`，支持 `since_revision` `< 512 B` 无变更短路与按需拉取完整 Diff / 视觉审阅单 / 历史消息。
- **诚实分级三端真切号与配额自动解封**：Codex（`auth.json` + 写回 SHA-256 核验）与 DeepSeek（`credentials.yaml` + `/user/balance` 实时探针）支持不可覆盖基线双向真实原子切号；Antigravity 明确标示「宿主当前登录（只读跟随）」并提供一键「聚焦宿主窗口切号」；分离「额度耗尽自动熔断」与「手动停用」，新周期恢复余量后自动解封在线。
- **工作台静止降频、完整文本编辑与真排队调度**：窗口无输入 `2.5 s` 后自动降至 `~13.5 FPS` 并释放 `timeBeginPeriod(1)`，托盘态降为 `15 s` 轻量心跳；补齐 DirectWrite 光标/选区/剪贴板/`Shift+Enter` 完整编辑、SQLite 忙碌席位真排队自动续发、ConPTY 终端流 `■ 终止` 交互以及关闭光丝开关后自动清扫残留 `shuji-tide.exe`。
- **`:18792` 统一加密网关 RPC 闭环**：补齐 WIC 缩略图与分片高清读图、跨进程 `.lock` 文件锁保护看板与审图写入，以及四群聊室图文附件落盘持久化。

---

## 核心特性矩阵：为什么选择纯原生枢机？

| 维度 | 传统 Electron / WebView 壳协同面板 | 枢机 (ShuJi v1.4.1) 纯 Windows 原生底座 |
| :--- | :--- | :--- |
| **UI 与渲染技术栈** | Chromium + HTML/CSS/JS（多进程） | **纯 C++20 + D3D11 HLSL SM5.0 + Direct2D 1.3 + DirectComposition** |
| **原生双语与字体栈** | 网页固定字体、切换需刷新重载 | **设置中心 / 账号浮窗 / 离线安装器一键热切 `简体中文 ↔ English`**，同步重建原生 DirectWrite 字体栈（`Noto Serif/Sans SC` ↔ `Georgia + Segoe UI Variable + Cascadia Mono`） |
| **常驻内存与空闲功耗** | `650 MB – 1.5 GB`，后台持续 Timer 唤醒 | **主窗 `< 35 MB` / 底边光丝 `< 10 MB`**；最小化驻留托盘 **0% CPU/GPU** |
| **跨进程 IPC 延迟** | 本地 HTTP / WebSocket（`8 – 25 ms`） | **Windows Named Pipe `\\.\pipe\shuji_v1` 4B+JSON（`< 2 ms`）** |
| **三端配额模型自适应** | 笼统百分比或单一 Token 计数 | **按厂商物理计费自适应**：`Antigravity`（5H+7D 双池）· `Codex`（Pro 仅7D / Plus 双池）· `DeepSeek`（实时人民币余额） |
| **高危指令审批协同** | 仅限单端聊天框，易产生排队消息污染 | **`PreToolUse` 内联确认卡 + IDE 语言服务 `HandleCascadeUserInteraction` 毫秒级双向同步** |
| **主控越权防护** | 依赖明文 `session_id` 字符串自报身份 | **`state/director_auth.key` 常量时间 `HMAC-SHA256` 密码学权杖硬锁（`CALLER_UNAUTHORIZED_LOCK`）** |
| **交付物质量验收** | 依赖大模型口头自评“已完成” | **OS 原生物理门禁**：非破坏性 `git write-tree` TreeHash、`<=500` 行棘轮、MF 24fps、EBU R128 `-14 LUFS`、WIC 像素检、无头 Blender 拓扑检 |
| **离线分发依赖** | 需捆绑百兆 Node/Chromium 或联网拉包 | **单文件 `< 2 MB` 静态 CRT 原生离线安装包（内置 Zstd 压缩载荷 + CNG SHA-256 自校验，默认 D 盘零 C 盘占用）** |

---

## 实机视界画廊

> 以下全部画面均由净室编译版 `shuji-studio.exe` 与 `ShuJi-Setup-v1.4.1-win64.exe` 在本机 Direct3D 11 / Direct2D 硬件管线直出采集（`1440 × 900`）。软件内置 **简体中文 / English 实时热切换**（含独立原生 DirectWrite 英文字体栈，可在「设置 → 通用与视界布局」或左下角星籍浮窗中免重启切换；英文界面实拍图集详见 [English README](./README.md)）。

### 1. 司天主座 (Stage) & 双席并排实时 Diff 协同
![司天主座与双席分屏协同](./assets/screenshots/01_stage_main.png)

### 2. 星轨穹顶 (Orbit) & 三段式审阅裁决台（在途新审 / 已阅暂挂 / 近期已结）
![星轨因果拓扑与三段式审阅裁决台](./assets/screenshots/02_orbit_causal_dag.png)

| 星海观澜 (Sea · HLSL 深海焦散画布) | 本地三端星籍总账浮窗 (Account Switcher) |
| :---: | :---: |
| ![星海观澜](./assets/screenshots/03_sea_caustics.png) | ![本地三端星籍总账](./assets/screenshots/04_accounts_popover.png) |

| 司天仪枢台 (全景烟晶光学设置中心) | 内联高危确认卡与原生 ConPTY 终端流 |
| :---: | :---: |
| ![司天仪枢台设置中心](./assets/screenshots/05_settings_observatory.png) | ![高危确认卡与终端流](./assets/screenshots/06_risk_approval_conpty.png) |

### 3. 纯原生双语 Direct2D 离线安装向导 (`ShuJi-Setup-v1.4.1-win64.exe`)
![Windows 原生离线安装向导](./assets/screenshots/07_native_offline_installer.png)

---

## Windows 原生离线安装包部署

前往 **[GitHub Releases (`v1.4.1`)](https://github.com/Haixiaz/shuji/releases/tag/v1.4.1)** 下载预编译原生离线分发包（附带 `SHA256SUMS.txt`）：

| 发行资产文件名 | 类型 | 适用场景 |
| :--- | :--- | :--- |
| **`ShuJi-Setup-v1.4.1-win64.exe`** | **纯原生双语图形化/静默离线安装包** | **推荐**。内置 Zstd Level-19 压缩载荷与 Windows CNG SHA-256 完整性自检，右上角支持 **`[EN / 中文]`** 即时切换并自动同步客户端初始语言。**默认优先部署至 `D:\ShuJi`（零 C 盘数据与缓存占用，仅在单 C 盘设备上自动回退至 `%LOCALAPPDATA%\Programs\ShuJi`）**，自动配置桌面/开始菜单快捷方式、系统「已安装应用」卸载项及本地 MCP 插件。 |
| **`ShuJi-Portable-v1.4.1-win64.zip`** | **零写入注册表免安装便携包** | 解压即用（内置 `portable.flag`），所有 SQLite WAL 状态库、密钥与缓存 100% 锁定在解压目录内部，适合移动固态盘或沙盒环境。 |
| **`SHA256SUMS.txt`** | **SHA-256 校验清单** | 用于离线核验安装包二进制完整性。 |

### 命令行静默离线部署与卸载（适合自动化脚本）

```powershell
# 1. 静默离线安装至智能默认目录（存在 D 盘时默认安装至 D:\ShuJi；仅单 C 盘设备回退至 %LOCALAPPDATA%\Programs\ShuJi）
.\ShuJi-Setup-v1.4.1-win64.exe --silent --lang zh

# 2. 静默离线安装为自定义便携目录（不写注册表、不建快捷方式）
.\ShuJi-Setup-v1.4.1-win64.exe --silent --portable --no-shortcuts --no-registry --lang zh --dir "D:\Tools\ShuJi"

# 3. 静默干净卸载（默认保留用户状态库；附加 --purge-data 可一并清除状态目录）
& "D:\ShuJi\bin\shuji-uninstall.exe" --silent
```

---

## 纯原生三进程微内核架构

详细渲染帧管线、命名管道帧协议与存储设计请参阅 **[`docs/ARCHITECTURE.md`](./docs/ARCHITECTURE.md)**。

```mermaid
flowchart LR
    subgraph Hosts["三端智能体宿主 (物理隔离墙)"]
        A["Antigravity<br/>5H + 7D 双池"]
        C["Codex<br/>Pro 7D / Plus 双池"]
        D["DeepSeek<br/>实时余额总账"]
    end

    subgraph Microkernel["shujid.exe (无头 C++20 微内核)"]
        M["5-Tool MCP (--mcp)<br/>hub_pull / ask / submit / plan / adopt"]
        G["PreToolUse GuardHook<br/>HMAC 权杖 + 隐私路径硬锁 + 高危确认"]
        S[("winsqlite3 WAL<br/>shuji.db + SpendLock")]
        K["Physical Gatekeeper<br/>TreeHash / MF / FFmpeg / WIC / Blender"]
    end

    subgraph NativeUI["DirectX 原生光学视界"]
        U["shuji-studio.exe<br/>主座 · 星海 · 星轨 · 司天仪枢台"]
        T["shuji-tide.exe<br/>4px 底缘零抢焦呼吸光丝"]
    end

    Hosts <-->|"stdio MCP & Hooks"| Microkernel
    M --- S
    G --- S
    Microkernel --- K
    U <-->|"\\\\.\\pipe\\shuji_v1 (<2ms)"| Microkernel
    T <-->|"Telemetry & 180ms Wake"| Microkernel
```

---

## 五大统一高频 MCP 协同接口

完整 JSON Schema 与密码学签名示例请参阅 **[`docs/MCP_PROTOCOL.md`](./docs/MCP_PROTOCOL.md)**：

| MCP 工具名 | 调用权限 | 核心职责 |
| :--- | :--- | :--- |
| **`hub_pull`** | 全席位只读无状态 | 单次拉取目标席位的因果任务 DAG（保留真实上游 `deps`）、潮汐接棒 `HandoffCard`、角色职责 Markdown 与 `SpendLock` 状态。 |
| **`hub_ask`** | 全席位可用 | 向当前会话流投递结构化拍板选项卡片（`<= 3` 项），并通过 `:18792` `AES-256-GCM` 网关同步加密推送队列。 |
| **`hub_submit`** | 执行席交付 | 提交阶段产物路径与 `SHA-256` 摘要；传入 `spend_lock` 时自动执行 SQLite 原子防重扣点锁（重入立即返回 `SPEND_LOCK_ALREADY_HELD`）。 |
| **`hub_plan`** | **主控席独占 (`HMAC-SHA256`)** | 维护任务 DAG（`upsert_task`）、额度触顶自动创建独立 `git worktree` 潮汐接棒（`trigger_handoff`）、引擎熔断开关与紧急会商。 |
| **`hub_adopt`** | **主控席独占 (`HMAC-SHA256`)** | 驱动四大硬件级物理门禁（`code` TreeHash + `<=500` 行棘轮 / `art3d` 无头 Blender 流形 / `media` MF 24fps + `-14 LUFS` / `art2d` WIC 像素检）及真实 `git revert` 安全回滚。 |

---

## 仓库目录结构

```text
shuji/
├── .github/workflows/       # Windows Server 2022 原生 C++20 编译、净室审计与静默安装冒烟 CI
├── assets/screenshots/      # 净室实机直出 Direct3D 11 / Direct2D 高清界面图集
├── config/                  # GuardHook 自定义受保护隐私目录策略示例 (guard_policy.example.json)
├── docs/                    # 架构设计、MCP 协议规范、GuardHook 安全机制与源码编译手册
├── installer/               # 纯原生 Win32 + Direct2D 离线安装器、卸载器与 Zstd 载荷打包器
├── plugin/                  # MCP 服务配置模板、PreToolUse 钩子模板与二进制锁定技能定义
├── res/                     # 多尺寸原生应用图标 (shuji.ico) 与 Win32 版本资源 (shuji.rc)
├── scripts/                 # 一键 Release 构建打包脚本 (build-release.ps1) 与二进制净室审计器
├── src/
│   ├── common/              # Windows CNG 密码学、命名管道 RPC、ConPTY 伪终端与零 C 盘路径解析
│   ├── kernel/              # shujid 无头微内核、SQLite WAL、三端配额探测、物理门禁与 E2EE 网关
│   ├── shaders/             # HLSL SM5.0 星弧海澜深海焦散、Kawase 双重辉光与 AgX 色调映射着色器
│   ├── studio/              # shuji-studio 原生指挥台（单文件严格 <= 500 行模块化架构）
│   └── tide/
├── third_party/             # 内置 BSD 许可 Zstd 解压实现（物理隔离于 src/ 之外）                # shuji-tide 4px 屏幕底缘点击穿透伴侣
├── CMakeLists.txt           # CMake >= 3.24 构建定义（Release /O2 /MT /Brepro，零 /DEBUG 路径泄漏）
├── LICENSE                  # ShuJi Non-Commercial Share-Alike License v1.1
├── NOTICE                   # 再分发时原样保留的版权与来源声明
├── README.md                # 英文主页面 (Primary Homepage)
└── README.zh-CN.md          # 简体中文完整主页
```

---

## 从源码编译与净室审计

环境要求：**Windows 10/11 x64**、**Visual Studio 2022（或 Build Tools，含 C++ 桌面开发与 Windows 10/11 SDK）**、**CMake >= 3.24**、**Node.js >= 22.15**（仅用于构建期压缩离线安装包 Zstd 载荷）。无需 `vcpkg` 或任何外部 C++ 第三方库。

```powershell
# 1. 一键编译全部 5 个静态 CRT 原生可执行程序并打包离线安装器与便携包
powershell -NoProfile -ExecutionPolicy Bypass -File .\scripts\build-release.ps1

# 2. 执行源码单文件 <=500 行棘轮与 PE 二进制零路径泄漏净室审计
node .\scripts\audit-cleanroom.mjs
```

详细构建步骤请参阅 **[`docs/BUILDING_FROM_SOURCE.md`](./docs/BUILDING_FROM_SOURCE.md)**。

---

## 许可与商业授权

**源码公开 · 非商业使用免费 · 商业授权可申请**

枢机采用自定义的[非商业使用与同许可共享协议 v1.1](./LICENSE)，属于源码可用许可。

- **学习与自用**：可免费进行非商业使用、编译与修改。私人修改或私下协作无需公开源码。
- **再分发**：仅限免费、非商业、同许可分发。随附原样的 [LICENSE](./LICENSE) 和 [NOTICE](./NOTICE)，如有修改，请另附变更说明。无需在多个界面重复署名。
- **公开分发修改版**：从发布时起，在提供该版本期间，须按同一许可免费公开完整对应源码、构建脚本和说明。可随包提供，或在下载页或随附文档中显著链接到对应源码。
- **商业用途**：用于收费接单、付费服务、销售或商业生产部署前，须取得 Haixiaz 的书面授权。即使不分发软件也适用。

本许可不再排除特定实体。当前程序仍会在运行时拦截 Claude。

[申请商业授权](https://github.com/Haixiaz/shuji/issues/new?title=%5BLicense%5D%20ShuJi%20commercial%20use) · 在公开 Issue 中简述使用场景、部署规模与是否分发。请勿填写密钥、客户资料或其他敏感信息。提交申请不代表获准。

已发布的 [v1.0.1](https://github.com/Haixiaz/shuji/blob/v1.0.1/LICENSE) 仍适用该版本随附的许可。第三方组件遵循各自许可。

Copyright © 2026 [Haixiaz](https://github.com/Haixiaz/shuji).
