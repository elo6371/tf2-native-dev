# TF2 Native 项目现状（2026-12-04 晚间版）

> 本文件取代 `docs/PROJECT-STATUS-2026-12-01.md`、`docs/PROJECT-STATUS-2026-11-30.md` 及所有更早的状态快照。
> 任务清单仍以 `docs/reports/MASTER-TASKLIST.md` 为唯一真相；本文件只回答一个问题：**到 2026-12-04 晚间为止，这个项目实际是什么状态**。

## 0. 一句话状态

v0.1.0 的**便携包已经能跑**：双击 `run.bat` 或把 `.dem` 拖上去，Direct2D 启动器出现 → 打开录像后**直接进工作区**（五轨 + 右侧玩家面板 + 顶栏「← 启动器」）→ 画面、声音、字幕、HUD、第三人称武器都在。渲染、动画、协议三条主线的定向门禁全绿，全链（`verify-all` 43 步 / `verify-release` 21 步）**未跑**，按所有者裁决延后，本批以人眼实测验收。

## 1. 用户能直接用的东西

| 项 | 路径 / 读数 |
|---|---|
| 便携包（文件夹） | `C:\Users\Administrator\Desktop\TF2-Demo-Player-Portable\`（8 项） |
| 便携包（压缩包） | `C:\Users\Administrator\Desktop\TF2-Demo-Player-Portable.zip`，**1995845 B**，sha256 `277c7dea792da0b7ef4f99d3263fea5c2406de5d8af3c9705026289aedb54a0e` |
| 主程序 | `tf2_demo_native.exe`，**4236800 B**，sha256 `a48ca02abb528d48a4d2a129d8d3d6630e8b357991dbb2beb90dc2e779dee25e` |
| 构建侧车 | `tf2_demo_native.identity`（449 B）：`sourceTree=21b05426f66d`、`buildUtc=2026-12-04T11:01:03Z`、`dirtyTracked=0`、`dirtyUntracked=3915` |
| 版本 | `VERSION.txt`：`package=tf2_demo_native version=0.1.0 versionCode=100` |
| 包内文档 | `README.md`（5025 B，含启动窗口/工作区说明）、`RELEASE-NOTES.md`（20232 B，= 仓库 `docs/reports/V0.1.0-RELEASE-NOTES-2026-12-03.md`）、`LICENSE`、`THIRD-PARTY-NOTICES.md` |
| 压缩包完整性 | 解包后与文件夹逐文件 sha256 比对 **8/8 MATCH**（`.scratch/checkzip.ps1`） |

**怎么跑**：解压 → 双击 `run.bat`（或把 `.dem` 拖到 `run.bat` 上）→ 启动器里选录像/拖入录像 → 自动进工作区。回到启动器：`Esc` 或顶栏右侧「← 启动器」。

**注意**：便携包目录里有 `settings.ini` / `ui.ini` 属正常（产品退出时会写回音量、视角等偏好）；交付/重打 zip 前要删掉，否则会把本机设置带给别人。

## 2. 仓库与 HEAD

| 项 | 实测 |
|---|---|
| 工作树 | `D:/TF2_Native_Worktrees/t117-merge` |
| 分支 | `task/merge-all` |
| HEAD | `21b05426`（`21b05426f66db986d32332bd0438aeb8b2f024aa`，2026-12-04 18:57:55 +0800） |
| `git describe` | `snapshot-2026-12-03-pre-d2d-32-g21b05426` |
| 提交总数 | 1899 |
| tracked dirty | **0** |
| untracked | 3915 项（各棵 `native/build-*` 构建树、`work/`、`.scratch/` 等，未纳入版本库） |
| 后端主库 | `elo6371/tf2-native-dev`（私有） |

**代码规模**（`native/src` + `native/include` + `native/tools`）：**312** 个 `.cpp/.h`、**176689** 行。

**门禁规模**：仓库根 **169** 个 `.sh`（全仓库 267 个 `.sh`）；`gate-registry-check.sh` → `GATE-REGISTRY=PASS gates=115 registered=54 excluded=61`。

**文档**：`docs/` 下 **289** 份 Markdown；`evidence/` 收录 **6891** 个文件。

## 3. 这一轮（2026-12-03 → 2026-12-04）实际改了什么

按提交时间倒序，全部已合入 `task/merge-all`：

| 提交 | 内容 |
|---|---|
| `21b05426` | docs(tasklist)：记录「开档进工作区」修复 |
| `052a3866` | test(evidence)：新外壳下重跑 player-animation 像素门禁（6 份 summary） |
| `24e3d72e` | **feat(ui)：打开录像直接进工作区 + 顶栏「← 启动器」**（`ui_d2d.h`/`ui_d2d.cpp`/`d2d_shell_probe.cpp`/发布说明） |
| `0ea82c03` | docs(tasklist)：记录 v0.1.0 最终打包读数 |
| `d08ba842` | docs(release)：记录 D2D 默认外壳与重钉后的 v0.1.0 包 |
| `c6966ad3` | test(evidence)：新外壳下重跑 timeline / HUD / 武器 / 职业像素门禁（337 文件） |
| `7abbf2ed` | **feat(ui)：D2D 外壳画出底部五轨 + 逐条复查；外壳默认翻转为 D2D**（14 文件 +1234/−70） |
| `7db18e76` | fix(animation,cosmetics)：发布 drive 层，按非逆矩阵合成饰品皮肤 |
| `13b16d8e` / `1df176e3` | docs(release)：记录职业像素重钉与便携包重打 |
| `17e6a555` | fix(tools)：职业像素台账写主体名而不是最后一个身体 |
| `4292fb88` | fix(gates)：实例 id 通道剔除道具，并标注 drive 选中的 clip |

**本轮修掉的那个真缺陷（所有者 2026-12-04 实测报的）**：从启动器打开 `.dem` 后，录像在播（开场声音都出来了）但画面还停在启动器。

- 根因不是渲染：`d2dOpenDemoPath`（`native/src/main.cpp:3081-3122`）不原地进工作区，它拼 `"<exe>" --demo "<path>"` 用 `CreateProcessW` 起新进程、再 `PostMessageW(g_productWindow, WM_CLOSE)` 关掉自己；新进程的 `ShellStage` 从 `Startup` 开始（`native/src/ui_d2d.cpp`），而当时唯一能进工作区的路径是点一条异常行（`ShellEvent::ActivateRow`）。没人替用户点那一下，于是看到的是「又一次启动器」。
- 修法：`Impl::draw()` 在选 stage 之前读一帧 `snapshot`，`snapshot.screen == UiScreen::Player && !snapshot.demoPath.empty()` 即进 `Workspace`——走产品已有状态（`native/src/native_ui.cpp:358-364 confirmImport()` 置 `screen_ = UiScreen::Player`），**没有新增回调、没有新增输入字段**。
- `launcherPinned` latch：`UiScreen::Player` 整个会话都是 Player，没有 latch 的话 `Esc`/返回按钮当帧回启动器、下一帧又被拽回工作区。`Esc`、顶栏按钮、点异常行三处分别置位/清位，换录像也清一次。
- 顶栏按钮：`computeWorkspaceLayout` 在 bar 右端切出 `layout.returnButton`（`kWorkspaceReturnButtonWidth = 96` DIPs、`kWorkspaceReturnButtonGap = 12`），title/status/hint 按「扣掉按钮后的宽度」分配；`hitTestWorkspace` 把它排在最前；点击与 `Esc` 同一条路（`ShellEvent::ReturnToStartup`）。

## 4. 现在的软件能做什么

### 4.1 渲染 / 光照
LT-1 Clean-Matte 预设；LT-3 RGB lightwarp（NPAR 2007 §5.1，`2.0` 不平方、CLAMP 采样器）；LT-4 VDC 连续 ambientboost + 真 `r_lightaverage` 时间平滑；LT-2 lump 15/54 回退 + `.hlsl` Top-4；CA-03 光照图 Gamma×OVERBRIGHT 2.0。世界几何：viewer-winding 背面剔除修正、DB-1 QAngles 范围修复、DB-4a/b 动态 brush 逐 tick 位姿与绘制。

### 4.2 动画 / 第一人称
CA-02c 单点插值（默认关）；A8 9/8 向移动混合；A11 脚部朝向 + B-1 `aimYaw` 修正；A12 手势层；A13 切枪 holster/deploy；D-26 tick-pure 相位（`--tick-phase-pure` 默认关）。

**默认开启**（`native/src/main_cli.h` 实测）：`g_cliFirstPerson = true`(:88)、`g_cliFootOrientation = true`(:113)、`g_cliGestureLayer = true`(:118)、`g_cliCosmetics = true`(:126)、`g_cliGameplayFx = true`(:158)、`g_cliGameplayFxParts = kGameplayFxPartAll`(:159)、`g_cliGameplayFxUberSource = 0`(:160)。

**第三人称玩家默认持武器**（2026-12-03 owner 裁决，`5201612c`）：跟随/观战模式下第三人称身体手上有该职业武器，按骨骼挂点定位；`--player-weapon-attach off` 保留为 A/B 对照。

### 4.3 UI 外壳（两套，D2D 是默认）
`native/include/ui_d2d.h:64` `ShellMode mode = ShellMode::D2D;`、:68 `reason = "d2d-default"`。默认外壳 = **Direct2D 自绘**（940×640 启动窗口 + 工作区）；`--ui-shell-d2d off` 回到旧 Win32 外壳（菜单栏/工具栏/状态栏/旧按钮，`createNativeUiControls` 只在非 D2D 模式创建，见 `native/src/main.cpp:4905-4928`）。

**启动器**：拖入/打开 `.dem`、最近打开列表、分析扫描进度、异常列表（`analysis: motion anomalies=32 hints=106`）。

**工作区**（打开录像后自动进入）：
- 顶栏：地图名（左）、`tick N / M · 播放中|暂停|就绪`（中）、`Esc 返回启动 · F12 逐条复查 · 异常 N`（右）、**「← 启动器」按钮（最右）**。
- 右侧玩家面板：RED/BLU 竖条、血量、12 名玩家，点行 = 跟随该实体。
- 底部五轨（`native/include/timeline_hud.h` + `native/src/timeline_hud.cpp`）：回合带（R1..Rn + 胜方描边）、击杀（RED 在中线之上 / BLU 之下）、异常轨道（红块宽度 = 异常持续 tick）、在场条（`presence`，按 `m_lifeState` 着色）、视角转速曲线（`curveThresholdY` 阈值线 + 逐列柱）、聚焦异常时的逐 tick 行（`focus.halfWindow` 窗口）。
- 逐条复查状态机（`native/include/timeline_hud.h:318 TimelineReviewMachine`）：`kSlowSpeed = 0.25`、`Slow → Countdown`（3-2-1）→ 停留 1 秒 → 1× 播放 2 秒；`step(±1)` / `replay()` / `toggleAuto()` / `stop()`；`TimelineReviewButton { Prev, Replay, Next, Auto, Exit }`。`F12` 开关横幅。
- 启动器阶段**禁全屏**（`native/src/main.cpp:3317-3327 toggleProductFullscreen` 里 `stage() == ShellStage::Startup` 时拒绝并记 `window: fullscreen refused source=... reason=launcher`）。

**产品侧接线点**（不是空壳，逐处可查）：`native/src/main.cpp:1865` `g_timelineReview`；:3196 `input.focus = hudTimelineFocus()`；:3198 `input.review = g_timelineReview.view()`；:3240 `d2dFollowEntityCallback`；:3248 `d2dReviewActionCallback`（button 0/1/2/3/4）；:3268 `d2dToggleReviewCallback`；:4922-4926 五个回调注册；:15714-15739 帧循环 `g_timelineReview.update(...)` + `takeCommands()` → `applyPlaybackRequest`。

**其它 UI**：S2b 深色主题（棕黑 `#1E1A18/#28231F/#322C28`，红 `#B8383B` 蓝 `#5885A2`）、设置面板（Ctrl+,）、子弹轨迹、第一人称准心、P4 玩法特效（治疗束/Pyro 火焰/Uber/Kritzkrieg/暴击/第一人称发光）。

### 4.4 数据 / 协议
D-29 双槽基线缓存 + gap 回退；DB-3 四账分类；实体 QAngles/VectorXY 修复；basemap 回退到 exe 旁的 `demos_tf_maps`；`.dem` 协议按 `demostf/parser` + `allprops.txt` 核对。

### 4.5 命令行
`native/src/main_cli.h` 共 **74** 个开关，含 `--demo`、`--tf-root`、`--window-size`、`--ui-shell-d2d on|off`、`--ui-shell-legacy`、`--hidden-window`、`--capture-*`、`--hud-*`、`--world-*`、`--first-person`、`--player-weapon-attach`、`--cosmetics`、`--gameplay-fx` 等。

## 5. 验证状态（哪些绿、读数是多少、哪些没跑）

### 5.1 本轮亲自跑过并 PASS 的

| 门禁 | 读数 |
|---|---|
| `d2d_shell_probe --self-test` | **PASS checks=352** |
| `d2d_shell_probe --smoke` | **PASS checks=32 frames=4**（空壳停在启动器 → 置 Player+demoPath 后**不点任何东西**进工作区 → 点「← 启动器」回启动器 → 下一帧仍是启动器（latch）→ 点异常行再进工作区 → F12 → 点播放头 → 点玩家行 → Esc → 仍是启动器） |
| 真实产品 trace（`--demo` snakewater） | `d2d: prepresent call=1 stage=startup size=940x640` → `call=2 stage=workspace` + `d2d: stage=workspace` |
| 真实产品截图 | `.scratch/shot/workspace2.png`（956×679）：顶栏地图名 + `tick 2838 / 64352 · 播放中` + 五轨 + 12 名玩家面板 + 「← 启动器」按钮，3D 画面正常 |
| 包内冒烟（发行包 exe） | `--version` rc=0；`--demo` 90 秒 trace 261403 行，`drawable=1` 出现 **1620** 次，`d2d: stage=workspace` 有记录，退出后目录无 `settings.ini` 残留 |
| `player-animation-pixels.sh` | **PASS**：`MASK pixels=260164 of 835504 (31.14%)`、`identity-coloured=7931 scenery=252233 (30.19%)`、body distinct colours **2527** ≥ 200、mean luminance **100.3** ≥ 12.0、pure-black **0.005** ≤ 0.35、`animation-off vs animated: differ=5045 (63.61%)`、`SCENERY vs animated differ=420 (0.17%) ≤ 1.0%` |
| `third-person-weapon-check.sh` | **PASS**：`cases=4 frame-size=4 phase-pinned=4 attached-deterministic=4 off-is-baseline=4 attach-row=4 refused-row=0 weapon-pixels=4` |
| `gate-registry-check.sh` | **PASS** `gates=115 registered=54 excluded=61` |
| 便携包 zip | 解包 **8/8 MATCH** |

### 5.2 2026-12-04 在新外壳上复跑过的（读数见发布说明 §4）

`match-timeline-check.sh` PASS（product offset == probe offset = 10319，rounds=2 kills=248 anomalies=32）；`review-workspace-check.sh` PASS（186 断言）；`hud-check.sh` PASS（200% 缩放下 region 改动 138880、区外 0）；`build-identity-check.sh` PASS（222 断言）；`idle-spin-check.sh` PASS；`camera-ui-check.sh` PASS；`class-pixels-check.sh` PASS（四职业 16 帧重抓，identity 两次捕获字节相同）；`pin-provenance-check.sh` PASS（84 断言）。

### 5.3 没跑的（必须说清楚）

- **`verify-all.sh` 43 步**：未跑。
- **`verify-release.sh` 21 步**（`launch-hygiene debt-claim verify-all rebuild outline third-person-weapon body-appearance class-pixels build-identity world-geometry-budget install-cli-contract playback-error-paths timeline hud-live cosmetics crosshair settings-panel phase-seek pose-invariant timeline-hud pin-provenance`）：未跑。
- 两项均按 `OWNER-RULING-2026-12-02.md` 第 5 条与 2026-12-03 14:03 裁决**延后**，本批以所有者人眼实测验收。**这不是 PASS，是 NOT RUN。**

## 6. 已知缺口与未验证项（诚实清单）

### 6.1 与所有者上一轮印象不一致的三条（现状已变，逐条更正）

1. **「`player-animation-pixels.sh` 是红的」** —— 今天的读数是 **PASS**（31.14% 掩膜、2527 种颜色、动画/静止差异 63.61%）。所有者记忆里的红来自 `docs/CHAIN-RED-ATTRIBUTION-2026-11-22.md` 第 26 步：当时同一 tick 上同一 body 采到两条 locomotion clip（crouch-walk + run），t61 要求「每条采样都等于 pick」，于是必然冲突，被归为 **C 类真回归**（`MASK pixels=262681` vs pin 3156、`2.24%` vs `68.00%`）。**要如实并列两句**：这条门禁**今天绿**，但它**曾经是红的、且那次红不是本轮引入的**。两个读数不可互相取消——当时的 C 类归因文档仍然有效，只是当前代码路径下复现不出那条冲突（`animsum: players=2 moving=2 advanced=2 skipped=0`）。
2. **「工作区五轨与逐条复查状态机仍未接」** —— 12-04 已不成立。数据层（`demo_match_timeline`/`demo_motion_detect`）、绘制层（`timeline_hud.cpp`：回合带/击杀/异常轨/在场条/转速曲线/逐 tick 行）、状态机（`TimelineReviewMachine`：0.25× 慢放 → 3-2-1 → 停留 1 秒 → 1× 播 2 秒）**与产品接线（五个回调 + 帧循环）都在**，`review-workspace-check.sh` 186 断言 PASS。本轮又补了「开档直接进工作区」与「← 启动器」。
3. **「D2D 仍需显式 `--ui-shell-d2d on`」** —— 12-04 `7abbf2ed` 已把默认翻成 D2D（`native/include/ui_d2d.h:64` `mode = ShellMode::D2D`、:68 `reason = "d2d-default"`）。现在不带开关就是 D2D；要回旧外壳用 `--ui-shell-d2d off`。

### 6.2 真实剩下的缺口

1. **全链未跑**（见 5.3）。这是最大的未验证面：所有"绿"都是定向门禁 + 人眼，不是 43 步整链。
2. **D2D 工作区没有自己的像素门禁**。仓库根 169 个 `.sh` 里没有任何脚本调用 `d2d_shell_probe`（`grep -rl d2d_shell_probe --include='*.sh'` 结果为空）。D2D 的验证目前只有三条间接证据：探针 `--self-test 352` / `--smoke 32`、真实产品 trace、一张截图。**`ui-shell_check` 系列的断言覆盖的是旧 Win32 外壳。**
3. **12-03 记录的三个 D2D 实测缺陷没有独立复验门禁**：①画面不随 tick 更新、②第三人称/第一人称手上无武器、③左上角残留 HUD 文字。它们由 `3240931a`「开档改为重启进入已验证的 `--demo` 路径」+「D2D 模式每帧关旧 D3D HUD」一并解决，今天的 trace（`drawable=1` × 1620）与截图支持"已解决"，但**没有门禁把这三条钉住**，回归时不会有人报警。
4. **A13 holster 覆盖不足**：只有 `c_spy_arms` 带 holster 序列，其他 arms 模型只有 draw，多数切枪的 holster 阶段不可见。
5. **A15 子弹拖尾是风格草案**（线宽/颜色/淡出未定稿），非原版还原。
6. **D-21 整链**：step 13（observer `NOT-OBSERVED`）与 step 28（缺 07-02 录像）是**具名 SKIP**，不是 PASS。
7. **环境/输入红（既有，非本轮回归）**：`quality-audit` 缺 07-02 录像；`quiet-capture --device` 依赖本机音频设备；`map-geometry-lighting-check.sh` 为仪器/参考帧问题（16 条，15/16 与旧二进制一致）。
8. **实体网格表 96 项缓存上限**：满表时超出的饰品网格被跳过（`capacityRefusals` 与 trace 可见），不影响播放。
9. **M2–M7 未完成**：M2 统一翻默认（clean-matte 正式确认）待所有者拍板；M3 基线重生成 + 目视未做；**M4/M5 需要第二台 Windows 机器（原定 12-05 前就位，目前未就位）**；M6/M7 v0.1.0 私有 Release 目标 **2026-12-23～12-28**。
10. **工作树有 3915 项 untracked**（多棵 `native/build-*`、`work/`、`.scratch/`），未清理；不影响构建，但打包/交接时容易误带。
11. **便携包目录会被产品写入 `settings.ini`/`ui.ini`**：重打 zip 前必须删除，否则把本机音量/视角设置带给别人（本轮已删过一次）。

## 7. 门禁资产索引（要复核时按这张表跑）

| 类别 | 脚本 |
|---|---|
| 整链入口 | `verify-all.sh`（43 步）、`verify-release.sh`（21 步）、`verify-fast.sh`、`gate-registry-check.sh` |
| D2D 外壳 | `d2d_shell_probe`（`native/tools/d2d_shell_probe.cpp`，`--self-test` / `--smoke`）——**注意：它是探针，不是 `.sh` 门禁，没进任何整链** |
| 工作区 / 时间轴 | `match-timeline-check.sh`（171 行）、`review-workspace-check.sh`（579 行）、`timeline-hud-check.sh` |
| 渲染 / 像素 | `class-pixels-check.sh`、`pin-provenance-check.sh`、`third-person-weapon-check.sh`、`player-animation-pixels.sh`、`body-appearance-check.sh`、`outline-check.sh`、`minimap-hud-check.sh` |
| 动画 | `a8-move-blend-check.sh`、`a11-foot-orientation-check.sh`、`a12-gesture-layer-check.sh`、`a13-*`、`phase-seek-check.sh`、`pose-invariant-check.sh` |
| HUD / 输入 | `hud-check.sh`（1436 行）、`hud-live-check.sh`、`camera-ui-check.sh`、`settings-panel-check.sh`、`crosshair-check.sh` |
| 外壳 / 身份 | `ui-shell-check.sh`（885 行，**覆盖旧 Win32 外壳**）、`build-identity-check.sh`、`idle-spin-check.sh`、`launch-hygiene-check.sh` |

## 8. 下一步建议（按优先级）

1. **给 D2D 工作区写一条真门禁**（当前最大的验证空洞）：把 `d2d_shell_probe --self-test/--smoke` 接进 `verify-all.sh`，并补一条真实产品臂——同 demo 间隔 64 tick 抓两帧比 sha（钉住"画面随 tick 更新"）、抓 viewmodel 区域像素（钉住"手上有武器"）、断言左上角无残留 HUD 文本（钉住"不残留文字"）。三条各对应 12-03 记的一个缺陷，回归时才有报警。
2. **跑一次 `verify-release.sh` 21 步**（在所有者放行后），哪怕红也要拿到红在哪一步。
3. **人眼验收**：所有者按 §1 路径打开便携包，确认启动器 → 工作区 → 五轨 → F12 逐条复查 → 「← 启动器」→ Esc 这条回路走得通。
4. **M4/M5 第二台 Windows**：12-05 前未就位，需要所有者安排；这是 M6/M7 的前置。
5. **清理 untracked 与本机 `settings.ini`**，再打一次干净包（当前包已干净，但下次重打要记得）。

## 9. 待所有者拍板

1. **M2 是否直接把 `clean-matte` 设为默认视觉档**（决定 M3 基线怎么重生成）。
2. **第二台 Windows 机器何时就位**（M4/M5 阻塞项）。
3. **发布前是否要求跑完 `verify-release` 21 步**，还是继续按"人眼实测验收"放行。

---

*本文所有读数均为 2026-12-04 19:00–19:10（+0800）在本机实测，命令与文件路径可直接复跑核验。未跑的一律标注 NOT RUN，没有把探针读数当整链结果。*
