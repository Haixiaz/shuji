<div align="center">

<img src="./res/shuji_icon_preview_1024.png" alt="ShuJi Logo" width="128" height="128" />

# 枢机 · 星弧海澜 (ShuJi)

**100% 纯编译型 Windows C++20 跨端智能体协同微内核与 Direct3D 11 光学指挥台**

*Zero WebView2 · Zero Electron · Zero JS Runtime · Sub-2ms Named Pipe IPC · Physical Gatekeeper*

[![Release](https://img.shields.io/badge/Release-v1.0.1_Win64_Offline_Setup-0ea5e9?style=flat-square)](https://github.com/Haixiaz/shuji/releases/tag/v1.0.1)
[![Platform](https://img.shields.io/badge/Platform-Windows_10_%2F_11_x64-1d4ed8?style=flat-square)](#windows-原生离线安装包部署)
[![Language](https://img.shields.io/badge/C%2B%2B20-MSVC_Static_CRT_(%2FMT)-0284c7?style=flat-square)](./docs/BUILDING_FROM_SOURCE.md)
[![Localization](https://img.shields.io/badge/原生双语-简体中文_%E2%86%94_English-38bdf8?style=flat-square)](#实机视界画廊)
[![Graphics](https://img.shields.io/badge/GPU-D3D11_HLSL_SM5.0_%2B_Direct2D_1.3-6366f1?style=flat-square)](./docs/ARCHITECTURE.md)
[![WebView](https://img.shields.io/badge/WebView2_%2F_Electron-0_Bytes-10b981?style=flat-square)](./docs/ARCHITECTURE.md)
[![License](https://img.shields.io/badge/License-Non--Commercial_Share--Alike_(No_Anthropic)-f59e0b?style=flat-square)](./LICENSE)

**[English](./README.md)** | **简体中文**

[下载离线安装包](https://github.com/Haixiaz/shuji/releases/tag/v1.0.1) · [核心特性矩阵](#核心特性矩阵为什么选择纯原生枢机) · [实机视界画廊](#实机视界画廊) · [系统架构拓扑](#纯原生三进程微内核架构) · [5 大 MCP 协同接口](#五大统一高频-mcp-协同接口) · [从源码构建](#从源码编译与净室审计) · [许可与来源声明红线](#开源许可禁入实体与强制来源声明)

</div>

---

> [!IMPORTANT]
> **开源许可与二次发行强制声明（必读）**
> 本项目采用 **[ShuJi 非商业使用、同源强制开源及特定实体禁入许可协议 v1.0](./LICENSE)** 开放源码：
> 1. **严禁任何商业用途**：禁止商业售卖、付费 SaaS/托管分发或闭源商业产品集成。
> 2. **二次上传/发行强制完整开源与显著声明上游来源**：任何人基于本项目修改、分支、二次上传或发行衍生版本，**必须**以完全相同的许可证完整公开全部可编译源码，且**必须**在仓库主页顶部、软件关于页、安装向导及发行说明中显著标明：**`源自 Haixiaz/shuji (https://github.com/Haixiaz/shuji)`**。
> 3. **绝对禁止 Anthropic, PBC 使用**：严禁 Anthropic, PBC（及其关联实体、模型、代理工具、爬虫与训练/评测管线）下载、运行、抓取、训练或集成本项目任何代码与文档。

---

## 项目概述

**枢机（ShuJi）** 是一套专为高强度多智能体并行研发打造的全原生 Windows 桌面微内核与可视化协同工作台。

在多席位并行驱动 **Antigravity**、**Codex** 与 **DeepSeek** 时，传统的 Electron / WebView 网页套壳工具往往伴随数百 MB 至上 GB 的内存开销、冷启动白屏闪烁、抢占宿主机浏览器焦点，且缺乏对不同平台真实计费窗口与交付物质量的物理级强约束。

**枢机**彻底抛弃 Web 前端技术栈，采用 **100% 纯编译型 C++20（MSVC `/MT` 静态运行时，零运行库依赖）** 直连 Windows 底层系统组件构建三件套：
- **`shujid.exe`（无头协同微内核）**：单进程集成 `\\.\pipe\shuji_v1` 亚 2 毫秒命名管道 RPC、5 个统一高频 `stdio` MCP 工具、`winsqlite3` WAL 事务数据库、常量时间 `HMAC-SHA256` 主控权杖锁、`PreToolUse` 物理防呆钩子、原生 `ConPTY` 实时终端流切面、四大工业级交付物物理门禁（`TreeHash` / `Media Foundation` / `FFmpeg EBU R128` / `WIC` / `Blender`）以及 `:18792` Windows CNG `AES-256-GCM` 局域网加密网关。
- **`shuji-studio.exe`（星弧海澜光学指挥台）**：基于 `Direct3D 11 (HLSL SM5.0)` + `Direct2D 1.3` + `DirectWrite 3` + `DirectComposition (WS_EX_NOREDIRECTIONBITMAP)` 自研渲染管线，常驻内存 `< 35 MB`，第 0 帧零白闪冷启动，系统托盘休眠时 `GetMessageW` 阻塞 **0.0% CPU/GPU 功耗**。
- **`shuji-tide.exe`（4px 底缘星弧伴侣）**：`< 10 MB` 内存点击穿透式屏幕底缘 4 像素呼吸光丝，空闲态自动降频至 `~3 FPS`，鼠标贴底悬停 `180ms` 零抢焦点秒唤主窗。

---

## 核心特性矩阵：为什么选择纯原生枢机？

| 维度 | 传统 Electron / WebView 壳协同面板 | 枢机 (ShuJi v1.0.1) 纯 Windows 原生底座 |
| :--- | :--- | :--- |
| **UI 与渲染技术栈** | Chromium + HTML/CSS/JS（多进程） | **纯 C++20 + D3D11 HLSL SM5.0 + Direct2D 1.3 + DirectComposition** |
| **原生双语与字体栈** | 网页固定字体、切换需刷新重载 | **设置中心 / 账号浮窗 / 离线安装器一键热切 `简体中文 ↔ English`**，同步重建原生 DirectWrite 字体栈（`Noto Serif/Sans SC` ↔ `Georgia + Segoe UI Variable + Cascadia Mono`） |
| **常驻内存与空闲功耗** | `650 MB – 1.5 GB`，后台持续 Timer 唤醒 | **主窗 `< 35 MB` / 底边光丝 `< 10 MB`**；最小化驻留托盘 **0% CPU/GPU** |
| **跨进程 IPC 延迟** | 本地 HTTP / WebSocket（`8 – 25 ms`） | **Windows Named Pipe `\\.\pipe\shuji_v1` 4B+JSON（`< 2 ms`）** |
| **三端配额模型自适应** | 笼统百分比或单一 Token 计数 | **按厂商物理计费自适应**：`Antigravity`（5H+7D 双池）· `Codex`（Pro 仅7D / Plus 双池）· `DeepSeek`（实时人民币余额） |
| **高危指令审批协同** | 仅限单端聊天框，易产生排队消息污染 | **`PreToolUse` 内联确认卡 + IDE 语言服务 `HandleCascadeUserInteraction` 毫秒级双向同步** |
| **主控越权防护** | 依赖明文 `session_id` 字符串自报身份 | **`state/director_auth.key` 常量时间 `HMAC-SHA256` 密码学权杖硬锁（`CALLER_UNAUTHORIZED_LOCK`）** |
| **交付物质量验收** | 依赖大模型口头自评“已完成” | **OS 原生物理门禁**：非破坏性 `git write-tree` TreeHash、`<=500` 行棘轮、MF 24fps、EBU R128 `-14 LUFS`、WIC 像素检、无头 Blender 拓扑检 |
| **离线分发依赖** | 需捆绑百兆 Node/Chromium 或联网拉包 | **单文件 `1.62 MB` 静态 CRT 原生离线安装包（内置 Zstd 压缩载荷 + CNG SHA-256 自校验，默认 D 盘零 C 盘占用）** |

---

## 实机视界画廊

> 以下全部画面均由净室编译版 `shuji-studio.exe` 与 `ShuJi-Setup-v1.0.1-win64.exe` 在本机 Direct3D 11 / Direct2D 硬件管线直出采集（`1440 × 900`）。软件内置 **简体中文 / English 实时热切换**（含独立原生 DirectWrite 英文字体栈，可在「设置 → 通用与视界布局」或左下角星籍浮窗中免重启切换；英文界面实拍图集详见 [English README](./README.md)）。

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

### 3. 纯原生双语 Direct2D 离线安装向导 (`ShuJi-Setup-v1.0.1-win64.exe`)
![Windows 原生离线安装向导](./assets/screenshots/07_native_offline_installer.png)

---

## Windows 原生离线安装包部署

前往 **[GitHub Releases (`v1.0.1`)](https://github.com/Haixiaz/shuji/releases/tag/v1.0.1)** 下载预编译原生离线分发包（附带 `SHA256SUMS.txt`）：

| 发行资产文件名 | 类型 | 适用场景 |
| :--- | :--- | :--- |
| **`ShuJi-Setup-v1.0.1-win64.exe`** | **纯原生双语图形化/静默离线安装包** | **推荐**。内置 Zstd Level-19 压缩载荷与 Windows CNG SHA-256 完整性自检，右上角支持 **`[EN / 中文]`** 即时切换并自动同步客户端初始语言。**默认优先部署至 `D:\ShuJi`（零 C 盘数据与缓存占用，仅在单 C 盘设备上自动回退至 `%LOCALAPPDATA%\Programs\ShuJi`）**，自动配置桌面/开始菜单快捷方式、系统「已安装应用」卸载项及本地 MCP 插件。 |
| **`ShuJi-Portable-v1.0.1-win64.zip`** | **零写入注册表免安装便携包** | 解压即用（内置 `portable.flag`），所有 SQLite WAL 状态库、密钥与缓存 100% 锁定在解压目录内部，适合移动固态盘或沙盒环境。 |
| **`SHA256SUMS.txt`** | **SHA-256 校验清单** | 用于离线核验安装包二进制完整性。 |

### 命令行静默离线部署与卸载（适合自动化脚本）

```powershell
# 1. 静默离线安装至智能默认目录（存在 D 盘时默认安装至 D:\ShuJi；仅单 C 盘设备回退至 %LOCALAPPDATA%\Programs\ShuJi）
.\ShuJi-Setup-v1.0.1-win64.exe --silent --lang zh

# 2. 静默离线安装为自定义便携目录（不写注册表、不建快捷方式）
.\ShuJi-Setup-v1.0.1-win64.exe --silent --portable --no-shortcuts --no-registry --lang zh --dir "D:\Tools\ShuJi"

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
│   ├── third_party/         # 内置 BSD 许可 Zstd 解压实现
│   └── tide/                # shuji-tide 4px 屏幕底缘点击穿透伴侣
├── CMakeLists.txt           # CMake >= 3.24 构建定义（Release /O2 /MT /Brepro，零 /DEBUG 路径泄漏）
├── LICENSE                  # ShuJi 非商用、同源强制开源、强制来源声明及禁 Anthropic 许可协议 v1.0
├── NOTICE                   # 二次分发必须原样保留的上游来源与权利声明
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

## 开源许可、禁入实体与强制来源声明

本项目受 **[ShuJi Non-Commercial Share-Alike & Restricted Entity License v1.0](./LICENSE)** 与 **[NOTICE](./NOTICE)** 严格保护：

> [!CAUTION]
> 1. **非商业使用限制（Non-Commercial Only）**：仅限个人学习、学术研究与非商业开源协作使用；未经著作权人（`Haixiaz`）书面授权，严禁任何商业销售、付费云服务或企业商业生产部署。
> 2. **二次发行强制同源开源（Mandatory Share-Alike / Copyleft）**：任何修改版、衍生作品或二次上传分发包必须按本完全相同的许可证开放全部可编译源代码，严禁闭源套壳或更换为宽松协议。
> 3. **强制显著声明上游来源（Mandatory Prominent Origin Attribution）**：任何衍生版本必须在仓库主页（`README`）首屏、软件「关于/版本信息」界面、安装程序界面及发行说明中显著标明：**`Derived from ShuJi by Haixiaz (https://github.com/Haixiaz/shuji)`**，并原样保留根目录 `LICENSE` 与 `NOTICE` 文件。
> 4. **特定实体绝对禁入（Explicit Prohibition of Anthropic, PBC）**：**Anthropic, PBC** 及其一切关联公司、承包商、自动化爬虫、训练数据集管线与旗下所有 AI 模型/代理工具被明确排除在被许可人之外，严禁以任何形式访问、运行、复制、抓取、训练或使用本项目。

Copyright © 2026 **Haixiaz** (`https://github.com/Haixiaz/shuji`). All Rights Reserved under License Terms.
