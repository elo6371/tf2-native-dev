# Direct2D 自绘 UI 基础设施设计（方案乙，2026-12-03）

> 依据：所有者 2026-12-03 17:03 裁决（第 16 项方案乙）——按 `docs/UI-SHELL-DESIGN-2026-11-22.md` §9 与 `docs/design-previews/09-1/09-2/09-3` 执行 Direct2D 自绘启动窗口与工作区；**废弃 S1–S6 Win32 外壳**。验收方式沿用第 13 项的「所有者人眼实测」，不要求像素级 OFF/ON。

## 1. 回退范围（已只读核实）

- **保留**：S1 全屏切换（`41e24e80`）；§9 的数据/逻辑层——`native_ui`（recentDemos/导入状态）、`demo_motion_detect`、`demo_match_timeline`、`timeline_hud`/`composeTimelineStrip`（五条轨道绘制形状）、`TimelineReviewMachine`（0.25× 复查状态机）、`playback_state`、`map_overviewBuildInput`（玩家行数据）。
- **废弃**：S2 菜单/工具栏/状态栏、S2b 深色 owner-draw、S3 ListView 面板、S4 GDI 时间轴标记、S5 GDI 全屏叠加（纯绘制列表 `composeUiShellFullscreenOverlay` 可保留）、S6 默认翻转；`createNativeUiControls` 全部旧按钮（含 Import/Open/Play/Stop/Tick/Reverse/时间轴 trackbar/HUD 控件/结果 listbox）。
- **可复用片段**（约 800–1,200 行，含 §9 所需 350–600 行）：`buildUiShellPlayerRows`、`buildUiShellTimelineMarkers`、`buildUiShellKillfeedRows`、Uber 队伍 census 归属、`ui_strings.cpp` 中文表、部分几何/命中测试。
- **回退记录**：在 `ba9ea32c` 打 annotated tag `snapshot-2026-12-03-pre-d2d`（含 S1–S6+S2b+文档），作为唯一回退点。
- **过渡策略（推荐 C，两阶段）**：阶段 1 保留 Win32 外壳在非默认开关 `--ui-shell-legacy` 下供 A/B；阶段 2 D2D 验收通过后删除全部 Win32 代码与 `--ui-shell*` 开关。

## 2. 窗口与消息模型（建议）

- **单窗口、启动态→工作态**：复用现有 `wWinMain`/窗口类与消息泵，新增一个「shell 模式」状态（Startup / Workspace），不另起进程；理由：现有 `WM_DROPFILES`、DPI、设置、隐藏窗口/采集路径都挂在同一窗口过程上，独立窗口会复制这些。
- **启动窗口**（09-1/§9.1）：940×640（09-2/09-3 与 §9.1 一致；09-1 的 760×540 作为早期稿，按 940×640 执行）。内容：拖入/打开 `.dem`、最近打开（`ui.ini recentDemo0..7`）、分析进度与完整性行、异常列表。
- **工作区**：顶部比分、右侧玩家面板、底部五条轨道、异常列表、逐条复查；S1 全屏保留。
- **脚本/门禁路径保持**：`--hidden-window`、`--capture-*`、`--ui-shell-legacy` 不进入 D2D 启动态；无 demo 的脚本运行仍走现有播放循环（与今天一致）。
- 消息路由：`WM_PAINT`/`WM_ERASEBKGND` 交给 D2D；`WM_DROPFILES`/DPI/快捷键沿用现有处理；旧控件不再创建。

## 3. D3D/D2D 互操作（建议）

- 复用现有 D3D11 设备与 DXGI swap chain：通过 `IDXGISurface` 创建 D2D bitmap（`D2D1_BITMAP_OPTIONS_TARGET | CANNOT_DRAW`），D2D 在 D3D 世界渲染之后、Present 之前绘制 UI；启动窗口阶段只画 D2D。
- **不做**双设备/独立工厂：避免两份适配器状态与 DPI 不一致；D2D 设备丢失与 D3D 一起重建。
- HUD 的世界内元素（小地图/时间线/全屏叠加）继续走现有 `Renderer::HudPrimitive`（已验收）；D2D 只负责外壳/启动窗口/工作区面板，二者不重叠。
- 文本：DirectWrite；UI 字体默认 Bahnschrift/Segoe UI，若用户 TF2 目录存在 `TF2 Build/TF2 Secondary` 则运行时加载（不入库，授权原因），缺字回退 CJK 字体；测量/省略号有确定规则。

## 4. 调色板

所有者要求「和预览版一样」，**以预览稿色值为准**：深底 `#2B2725`、面板 `#36302C`、高亮 `#463E38`、文字 `#EBE2CA`、红队 `#BD3B3B`、蓝队 `#5B7A8C`、提示 `#CF6A32`、告警 `#FF4B3E`。S2b 的 `#1E1A18/#28231F/#322C28/#B8383B/#5885A2/#FF5544` 作为历史实现，不再作为基准。

## 5. 数据复用与唯一缺口

§9 所需元素与现有 API 的对应（审计 §5）：启动/最近列表/导入进度/完整性行/摘要/异常行/点击跳转/玩家面板/Uber 格/五条轨道/复查状态机——数据或逻辑均已存在（`UiResultRow`、`MatchTimelineReport`、`TimelineHudView`、`TimelineReviewMachine`、`OverviewPlayer`、`DemoFxCensus` 等）。
**唯一数据缺口**：按 sha256 的分析结果缓存（`session.demoSha256` 已有，但没有持久化缓存）。首版可先不做缓存（每次扫描），缓存作为独立小项。

## 6. 实施顺序（按裁决）

1. **本设计稿**（窗口模型/互操作/DPI/文本/回退）——你审。
2. **启动窗口 09-1**：D2D 基础设施 + 940×640 启动态（拖入/最近/扫描进度/异常列表），接现有数据层；旧 `createNativeUiControls` 不再创建。
3. **点击跳转 09-2**：异常行→工作区，seek 到 start−200 tick、跟随玩家（复用 `activateResultRow`/`applyPlaybackRequest`/`g_spectateManualTarget`）。
4. **工作区五条轨道**：轨道 1/3/5 新接 UI（`TimelineHudView` 已有形状），轨道 2/4 复用 `composeTimelineStrip`；09-3 视觉参照。
5. **逐条复查状态机**：0.25×→3-2-1→停 1s→1×2s，复用 `TimelineReviewMachine`，按需新建小文件。

## 7. 验证

- 所有者人眼实测（第 13 项口径）；不要求像素 OFF/ON。
- 自检：新增 D2D 窗口自检（启动/绘制一帧/关闭不崩溃；类似 `native_ui_probe --self-test`），以及变异（破坏 recentDemo 读取或异常列表绑定必须红）。
- 回归保护：现有播放/相机/HUD/采集路径的调用不变；`--hidden-window`/`--capture-*` 与 `--ui-shell-legacy` 下的旧路径仍可跑；两族 pin 不因 UI 改动移动（D2D 只在窗口态绘制，不进 D3D 帧）。
- 白屏（BUG-UI-2 ②）在 D2D 重做后**重新验证**，不假定自动消失。

## 8. 决策记录（2026-12-03，所有者授权 F 代拍）

- **D1 单窗口**：复用现有 `wWinMain`/窗口过程，增加 Startup/Workspace 状态；不另起进程。
- **D2 D2D 复用 DXGI**：`IDXGISurface` → D2D bitmap，跟随同一 D3D11 设备/交换链重建。
- **D3 调色板以预览稿为准**：`#2B2725/#36302C/#463E38/#EBE2CA/#BD3B3B/#5B7A8C/#CF6A32/#FF4B3E`。
- **D4 启动窗口 940×640**（09-2/09-3/§9.1）。
- **D5 过渡期保留 `--ui-shell-legacy`**；D2D 验收后（S6 等价步骤）删除 Win32 层。
- **D6 首版不做 sha256 分析缓存**；缓存单独立项。
- **D7 `createNativeUiControls` 彻底退役**（含 Import/Open/Play/Stop/Tick/Reverse/时间轴/HUD/结果 listbox）。

## 9. 原始待确认问题（已由 §8 决策回答）

1. 窗口模型：单窗口启动态→工作态（推荐）还是独立启动窗口？
2. D2D 复用现有 D3D11/DXGI 后缓冲（推荐）还是独立设备？
3. 调色板以预览稿为准（推荐，符合「和预览版一样」）？
4. 启动窗口尺寸 940×640（09-2/09-3/§9.1）为准（推荐）？
5. 过渡期保留 `--ui-shell-legacy` 做 A/B（推荐）还是直接删除 Win32 层？
6. 分析结果缓存（sha256）首版是否必须？
7. 旧 `createNativeUiControls` 是否保留一个「开发期调试入口」开关，还是彻底删除？
